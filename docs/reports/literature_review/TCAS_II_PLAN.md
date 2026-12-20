# TCAS-II Express Brief plan: sequence-unaware dither cancellation

**Target:** IEEE Transactions on Circuits and Systems II: Express Briefs (TCAS-II)  
**Prepared:** 19 December 2026  
**Direction:** sequence-unaware dither cancellation for two-channel TI-ADCs with shared-pulse dither  
**Companion documents:** [Literature review](README.md) · [Related work](related_work.tex) · [Source register](sources.md) · [Novelty analysis](NOVELTY_ANALYSIS.md) · [Novelty analysis PDF](NOVELTY_ANALYSIS.pdf)

## 1. What TCAS-II requires

- **Length:** strictly 5 pages in the two-column transactions format:
  4.5 pages of content plus 0.5 page of references; the last column is reserved
  for references ([TCAS-II Manuscript Submission Guide](https://ieee-cas.org/publication/TCAS-II/tcas-ii-manuscript-submission-guide)).
- **Format:** Express Brief; one clear contribution, concise analysis, and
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
verification and implementation cost. The new direction has a clearer
capability claim than calibration-only, but it must be supported by
whole-record measured performance, not only pulse-region residual reduction.

## 2. Fit of the current project to the new direction

**As of 19 December 2026: promising, not TCAS-II-ready.**

**Strengths.**

- The production output stage already learns tone frequency, event spacing,
  pulse shape and every sign from ADC samples
  ([adc_calibration_loop_output.h](../../../calibration_loop_c/adc_calibration_loop_output.h)).
- The implementation has independent-event validation, odd/even profile
  cross-validation, support/quiet-region gates and explicit non-cancelled
  pass-through statuses.
- The 52-source review found no direct prior for sequence-unaware dither
  cancellation; the closest family is known-sequence cancellation and
  known reference subtraction.

**Gaps.**

- **Measured evidence is one-sided.** Current numbers are pulse-region energy
  reductions: 48.62/49.52 dB on an offline replay and 22.468/22.274 dB on one
  fresh board frame. There is no whole-record SNDR/SFDR/ENOB result.
- **Only one board output frame.** No repeated frames/runs or stability
  statistics for the canceller.
- **No cancellation-specific analysis yet.** Sign-decision error, event/profile
  identifiability and validation-gate false-cancel/pass-through behaviour are
  not yet derived or measured.
- **Signal-class restrictions.** The supported class is a dominant single tone
  plus sparse, equally spaced, stable-shape signed pulses with integer spacing
  and at least six events; support/core gates apply.
- **TCAS-II fit risk.** The capability is new in the checked literature, but
  reviewers may view "learn pulse spacing/signs/profile" as adjacent to blind
  sparse deconvolution unless the specific two-channel TI-ADC model, sign
  inference, validation and measured dynamic gain are demonstrated.

### 2.1 Findings from the 19 December review

The review reproduced the 48.62/49.52 dB pulse-region reduction from the
archived replay. It also ran a full-frame single-tone fit (fundamental power
over fit-residual power) on six offline test captures:

| Stream | Before | After | Change |
|---|---:|---:|---:|
| Channel A | 23.09 dB | 63.32 dB | +40.22 dB |
| Channel B | 23.11 dB | 63.78 dB | +40.67 dB |
| Interleaved A/B | 21.91 dB | 28.12 dB | +6.21 dB |

The six captures still carry about 8% channel-gain mismatch, which limits the
interleaved result. These numbers are offline fundamental-to-residual ratios,
not formal board SNDR/SFDR/ENOB results.

Three plan adjustments follow from the review:

1. **Complete the same-frame data chain.** The board currently exports only the
   final output. The next measurement must retain the same frame's
   pre-calibration, post-calibration and post-cancellation data.
2. **Set the oracle criterion correctly.** Show that the cost of omitting the
   known sequence is small enough; the algorithm does not need to beat an ideal
   known-sequence scheme.
3. **Prioritize interleaved output.** Single-channel cancellation is already
   strong; the final claim must be judged on the complete TI-ADC's
   SNDR/SFDR/ENOB.

## 3. Recommended Brief scope

The title, claim and contribution list below are working hypotheses. Do not
freeze a paper outline before the algorithm runs and the data exist; revise this
scope against the measurements.

**Working title:** *Sequence-Unaware Dither Cancellation for Two-Channel TI-ADCs
With Shared-Pulse Dither*

**One-sentence claim:** A frozen post-calibration snapshot can be cleaned of a
shared-pulse dither without a supplied pulse template, event schedule or
polarity sequence by learning event spacing, per-event signs and
channel-specific profiles from the residual and validating them on independent
events.

**Three contributions (at most):**

1. **Capability / algorithm.** Learn the event grid, per-event signs and
   channel-specific pulse profiles from the residual; average sign-normalised
   profiles; validate each parity group on the other; subtract the signed
   profile; pass through with an explicit status when validation fails.
2. **Analysis.** Event-spacing/profile identifiability and per-event sign
   decision: for profile \(h\) and residual event \(y\), the sign decision is
   \(\arg\max_{s\in\{\pm1\}} s\,y^T h\); error probability is set by event SNR
   and profile mismatch. This gives conditions for reliable sign/profile
   learning and event-count requirements; the validation gate is analysed as a
   false-cancellation versus pass-through trade-off.
3. **Measured whole-record verification.** Compare raw, calibrated-only and
   calibrated-plus-cancelled frames on SNDR/SFDR/ENOB, with tone amplitude and
   phase, quiet-region error, pass-through rate and a known-sequence cancellation
   oracle.

**Calibration front end.** The sequence-unaware shared-pulse calibration front
end is the enabling stage; it is described briefly as context and is not a
co-equal novelty claim. The Brief's main contribution is cancellation.

## 4. Evidence package for TCAS-II

### 4.1 Must add: measured whole-record performance

- For multiple independent output frames/runs, compute **whole-record
  SNDR/SFDR/ENOB** for:
  1. raw (uncalibrated) output,
  2. calibrated-only output,
  3. calibrated + cancelled output.
- **Keep the same frame through the whole chain.** Capture the pre-calibration,
  post-calibration and post-cancellation data from the same frame; the current
  board export gives only the final output. Schedule this capture-path update
  before the R2 measurement campaign.
- Report tone amplitude/phase preservation, quiet-region error and residual
  pulse energy. Use the same frames for all three stages.
- Compare with a **known-sequence cancellation oracle** (same frames, known DPG
  sequence/template) and a no-cancel control. The criterion is that the cost of
  omitting the known sequence is small enough; the algorithm does not need to
  beat an ideal known-sequence scheme.
- **Report interleaved A/B output as the primary metric**, with separate A/B
  results as support. The offline review found strong single-channel
  cancellation but only +6.21 dB interleaved, limited by about 8% residual
  channel-gain mismatch; control or calibrate that mismatch when scoring the
  interleaved result.
- State measurement conventions: record length, window, tone bin, harmonic
  treatment, averaging over frames.
- Report implementation cost: A53 compute per frame (existing `compute_ms_avg`
  values are available for the calibration loop; measure the output stage), and
  FPGA resources if available.

**Current limitation:** existing `dither_cancel_verify_v2_20261119_124959`
output reports 22.468/22.274 dB pulse-region reduction for one frame; offline
replay reports 48.62/49.52 dB. These are not whole-record SNDR/SFDR results.

### 4.2 Must add: cancellation-specific analysis and ablations

- **Sign-decision analysis:** error probability versus event SNR, profile
  mismatch and number of events; condition for reliable sign inference.
- **Identifiability:** spacing/support determination, time-shift/scale
  ambiguities, core/support gates, quiet-region requirement.
- **Validation gate:** false-cancel rate (accepting an incorrect profile) and
  pass-through/availability rate across SNR, event count, spacing error,
  profile variation and tone separation.
- **Ablations:** known template + known signs oracle; known template with
  unknown signs; learned template/signs; cross-validation off; robust tone fit
  off.
- **Metadata independence:** replay identical raw bytes/state with different
  unused waveform metadata; confirm no change in output decisions.

### 4.3 Comparison table for the Brief

One table comparing known-sequence cancellation, blind calibration and
sequence-unaware cancellation on: what information is supplied, what is learned,
what is removed/corrected, evidence (simulation/measurement), and key metric.
Do not make a chip-level comparison where resolutions and inputs differ.

## 5. Five-page layout

| Section | Content | Space |
|---|---|---:|
| I. Introduction | The dither remains after calibration; known-sequence removal prior; unknown-sequence capability gap; three contributions | 0.75 page |
| II. System and method | Fig. 1 block diagram; frozen snapshot; robust tone/DC fit; residual event discovery; spacing/support; sign/profile learning; cross-event validation; subtraction/pass-through | 1.25 pages |
| III. Analysis | Sign-decision error; identifiability; validation-gate trade-off | 0.5 page |
| IV. Results | Fig. 2 stage-wise spectrum and SNDR/SFDR; Fig. 3 sign/profile/SNR ablation or operating boundary; Table I comparison | 1.75 pages |
| V. Conclusion | Conditions, limitations, application scope | 0.25 page |
| References | Last column only | 0.5 page |

**Figure plan.**

1. **Fig. 1:** two-channel signal path, frozen calibration, and the
   sequence-unaware canceller, marking exactly which pulse information is
   withheld.
2. **Fig. 2:** measured/whole-record result: before/after cancellation spectrum
   and stage-wise SNDR/SFDR (raw, calibrated, calibrated+cancelled).
3. **Fig. 3:** learned-only versus oracle ablation (known template/signs vs
   learned) and/or sign accuracy / pass-through-boundary sweep.
4. **Table I:** prior-art comparison and implementation cost.

## 6. Go / no-go gates

- **Gate 1 (capability):** the Brief must make a reviewer accept that learning
  event spacing, signs and profiles from a frozen residual and cancelling
  without a supplied sequence is a distinct, useful contribution. If the
  learned pipeline offers no meaningful gain over a fixed template/sign or
  known-sequence oracle, reassess the claim.
- **Gate 2 (measurement):** do not submit without whole-record SNDR/SFDR (or
  equally strong measured system metric), repeated independent frames, tone
  amplitude/phase preservation and a known-sequence oracle. One pulse-region
  frame is not enough.
- **Gate 3 (analysis):** include at least one crisp sign/identifiability or
  gate result that explains the cancellation conditions, not only empirical
  plots.
- **Gate 4 (page):** content must fit 4.5 pages; last column references only.
- **Gate 5 (reviewer answers):** have a written answer to anticipated
  objections before submission.

## 7. R0–R4 data-first work order and schedule

Execution order is fixed: **run the algorithm and collect data first; use the
data to settle the story; only then write the outline and paper.** A short
experiment spec (what to run, what to log, how to compute metrics) is allowed
and required; a paper outline is not.

| Phase | Status | Work | Deliverable / gate |
|---|---|---|---|
| **R0** | Partially complete | Reproduce the archived replay and existing output tests; check the six offline test captures | 48.62/49.52 dB reproduced; offline tone-to-residual table; not formal board SNDR |
| **R1** | **Next (now)** | Output-stage simulation harness; known-sequence oracle; SNR/event-count/spacing/profile sweep; sign accuracy, profile error, pass-through; metadata independence | First simulation CSV/plots; Gate 1 |
| **R2** | After R1 | Full TI-ADC multi-frame measurement; same-frame pre-cal / post-cal / post-cancel data chain; interleaved SNDR/SFDR/ENOB; known-sequence oracle; repeats | Gate 2 measured data package |
| **R3** | With/after R2 | Sign/identifiability analysis, failure boundary, ablations, implementation cost | Gate 3 analysis result |
| **R4** | After R2/R3 | Outline from observed data; 3 figures + 1 table; 5-page Brief; mock review; page-limit check | Gate 4/5; submission package |

**R1 first-pass status (19 December 2026):** `checks/cancellation_sim.py` ran
320 synthetic trials (20 per condition) through the production output stage.
In matched channels the learned canceller tracks the exact known-dither oracle
within about 0.05–0.10 dB (`tone-to-residual`) across noise sigma 0.25–8 and
record lengths 512–1020; 8% channel-B gain mismatch limits the interleaved
result to about 28.3 dB; period 13 samples/lane was rejected 20/20 by the
tone-fit gate. These are synthetic full-frame tone-to-residual numbers, not
board SNDR/SFDR/ENOB. See `calibration_out/r1_cancellation_sim_20261219/`.

| Week | Focus | Deliverable |
|---|---|---|
| Week 1 | R1: audit output code/tests; build harness; reproduce baseline; first simulation sweep | Harness + first data table |
| Week 2 | Finish R1; start R2: first same-frame / multi-frame lab measurements | Simulation dataset; first whole-record interleaved table |
| Week 3 | R2 repeats; R3: sign/identifiability analysis and boundary | Measurement package; analysis result |
| Week 4 | R3 final; R4: outline from data, Method/Results, draft v1 | Outline; Draft v1 |
| Week 5 | R4: mock review, trim to 4.5 pages, format/reference check | Submission-ready PDF |
| Week 6–7 | Buffer for repeats or delayed submission | Submit only if Gates 1–5 pass |

**Decision rule:** if whole-record SNDR/SFDR does not improve, or if the learned
canceller only reduces pulse-region residual without dynamic gain, do not force
a TCAS-II submission on this capability claim. Return to the calibration
characterisation route or thesis.

## 8. Do not submit if

- the abstract claims "first dither removal" or "first blind calibration";
- the only validation is pulse-region residual reduction or the estimator's own
  HOLD;
- there is no measured whole-record SNDR/SFDR (or equivalent) and no
  like-for-like known-sequence oracle;
- "sequence-unaware" is not demonstrated by a metadata-independence check;
- the Brief needs more than 4.5 pages of content to present its controls.
