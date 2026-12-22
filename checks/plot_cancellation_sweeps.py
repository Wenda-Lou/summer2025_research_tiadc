"""Render the R1 sweep and edge diagnostic figures from saved summaries."""
from __future__ import annotations

import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
from matplotlib import pyplot as plt
from matplotlib.colors import LinearSegmentedColormap
from matplotlib.lines import Line2D
from matplotlib.patches import Rectangle
import numpy as np

if __package__:
    from .cancellation_briefs import save_simulation
else:
    from cancellation_briefs import save_simulation

INK, BODY, LIGHT = "#122c40", "#435c6c", "#dbe5eb"
TEAL, BLUE, RUST = "#00766e", "#315ea4", "#b14b22"
plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 10,
                     "text.color": INK, "axes.labelcolor": BODY,
                     "xtick.color": BODY, "ytick.color": BODY,
                     "axes.spines.top": False, "axes.spines.right": False,
                     "axes.spines.left": False, "axes.edgecolor": LIGHT,
                     "pdf.fonttype": 42})


def read(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def page(n, title, subtitle):
    fig = plt.figure(figsize=(13, 8), facecolor="white")
    fig.text(.061, .935, "TI-ADC   /   R1     •     SEQUENCE-UNAWARE DITHER CANCELLATION",
             color=TEAL, size=10, weight="bold")
    fig.text(.948, .935, f"SIMULATION     /     20 DEC 2026        •        {n}  /  3", ha="right", color=BODY, size=9)
    fig.text(.06, .868, title, weight="bold", size=22)
    fig.text(.061, .823, subtitle, color=BODY, size=11)
    return fig


def note(fig, first, second):
    fig.add_artist(Line2D([.06, .947], [.114, .114], color=LIGHT, lw=1))
    fig.text(.061, .074, first, size=10, weight="bold")
    fig.text(.061, .037, second, size=9.5, color=BODY)


def compact_table(ax, columns, values, widths):
    ax.axis("off")
    table = ax.table(cellText=values, colLabels=columns, cellLoc="center",
                     colWidths=widths, bbox=(0, 0, 1, 1))
    table.auto_set_font_size(False)
    table.set_fontsize(9.5)
    for (i, j), cell in table.get_celld().items():
        cell.set_linewidth(0)
        cell.set_facecolor(INK if not i else ("#edf4f6" if i % 2 else "#fafcfd"))
        txt = cell.get_text()
        txt.set_color("white" if not i else INK)
        if not i or j == 0:
            txt.set_weight("bold")


def amplitude(out):
    data = read(out / "summary.csv")
    cells = {(float(r["sigma_codes"]), int(r["peak_codes"])): r
             for r in data if r["sweep"] in ("noise", "both")}
    sigmas = sorted({s for s, _ in cells})
    peaks = sorted({a for _, a in cells})
    rates = np.array([[float(cells[s, a]["success_pct"]) for a in peaks] for s in sigmas])
    hold = read(out / "validation/summary.csv")
    validation = [r for r in hold if r["peak_codes"] == "120"]
    f = page(1, "At 120 codes, 98.8–99.6% of frames passed cancellation checks",
             "At 199.375 MHz, the algorithm learns pulse spacing, signs and both channel profiles from the samples without a supplied sequence or template.")
    f.text(.061, .757, "A    Frames with cancellation per 100 trials", weight="bold", size=12)
    f.text(.944, .757, "Outlined column  ·  120 codes", color=RUST, ha="right")
    ax = f.add_axes([.105, .487, .836, .230])
    cmap = LinearSegmentedColormap.from_list("rate", ["#f1f4f6", "#b9dedb", "#419e97", "#00675f"])
    ax.imshow(rates, cmap=cmap, aspect="auto", vmin=0, vmax=100)
    for (i, j), v in np.ndenumerate(rates):
        ax.text(j, i, f"{v:g}", ha="center", va="center", fontsize=8.6,
                color="white" if v > 63 else INK)
    ax.set_xticks(range(len(peaks)), [str(x) for x in peaks], fontsize=8.5)
    ax.set_yticks(range(len(sigmas)), [f"{x:g}" for x in sigmas])
    ax.set_xticks(np.arange(len(peaks)+1)-.5, minor=True)
    ax.set_yticks(np.arange(len(sigmas)+1)-.5, minor=True)
    ax.grid(which="minor", color="white", linewidth=1.1)
    ax.tick_params(which="both", length=0, pad=6)
    ax.set_xlabel("Injected peak (ADC codes, discrete test levels)", labelpad=7)
    ax.set_ylabel("Noise σ (codes)", labelpad=7)
    ax.add_patch(Rectangle((peaks.index(120)-.5, -.5), 1, len(sigmas),
                           fill=False, lw=2, ec=RUST, clip_on=False, zorder=5))
    f.text(.061, .366, "B    Independent repeat at 120 codes", size=12, weight="bold")
    f.text(.944, .366, "500 new frames per noise level   /   all frames included", color=BODY, ha="right")
    values = []
    for r in validation:
        values.append([r["sigma_codes"], f"{r['cancelled']} / {r['frames']}",
                       f"{float(r['success_pct']):.1f}%",
                       *[f"{float(r[k]):.2f}" for k in ("before_db", "after_db", "oracle_db", "gap_db")]])
    compact_table(f.add_axes([.061,.144,.883,.196]),
                  ["Noise σ", "Cancelled", "Rate", "Before (dB)", "After (dB)",
                   "Oracle (dB)", "After − oracle (dB)"], values, [.1,.14,.1,.15,.15,.15,.21])
    note(f, "Scores are mean full-frame tone-to-residual ratios in dB. The oracle subtracts the exact dither after quantization.",
         "Matched lanes at 1.3 GS/s each, 2.6 GS/s interleaved. 1,020 samples per lane, 14-bit rounding, 800-code tone, 65 lane samples between pulses.")
    return f


def frequency(out):
    data = read(out / "candidate/fit_probe.csv")
    offset = read(out / "offset/summary.csv")
    f = page(2, "Some tone frequencies cause the fit to fail before cancellation",
             "At 120 codes, the production algorithm cancelled at least 95% of frames at 51 of 58 test frequencies for both noise levels.")
    ax = f.add_axes([.111,.540,.820,.189])
    f.text(.061,.760,"A    Production cancellation rate at 120 codes",weight="bold",size=12)
    for sd, col, marker in [(1,TEAL,"o"),(8,BLUE,"x")]:
        g = [r for r in data if float(r["sigma_codes"]) == sd]
        ax.scatter([float(r["frequency_mhz"]) for r in g],
                   [100*float(r["stock_cancelled"])/float(r["frames"]) for r in g],
                   marker=marker, color=col, facecolors="none" if marker == "o" else col,
                   s=33, linewidths=1.1, zorder=3, label=f"σ = {sd} code" + ("s" if sd!=1 else ""))
    ax.legend(frameon=False, ncol=2, loc="center right", bbox_to_anchor=(1.,1.22), handletextpad=.25)
    ax.set_xlim(-7,657)
    ax.set_ylim(-6,109)
    ax.set_xticks([0,100,200,300,400,500,600,650])
    ax.set_yticks([0,25,50,75,100])
    ax.set_ylabel("Cancelled (%)")
    ax.set_xlabel("Input tone frequency (MHz)")
    ax.grid(axis="y",color=LIGHT,lw=.8)
    ax.tick_params(length=0,pad=5)
    for x,y,dx,dy,label in [(2,12.5,17,31,"2"),(199.31640625,49.5,223,69,"199.316"),
                             (250,0,272,19,"250"),(575,0,540,19,"575"),(648,0,620,14,"648")]:
        ax.annotate(label,(x,y),xytext=(dx,dy),color=RUST,size=9.5,ha="center",
                    arrowprops=dict(arrowstyle="-",color=RUST,lw=.8))
    f.text(.061,.405,"B    Detail near 250 MHz",weight="bold",size=12)
    f.text(.061,.371,"Production fit   /   σ = 1 code   /   100 frames per point",size=9.5,color=BODY)
    ax = f.add_axes([.105,.209,.35,.140])
    for pk,col,style in [(60,TEAL,"o"),(600,BLUE,"s")]:
        g = [(float(r["frequency_mhz"])*512/1300-98, float(r["success_pct"])) for r in offset
             if int(r["peak_codes"])==pk and 98.34<float(r["frequency_mhz"])*512/1300<98.601]
        x,y = zip(*sorted(g))
        ax.plot(x,y,color=col,marker=style,lw=1.35,ms=3,label=f"{pk} codes")
    ax.axvline(6/13,color=RUST,ls="--",lw=1)
    ax.text(6/13,57,"250 MHz",ha="center",size=8.5,color=RUST,
            bbox=dict(facecolor="white",edgecolor="none",pad=1.2))
    ax.set_xlim(.344,.606)
    ax.set_ylim(-6,107)
    ax.set_xticks([.35,.40,.45,.50,.55,.60])
    ax.set_yticks([0,50,100])
    ax.tick_params(length=0,pad=5)
    ax.grid(axis="y",color=LIGHT,lw=.8)
    ax.set_ylabel("Cancelled (%)")
    ax.set_xlabel("Fractional FFT bin above bin 98",labelpad=4)
    ax.legend(frameon=False,fontsize=8,loc="lower right",handlelength=1.4,borderpad=.1)
    f.text(.518,.405,"C    Search-order diagnostic",weight="bold",size=12)
    f.text(.518,.371,"120 codes   /   σ = 1 code   /   same 200 frames per row",size=9.5,color=BODY)
    values = [[f"{float(r['frequency_mhz']):.3f}".rstrip("0").rstrip("."),
               r["stock_cancelled"],r["probe_cancelled"]] for r in data
              if int(r["sigma_codes"]) == 1 and int(r["stock_cancelled"]) < 190]
    compact_table(f.add_axes([.518,.143,.425,.204]),
                  ["Tone (MHz)", "Production", "Both directions"],values,[.32,.32,.36])
    note(f,"Testing both search directions enabled cancellation on most frames at 250 and 575 MHz. All 648 MHz frames still failed.",
         "At each of 56 tested points from 4 to 646 MHz, the two-direction fit reached at least 98% at both noise levels. Page 3 examines the upper edge.")
    return f


def edge(out):
    data = read(out / "candidate/edge_probe.csv")
    stock = {(r["frequency_mhz"], r["sigma_codes"]): r
             for r in read(out / "candidate/fit_probe.csv")}
    data.sort(key=lambda r: (float(r["frequency_mhz"]), float(r["sigma_codes"])))
    cases = [r for r in data if float(r["frequency_mhz"]) == 648]
    passed = sum(int(r["edge_cancelled"]) for r in cases)
    total = sum(int(r["frames"]) for r in cases)
    fig = page(3, f"At 648 MHz, {passed}/{total} frames passed with bin 255 included",
               "The initial tone search uses a 512-point FFT on channel A. The production search stops at bin 254, excluding the bin closest to 648 MHz.")
    fig.text(.061, .757, "A    Initial frequency estimates near the lane Nyquist limit",
             weight="bold", size=12)
    fig.text(.944, .757, "FFT spacing   1,300 / 512 = 2.539 MHz", color=BODY, ha="right")
    ax = fig.add_axes([.064,.525,.88,.188])
    ax.set_xlim(644.0,650.92)
    ax.set_ylim(-1,1)
    ax.axis("off")
    ax.hlines(0,644.38,650,colors="#aabcc6",lw=1.8)
    for k, label, col in [(254, "Original upper bin", BLUE),
                          (255, "Added in edge test", TEAL),
                          (256, "Lane Nyquist limit", BODY)]:
        x = k * 1300 / 512
        ax.vlines(x, -.12, .22, color=col, lw=2)
        ax.scatter([x],[0],s=65, color=col,zorder=3)
        ax.text(x,.62,f"Bin {k}  ·  {x:.3f} MHz",color=col,weight="bold",ha="center",size=11)
        ax.text(x,.34,label,ha="center",size=10,color=BODY)
    for tone, k in ((646,254),(648,255)):
        x = k * 1300 / 512
        ax.vlines(tone, -.32,.1,color=RUST,lw=1.6)
        ax.annotate("", xy=(x,-.23),xytext=(tone,-.23),
                    arrowprops=dict(arrowstyle="->",lw=1.3,color=RUST))
        ax.text(tone,-.55,f"{tone} MHz input",ha="center",weight="bold",color=RUST,size=11)
        ax.text(tone,-.82,f"{tone-x:.3f} MHz from bin {k}",ha="center",color=BODY,size=9.5)
    fig.text(.061,.46,"B    Frames with cancellation out of 200",weight="bold",size=12)
    fig.text(.944,.46,"120-code peak   /   paired inputs in each row",ha="right",color=BODY)
    values = []
    for r in data:
        base = stock[r["frequency_mhz"], r["sigma_codes"]]
        if (r["frames"], r["probe_cancelled"]) != (base["frames"], base["probe_cancelled"]):
            raise ValueError("Inconsistent two-direction comparison")
        values.append([f"{float(r['frequency_mhz']):g}", r["sigma_codes"],
                       base["stock_cancelled"], r["probe_cancelled"],
                       f"{r['edge_cancelled']}  ({100*int(r['edge_cancelled'])/int(r['frames']):g}%)",
                       f"{float(r['edge_after_db']):.2f}", f"{float(r['edge_gap_db']):+.2f}"])
    compact_table(fig.add_axes([.061,.257,.883,.171]),
                  ["Tone (MHz)", "Noise σ", "Production", "Both directions",
                   "Both + bin 255", "Final (dB)", "Gap (dB)"],
                  values,[.14,.105,.135,.17,.19,.13,.13])
    fig.text(.061,.208,"Final and gap use all 200 frames with bin 255 enabled. Gap is the final score minus the same-frame oracle score.",color=BODY,size=10)
    fig.text(.061,.16,"At 648 MHz all 400 frames passed the tone fit. Two failed the pulse-spacing check and passed through unchanged.",color=BODY,size=10)
    note(fig,"Only 646 and 648 MHz were retested with bin 255 enabled. The 2 MHz limitation remains open.",
         "Both changes were tested in isolated host builds. These are discrete simulation points. Continuous bandwidth and board SNDR, SFDR and ENOB remain unverified.")
    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    out = parser.parse_args().out
    for name, plot in (("amplitude_noise", amplitude), ("frequency", frequency),
                       ("edge_648", edge)):
        fig = plot(out)
        fig.savefig(out / f"{name}.png", dpi=160)
        plt.close(fig)
    save_simulation(out)


if __name__ == "__main__":
    main()
