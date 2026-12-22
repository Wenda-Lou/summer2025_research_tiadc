# Sequence-unaware dither cancellation for two-channel TI-ADCs

**Novelty analysis**  ·  Internal discussion draft  ·  52 sources reviewed through 19 December 2026

## 1. Why focus on cancellation?

Recent blind digital methods already estimate offset, gain and timing skew from
the ADC channels [R16, R35, R37–R39]. Other designs inject a shared dither to
calibrate mismatches [R02–R05, R42]. This leaves little room for a broad
novelty claim based on calibration alone. We propose keeping our reference-free
calibration loop as the front end and studying what happens to the injected
pulses at the output.

> **Research question.** Can we remove a shared pulse train from a frozen
> two-channel record while preserving the input tone, given no pulse template,
> nominal pulse rate, event schedule or polarity sequence?

### What the output stage learns

1. **Fit the tone.** With the calibration coefficients frozen, take a separate
   A/B snapshot. Estimate the dominant tone frequency, amplitude, phase and DC
   from the samples. The tone fit never enters feedback or changes HOLD scores.
2. **Find the pulses.** Infer integer spacing and grid phase from peaks in the
   residual. Estimate the polarity of each pulse and average sign-aligned
   pulses to learn the response of each channel.
3. **Check before subtracting.** Use odd events to estimate profiles for even
   events and vice versa. Check the residual in both channels and between
   pulses. If a check fails, return the original samples with a reason.

The groups share a tone fit, grid and support estimate. Splitting the events
tests profile transfer within a frame. End-to-end performance still requires
independent frames.

### What the first simulations show

The R1 simulations use matched channels at 1.3 GS/s each, 1,020 samples per
channel and 65 samples between pulses. The frequency sweep uses 120-code
pulses and noise standard deviations of 1 and 8 ADC codes.

| Test | Observation | Interpretation |
|---|---|---|
| Production C, 199.375 MHz input | At a 120-code pulse peak, cancellation passed on 98.8–99.6% of frames across six noise levels, with 500 fresh frames per level. | Mean interleaved scores were 0.11–0.47 dB below ideal subtraction, including unchanged frames. |
| Production C, 58 simulated tones | At 51 frequencies, at least 95% of frames passed at both noise levels. At 250, 575 and 648 MHz, every frame passed through unchanged. | The initial tone estimate and the search for a better fit limit when the canceller can act. |
| Offline search variants | Checking both search directions raised the count to 56 of 58 frequencies. Adding FFT bin 255 then enabled cancellation in 398/400 frames at 648 MHz. | The final change was tested only at 646 and 648 MHz. Continuous bandwidth and board performance remain open. |

The simulation score is the full-record ratio of fitted tone power to residual
power in the interleaved output. The oracle subtracts the exact sampled dither
after quantization. A small gap means little performance was lost by withholding
the sequence under these conditions. All 19,800 production evaluations with
zero dither returned the original samples unchanged.

**Recommendation.** Test the same comparison on repeated board captures before
claiming a measured improvement in SNDR, SFDR or ENOB.

## 2. What the closest work establishes

The key comparison is the information available at subtraction time. A digital
copy of the injected sequence can remain available even when the analog path
changes. In our case, the receiver must infer both the pulse train and how it
appears in each lane.

