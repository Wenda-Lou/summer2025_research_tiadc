# TCAS-II Express Brief plan: sequence-unaware shared-pulse dither calibration

**Target:** IEEE Transactions on Circuits and Systems II: Express Briefs (TCAS-II)  
**Prepared:** 19 December 2026  
**Companion documents:** [Novelty analysis](NOVELTY_ANALYSIS.md) · [Review and proposed comparisons](README.md) · [Source register](sources.md) · [Related work](related_work.tex)

## 1. What TCAS-II requires

- **Length:** strictly 5 pages in the two-column transactions format:
  4.5 pages of content plus 0.5 page of references; the last column is reserved
  for references ([TCAS-II Manuscript Submission Guide](https://ieee-cas.org/publication/TCAS-II/tcas-ii-manuscript-submission-guide)).
- **Format:** Express Brief; one clear contribution, concise derivation, and
  validation of the principal claims by simulation and/or experiment.
- **Recent TI-ADC calibration benchmark in TCAS-II:**
  - Zhang et al., 2026, SR-JET ([DOI](https://doi.org/10.1109/TCSII.2026.3734270)):
    4-channel 12-bit 5-GS/s near-Nyquist simulation, measured 8-bit 4-channel
    3-GS/s data, and post-synthesis FPGA resources (4761 LUTs, 4468 FFs,
    35 DSPs).
  - Li et al., 2025, FR-CNN ([DOI](https://doi.org/10.1109/TCSII.2025.3630996)):
    12-bit 3.6-GS/s TI-ADC test board and FPGA implementation; measured SNDR,
    SFDR and 40-mW calibrator power.
  - Pu et al., 2025, windowed autocorrelation
    ([DOI](https://doi.org/10.1109/TCSII.2025.3620351)): 12-bit 3-GS/s
    four-channel commercial ADC plus FPGA; measured SFDR improvement.

**Implication.** A TCAS-II TI-ADC brief is expected to show measured
verification and implementation cost, not only estimator self-consistency or
simulation. A pure characterisation/negative-result paper is a poor fit; the
brief needs a sharp technique claim plus measured support.

## 2. Fit of the current project

**As of 19 December 2026: not TCAS-II-ready.** The main gaps are:

1. **Novelty is a combination claim.** Pulse injection, global dither, blind
   all-digital three-error calibration and phase-regression delay estimation
   are all established. The 2026 blind joint-calibration papers
   ([SR-JET](https://doi.org/10.1109/TCSII.2026.3734270),
   [Yu et al.](https://doi.org/10.1109/TIM.2026.3754135),
   [Wang et al.](https://doi.org/10.1109/TIM.2026.3652743)) are direct
   competition for the word "blind".
2. **Measured evidence is too thin for a Brief.** Current records include one
   board joint-HOLD corner, one fresh output frame with pulse-region reduction
   (22.468/22.274 dB), and offline output replay (48.62/49.52 dB). There is no
   whole-record SNDR/SFDR/ENOB result for the reference-free loop and no
   repeated board-corner statistics.
3. **No like-for-like baseline comparison yet.** TCAS-II reviewers will ask for
   uncalibrated, blind/conventional, and known-sequence comparison under equal
   observation time and dither power.
4. **The output canceller is a second contribution.** It cannot be developed as
   a co-equal result in a 5-page brief; use it as a short secondary demonstration
   or keep it for a separate paper.

**Potential after a focused revision.** A defensible Express Brief is possible
if the claim is narrowed to one information-constrained technique and supported
by measured dynamic performance. It is not guaranteed: the novelty argument
must survive the "just a combination" objection.

## 3. Recommended brief scope

### Primary option (recommended)

**Working title:** *Sequence-Unaware Shared-Pulse Dither Calibration for
Two-Channel TI-ADCs: Accuracy–Time–Power Trade-Offs and a Board Demonstration*

**One-sentence claim:** In a two-channel TI-ADC, a single shared band-limited
pulse train whose template, event schedule and polarity sequence are withheld
from the digital estimator can provide relative offset, gain and effective
delay; this work establishes the observation-time/power cost and measured
board-level benefit of that information-constrained regime.

**Three contributions (at most):**

1. **Method / information regime.** A sequence-unaware estimator that uses only
   the two channel records, channel sample rate and nominal interleaving mode;
   automatic main-tone masking and data-driven bin selection; all three
   relative estimates from the same 512-point FFT pair.
2. **Quantitative characterisation.** Conditional variance/bias model and
   measured scaling with frame length and dither power, plus the validity
   boundary. This is the part that can lift the paper above an engineering
   integration.
3. **Measured verification.** AD9695 2 x 1.3-GS/s board results: SNDR/SFDR/ENOB
   before/after, convergence/HOLD, and implementation cost. The 2026-11-04
   reference-free toned runs report 300 qualified frames in 300 captures with
   about 3–5 ms average A53 compute per iteration; these are useful
   implementation-cost inputs, not dynamic-performance evidence.

### Alternative / second paper

If the output stage becomes the stronger novelty, write a separate brief on
**sequence-unaware dither removal**: learn pulse spacing, signs and
channel-specific profiles on a frozen snapshot and measure whole-record
SNDR/SFDR. Do not mix it with the calibration brief as a co-equal claim.

## 4. Evidence package for TCAS-II

### 4.1 Must add: measured dynamic performance

- Re-capture or use stored raw frames from the current reference-free loop to
  compute **SNDR/SFDR/ENOB before and after calibration** at at least one
  representative tone (preferably 2–3 frequencies and amplitudes).
- State the measurement convention: which channel or reconstructed/interleaved
  output, record length, window, tone bin, harmonics, dither-in-band treatment.
- Report mean and spread across independent frames/runs, not a single best
  frame.
- If the output canceller is included, report whole-record SNDR/SFDR and tone
  amplitude/phase preservation, not only pulse-region energy reduction.
- Quantify implementation cost: A53 compute time per frame (existing
  `compute_ms_avg`), memory/ops, and-if available-FPGA LUT/FF/DSP counts.
  Clearly label host/A53 versus FPGA numbers.

### 4.2 Must add: independent validation

- The current HOLD uses the same estimator that trained the loop. That is
  repeatability, not independent precision.
- Use an independent truth in simulation and an independent tone/residual-image
  check on board. Report at least 3 board corners/repeats if claiming
  generalisation; otherwise label the result preliminary and limit the claim.

### 4.3 Must add: controlled comparisons

- **Matched-RMS band-limited noise vs pulse vs no injection** at equal total
  observation time and equal input headroom.
- **Known-sequence oracle vs hidden-sign vs current estimator vs conventional
  blind** to isolate the value of the withheld sequence.
- **Equal-time FFT comparison**: 130 x 512 vs 65 x 1024 on 66,560 samples per
  channel; same physical mask width; per-frame and aggregate errors; closed-loop
  convergence in time with the 20-frame skew-batch difference accounted for.
- **Dither power / period** and **Monte Carlo boundary** can be reduced to one
  figure each for the Brief; full sweeps belong in the thesis/supplement.

### 4.4 Comparison table for the Brief

A single table should compare 4–6 closest works on: architecture/channels,
technology, excitation and prior information, errors covered, measured vs
simulated evidence, and key metric. Do not put 43 references in a table; use
the closest TCAS-II/JSSC/ISSCC TI-ADC calibration works and state "not
directly comparable" where resolutions or inputs differ.

## 5. Five-page layout

| Section | Content | Space |
|---|---|---:|
| I. Introduction | Information-constrained problem; prior work in 1 short paragraph; 3 contributions; no priority claim | 0.75 page |
| II. Model and estimator | Fig. 1 signal/estimator block diagram; relative mismatch model; offset/gain/skew equations; masking and rejection | 1.25 pages |
| III. Analysis | Conditional variance/bias under stated assumptions; definitions of SNR, \(B_{\rm rms}\), \(N\); effective-delay identifiability | 0.5 page |
| IV. Results | Fig. 2 measured before/after spectrum and convergence; Fig. 3 matched-noise/knowledge ablation and/or frame-length trade-off; Table I comparison | 1.75 pages |
| V. Conclusion | Results, limitations, applications | 0.25 page |
| References | 0.5 page, last column only | 0.5 page |

Figure plan (keep to three main figures):

1. **Fig. 1**: two-channel signal path + sequence-unaware estimator; mark
   exactly which information is withheld.
2. **Fig. 2**: measured board result: SNDR/SFDR before/after and/or
   convergence/HOLD vs frame index.
3. **Fig. 3**: information-value ablation (pulse vs matched-RMS noise vs no
   injection; or known-sequence vs hidden-sign vs current) and/or the
   frame-length trade-off.
4. **Table I**: state-of-the-art comparison and implementation cost.

## 6. Go / no-go gates

- **Gate 1 (novelty):** the Brief must make a reviewer accept that "sequence-
  unaware shared-pulse three-error calibration with a measured time/power
  trade-off" is a distinct, useful contribution. If the matched-noise control
  ties and no further insight emerges, TCAS-II is likely out of reach; reframe
  as a thesis characterization or a different venue.
- **Gate 2 (measurement):** do not submit without measured SNDR/SFDR (or an
  equally strong measured system metric), repeated runs, and independent
  validation. One HOLD corner plus one output frame is not enough.
- **Gate 3 (page):** content must fit 4.5 pages; the last column must contain
  references only. Trim the thesis material, not the controls.
- **Gate 4 (reviewer answers):** have a written answer to each anticipated
  reviewer objection before submission.

## 7. Revised plan: from the six-step thesis plan to a TCAS-II Brief

The six-step plan is still the right thesis plan. TCAS-II changes the critical
path: the paper must be a **5-page, one-contribution Brief with measured
validation**, not a 9-chapter thesis. The revised plan is therefore narrower
and front-loads the two experiments that decide whether the Brief exists.

### 7.1 What changes, step by step

| Existing step | Change for TCAS-II |
|---|---|
| Step 1: literature review + novelty, 2–3 days | Keep the 43-source register. Write a 1-page Brief introduction with only the closest 15–25 works; freeze title, one-sentence claim and at most three contributions. |
| Step 2: complete derivations | Derive only what the Brief uses: conditional variance, bias terms, effective-delay identifiability and scaling with N and dither power. Put the full derivations in the thesis/supplement. |
| Step 3: FFT-size sweep, first experiment | Move to second priority. Keep 512/512, 512/1024, 1020/1024 and 1024/1024 in the Brief; 256/2048 can go to the thesis/supplement. Equal-time aggregation is mandatory. |
| Step 4: p26/p130/p260 + intermediate periods | Reduce to p26/p130/p260 and one dither-power sweep (one figure). Do not generate new intermediate periods on the critical path. |
| Step 5: Monte Carlo + benchmark | Split. E1 sequence-value ablation and the like-for-like baseline comparison come first; the full boundary Monte Carlo follows; the broad parameter study goes to the thesis. |
| Step 6: thesis logic / results | Write the 5-page Brief, not the 9-chapter thesis. Full thesis chapters become the backup/extension. |
| "Pause new hardware experiments" | **Reversed for TCAS-II.** One focused board measurement campaign is mandatory: SNDR/SFDR/ENOB before/after, independent HOLD, repeated runs/corners. No new firmware feature is needed, but new captures and analysis are. |
| 5–6 weeks | 6–7 weeks if board time is available; reserve week 6–7 as buffer for repeats. |

### 7.2 Must-have vs. thesis/supplement

**Must-have for TCAS-II submission:**

1. Locked one-sentence claim and three contributions; no priority claim.
2. Sequence-value ablation: matched-RMS band-limited noise vs pulse vs no
   injection; known-sequence oracle vs hidden-sign vs current estimator vs
   conventional blind.
3. Equal-time 512 vs 1024 comparison.
4. Conditional variance/bias model + empirical scaling check.
5. Measured board SNDR/SFDR/ENOB before/after for the reference-free loop, with
   repeated runs/corners and independent truth/residual-image validation.
6. One comparison table with recent TCAS-II/JSSC/ISSCC TI-ADC calibration work;
   implementation cost (A53 compute time, and optionally FPGA resources).
7. Five-page draft that fits 4.5 pages of content + 0.5 page of references.

**Thesis / supplement / optional:**

- 256- and 2048-point cases; full FFT/window sweep.
- Full p26/p130/p260 and intermediate-period study; complete dither-power sweep.
- Full Monte Carlo over noise, bandwidth, mismatch and tone frequency/amplitude.
- Whole-record output-canceller SNDR/SFDR and tone metrology, if it is not the
  Brief's main claim. This may become a second paper.

### 7.3 Six-week schedule and gates

| Time | Main work | Deliverable / gate |
|---|---|---|
| Week 1 | Freeze title, claim and 5-page outline. Build the research harness and measurement script. Audit existing raw frames / combiner runs for reusable SNDR data. Start E1 ablation and theory skeleton. | Gate 0: claim + figure plan; ablation prototype and theory note. |
| Week 2 | Complete E1 sequence-value ablation. First board measurement campaign: SNDR/SFDR/ENOB before/after at 2–3 tone frequencies/amplitudes, repeated captures, independent HOLD. Run equal-time 512 vs 1024. | Gate 1: does the sequence-unaware story survive E1? First measured SNDR/SFDR table and FFT figure. |
| Week 3 | Board repeats/corners and independent truth/residual-image check. Implement/complete conventional-blind and known-sequence baselines. Dither-power/period subset. Compare theory predictions with simulation. | Gate 2: TCAS-II measurement package complete; decide whether output canceller is included or deferred. |
| Week 4 | Boundary Monte Carlo; finalize figures (3 main figures + 1 table); write Method/Results; produce 5-page draft v1. | Draft v1 with every abstract claim mapped to a figure/table. |
| Week 5 | Internal mock review against anticipated reviewer objections; fix missing controls; compress to 4.5 pages; verify last-column references and IEEE format. | Submission-ready PDF; Gate 3: page limit passed. |
| Week 6–7 | Buffer for repeat measurements, reviewer-style re-check, or delaying submission. | Submit only when Gates 1–3 pass. |

**Decision rule:** if E1 shows that matched-RMS noise ties with pulse
excitation and no additional theoretical/algorithmic insight emerges, do not
force a TCAS-II submission; switch to the thesis/characterization path. If the
board measurement cannot be completed, do not substitute internal HOLD scores;
delay submission.

**Experiment priority:** E1 and the measured SNDR/SFDR campaign first; equal-time
FFT comparison second; dither power/period and boundary third; output-stage
whole-record metrics last (or a second Brief). Do not spend week 1 tuning
p26/p130/p260.

## 8. Do not submit if

- the abstract contains "first", "priority", "state of the art" or "unprecedented";
- the only validation is the estimator's own HOLD or a single board frame;
- there is no measured SNDR/SFDR (or equivalent) and no like-for-like baseline;
- the "sequence-unaware" contribution is presented as "blind three-error
  calibration" without distinguishing the 2026 blind joint-calibration work;
- the Brief needs more than 4.5 pages of content to present its controls.
