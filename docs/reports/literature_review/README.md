# Shared pulse dither for two-channel TI-ADC calibration

**What can be estimated from two ADC records when the pulse sequence is
withheld?** The implemented feedback path estimates relative offset, gain and
effective delay from one shared broadband excitation. It uses the channel
sampling rate and nominal sampling mode. It does not read a pulse template,
a slot schedule, a polarity sequence or a tone frequency. The principal
research question is how much observation time and injected power this
choice costs at a given error and acceptance rate.

A follow-up search on 19 December 2026 added the 2025–2026 work in R37–R43.
It found several blind all-digital joint-calibration methods; the novelty
position below has been revised accordingly.

[English related-work section](related_work.tex) · [Source register](sources.md) · [BibTeX library](references.bib) · [Novelty analysis](NOVELTY_ANALYSIS.md) · [Novelty analysis PDF](NOVELTY_ANALYSIS.pdf) · [TCAS-II plan](TCAS_II_PLAN.md)

## What the closest work establishes

The review uses two questions throughout. What produces an identifiable
error, and what information does the estimator receive? A Fourier transform
can be used with any of the information sources in
[Gu et al.](https://doi.org/10.1109/OJSSCS.2024.3519486).
The table groups conference and journal versions of the same design. Rows
marked † were added in the 19 December 2026 follow-up search and are based on
abstract-level evidence.

| Work | Information available for estimation | Observable or correction | Implication for this project |
|---|---|---|---|
| [Ali, 2013](https://patents.google.com/patent/US20130307712A1/en), Fig. 5 | Common random pulses and their injected values | Sample the plateau or edge and correlate each output with dither for gain, timing and bandwidth | Random pulse injection and using pulse edges for timing have prior art. The correlator has access to the dither values. |
| [Cao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454350), Fig. 22.1.1 | Shared PN-controlled ramp and pulse | Ramp correlation for skew, pulse correlation for gain, mean for offset | Closest converter covering all three errors. Compare the need for a synchronized digital sequence and specialized stimuli. |
| [Tao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454299) and [2026](https://doi.org/10.1109/JSSC.2026.3677867) | Clock injection and its PRBS | PRBS correlation recovers the timing component. The journal abstract reports single-tap removal. | Dither removal has prior art. Their comparator-offset loop addresses a different error from inter-channel offset. |
| [García et al., 2012](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf#page=4), Sec. 3.3 | Noise with controlled bandwidth, no sample-by-sample replica | Wideband mean and variance matching, then band-pass noise and image minimization | The strongest counterexample to claiming that an unknown injected waveform alone is new. Test whether one pulse train can replace two excitation settings. |
| [Guo et al., 2014](https://doi.org/10.2478/mms-2014-0045), Sec. 3 | Known sinusoidal input and a reference lane | Per-lane DFT magnitude ratio and phase difference | The spectral observables have precedent. Here the delay comes from multiple retained bins with the nominal TI shift removed. |
| [Divi and Wornell, 2009](https://sia.mit.edu/wp-content/uploads/2015/04/2009-divi-wornell-stsp.pdf#page=2) and [Vogel, 2006](https://doi.org/10.1109/NORCHP.2006.329241) | Spectral support constraints on the input | Infer timing from replicas in a region the undistorted signal does not occupy | State where each method can identify skew. A vacant aggregate band and two unaliased channel spectra impose different conditions. |
| [Sun et al., 2023](https://www.mdpi.com/2079-9292/12/24/5042), Figs. 23–24 | Interleaved samples and image structure | Adapt orthogonal correction coefficients for three errors | The roughly 600 samples in Fig. 23 refer to simulated coefficient convergence. A board run of 600 attempted frames has different units and a different endpoint. |
| [Zhi et al., 2024](https://doi.org/10.1049/ell2.70030), Fig. 4, Eq. 23 | Output power split between two frequency bands | Search for corrections to offset, gain and timing using a band-power ratio | A direct challenge to broad claims of blind three-error calibration. Test the value of deliberately supplying excitation on weak or narrowband inputs. |
| [Piersol, 1981](https://doi.org/10.1109/TASSP.1981.1163555) and [Faerman et al., 2022](https://www.mdpi.com/1424-8220/22/3/965), Sec. 2.4 | Two observations of a common signal | Delay from regression of phase against frequency | Cross-phase regression is established. Weighting, intercept, bin selection and finite-record bias require separate justification. |
| [Zhang et al., 2026†](https://doi.org/10.1109/TCSII.2026.3734270) | Both channel records only; blind all-digital | First-order jet inverse; restores channel-wise statistical symmetry in mean, power and derivative correlation | A 2026 blind joint offset/gain/timing method without a reference ADC, pilot tone or known input waveform. "Blind three-error calibration" is no longer a gap. |
| [Yu et al., 2026†](https://doi.org/10.1109/TIM.2026.3754135) and [Wang et al., 2026†](https://doi.org/10.1109/TIM.2026.3652743) | Channel records; all-digital background | Statistical-feature-guided (Hadamard-like modulation) and spectral-aware polynomial calibration for mixed mismatches | Further 2026 all-digital joint calibration lines. Compare assumptions and evidence before claiming novelty. |
| [Tao et al., 2024 (ISCAS)†](https://doi.org/10.1109/ISCAS58744.2024.10558642) and [Zhang et al., 2024 (CICC)†](https://doi.org/10.1109/CICC60959.2024.10528960) | Known PRBS or differ-based dither injection | Dither-assisted digital-mixing timing-skew calibration (timing only) | Known-dither timing prior art extends beyond the ISSCC/JSSC pair. Not a shared-pulse, sequence-unaware estimator. |
| [Xu et al., 2025†](https://doi.org/10.1007/s00034-024-02873-1) and [Chung et al., 2026†](https://doi.org/10.1109/TCSI.2026.3744173) | User-provided calibration signal or global dither | Signal-independent background calibration for offset, gain and timing (Xu); gain and offset only (Chung) | "Signal-independent" and global dither injection are established; compare what must be supplied and which errors are covered. |

The 2026 additions sharpen the novelty position. Blind all-digital joint
calibration of offset, gain and timing is now a crowded area. The remaining
question is not whether three errors can be corrected without a reference
converter or known input; it is what a single shared pulse excitation supplies
when its template, event schedule and signs are withheld, and what that costs.

## What is not novel, and the gap that remains

The follow-up pass makes the boundary of the contribution explicit. The
following claims are not available:

- **First random-pulse injection or pulse-edge timing estimation.** Ali (2013)
  describes common random pulses and output-to-dither correlation; Cao et al.
  (2024) use a shared ramp and pulse; Tao et al. (2024) use a PRBS and a
  reference comparator.
- **First global-dither calibration.** Cao et al. (2024) and Tao et al.
  (2024, 2026) inject a global dither; Chung et al. (2026) use global dither
  injection for signal-independent gain and offset calibration.
- **First all-digital blind joint offset, gain and timing calibration.**
  Sun et al. (2023), Zhi et al. (2024), Zhang et al. (2026, SR-JET),
  Yu et al. (2026) and Wang et al. (2026) already address all three errors
  without a reference ADC or known input waveform.
- **First phase-regression delay estimator.** Piersol (1981) and Faerman et al.
  (2022) establish the method; Holm and Ottesen (1986) and Weinstein and Weiss
  (1984) give the finite-record and ambiguity caveats.
- **First dither removal.** Tao et al. (2026) report single-tap removal.

The gap that remains is narrower and testable. **Given one shared, band-limited
pulse train and only the two channel records, with the pulse template, event
schedule and polarity sequence withheld from the digital estimator, what
observation time and injected power are required for a specified error and
acceptance rate, and where does the estimator fail?** No source found in this
search answers that question for the same two-channel, shared-pulse,
same-record, three-estimate setup. This is a characterisation claim, not a
priority claim.

## What is defensible

**Working claim.** A two-channel TI-ADC feedback estimator can obtain relative
offset, gain and effective delay from one shared band-limited pulse train when
the digital estimator receives no pulse template, event schedule or polarity
sequence; this work quantifies the observation time and injected power that
restriction costs, and the conditions under which it fails.

**Engineering contribution.** The same pair of channel records supplies all
three relative estimates, with no auxiliary ADC and no digital copy of the
stimulus. A single pulse family supplies excitation. State the cost of the
DAC, analog injection path and input headroom. The comparison above supports
this description of the implementation. It does not establish priority or a
performance advantage.

**Research contribution to test.** Quantify the errors, rejection probability
and observation time when the digital estimator gives up pulse information.
The strongest result would be a region of noise, bandwidth and mismatch in
which the restricted estimator meets a declared target, together with a
boundary where it fails. An adverse result still identifies when synchronization
or a stronger input model is worth its cost.

**Secondary contribution.** After calibration, a separate snapshot can
support dither removal by learning event spacing, signs and opposite-group
pulse profiles. This is conditional on a separable dominant tone and stable
sparse pulses. Report pass-through rates, amplitude and phase error, and
whole-record dynamic performance. Pulse-region suppression alone cannot
establish an SNDR improvement.

A suitable working title is *Two-Channel TI-ADC Calibration with Shared
Pulse Dither and No Prior Knowledge of the Pulse Sequence*.

## What the implementation measures

The following statements refer to revision `7cee66d7`. The
[board configuration](../../../firmware/thesis_v3_loop_appl/loop_waveform.h#L8)
supplies the sample clock. The [initializer](../../../calibration_loop_c/adc_calibration_loop.c#L1791)
exits before constructing a waveform replica. The
[estimator dispatch](../../../calibration_loop_c/adc_calibration_loop.c#L1182)
selects the sample-only path.

- [Bin selection](../../../calibration_loop_c/adc_calibration_loop_blind.h#L52)
  uses the largest power of two that fits the record. It starts with a Hann
  window. If one bin exceeds 10% of the summed cross-magnitudes in the search
  band, it recomputes with a four-term Blackman–Harris window and masks the
  peak and up to six bins on each side. It retains bins at or above 1% of
  the remaining peak. This gate cannot identify the physical source of
  every surviving bin.
- [Relative estimates](../../../calibration_loop_c/adc_calibration_loop_blind.h#L110)
  use the retained set $K$. For spectra $A_k,B_k$, the gain estimate is
  $r=\sqrt{\sum_K |B_k|^2/\sum_K |A_k|^2}$. The DC combination is
  $d=\bar b-r\bar a$. The two internal offset estimates are $-d/(2r)$ and
  $d/2$. The logged difference is $d(1+1/r)/2$. Compare against truth in
  the same convention, especially when gain mismatch is large.
- For $\omega_k=2\pi k/N$, the residual phase is
  $\phi_k=\operatorname{wrap}(\arg(B_k A_k^*)-q\omega_k)$, where $q=1/2$
  in TI mode and $q=0$ in parallel mode. With $w_k=|A_k||B_k|$, the delay
  in seconds is $\sum_K w_k\omega_k\phi_k/(F_s\sum_K w_k\omega_k^2)$.
  Positive delay means B samples later. The fit goes through the origin.
  Weight concentration, energy and phase residuals can cause rejection.
- [Feedback](../../../calibration_loop_c/adc_calibration_loop.c#L1988)
  acts on corrected samples. The board updates offset and gain per accepted
  frame and decides skew in batches. [HOLD and output](../../../firmware/thesis_v3_loop_appl/butils_loop_test.c#L608)
  use separate captures. [Output fitting](../../../calibration_loop_c/adc_calibration_loop_output.h#L144)
  never tunes the feedback or its score.

**Identifiability limit.** For a common unaliased input, its phase cancels
in the ideal cross-spectrum, while its power remains. A linear phase
difference in the two analog paths is indistinguishable from a sampling
delay with these observations. Report effective relative delay. Common
gain, absolute offset and absolute arrival time need an external anchor.
A useful signal with broadband energy can also enter the accepted bins.
A comparison with matched band-limited noise is therefore essential to
determine whether pulse structure adds value beyond excitation. With
1.3 GS/s per channel the initial model assumes energy below 650 MHz.
The estimator uses only part of that band, up to about 520 MHz.
Aliased inputs require a different model.

## Which experiment would change the conclusion?

### Isolate the value of the polarity sequence

[Chen and Blum, Sec. IV](https://arxiv.org/pdf/1805.01533#page=4)
distinguish unknown waveform samples from unknown pulse amplitudes with
known pulse shape. Apply that distinction to a paired, offline comparison.
Keep the same A/B observations, unknown common arrival time, gain and offset
model, and search interval in the first two rows. No reference data enters
the board path.

| Estimator | Supplied pulse information | Question answered |
|---|---|---|
| A. Matched fit with known signs | Effective pulse shape, slot grid and signs | How well does the specified fit work with synchronized side information? |
| B. Same fit with hidden signs | Same shape and slot grid, one unknown shared sign per event | What is the effect of removing just the signs from that fit? |
| C. Current cross-spectrum fit | No shape, slot grid or signs | What does the deployed estimator achieve with the same samples? |
| D. Conventional blind control | No pulse information, with and without injection | How much does deliberate excitation help when natural input statistics are inadequate? |

For isolated, non-overlapping pulses with white noise, the A/B comparison
has a simple check. Stack both lanes for event $j$ into $y_j$ and let
$h_j(\theta)$ be the prediction for a positive pulse at a fixed trial
parameter vector, with other modeled terms removed. A uses the true
$s_j$ in $\|y_j-s_j h_j\|^2$. B minimizes over a shared binary sign.

$$
\min_{s_j\in\{-1,+1\}}\|y_j-s_jh_j\|^2
=\|y_j\|^2+\|h_j\|^2-2|y_j^T h_j|.
$$

This follows by expanding the square. For that trial vector the costs
coincide if the known sign agrees with the inner product. Report sign
errors as noise increases. The identity assumes free per-event signs.
A known balance constraint or overlapping pulse tails couples events and
requires a joint fit. This control supplies a model of the received pulse,
so its error is conditional on template accuracy. Repeat with path distortion.
Only A versus B isolates sign knowledge. C versus A changes the model,
gating and algorithm as well. For D, start with an adjacent-channel
correlation metric on inputs where its assumptions hold
([Yang et al., Sec. 3.3](https://doi.org/10.1155/2015/689869)).
Label any two-channel adaptation explicitly.

### Decide whether a design choice is justified

| Hypothesis | Paired control | Evidence that would narrow the claim |
|---|---|---|
| The code needs no stimulus metadata | Replay identical raw bytes with identical initial state and clock, varying only unused waveform fields. Compare split, rejection, estimates and updates. | Any changed decision points to a hidden dependency. Different physical sequences are a separate robustness test. |
| Pulses help beyond their power | Match input RMS after common filtering, then compare pulses, spectrally matched noise and no injection. Track headroom and clipping. | Equal performance with matched noise supports broadband excitation as the mechanism. Pulse sparsity might still help removal. |
| Longer records improve precision per unit time | Compare 130 × 512 with 65 × 1024 on the same 66,560 samples per channel. Control the mask in Hz, then repeat with the production mask. | A benefit confined to 199.375 MHz or a particular window may be a leakage effect. Include neighbouring frequencies and random start phases. |
| The output stage preserves the desired signal | After freeze, compare no injection, injected before and after removal, and subtraction of the true injected component offline. | Rejected snapshots and changes in desired amplitude, phase or quiet-region error limit any cancellation claim. |

Use independent noise, code starts and initial phase across paired trials.
One repeated DAC word can produce correlated frames. Compute intervals
across trials. Report bias, standard deviation, RMSE and 95th-percentile
absolute error in codes, ppm and ps against injected truth. Include
acceptance, failed trials, attempted samples and elapsed observation time.
For comparisons with output-only algorithms use the same residual image,
SNDR and SFDR measurement. Keep single-frame estimation, closed-loop
updates and frozen HOLD separate.

## Evidence already available

- [Reference-free tests](../../../calibration_sim/sim_loop_tests.c#L696)
  cover invalid waveform metadata and signed delays. [The interference test](../../../calibration_sim/sim_loop_tests.c#L865)
  deliberately gives the tone and broadband component different gains and
  phases. These cases support the signal routing. A paired byte-for-byte
  metadata experiment across full TI runs remains open.
- [TI regression](../../../calibration_sim/sim_loop_tests.c#L1425) covers
  opposite skew signs, freezes updates, checks new frames and verifies that
  output fitting preserves loop state. It is a functional test.
- [Bench history](../../AGENTS_HISTORY.md#L7) records one band-limited
  dither-only TI point with 400 accepted HOLD frames. They constitute one
  run. The same estimator scores HOLD, so it cannot independently establish
  absolute precision. The recorded TI tone-plus-dither cancellation results
  were offline replays. The revised TI firmware still needs fresh confirmation.
- [Output validation history](../../AGENTS_HISTORY.md#L121-L129) also records
  one fresh 600-frame board run whose frozen output was cancelled/validated
  with pulse-region reductions of 22.468/22.274 dB. Together with the offline
  48.62/49.52 dB replay, this is pulse-region evidence only; whole-record
  SNDR/SFDR and independent tone metrology remain open.

## Deep-reading priority

The source register is deliberately broader than the set needed for the first
draft. A 6–8 paper deep-reading pass should start with:

1. Cao et al. (2024, ISSCC/JSSC) and Tao et al. (2024, 2026) — closest
   known-dither/injection converter designs.
2. García et al. (2012) — strongest precedent for calibrating without a
   sample-by-sample replica.
3. Zhang et al. (2026, SR-JET) and Yu et al. (2026) — closest blind joint
   three-error methods.
4. Zhi et al. (2024) and Sun et al. (2023) — blind three-mismatch calibration
   without injection.
5. Ali (2013) — random-pulse injection and timing/bandwidth prior art.
6. Elbornsson et al. (2005) and Divi and Wornell (2009), with Piersol (1981)
   and Holm and Ottesen (1986) — identifiability, bounds and delay bias.

## Using the draft

Include `related_work.tex` from the thesis and add `references.bib` to its
bibliography. The section uses standard LaTeX commands. R01–R43 in the
[source register](sources.md) map to stable citation keys independently of
the thesis bibliography style. The detailed claim audit and novelty ranking
are in [NOVELTY_ANALYSIS.md](NOVELTY_ANALYSIS.md).
