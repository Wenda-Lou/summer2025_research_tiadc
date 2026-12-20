"""Isolated R1 diagnostic. Test both frequency neighbours before taking a step.

Only the throwaway host build under build/r1-sweeps is edited. The paired
baseline is the unchanged production candidate grid from cancellation_sweeps.
"""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
import os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import shutil

if __package__:
    from . import cancellation_sweeps as sweep
else:
    import cancellation_sweeps as sweep


def build_probe(cc):
    work = sweep.BUILD / "fit-probe"
    work.mkdir(parents=True, exist_ok=True)
    header = "adc_calibration_loop_output.h"
    for src in [sweep.CORE / "adc_calibration_loop.c", *sweep.CORE.glob("*.h")]:
        if src.name != header:
            shutil.copyfile(src, work / src.name)
    code = (sweep.CORE / header).read_text(encoding="utf-8")
    # Freeze the search centre during the pair of tests. Keep the best SSE.
    for old, new in (
        ("int improved = 0;", "int improved = 0;\n                const double centre = *freq;"),
        ("const double f = *freq + side*step;", "const double f = centre + side*step;"),
        ("improved = 1; break;", "improved = 1;"),
    ):
        if code.count(old) != 1:
            raise RuntimeError(f"Unexpected production version at {old!r}")
        code = code.replace(old, new)
    (work / header).write_text(code, encoding="utf-8")
    return sweep.load_bridge(cc, core=work, build=work)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    parser.add_argument("--workers", type=int, default=min(8, os.cpu_count() or 1))
    args = parser.parse_args()
    root = args.candidate
    cfg = json.loads((root / "run.json").read_text())
    if cfg["grid"] != "candidate":
        parser.error("Expected a candidate grid")
    for filename, digest in cfg["source_sha256"].items():
        folder = sweep.CORE if filename.startswith("adc_") else sweep.BRIDGE.parent
        if Path(filename).name != filename or hashlib.sha256((folder / filename).read_bytes()).hexdigest() != digest:
            raise RuntimeError(f"Source no longer matches baseline: {filename}")
    with (root / "summary.csv").open(newline="") as f:
        base = list(csv.DictReader(f))
    stims = [sweep.stimulus(cfg["seed"] + t) for t in range(cfg["trials_per_cell"])]
    probe = build_probe(args.cc)

    def compare(row):
        cell = (float(row["frequency_mhz"]) * 1e6, int(row["peak_codes"]),
                float(row["sigma_codes"]), "probe")
        alt = sweep.summarise(sweep.run_cell(cell, stims, probe))
        result = {k: row[k] for k in ("frequency_mhz", "peak_codes", "sigma_codes", "frames")}
        for field in ("cancelled", "after_db", "gap_db", "rejections", "wrong_period",
                      "worse_over_0p1_db", "abs_p95_amp_error_pct", "abs_p95_phase_error_deg"):
            result["stock_" + field] = row[field]
            result["probe_" + field] = alt[field]
        return result

    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        rows = list(pool.map(compare, base))
    with (root / "fit_probe.csv").open("x", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)
    for key in ("stock_cancelled", "probe_cancelled"):
        print(key, sum(int(row[key]) for row in rows), "of", len(rows)*len(stims))


if __name__ == "__main__":
    main()
