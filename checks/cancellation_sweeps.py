"""Paired R1 amplitude/noise and input-frequency sweeps. No board access.

Run from the repository root with NumPy, a host C compiler and the built
adc_signal_replay executable. See --help. No signal metadata enters the C stage.
"""
from __future__ import annotations

import argparse
import csv
import ctypes as ct
import gzip
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

import numpy as np

if __package__:
    from . import cancellation_sim as sim
else:
    import cancellation_sim as sim

N, PERIOD, FS = sim.N_SAMPLES, sim.PERIOD, sim.FS_LANE
T = np.arange(2 * N) * 0.5
PEAKS = (0, 2, 4, 6, 8, 10, 12, 16, 20, 24, 32, 48, 60, 80, 96, 120,
         160, 240, 320, 480, 600, 800, 1200)
SIGMAS = (0.25, 0.5, 1, 2, 4, 8)
FREQ_PEAKS = (0, 60, 600)
FREQ_MHZ = (2, 4, 5, 6, 8, 10, 20, 25, 40, 50, 75, 80, 100, 120, 125, 150,
            160, 175, 180, 195, 198.046875, 199.31640625, 199.375, 200,
            200.5859375, 220, 225, 240, 250, 275, 280, 300, 320, 325, 340,
            350, 375, 400, 425, 440, 450, 475, 480, 500, 520, 525, 550, 560,
            575, 600, 620, 625, 640, 642, 644, 645, 646, 648)
BUILD = sim.ROOT / "build" / "r1-sweeps"
CORE = sim.ROOT / "calibration_loop_c"
BRIDGE = Path(__file__).with_name("cancellation_replay_bridge.c")


def grid(which="main"):
    if which == "candidate":
        return [(mhz * 1e6, 120, sd, "candidate") for mhz in FREQ_MHZ for sd in (1, 8)]
    if which == "offset":
        # Resolve the 250 and 575 MHz failures within their 512-point FFT bins.
        # Both have fractional index 6/13. Bin 78 contains the original tone.
        fractions = (0, .1, .2, .3, .35, .375, .39, .40, .41, .42, .43, .44,
                     .45, .46, 6/13, .47, .48, .49, .495, .5, .505, .51, .52,
                     .53, 7/13, .54, .55, .56, .58, .6, .625, .65, .7, .8, .9)
        return [((k + frac) * FS / 512, peak, 1, "offset")
                for k in (78, 98, 226) for frac in fractions for peak in FREQ_PEAKS]
    if which == "validation":
        # Fixed from the first grid. Recheck each observed 95% crossing,
        # its neighbours and a common candidate on fresh seeds.
        crossings = (6, 8, 16, 24, 48, 96)
        cells = []
        for sd, level in zip(SIGMAS, crossings):
            i = PEAKS.index(level)
            peaks = {0, 120, 160, *PEAKS[i-1:i+2]}
            if sd == 1:
                peaks.update((60, 600))
            cells.extend((sim.TONE_HZ, peak, sd, "validation") for peak in sorted(peaks))
        return cells
    # Reuse the three shared anchor cells instead of counting them twice.
    cells = {(sim.TONE_HZ, peak, sd): "noise" for sd in SIGMAS for peak in PEAKS}
    for mhz in FREQ_MHZ:
        for peak in FREQ_PEAKS:
            key = (mhz * 1e6, peak, 1)
            cells[key] = "both" if key in cells else "frequency"
    return [(*key, name) for key, name in cells.items()]


def load_bridge(cc, *, core=CORE, build=BUILD):
    build.mkdir(parents=True, exist_ok=True)
    library = build / ("replay.dll" if os.name == "nt" else "replay.so")
    flags = ["-std=c11", "-O3", "-DNDEBUG", "-Wall", "-Wextra", "-Wpedantic",
             "-Wconversion", "-Wshadow", "-shared"]
    if os.name != "nt":
        flags.append("-fPIC")
    subprocess.run([cc, *flags, "-I", str(core), str(BRIDGE),
                    str(core / "adc_calibration_loop.c"), "-o", str(library), "-lm"],
                   check=True)
    f = ct.CDLL(str(library)).replay_lanes
    matrix = np.ctypeslib.ndpointer(dtype=np.float64, shape=(2, N), flags="C_CONTIGUOUS")
    f.argtypes = [matrix, ct.c_size_t, ct.c_double, matrix, ct.POINTER(ct.c_char_p),
                  ct.POINTER(ct.c_uint), ct.POINTER(ct.c_uint)]
    f.restype = ct.c_char_p

    def replay(x):
        lanes = np.ascontiguousarray(x.reshape(N, 2).T)
        out = np.empty_like(lanes)
        reason, period, events = ct.c_char_p(), ct.c_uint(), ct.c_uint()
        status = f(lanes, N, FS, out, ct.byref(reason), ct.byref(period), ct.byref(events))
        if not status or not reason.value:
            raise RuntimeError("Output stage failed")
        y = out.T.ravel()
        if status != b"cancelled" and not np.array_equal(y, x):
            raise RuntimeError("Pass-through changed the record")
        return y, status.decode(), reason.value.decode(), period.value, events.value

    return replay


