"""Build the two single-page TI-ADC discussion PDFs from the saved R1 summaries."""
from __future__ import annotations

import csv
from pathlib import Path

import matplotlib
from matplotlib.figure import Figure
from matplotlib.patches import Rectangle

ROOT = Path(__file__).resolve().parents[1]
RUN = ROOT / "calibration_out/r1_cancellation_sweeps_20261219"
REVIEW = ROOT / "docs/reports/literature_review"
W, H = 595.28, 841.89  # A4 in points
L, R = 42, W - 42
INK, BODY, TEAL, BLUE = "#112e44", "#334e60", "#006e67", "#275ba0"
RULE, PALE = "#d8e4e8", "#eaf6f4"


class Brief:
    """Use print points from the top left for both pages."""

    def __init__(self, label, title):
        self.fig = Figure(figsize=(W / 72, H / 72))
        self.title = title
        self.text(L, 41, "TI-ADC     /     " + label, 9, TEAL, bold=True)
        self.text(R, 41, "INTERNAL DISCUSSION     /     20 DEC 2026", 8.5, BODY, right=True)
        self.bar(L, 54, R - L, 1.4, TEAL)
        self.text(L, 90, title, 22.5, INK, bold=True)

    def text(self, x, y, value, size=10.8, color=BODY, *, bold=False, right=False, url=None):
        for line, content in enumerate(value.splitlines()):
            baseline = y + line * size * 1.46
            self.fig.text(x / W, 1 - baseline / H, content, fontsize=size, color=color,
                          fontfamily="DejaVu Sans", ha="right" if right else "left",
                          va="baseline", weight="bold" if bold else "normal", url=url)

    def bar(self, x, y, width, height, color):
        self.fig.add_artist(Rectangle((x / W, 1 - (y + height) / H), width / W, height / H,
                                      transform=self.fig.transFigure, color=color, lw=0))

    def heading(self, y, label):
        self.text(L, y, label, 14, INK, bold=True)

    def highlight(self, y, label, body):
        self.bar(L, y, R - L, 79, PALE)
        self.bar(L, y, 3, 79, TEAL)
        self.text(L + 14, y + 21, label, 9, TEAL, bold=True)
        self.text(L + 14, y + 43, body, 11.6, INK, bold=True)

    def footer(self, body):
        self.bar(L, 767, R - L, 1, RULE)
        self.text(L, 787, body, 9.3)

    def save(self, path):
        with matplotlib.rc_context({"pdf.fonttype": 42}):
            self.fig.savefig(path, metadata={"Title": self.title, "Author": "TI-ADC project"})


