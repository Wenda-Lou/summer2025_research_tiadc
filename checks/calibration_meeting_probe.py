"""Meeting experiment. Vary batch, budget and seed in copies of the joint tests.

Run from the repository root with Python 3 and GCC. Uses the checked-in
controller unchanged. No firmware, hardware access or production settings.
"""
from __future__ import annotations

import csv
import math
import os
import re
import statistics
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SIM = ROOT / "calibration_sim"
CORE = ROOT / "calibration_loop_c"
BUILD = ROOT / "build/cal_meeting"
REPEATS = 5
DESIGNS = [(20, 600), (10, 600), (5, 600), (20, 320), (10, 240), (20, 240)]
AXES = ("offset", "gain_ppm", "skew_ps")
LIMITS = (0.5, 1000, 10)


def compile_probe(folder: Path) -> Path:
    # Reuse the stock regression and assertion helpers without linking board code.
    tests = (SIM / "sim_loop_tests.c").read_text(encoding="utf-8")
    start = tests.index("static void test_joint_three_axis(")
    # Count actual captures at the simulated actuator, including any rejections.
    source = "static int attempts, last_move;\n" + tests[:start]
    source = source.replace("b->moves++;", "b->moves++; last_move = attempts;")
    source = source.replace("int16_t words[LT_WORDS];", "int16_t words[LT_WORDS]; attempts++;")
    case = tests[start:tests.index("static void test_blind_closed_loop(", start)]
    for old, new in [
        ("TRAIN = 600, ", ""),
        ("static double truth[3][TRAIN];", "static double truth[3][600];"),
        ("opt.skew_batch_frames = 20;", "opt.skew_batch_frames = batch;"),
        ("7000U + corner", "7000U + 9U * rep + corner"),
        ("corner++;", 'fprintf(summary, "status %u %u %u\\n", corner, ctx->failed, hold_n);'
                     ' ctx->failed = 0; corner++;'),
    ]:
        if case.count(old) != 1:
            raise ValueError(f"Unexpected regression code at {old}")
        case = case.replace(old, new)
    support = (SIM / "sim_tests.c").read_text(encoding="utf-8")
    helpers = support[support.index("void sim_assert_context_init("):support.index("static int make_dir_if_needed(")]
    # Separate native TI case. Retain the original endpoint for comparison.
    # In a second branch reuse the joint test's stable-code training average.
    ti = tests[tests.index("static void test_interleaved_joint("):tests.index("/* Both output cases use fresh")]
    ti = ti.replace("&dither, 187U", "&dither, 187U + rep")
    ti = ti.replace("opt.reference_free = opt.interleaved = 1;",
                    "opt.reference_free = opt.interleaved = 1; opt.skew_batch_frames = batch;")
    ti = ti.replace("adc_cal_loop_test_tone_calls(1);", "attempts = last_move = 0; adc_cal_loop_test_tone_calls(1);")
    a = ti.index("SIM_ASSERT_EQ_INT(ctx, adc_cal_loop_run(")
    b = ti.index("SIM_ASSERT_TRUE(ctx, !g_loop.skew_abort", a)
    collect = case[case.index("for (int i = 0; i < TRAIN;"):case.index("truth[0][i] =")]
    freeze = case[case.index("if (freeze_n >= 20U)"):case.index("g_loop.opt.update_axes = 0U;")]
    ti = ti[:a] + """
        unsigned freeze_n = 0, accepted = 0;
        double freeze_a = 0., freeze_b = 0., freeze_log_gain = 0.;
        if (ti_budget == 0) {
    """ + ti[a:b] + """
        } else {
            const int TRAIN = ti_budget, FREEZE = ti_budget / 2;
    """ + collect + """
            }
            SIM_ASSERT_EQ_INT(ctx, accepted, ti_budget);
            SIM_ASSERT_TRUE(ctx, freeze_n >= 20);
    """ + freeze + """
        }
    """ + ti[b:]
    ti = ti.replace("g_loop.opt.close_skew_loop = 0;", "const int train_n = attempts; g_loop.opt.close_skew_loop = 0;")
    ti += """
        fprintf(summary, "ti,%d,%d,%d,%d,%u,%u,%g,%g,%g,%g\\n", direction, train_n, bench.moves, last_move,
                freeze_n, ctx->failed, offset/40., gain*25000., skew/40., lt_true_skew(&bench) - half_ps);
        ctx->failed = 0;
    }
}
"""
    main = """
int main(int argc, char **argv) {
    if (argc != 4) return 2;
    batch = atoi(argv[1]); TRAIN = atoi(argv[2]); rep = (unsigned)atoi(argv[3]);
    if (TRAIN < 200 || TRAIN > 600 || batch < 2 || batch > 256) return 3;
    sim_assert_context_t ctx;
    sim_assert_context_init(&ctx, stdout, NULL);
    FILE *trace = fopen("trace.csv", "w");
    if (!trace) return 4;
    test_joint_three_axis(&ctx, stdout, trace, 2400.0, 1.0, 1);
    fclose(trace);
    if (TRAIN == 600) {
        ti_budget = 0; test_interleaved_joint(&ctx, stdout);
        ti_budget = 180; test_interleaved_joint(&ctx, stdout);
        ti_budget = 120; test_interleaved_joint(&ctx, stdout);
    }
    return ctx.failed != 0;
}
"""
    src = folder / "probe.c"
    src.write_text(source + "\nstatic int TRAIN, batch, ti_budget;\nstatic unsigned rep;\n" + case + ti + helpers + main,
                   encoding="utf-8")
    exe = folder / ("probe.exe" if os.name == "nt" else "probe")
    subprocess.run([os.environ.get("CC", "gcc"), "-std=c11", "-O2", "-DADC_CAL_SOFTWARE_SIMULATION=1",
                    "-I", str(CORE), "-I", str(SIM), str(src), str(CORE / "adc_calibration_loop.c"),
                    "-lm", "-o", str(exe)], check=True)
    return exe


