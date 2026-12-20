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
- The 51-source review found no direct prior for sequence-unaware dither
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
- Report tone amplitude/phase preservation, quiet-region error and residual
  pulse energy. Use the same frames for all three stages.
- Compare with a **known-sequence cancellation oracle** (same frames, known DPG
  sequence/template) and a no-cancel control. This isolates the cost of not
  knowing the sequence.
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

## 7. Data-first work order and schedule

Execution order is fixed: **run the algorithm and collect data first; use the
data to settle the story; only then write the outline and paper.** A short
experiment spec (what to run, what to log, how to compute metrics) is allowed
and required; a paper outline is not.

| Time | Work | Deliverable / gate |
|---|---|---|
| Week 1 | Audit output-stage code and tests; build output-only simulation harness; reproduce existing offline pulse-region numbers; start simulation sweep (SNR/event count; known-template-oracle vs learned); define CSV fields and metric definitions. No outline/paper writing. | Harness; baseline reproduction; first data table |
| Week 2 | Complete simulation sweep; first board multi-frame measurement for whole-record SNDR/SFDR; known-sequence oracle; sign accuracy, profile error and pass-through | Gate 1: is there measurable whole-record benefit? First data package |
| Week 3 | Board repeats/runs/corners; complete ablations and boundary; analyse data; decide whether the capability claim is supported and what the figure story is | Gate 2: measured package; story selected from data |
| Week 4 | Only now write the outline (3 figures + 1 table) and Method/Results; draft 5-page Brief | Outline from data; Draft v1 |
| Week 5 | Internal mock review; fix missing controls; compress to 4.5 pages; check IEEE format and last-column references | Submission-ready PDF |
| Week 6–7 | Buffer for repeat measurements or delayed submission | Submit only if Gates 1–5 pass |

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