def stimulus(seed):
    # Unit noise, signs, tone phase and fractional grid alignment are paired
    # across the entire grid. Include partial events from both frame edges.
    rng = np.random.default_rng(seed)
    phase, start = rng.uniform(-np.pi, np.pi), rng.uniform(0, PERIOD)
    noise = rng.normal(size=2 * N)
    starts = np.arange(start - PERIOD, N, PERIOD)
    dither = np.zeros_like(T)
    for s, sign in zip(starts, rng.choice([-1., 1.], len(starts))):
        dither += sign * sim.raised_cosine_pulse(T - s)
    return seed, phase, start, noise, dither


def make_frame(stim, freq, peak, sigma):
    _, phase, _, noise, pulse = stim
    tone = sim.TONE_AMP * np.sin(2 * np.pi * freq * T / FS + phase)
    injected = peak * pulse
    x = np.rint(tone + sigma * noise + injected)
    if x.min() <= -8192 or x.max() >= 8191:
        raise ValueError("ADC rail reached")
    return x, x - injected


def check_bridge(replay, exe, stims):
    # Compare full output arrays and decisions with the stock CSV path.
    checks = [(sim.TONE_HZ, p, s) for p, s in
              [(0, 1), (10, 1), (60, 1), (600, 1), (1200, 8), (48, 4)]]
    checks += [(f * 1e6, 600, 1) for f in (2, 199.31640625, 325, 640)]
    n = 0
    for stim in stims[:2]:
        for freq, peak, sd in checks:
            x, _ = make_frame(stim, freq, peak, sd)
            y, *meta = replay(x)
            a, b, result = sim.run_replay(exe, x[::2], x[1::2], BUILD)
            expected = [result[k] for k in ("status", "reason", "period_samples", "events")]
            if meta != expected or not np.array_equal(y, sim.interleave(a, b)):
                raise RuntimeError(f"CSV replay mismatch at {freq}, {peak}, {sd}")
            n += 1
    return n


def run_cell(cell, stims, replay):
    freq, peak, sigma, sweep = cell
    rows = []
    for stim in stims:
        seed, phase, start = stim[:3]
        x, oracle = make_frame(stim, freq, peak, sigma)
        y, status, reason, period, events = replay(x)
        before = sim.tone_fit(x, sim.FS_INT, freq)[0]
        after, amp, angle = sim.tone_fit(y, sim.FS_INT, freq)
        ideal, ref_amp, ref_angle = sim.tone_fit(oracle, sim.FS_INT, freq)
        rows.append(dict(sweep=sweep, frequency_mhz=freq / 1e6, peak_codes=peak,
                         sigma_codes=sigma, seed=seed, phase_rad=phase, start_samples=start,
                         status=status, reason=reason, period=period, events=events,
                         unchanged=int(np.array_equal(x, y)), before_db=before, after_db=after,
                         oracle_db=ideal, gain_db=after - before, gap_db=after - ideal,
                         amp_error_pct=100 * (amp / ref_amp - 1),
                         phase_error_deg=(angle - ref_angle + 180) % 360 - 180))
    return rows