def run(exe: Path, batch: int, budget: int, rep: int) -> tuple[list[dict], list[dict]]:
    folder = exe.parent / f"b{batch}_t{budget}_r{rep}"
    folder.mkdir()
    log = subprocess.run([str(exe), str(batch), str(budget), str(rep)], cwd=folder,
                         capture_output=True, text=True, check=True).stdout
    statuses = re.findall(r"^status (\d+) (\d+) (\d+)", log, re.M)
    summaries = [line for line in log.splitlines() if line.startswith("joint dither_dac")]
    assert len(statuses) == len(summaries) == 9
    with (folder / "trace.csv").open(newline="") as f:
        traces = list(csv.DictReader(f))
    results = []
    for (corner, failed, n), line in zip(statuses, summaries):
        data = [r for r in traces if r["corner"] == corner]
        train = [r for r in data if r["phase"] == "train"]
        hold = [r for r in data if r["phase"] == "hold" and r["rejected"] == "0"]
        assert len(train) == budget and len(hold) == int(n) and len(hold) > 1
        index = re.search(r"converge_frames offset=(\d+) gain=(\d+) skew=(\d+)", line)
        assert index
        stats = {axis: int(i) + 1 for axis, i in zip(AXES, index.groups())}
        moves = [i + 1 for i, r in enumerate(train)
                 if r["code"] != (train[i-1]["code"] if i else "24")]
        result = dict(batch=batch, train=budget, seed=7000 + 9 * rep + int(corner),
                      corner=corner, accepted=sum(r["rejected"] == "0" for r in train),
                      moves=len(moves), last_move=max(moves, default=0),
                      freeze=int(re.search(r"freeze_n=(\d+)", line)[1]),
                      abort=int(re.search(r"abort=(\d+)", line)[1]),
                      hold_n=len(hold), joint_ok=int(failed == "0"))
        for axis in AXES:
            # The C trace prints estimates with six significant digits.
            estimates = [float(r["est_" + axis]) for r in hold]
            result["settle_" + axis] = stats[axis]
            result["bound_" + axis] = abs(statistics.mean(estimates)) + (
                1.96 * statistics.stdev(estimates) / math.sqrt(len(hold)))
            result["truth_" + axis] = float(hold[0]["true_" + axis])
        result["all_settle"] = max(stats.values())
        result["bounds_ok"] = int(all(result["bound_" + a] <= t for a, t in zip(AXES, LIMITS)))
        results.append(result)
    ti_fields = ("direction", "attempts", "moves", "last_move", "freeze_n", "failed_checks",
                 "hold_offset", "hold_gain_ppm", "hold_skew_ps", "truth_skew_ps")
    ti_rows = [dict(batch=batch, seed=187 + rep, **dict(zip(ti_fields, line.split(",")[1:])))
               for line in log.splitlines() if line.startswith("ti,")]
    assert len(ti_rows) == (6 if budget == 600 else 0)
    return results, ti_rows


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as d:
        exe = compile_probe(Path(d))
        jobs = [(b, t, rep) for b, t in DESIGNS for rep in range(REPEATS)]
        with ThreadPoolExecutor(max_workers=4) as pool:
            runs = list(pool.map(lambda p: run(exe, *p), jobs))
            rows = [r for group, _ in runs for r in group]
            ti = [r for _, group in runs for r in group]
    for name, records in [("batch_study", rows), ("ti_study", ti)]:
        with (BUILD / f"{name}.csv").open("w", newline="", encoding="utf-8") as f:
            writer = csv.DictWriter(f, fieldnames=list(records[0]))
            writer.writeheader()
            writer.writerows(records)
    for b in (20, 10, 5):
        for budget, tail in [(180, False), (180, True), (120, True)]:
            group = [r for r in ti if r["batch"] == b and int(r["attempts"]) == budget
                     and (int(r["freeze_n"]) > 0) == tail]
            assert len(group) == 10
            print("TI", b, budget, "tail", tail, "last move", max(int(r["last_move"]) for r in group),
                  "passed", sum(r["failed_checks"] == "0" for r in group), "of", len(group))
    for b, t in DESIGNS:
        group = [r for r in rows if r["batch"] == b and r["train"] == t]
        print(b, t, len(group), "max indices + 1", [max(r["settle_" + a] for r in group) for a in AXES],
              "median all", statistics.median(r["all_settle"] for r in group),
              "joint", sum(r["joint_ok"] for r in group), "bounds", sum(r["bounds_ok"] for r in group),
              "aborts", sum(r["abort"] for r in group))


if __name__ == "__main__":
    main()
