# Sequence-unaware dither cancellation for two-channel TI-ADCs with shared-pulse dither

**Can an injected shared-pulse dither be cancelled without its template, event
schedule or polarity sequence?** A two-channel TI-ADC uses a shared broadband
pulse train to estimate relative offset, gain and effective delay. The
calibration front end receives only the two channel records, the channel sample
rate and the nominal interleaving mode: it does not read a pulse template,
event schedule, polarity sequence or tone frequency. After calibration freezes,
a separate snapshot still contains the dominant tone and the injected dither.
This review asks whether the dither can be learned from that snapshot and
removed, and what whole-record dynamic performance that recovery provides.

The principal question is: **given no supplied dither template, event schedule
or polarity sequence, under what conditions can a two-channel output stage learn
the event spacing, signs and channel-specific pulse profiles, validate them on
independent events, and cancel the dither without corrupting the main tone?**

[English related-work section](related_work.tex) · [Source register](sources.md) · [BibTeX library](references.bib) · [Full novelty analysis](NOVELTY_ANALYSIS.md) · [One-page PDF](NOVELTY_ANALYSIS.pdf) · [TCAS-II plan](TCAS_II_PLAN.md)

Run `python checks/cancellation_briefs.py` from the project root to regenerate
the one-page novelty and simulation PDFs from the December 2026 results.

## What the closest work establishes

The review uses two questions throughout: what does the canceller know about
the dither, and what does it learn from the ADC data? The table groups
conference and journal versions of the same design. Rows marked † were added
in the 19 December 2026 follow-up searches.