def read_rows(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def repeat(out):
    rows = [r for r in read_rows(out / "validation/summary.csv") if int(r["peak_codes"]) == 120]
    rows.sort(key=lambda r: float(r["sigma_codes"]))
    if ([float(r["sigma_codes"]) for r in rows] != [.25, .5, 1, 2, 4, 8]
            or any(float(r["frequency_mhz"]) != 199.375 or int(r["frames"]) != 500 for r in rows)):
        raise ValueError("Expected the 199.375 MHz, 120-code repeat with six noise levels")
    gaps = [-float(r["gap_db"]) for r in rows]
    return rows, f"{min(gaps):.2f}–{max(gaps):.2f} dB"


def save_novelty():
    _, gap = repeat(RUN)
    page = Brief("NOVELTY ANALYSIS", "Sequence-unaware dither cancellation")
    page.text(L, 120,
              "Recent blind digital methods already correct offset, gain and timing skew in TI-ADCs.\n"
              "That limits the novelty of calibration alone. We propose keeping calibration as the\n"
              "front end and studying how to remove the injected pulses from the output.")
    page.highlight(184, "RESEARCH QUESTION",
                   "Can we remove the pulses and preserve the input tone without a\n"
                   "supplied pulse template, nominal rate, schedule or sign sequence?")
    page.heading(300, "What the closest work establishes")
    page.text(L, 328, "Blind calibration", 10.8, INK, bold=True)
    page.text(L, 346, "Zhang et al. (2026)", 9.7, BLUE, url="https://doi.org/10.1109/TCSII.2026.3734270")
    page.text(200, 328,
              "Channel statistics can reveal multiple mismatches.\n"
              "Removing a deliberately injected signal remains a\n"
              "separate task.", 10.4)
    page.bar(L, 375, R - L, .8, RULE)
    page.text(L, 396, "Dither subtraction", 10.8, INK, bold=True)
    page.text(L, 414, "Tao et al. (2026)", 9.7, BLUE, url="https://doi.org/10.1109/JSSC.2026.3677867")
    page.text(L, 430, "Bruhns & Pursel (2006)", 9.7, BLUE,
              url="https://patents.google.com/patent/US7015851B1/en")
    page.text(200, 396,
              "Tao et al. report single-tap dither removal. Bruhns and\n"
              "Pursel use a known sequence to learn the analog path.\n"
              "Our receiver must infer the pulse sequence itself.", 10.4)
    page.bar(L, 446, R - L, .8, RULE)
    page.text(L, 467, "Periodic artifacts", 10.8, INK, bold=True)
    page.text(L, 485, "PARRM (2021)", 9.7, BLUE, url="https://pmc.ncbi.nlm.nih.gov/articles/PMC8443190/")
    page.text(200, 467,
              "PARRM refines the period from a nominal rate and the\n"
              "recording. Here the rate is unknown, and averaging\n"
              "opposite signs at the same phase can erase the pulse.", 10.4)
    page.heading(548, "What we propose to test")
    page.text(L, 573,
              "With calibration frozen, fit the dominant tone in a two-channel snapshot. Infer the\n"
              "pulse spacing and each pulse’s sign. Align the signs to estimate each channel’s pulse\n"
              "shape. Check odd events against even events and vice versa. If a check fails, return\n"
              "the original samples. This output stage never changes the calibration loop.")
    page.heading(673, "Why a board test is worthwhile")
    page.text(L, 698,
              "At 199.375 MHz with 120-code pulses, the mean simulated tone-to-residual ratio fell\n"
              f"{gap} below ideal subtraction across six noise levels. Compare raw, calibrated\n"
              "and cancelled outputs on repeated board captures. Measure interleaved SNDR, SFDR\n"
              "and ENOB, and check that the input tone retains its amplitude and phase.")
    page.footer("The targeted review covered 52 sources, including 19 abstract-only checks. We found no direct\n"
                "match for the combined conditions. A claim of priority would require a broader search.")
    page.save(REVIEW / "NOVELTY_ANALYSIS.pdf")


def save_simulation(out):
    rows, gap = repeat(out)
    sweep = read_rows(out / "candidate/fit_probe.csv")
    tones = {float(r["frequency_mhz"]) for r in sweep}
    cells = {(f, s) for f in tones for s in [1, 8]}
    if (not tones or len(sweep) != len(cells)
            or {(float(r["frequency_mhz"]), float(r["sigma_codes"])) for r in sweep} != cells
            or any(int(r["frames"]) != 200 or int(r["peak_codes"]) != 120 for r in sweep)):
        raise ValueError("Expected paired 120-code sweeps at noise levels 1 and 8")
    page = Brief("R1 SIMULATION RESULTS", "Simulated TI-ADC dither cancellation")
    page.text(L, 120,
              "We varied pulse amplitude, noise and tone frequency on two matched channels at\n"
              "1.3 GS/s each (2.6 GS/s interleaved). Each channel had 1,020 samples with pulses\n"
              "65 samples apart. The algorithm received no pulse template, timing or signs.")
    rates = [float(r["success_pct"]) for r in rows]
    page.highlight(184, "199.375 MHz INPUT     /     120 ADC CODES PEAK DITHER",
                   f"Cancellation passed on {min(rates):.1f}–{max(rates):.1f}% of frames. Mean scores were\n"
                   f"{gap} below ideal subtraction across six noise levels.")
    page.heading(298, "Noise sweep")
    page.text(R, 297, "500 fresh frames per level    /    production code", 9.5, right=True)
    columns = [L + 9, 192, 277, 363, 449, R - 9]
    headers = ["Noise σ", "Passed", "Before (dB)", "Learned (dB)", "Ideal (dB)", "Gap (dB)"]
    for i, r in enumerate([None] + rows):
        y = 313 + 22 * i
        if i == 0 or i % 2:
            page.bar(L, y, R - L, 22, INK if i == 0 else "#eef4f6")
        values = headers if r is None else [r["sigma_codes"], f"{r['cancelled']}/{r['frames']}",
                                          *[f"{float(r[k]):.2f}".replace("-", "−") for k in
                                            ("before_db", "after_db", "oracle_db", "gap_db")]]
        for j, (x, value) in enumerate(zip(columns, values)):
            page.text(x, y + 15, value, 10, "white" if not i else TEAL if j == 3 else INK,
                      bold=not i or j == 3, right=j != 0)
    page.text(L, 488,
              "Noise σ is the standard deviation of Gaussian noise added before quantization, in ADC codes.\n"
              "Passed counts frames where the algorithm applied cancellation. All others passed through\n"
              "unchanged. Scores average the interleaved tone-to-residual power ratio in dB over all 500\n"
              "frames. Higher scores mean less residual power relative to the input tone.", 9.9)
    page.text(L, 556,
              "Before includes the injected pulses. Learned uses the estimated pulses for subtraction. Ideal\n"
              "subtracts the exact pulses from the same quantized samples. Gap equals Learned minus Ideal.", 9.9)
    example = next(r for r in rows if float(r["sigma_codes"]) == 1)
    page.text(L, 600,
              f"At σ = 1, cancellation improved the score by {float(example['gain_db']):.2f} dB, "
              f"finishing {abs(float(example['gap_db'])):.2f} dB below ideal.", 10.2, TEAL, bold=True)
    page.heading(638, "How many input frequencies met the target?")
    page.text(L, 661,
              "The target was cancellation on at least 95% of frames at both noise levels (σ = 1 and 8).\n"
              "We tested 200 frames per frequency and noise level with a 120-code pulse peak.", 10.2)
    for y, label, key, color in [(707, "Production", "stock_cancelled", BLUE),
                                 (735, "Both directions", "probe_cancelled", TEAL)]:
        misses = {float(r["frequency_mhz"]) for r in sweep if int(r[key]) < 190}
        hits = len(tones - misses)
        page.text(L, y, label, 10.4, INK, bold=True)
        page.bar(166, y - 10, 316, 11, RULE)
        page.bar(166, y - 10, 316 * hits / len(tones), 11, color)
        page.text(R, y, f"{hits} / {len(tones)}", 11, color, bold=True, right=True)
    page.footer("The offline variant tests both directions when refining the tone frequency. These discrete tests\n"
                "do not establish continuous bandwidth. Board SNDR, SFDR and ENOB remain unverified.")
    page.save(out / "sweeps.pdf")


if __name__ == "__main__":
    save_novelty()
    save_simulation(RUN)