| Work | Information and method | Implication for this study |
|---|---|---|
| [Tao et al., 2026](https://doi.org/10.1109/JSSC.2026.3677867) [R04–R05] | The 2024 design shares a PRBS with a correlator. The 2026 journal abstract reports single-tap removal. | Dither removal in a TI-ADC has precedent. The abstract leaves the information required by the removal step unclear. |
| [Bruhns and Pursel, 2006](https://patents.google.com/patent/US7015851B1/en) [R45] | A digital filter adapts to the analog path using a known pseudorandom bit sequence (PRBS). | Learning the analog response alone is established. |
| [Shu and Song, 2006](https://doi.org/10.1109/VLSIC.2006.1705388) [R44] | The introduction describes correlation and subtraction using a shared pseudonoise sequence in a pipeline ADC. | The receiver already has the sequence used for injection. |
| [Speir et al., 2017](https://patents.google.com/patent/US9654133B2/en) [R46] | The digital path uses measured analog dither amplitude for subtraction. | Amplitude calibration can coexist with known event timing. |
| [Gupta and Singh, 2024](https://patents.google.com/patent/US20240137034A1/en) [R47] | A TI-ADC adds a digital multi-tone reference and subtracts a replica after skew correction. | The digital reference is available at the output. |
| [US 2025/0219652 A1](https://patents.google.com/patent/US20250219652A1/en) [R48] | The patent application describes circuitry for removing known dither. | The cited passage assumes access to the dither signal. |
| [Cao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454350), [Tao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454299) [R02–R04] | Deliberately injected excitation supports mismatch estimation. | Shared excitation and dither calibration are established. |
| [Sun et al., 2023](https://doi.org/10.3390/electronics12245042), [Zhi et al., 2024](https://doi.org/10.1049/ell2.70030), [Zhang et al., 2026](https://doi.org/10.1109/TCSII.2026.3734270), [Yu et al., 2026](https://doi.org/10.1109/TIM.2026.3754135), [Wang et al., 2026](https://doi.org/10.1109/TIM.2026.3652743) [R16, R35, R37–R39] | Blind digital methods use input statistics or spectra to correct channel mismatches. | These papers address the calibration problem. Their reported objectives do not include removing an injected pulse train. |
| [García et al., 2012](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf) [R06] | Controlled noise bandwidth supports mean, variance and image-power measurements. | Calibration can operate without a sample-by-sample replica of the excitation. |
| [Ekanadham et al., 2011](https://proceedings.neurips.cc/paper_files/paper/2011/hash/e0ec453e28e061cc58ac43f91dc2f3f0-Abstract.html), [Labat and Idier, 2006](https://doi.org/10.1109/ICASSP.2006.1660729), [Chi, 2016](https://doi.org/10.1109/JSTSP.2016.2543462) [R49–R51] | Sparse blind deconvolution estimates unknown events and waveforms under structural assumptions. | Joint pulse and waveform estimation has precedent. Compare under the same timing and polarity constraints. |
| [Dastin-van Rijn et al., 2021](https://doi.org/10.1016/j.crmeth.2021.100010) [R52] | PARRM estimates the period and averages samples at similar stimulation phases to reconstruct a recurring artifact. | Period estimation and removal from a recording are established. Opposite pulse signs need special treatment here. |
| **This work** | Two ADC records, their length and the lane sample rate. The tone frequency and pulse train are unknown. | Infer the shared grid, event signs and A/B profiles. Check profiles across events before subtraction. |

### Why random polarity matters

[PARRM’s methods section](https://pmc.ncbi.nlm.nih.gov/articles/PMC8443190/)
starts with the sampling rate and nominal stimulation frequency, then refines
the period from the recording. The method subtracts an estimate of the
repeating artifact. Exact timing need not be supplied in advance.

Consider two pulses with the same shape and opposite signs. Averaging the two
at the same phase gives zero, even when each pulse is large. Aligning the signs
before averaging preserves the shape. Our proposed comparison should isolate
the value of estimating those signs when the nominal pulse rate is also withheld.

## 3. Which claims can we support?

The review found no direct match for the full set of conditions in C5. That
makes it the strongest research question in this set. The search is too narrow
to establish priority.

| ID | Claim under review | Assessment | Basis or missing evidence |
|---|---|---|---|
| C1 | First digital removal of ADC dither | Reject | Removal and subtraction appear in R05 and R44–R48. |
| C2 | First removal with an unknown analog response | Reject | Adaptive filtering and amplitude measurement appear in R45–R46. |
| C3 | First reference subtraction in a TI-ADC | Reject | R47 describes subtraction of a digital replica. |
| C4 | First blind digital correction of multiple mismatches | Reject | R16, R35 and R37–R39 already address this problem. |
| C5 | Learn the pulse grid, signs and channel profiles from a frozen TI-ADC record and cancel without a supplied sequence | **Lead candidate** | R1 supports feasibility for a dominant tone and sparse pulses. Test the cost of withholding the sequence on repeated board frames. |
| C6 | A new joint estimator for events and profiles | Conditional | Compare with sparse pulse learning and periodic artifact removal [R49–R52]. Isolate the effect of sign alignment and profile checks. |
| C7 | Quantified limits on sign recovery and profile error | Open | Resolve the sign convention. Vary event count, pulse SNR, drift, spacing and pulse width. |
| C8 | Measured whole-record SNDR, SFDR and ENOB improvement | Open | R1 uses a simulated tone-to-residual ratio. Prior board data cover the pulse region of one frame. |
| C9 | Reference-free shared-pulse calibration | Front end | The frozen calibration state supplies the input to the output stage. Assess calibration independently. |
| C10 | AD9695 and ZCU102 implementation | Engineering | The platform enables a repeatable test of the proposed capability. |

### Conditions and failure modes

The present method assumes a dominant single tone and stable, equally spaced
pulses with binary signs. It needs at least six complete events, with three
per group. The strong core can span up to one third of a period. Total support
can span up to three quarters and must leave a quiet interval. Overlapping
pulses and modulated inputs remain outside the claim.

A global reversal of all signs and both channel profiles gives identical
reconstructed pulses. Align this sign convention before scoring event accuracy.
Report rejected frames as well as incorrect subtractions.

### Evidence needed for a paper

One offline replay reduced pulse-region energy by 48.62/49.52 dB in A/B.
One fresh board frame gave 22.468/22.274 dB. Neither result measures the
dynamic performance of the full interleaved output.

On repeated captures, compare raw, calibrated and calibrated-plus-cancelled
outputs from the same record. Include a known-sequence reference and a
no-dither control. Measure interleaved SNDR, SFDR, ENOB, tone amplitude and
phase, quiet-region error and pass-through rate. A small gap to the reference
is useful only if cancellation also improves on calibration alone.

### Search coverage

The 52-source register includes 32 text or excerpt checks, 19 abstract checks
and one bibliographic record. The cancellation follow-up added nine sources
[R44–R52]. Full methods for R05 and broader patent, non-English and
forward-citation searches remain priorities.