| Work | Information available to the canceller | Observable or correction | Implication for this project |
|---|---|---|---|
| [Tao et al., 2026](https://doi.org/10.1109/JSSC.2026.3677867) | A known global PRBS and a dither-removal mechanism | The abstract reports single-tap dither removal; timing skew is calibrated separately | The closest known-sequence dither-removal precedent. The digital side has the sequence; the abstract does not establish the unknown-sequence case. |
| [Bruhns and Pursel, 2006†](https://patents.google.com/patent/US7015851B1/en) | A known single-bit PRBS dither; unknown analog path | Correlation and adaptive digital filtering remove the known dither; the digital filter emulates the analog path | Cancellation with an estimated analog response is prior art, but the sequence is known. |
| [Shu and Song, 2006†](https://doi.org/10.1109/VLSIC.2006.1705388) | A known PN-dither calibration sequence in a pipeline ADC | The PN-dither scheme correlates the injected dither with the same sequence and subtracts it digitally | Known-sequence dither subtraction in a pipeline ADC; not TI-ADC, not unknown sequence. |
| [Speir et al., 2017†](https://patents.google.com/patent/US9654133B2/en) | A known dither sequence and timing; the actual analog dither may need measurement | Dither subtraction after the analog amplitude is calibrated or measured | Analog nonideality is recognised prior art; the sequence is still known. |
| [Gupta and Singh, 2024†](https://patents.google.com/patent/US20240137034A1/en) | Known digital multi-tone reference signals | The TI-ADC output is corrected and the known digital reference is subtracted | Known-reference subtraction in a TI-ADC; not unknown-sequence pulse cancellation. |
| [US 2025/0219652 A1†](https://patents.google.com/patent/US20250219652A1/en) | Known dither signals and timing | Dither-removal circuitry adjusts the converter output | Recent industrial activity in known-dither cancellation; no unknown-sequence learning. |
| [Cao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454350), [Tao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454299), [Tao et al., 2024 (ISCAS)†](https://doi.org/10.1109/ISCAS58744.2024.10558642), [Zhang et al., 2024†](https://doi.org/10.1109/CICC60959.2024.10528960), [Chung et al., 2026†](https://doi.org/10.1109/TCSI.2026.3744173) | Known PN, ramp, pulse or global dither | Calibration of skew, gain and/or offset; some designs add known-dither removal | Dither injection and known-dither calibration are mature. None learns an unknown pulse schedule and signs from the residual. |
| [Sun et al., 2023](https://doi.org/10.3390/electronics12245042), [Zhi et al., 2024](https://doi.org/10.1049/ell2.70030), [Zhang et al., 2026](https://doi.org/10.1109/TCSII.2026.3734270), [Yu et al., 2026](https://doi.org/10.1109/TIM.2026.3754135), [Wang et al., 2026](https://doi.org/10.1109/TIM.2026.3652743) | Natural input and channel statistics | Blind all-digital calibration of multiple mismatches | They already handle blind multi-error calibration; they do not inject or remove a dither. They are contrast, not competitors for cancellation. |
| [García et al., 2012](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf#page=4) | Noise with controlled bandwidth, no sample-by-sample replica | Wideband mean/variance and image-power calibration | Closest unknown-excitation calibration precedent, but changes excitation and does not cancel a shared pulse train. |
| [Ekanadham et al., 2011†](https://proceedings.neurips.cc/paper_files/paper/2011/hash/e0ec453e28e061cc58ac43f91dc2f3f0-Abstract.html), [Labat and Idier, 2006†](https://doi.org/10.1109/ICASSP.2006.1660729), [Chi, 2016†](https://doi.org/10.1109/JSTSP.2016.2543462) | Unknown waveform and sparse events | Blind sparse deconvolution / spike-train identification | Our signal model includes a dominant tone of unknown frequency, equal spacing, binary signs, two channels and cross-event validation. |
| [Dastin-van Rijn et al., 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8443190/) | Nominal stimulation and sampling rates | PARRM refines the period from recorded data and subtracts an artifact estimated from samples at similar phases | Our canceller learns spacing without a nominal pulse rate, resolves event polarities and estimates separate A/B profiles. |
| [Chen and Blum, 2018](https://arxiv.org/abs/1805.01533) | Unknown samples vs known pulse shape with unknown complex amplitudes | Passive-radar inference | Distinguishes which pulse information is withheld; not a TI-ADC or dither-cancellation prior. |

## What is not novel, and the gap that remains

The following claims are not available:

- **First dither removal or dither subtraction.** Tao et al. (2026), Bruhns and
  Pursel (2006), Shu and Song (2006), Speir et al. (2017), Gupta and Singh
  (2024) and the 2025 TI application already cover known-dither removal.
- **First known-path estimation / calibration of dither nonideality.** The
  adaptive digital filter of Bruhns and Pursel and the measured analog dither
  of Speir et al. explicitly address the analog path.
- **First dither injection or global-dither calibration.** Cao et al. (2024),
  Tao et al. (2024, 2026), Chung et al. (2026) and others establish it.
- **First blind all-digital multi-mismatch calibration.** Sun et al. (2023),
  Zhi et al. (2024), SR-JET (2026), Yu et al. (2026) and Wang et al. (2026)
  already cover it.
- **First joint pulse-template and sparse-event learning.** Ekanadham et al.
  (2011), Labat and Idier (2006) and Chi (2016) are adjacent precedents.

The gap is narrower and capability-level. **Given a frozen post-calibration
snapshot with a dominant tone and a shared train of sparse, equally spaced,
signed pulses, can the canceller learn the event spacing, per-event signs and
channel-specific pulse profiles from the residual without a supplied template,
event schedule or polarity sequence, check profiles across event groups and
subtract them?** No direct prior for that setting was found in the 52-source
register. This is a candidate capability claim, not a priority claim.

## What is defensible

**Capability.** A sequence-unaware canceller that learns the event grid and
per-event signs from the data, builds separate A/B and odd/even profiles, and
uses each event group to validate the other. Records that fail validation are
passed through with an explicit status rather than silently altered.

**Analysis.** Event/sign/profile identifiability and the sign-decision error
probability; profile error versus number of events; the false-cancellation
versus pass-through trade-off of a validation gate. These are research
questions to derive and verify, not established results.

**Measurement.** Whole-record SNDR/SFDR/ENOB for raw, calibrated-only and
calibrated-plus-cancelled frames, plus tone amplitude/phase preservation,
quiet-region error and pass-through rate. A known-sequence cancellation oracle
on the same frames quantifies the gap to an ideal reference.

**What the calibration front end contributes.** The shared-pulse feedback
estimator supplies the frozen offset/gain/skew state; it is the enabling stage,
not the novelty claim of this review. No result here establishes independent
three-axis precision.

## What the output stage measures

The following statements refer to output revision 2 in
[`adc_calibration_loop_output.h`](../../../calibration_loop_c/adc_calibration_loop_output.h).
The stage runs on a separate snapshot with calibration coefficients frozen;
the calibration estimator never consumes its output.

- **Tone fit.** A Hann-windowed FFT locates a dominant tone candidate. A robust
  three-parameter (cosine, sine, DC) fit, with outlier exclusion and frequency
  refinement, is performed separately for A and B. A record without a dominant
  tone is marked `no-tone`.
- **Event discovery.** After tone/DC removal, contiguous residual outliers above
  `max(8 sigma, 0.10 peak)` form candidate pulse cores. At least six events are
  required; records with too few events are marked `ambiguous`.
- **Event grid and support.** The median inter-peak distance proposes the
  spacing; a small search selects period and phase consistent with the peaks.
  The strong core must occupy at most one third of the period. Separate A/B and
  odd/even profiles are formed over a full period.
- **Sign and profile learning.** Profiles are averaged after sign normalisation;
  each group must contain at least three events. The learned support may cover
  at most three quarters of the period and must leave a quiet region. Each
  event is assigned a sign from the correlation with the opposite group's
  profile, and the opposite-group profile is subtracted.
- **Validation.** Both channels must show more than approximately 6 dB residual
  energy reduction on the independent-event profile test; the post-cancellation
  residual and the non-pulse region must be consistent with the fitted noise and
  tone. Otherwise the record is passed through or marked `no-tone`, `no-dither`,
  `ambiguous` or `unavailable`. Pulse-region energy reduction alone is not an
  SNDR result.

The supported signal class is a dominant single tone plus sparse, equally
spaced, stable-shape signed pulses with integer sample spacing and at least six
complete events. Multi-tone, modulated or overlapping-pulse inputs are outside
the current claim.

## Which experiment would change the conclusion?

| Hypothesis | Paired control | Evidence that would narrow the claim |
|---|---|---|
| Sequence-unaware cancellation improves the whole output | Compare raw, calibrated-only and calibrated-plus-cancelled frames with the same tone; include strong and weak dither, and a known-sequence oracle | A gain confined to pulse-region residual, or absent in whole-record SNDR/SFDR/ENOB, limits the claim. Report tone amplitude/phase and quiet-region error. |
| Sign/profile learning works from data alone | Compare known template/signs oracle, known template with unknown signs, and the full learned pipeline; ablate odd/even cross-validation and the robust tone fit | Failure concentrated at low event SNR, few events, core > period/3, support > 3 period/4 or profile drift identifies the actual operating boundary. |
| The output stage is truly sequence-unaware | Replay identical raw bytes and state with different unused waveform metadata; check that split, event grid, signs, profiles and decisions do not change | Any changed decision point identifies a hidden sequence dependency. Different physical sequences are a separate robustness test. |
| The validation gate separates reliable from unreliable records | Sweep SNR, event count, spacing error, profile variation, tone separation and overlap; report sign accuracy, false-cancel and pass-through rates | A gate that accepts corrupted records or rejects usable ones gives the false-cancellation/availability trade-off. |
| Calibration front end and canceller compose | Compare frozen calibration vs neutral calibration, then raw/calibrated/cancelled stages on the same frames | Whole-record improvement must survive the independent HOLD and not be explained by calibration alone. |

Use independent trials: randomized noise, code start, tone frequency/amplitude,
initial mismatch and polarity sequence. Report mean and spread across
independent frames/runs, not a single best frame. Keep single-frame cancellation,
closed-loop updates and frozen HOLD separate.

## Evidence already available

- The production output stage has native tests for learned pulse cancellation,
  independent-event validation, frozen state, sub-threshold records and
  pass-through at [sim_loop_tests.c](../../../calibration_sim/sim_loop_tests.c#L1233).
  An offline production-C replay of a 1020-sample/lane frame identified a
  199.375 MHz tone, a 65-sample event period and 15 events, and reported
  pulse-region reductions of 48.62/49.52 dB (A/B).
- Project history records one fresh 600-frame board run whose frozen output
  was cancelled/validated with pulse-region reductions of 22.468/22.274 dB
  ([AGENTS_HISTORY.md](../../AGENTS_HISTORY.md#L129-L137)). This is one board
  output frame; it is not a whole-record SNDR/SFDR measurement or independent
  tone metrology.
- The [R1 sweeps](../../../calibration_out/r1_cancellation_sweeps_20261219/README.md)
  report simulated whole-record tone-to-residual ratios and rejection rates.
  Measured interleaved SNDR and SFDR remain open. The calibration evidence (one board
  corner with 400 accepted HOLD frames) is separate and also limited: HOLD is
  scored by the same estimator.

## Deep-reading priority

1. Tao et al. (2026, JSSC) — the known-sequence single-tap removal precedent.
2. Bruhns and Pursel (2006) and Shu and Song (2006) — known-PRBS removal and
   analog-path estimation.
3. Speir et al. (2017) and Gupta and Singh (2024) — dither subtraction with
   measured analog amplitude and known-reference subtraction in TI-ADCs.
4. Ekanadham et al. (2011), Labat and Idier (2006), Chi (2016) and Dastin-van
   Rijn et al. (2021) — adjacent blind sparse deconvolution and periodic
   artifact removal.
5. Cao et al. (2024) and Tao et al. (2024) — dither injection and calibration
   context.
6. SR-JET (2026), Yu et al. (2026) and Wang et al. (2026) — contrast with blind
   all-digital multi-mismatch calibration.
7. Chen and Blum (2018) — unknown waveform samples versus known pulse shape.

## Using the draft

Include `related_work.tex` from the thesis and add `references.bib` to its
bibliography. The section uses standard LaTeX commands. R01–R52 in the
[source register](sources.md) map to stable citation keys independently of
the thesis bibliography style. The detailed claim audit and novelty ranking
are in [NOVELTY_ANALYSIS.md](NOVELTY_ANALYSIS.md).
