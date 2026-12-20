"""R1 cancellation simulation: learned canceller versus known-dither oracle.

Generates synthetic two-channel TI-ADC frames with a known tone, a known sparse
signed pulse train and Gaussian noise, then calls the production deterministic
output stage through ``adc_signal_replay``.  Two measurements are reported:

* channel A, channel B, and the A/B interleaved output;
* tone-to-residual ratio before cancellation, after the learned production
  canceller, and after exact known-dither subtraction (oracle).

This is a simulation harness for the paper's R1 phase.  It does not change the
production estimator and does not access the board.  The tone-to-residual ratio
is a full-record fundamental/fit-residual power ratio, not a formal IEEE SNDR
measurement.

Usage:
    python checks/cancellation_sim.py
    python checks/cancellation_sim.py --trials 30 --out calibration_out/cancellation_sim
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_EXE = ROOT / "build/cloud-7cee66d7-native/adc_signal_replay.exe"

FS_LANE = 1.3e9
FS_INT = 2.6e9
TONE_HZ = 199.375e6
N_SAMPLES = 1020
PERIOD = 65
START = 30.0
TONE_AMP = 800.0
DITHER_AMP = 600.0
EDGE = 2.0
TOP = 2.0
NOISE_DEFAULT = 1.0
EVENTS_DEFAULT = 15

CONDITIONS = {
    "noise": [0.25, 0.5, 1.0, 2.0, 4.0, 8.0],
    "record": [512, 640, 768, 896, 1020],
    "period": [13, 65, 130],
    "gain_b": [1.0, 1.08],
}


def raised_cosine_pulse(t: np.ndarray, er: float = EDGE, tw: float = TOP) -> np.ndarray:
    """The same raised-cosine pulse shape used by the C simulator tests."""
    out = np.zeros_like(t, dtype=float)
    total = 2.0 * er + tw
    m = (t >= 0.0) & (t < er)
    out[m] = 0.5 * (1.0 - np.cos(np.pi * t[m] / er))
    m = (t >= er) & (t < er + tw)
    out[m] = 1.0
    m = (t >= er + tw) & (t < total)
    out[m] = 0.5 * (1.0 - np.cos(np.pi * (total - t[m]) / er))
    return out


def tone_fit(y: np.ndarray, fs: float, freq: float = TONE_HZ) -> tuple[float, float, float]:
    """Least-squares cosine/sine/DC fit over the whole record.

    Returns (tone-to-residual dB, fitted amplitude, fitted phase in degrees).
    This is the same metric used by the offline paired check: a full-record
    fundamental-to-fit-residual ratio, not a formal SNDR.
    """
    y = np.asarray(y, dtype=float)
    n = len(y)
    z = y - y.mean()
    i = np.arange(n, dtype=float)
    w = 2.0 * np.pi * freq / fs
    c = np.cos(w * i)
    s = np.sin(w * i)
    c -= c.mean()
    s -= s.mean()
    cc = np.dot(c, c)
    ss = np.dot(s, s)
    cs = np.dot(c, s)
    cy = np.dot(c, z)
    sy = np.dot(s, z)
    det = cc * ss - cs * cs
    a = (cy * ss - sy * cs) / det
    b = (sy * cc - cy * cs) / det
    tone = a * c + b * s
    err = z - tone
    ratio = 10.0 * math.log10(float(np.dot(tone, tone) / np.dot(err, err)))
    return ratio, float(math.hypot(a, b)), float(math.degrees(math.atan2(-b, a)))


def interleave(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    out = np.empty(2 * len(a), dtype=float)
    out[0::2] = a
    out[1::2] = b
    return out


@dataclass(frozen=True)
class TrialSpec:
    condition: str
    level: float
    trial: int
    seed: int
    n_samples: int
    n_events: int
    period: int
    noise_sigma: float
    gain_b: float


def n_events_for(period: int, n_samples: int = N_SAMPLES) -> int:
    # The production canceller assumes the event grid continues to the frame
    # edge.  Generate a pulse at every grid position whose start is in frame;
    # the last pulse may be truncated by the frame boundary.
    return int(math.ceil((n_samples - START) / period))


def make_trial(spec: TrialSpec) -> dict:
    rng = np.random.default_rng(spec.seed)
    n = spec.n_samples
    i = np.arange(n, dtype=float)

    signs = rng.choice(np.array([-1.0, 1.0]), size=spec.n_events)
    if np.all(signs == signs[0]):
        signs[0] *= -1.0
    phi = float(rng.uniform(0.0, 2.0 * math.pi))

    tone_a = TONE_AMP * np.sin(2.0 * math.pi * TONE_HZ * i / FS_LANE + phi)
    tone_b = TONE_AMP * np.sin(2.0 * math.pi * TONE_HZ * (i + 0.5) / FS_LANE + phi)

    dither_a = np.zeros(n, dtype=float)
    dither_b = np.zeros(n, dtype=float)
    for j in range(spec.n_events):
        center = START + j * spec.period
        dither_a += signs[j] * DITHER_AMP * raised_cosine_pulse(i - center)
        # Channel B samples half a lane period after A (nominal TI geometry).
        dither_b += signs[j] * DITHER_AMP * raised_cosine_pulse(i + 0.5 - center)

    noise_a = rng.normal(0.0, spec.noise_sigma, n)
    noise_b = rng.normal(0.0, spec.noise_sigma, n)
    a = tone_a + dither_a + noise_a
    b = spec.gain_b * (tone_b + dither_b) + noise_b

    # Exact known-dither oracle: subtract the true injected waveform from each
    # channel.  This is the known-sequence upper bound.
    oracle_a = a - dither_a
    oracle_b = b - spec.gain_b * dither_b

    return {
        "a": a,
        "b": b,
        "oracle_a": oracle_a,
        "oracle_b": oracle_b,
        "signs": signs,
    }


def run_replay(exe: Path, a: np.ndarray, b: np.ndarray, workdir: Path) -> tuple[np.ndarray, np.ndarray, dict]:
    """Run the production output stage through adc_signal_replay."""
    with tempfile.TemporaryDirectory(prefix="r1_", dir=str(workdir)) as td:
        td = Path(td)
        inp = td / "input.csv"
        out = td / "output.csv"
        with inp.open("w", newline="") as fh:
            w = csv.writer(fh)
            w.writerow(("sample", "time_s", "output_a_codes", "output_b_codes"))
            for i in range(len(a)):
                w.writerow((i, f"{i / FS_LANE:.17g}", f"{a[i]:.17g}", f"{b[i]:.17g}"))
        proc = subprocess.run([str(exe), str(inp), str(out), "1300000000"],
                              capture_output=True, text=True)
        if proc.returncode not in (0, 1):
            raise RuntimeError(f"adc_signal_replay failed ({proc.returncode}): {proc.stderr.strip()}")
        with out.open(newline="") as fh:
            rows = list(csv.DictReader(fh))
        meta = json.loads(out.with_suffix(".json").read_text())
    oa = np.array([float(r["output_a_codes"]) for r in rows], dtype=float)
    ob = np.array([float(r["output_b_codes"]) for r in rows], dtype=float)
    return oa, ob, meta


def make_specs(trials: int, base_seed: int) -> list[TrialSpec]:
    specs: list[TrialSpec] = []
    default_events = n_events_for(PERIOD)
    for ci, (condition, levels) in enumerate(CONDITIONS.items()):
        for li, level in enumerate(levels):
            for t in range(trials):
                spec = TrialSpec(
                    condition=condition,
                    level=float(level),
                    trial=t,
                    seed=base_seed + ci * 100_000 + li * 1_000 + t,
                    n_samples=N_SAMPLES,
                    n_events=default_events,
                    period=PERIOD,
                    noise_sigma=NOISE_DEFAULT,
                    gain_b=1.0,
                )
                if condition == "noise":
                    spec = TrialSpec(**{**spec.__dict__, "noise_sigma": float(level)})
                elif condition == "record":
                    spec = TrialSpec(**{**spec.__dict__, "n_samples": int(level),
                                        "n_events": n_events_for(PERIOD, int(level))})
                elif condition == "period":
                    spec = TrialSpec(**{**spec.__dict__, "period": int(level),
                                        "n_events": n_events_for(int(level), N_SAMPLES)})
                elif condition == "gain_b":
                    spec = TrialSpec(**{**spec.__dict__, "gain_b": float(level)})
                specs.append(spec)
    return specs


def summarise(rows: list[dict]) -> list[dict]:
    groups: dict[tuple[str, float], list[dict]] = {}
    for row in rows:
        groups.setdefault((row["condition"], row["level"]), []).append(row)
    out: list[dict] = []
    for (condition, level), group in groups.items():
        keys = ("before_ab_db", "after_ab_db", "oracle_ab_db",
                "before_a_db", "after_a_db", "before_b_db", "after_b_db")
        rec = {"condition": condition, "level": level, "trials": len(group),
               "cancelled": sum(1 for r in group if r["status"] == "cancelled")}
        for k in keys:
            vals = np.array([r[k] for r in group], dtype=float)
            rec[k + "_mean"] = float(vals.mean())
            rec[k + "_std"] = float(vals.std(ddof=1)) if len(vals) > 1 else 0.0
        rec["improvement_ab_db_mean"] = rec["after_ab_db_mean"] - rec["before_ab_db_mean"]
        rec["gap_to_oracle_ab_db_mean"] = rec["after_ab_db_mean"] - rec["oracle_ab_db_mean"]
        out.append(rec)
    return out


def plot_summary(summary: list[dict], path: Path) -> None:
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except Exception as exc:  # pragma: no cover - optional output
        print(f"warning: no plot: {exc}")
        return
    fig, axs = plt.subplots(2, 2, figsize=(11, 7.2))
    for ax, cond, xlabel, xscale in [
        (axs[0, 0], "noise", "noise RMS (codes)", "log"),
        (axs[0, 1], "record", "record length (lane samples)", "linear"),
        (axs[1, 0], "period", "event period (lane samples)", "log"),
        (axs[1, 1], "gain_b", "channel-B gain", "linear"),
    ]:
        rows = [r for r in summary if r["condition"] == cond]
        x = [r["level"] for r in rows]
        for key, label, color in (
            ("before_ab_db", "before", "#7b8794"),
            ("after_ab_db", "learned", "#1f6fb2"),
            ("oracle_ab_db", "known-dither oracle", "#d97706"),
        ):
            y = [r[key + "_mean"] for r in rows]
            ax.plot(x, y, marker="o", label=label, color=color)
        ax.set_xscale(xscale)
        ax.set_xlabel(xlabel)
        ax.set_ylabel("interleaved tone-to-residual (dB)")
        ax.grid(True, alpha=0.25)
        ax.set_title(f"{cond} sweep")
    handles, labels = axs[0, 0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=3, frameon=False)
    fig.tight_layout(rect=(0, 0.06, 1, 1))
    fig.savefig(path, dpi=160)
    plt.close(fig)


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--trials", type=int, default=20, help="trials per condition level (default 20)")
    ap.add_argument("--seed", type=int, default=20261219, help="base RNG seed")
    ap.add_argument("--exe", type=Path, default=DEFAULT_EXE, help="adc_signal_replay executable")
    ap.add_argument("--out", type=Path, help="output directory")
    args = ap.parse_args(argv)

    if not args.exe.exists():
        raise SystemExit(f"missing executable: {args.exe}")
    out = args.out or (ROOT / "calibration_out" / f"cancellation_sim_{time.strftime('%Y%m%d_%H%M%S')}")

    specs = make_specs(args.trials, args.seed)
    out.mkdir(parents=True, exist_ok=True)
    work = out / "_work"
    work.mkdir(exist_ok=True)

    rows: list[dict] = []
    t0 = time.time()
    for idx, spec in enumerate(specs, 1):
        trial = make_trial(spec)
        oa, ob, meta = run_replay(args.exe, trial["a"], trial["b"], work)

        # Exact oracle outputs are measured with the same fit as the production
        # output.  The canceller output for a pass-through is unchanged input.
        before_ab = interleave(trial["a"], trial["b"])
        after_ab = interleave(oa, ob)
        oracle_ab = interleave(trial["oracle_a"], trial["oracle_b"])

        def scores(streams: dict[str, tuple[np.ndarray, float]]) -> dict[str, float]:
            out_d: dict[str, float] = {}
            for label, (y, fs) in streams.items():
                db, amp, phase = tone_fit(y, fs)
                out_d[label] = db
                out_d[label + "_amp"] = amp
                out_d[label + "_phase"] = phase
            return out_d

        sb = scores({"a": (trial["a"], FS_LANE), "b": (trial["b"], FS_LANE), "ab": (before_ab, FS_INT)})
        sa = scores({"a": (oa, FS_LANE), "b": (ob, FS_LANE), "ab": (after_ab, FS_INT)})
        so = scores({"a": (trial["oracle_a"], FS_LANE), "b": (trial["oracle_b"], FS_LANE), "ab": (oracle_ab, FS_INT)})

        row = {
            "condition": spec.condition,
            "level": spec.level,
            "trial": spec.trial,
            "seed": spec.seed,
            "n_samples": spec.n_samples,
            "n_events": spec.n_events,
            "period": spec.period,
            "noise_sigma": spec.noise_sigma,
            "gain_b": spec.gain_b,
            "status": meta.get("status", ""),
            "reason": meta.get("reason", ""),
            "detected_events": meta.get("events", ""),
            "detected_period": meta.get("period_samples", ""),
            "validation_db_a": meta.get("validation_db_a", ""),
            "validation_db_b": meta.get("validation_db_b", ""),
            "before_a_db": sb["a"], "after_a_db": sa["a"], "oracle_a_db": so["a"],
            "before_b_db": sb["b"], "after_b_db": sa["b"], "oracle_b_db": so["b"],
            "before_ab_db": sb["ab"], "after_ab_db": sa["ab"], "oracle_ab_db": so["ab"],
            "amp_change_ab_pct": 100.0 * (sa["ab_amp"] / sb["ab_amp"] - 1.0) if sb["ab_amp"] else float("nan"),
            "phase_change_ab_deg": (sa["ab_phase"] - sb["ab_phase"] + 180.0) % 360.0 - 180.0,
        }
        rows.append(row)
        if idx % 20 == 0 or idx == len(specs):
            print(f"[{idx}/{len(specs)}] {time.time()-t0:.1f}s")

    fields = list(rows[0].keys())
    with (out / "trials.csv").open("w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=fields)
        w.writeheader()
        w.writerows(rows)

    summaries = summarise(rows)
    with (out / "summary.csv").open("w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=list(summaries[0].keys()))
        w.writeheader()
        w.writerows(summaries)

    (out / "run.json").write_text(json.dumps({
        "script": "checks/cancellation_sim.py",
        "exe": str(args.exe),
        "trials_per_level": args.trials,
        "seed": args.seed,
        "n_samples": N_SAMPLES,
        "tone_hz": TONE_HZ,
        "fs_lane": FS_LANE,
        "fs_interleaved": FS_INT,
        "conditions": CONDITIONS,
        "note": "tone-to-residual is a full-record fundamental/fit-residual ratio, not formal SNDR",
    }, indent=2), encoding="utf-8")

    plot_summary(summaries, out / "r1_overview.png")
    print(f"\nwrote {out}")
    print("condition   level   n  cancelled  before_ab  after_ab  oracle_ab  gap_to_oracle")
    for s in summaries:
        print(f"{s['condition']:9s} {s['level']:7g} {s['trials']:3d}  {s['cancelled']:3d}  "
              f"{s['before_ab_db_mean']:8.2f}  {s['after_ab_db_mean']:8.2f}  "
              f"{s['oracle_ab_db_mean']:8.2f}  {s['gap_to_oracle_ab_db_mean']:8.2f}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