def summarise(rows):
    n = len(rows)
    ok = [r for r in rows if r["status"] == "cancelled"]
    rejected = Counter(r["reason"] for r in rows if r["status"] != "cancelled")
    p = len(ok) / n
    z = 1.959963984540054
    denom = 1 + z*z / n
    centre = (p + z*z / (2*n)) / denom
    width = z * math.sqrt((p*(1-p) + z*z/(4*n)) / n) / denom
    s = {k: rows[0][k] for k in ("sweep", "frequency_mhz", "peak_codes", "sigma_codes")}
    s.update(frames=n, cancelled=len(ok), unchanged=sum(r["unchanged"] for r in rows),
             success_pct=100*p, wilson95_lo_pct=max(0, 100*(centre-width)),
             wilson95_hi_pct=min(100, 100*(centre+width)),
             wrong_period=sum(r["period"] != PERIOD for r in ok),
             worse_over_0p1_db=sum(r["gain_db"] < -0.1 for r in rows),
             rejections=json.dumps(rejected, sort_keys=True))
    for field in ("before_db", "after_db", "oracle_db", "gain_db", "gap_db"):
        s[field] = np.mean([r[field] for r in rows])
    s["gain_median_db"] = np.median([r["gain_db"] for r in rows])
    s["accepted_gap_db"] = np.mean([r["gap_db"] for r in ok]) if ok else ""
    for field in ("amp_error_pct", "phase_error_deg"):
        s["abs_p95_" + field] = np.percentile([abs(r[field]) for r in rows], 95)
        s["abs_max_" + field] = max(abs(r[field]) for r in rows)
    return s


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--grid", choices=("main", "offset", "validation", "candidate"), default="main")
    parser.add_argument("--trials", type=int, default=100)
    parser.add_argument("--seed", type=int, default=4825000)
    parser.add_argument("--workers", type=int, default=min(os.cpu_count() or 1, 8))
    parser.add_argument("--cc", default=os.getenv("CC", "gcc"))
    parser.add_argument("--exe", type=Path, default=sim.DEFAULT_EXE)
    args = parser.parse_args()
    if args.trials < 1 or args.seed < 0 or args.workers < 1:
        parser.error("trials and workers must be positive and seed nonnegative")
    out = args.out
    if out.exists() and any(out.iterdir()):
        parser.error("Choose an empty output directory to preserve previous results")
    cells = grid(args.grid)
    stims = [stimulus(args.seed + t) for t in range(args.trials)]
    replay = load_bridge(args.cc)
    verified = check_bridge(replay, args.exe.resolve(), stims)
    print(f"{verified} exact CSV checks passed. Running {len(cells)} cells.", flush=True)
    out.mkdir(exist_ok=True, parents=True)
    t0 = time.monotonic()
    with (out / "summary.csv").open("w", newline="") as sf, \
            gzip.open(out / "trials.csv.gz", "wt", newline="") as tf, \
            ThreadPoolExecutor(max_workers=args.workers) as pool:
        def run(cell):
            return run_cell(cell, stims, replay)

        for i, rows in enumerate(pool.map(run, cells), 1):
            s = summarise(rows)
            if i == 1:
                sw = csv.DictWriter(sf, fieldnames=list(s))
                tw = csv.DictWriter(tf, fieldnames=list(rows[0]))
                sw.writeheader()
                tw.writeheader()
            sw.writerow(s)
            tw.writerows(rows)
            if i % 20 == 0 or i == len(cells):
                sf.flush()
                print(f"{i}/{len(cells)} cells, {time.monotonic()-t0:.1f} s", flush=True)
    sources = [Path(__file__), Path(sim.__file__), BRIDGE,
               CORE / "adc_calibration_loop.c", *sorted(CORE.glob("*.h"))]
    config = dict(grid=args.grid, cells=len(cells), trials_per_cell=args.trials, seed=args.seed,
                  csv_crosschecks=verified, samples_per_lane=N, fs_lane_hz=FS,
                  period_per_lane=PERIOD, tone_peak=sim.TONE_AMP, main_hz=sim.TONE_HZ,
                  pulse_edge=sim.EDGE, pulse_top=sim.TOP,
                  peaks=sorted({cell[1] for cell in cells}),
                  sigmas=sorted({cell[2] for cell in cells}),
                  frequency_mhz=sorted({cell[0] / 1e6 for cell in cells if cell[3] != "noise"}),
                  frequency_peaks=sorted({cell[1] for cell in cells
                                          if cell[3] in ("both", "frequency", "offset", "candidate")}),
                  python=sys.version.split()[0], numpy=np.__version__,
                  compiler=subprocess.check_output([args.cc, "--version"], text=True).splitlines()[0],
                  source_sha256={p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in sources})
    (out / "run.json").write_text(json.dumps(config, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
