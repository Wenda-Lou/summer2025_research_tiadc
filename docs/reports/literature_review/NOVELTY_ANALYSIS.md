# Novelty analysis: sequence-unaware shared-pulse dither for two-channel TI-ADC calibration

**Prepared:** 19 December 2026  
**Search cut-off:** 19 December 2026; 43-source register  
**Status:** Internal working draft — for group discussion; not for external distribution.  
**Companion files (same folder):** README.md · sources.md · related_work.tex · references.bib · TCAS_II_PLAN.md

## 0. Summary

- **Priority is not established and should not be claimed.** Pulse injection, global
  dither, blind all-digital three-error calibration, cross-spectral phase delay
  estimation and dither removal all have prior art.
- **The calibration-only contribution is a narrow combination and
  characterisation claim.** The specific information regime (one shared pulse
  train; template, event schedule and polarity withheld; all three relative
  estimates from the same A/B record) was not found in the 43-source register,
  but every individual estimator component is standard.
- **The strongest capability-level novelty candidate is sequence-unaware dither
  cancellation.** Learning event spacing, signs and channel-specific profiles
  from a residual and removing the injected pulses without a template, schedule
  or polarity sequence is a capability rather than an information constraint.
  No direct prior was found in the checked sources, but the current evidence is
  pulse-region energy only and this candidate remains conditional.
- **Other defensible claims are characterisation-level:** a quantitative account
  of the observation-time and injected-power cost of withholding the pulse
  sequence, plus the boundary where the restricted estimator fails. These are
  research questions, not established results.

## 1. What is assessed

The object is the two-channel TI-ADC calibration system at implementation
`7cee66d7`: two channels sample a shared input; the feedback path estimates
relative offset, gain and effective delay from one broadband pulse train. The
digital estimator receives the channel sample rate and nominal sampling mode,
but no pulse template, event slot schedule, polarity sequence, tone frequency or
reference converter. A separate output stage learns and subtracts dither pulses
on a frozen snapshot.

**Reference-free in this project** means that the feedback path receives no
supplied reference ADC, pulse template, event schedule, polarity sequence or
tone frequency. It still receives the channel sample rate, the nominal
interleaving mode and the two ADC records, and it relies on assumptions about
the excitation (shared, band-limited, broadband, stationary over a record) and
the analog paths (matched apart from gain and relative delay). It is not
assumption-free.

**Blind calibration in the literature** usually means calibration without a
reference converter, pilot tone or known input waveform. Most blind methods
exploit statistics or spectral structure of the natural input; they do not
deliberately inject a shared pulse train.

**Sequence-unaware shared-pulse calibration** sits between the two: excitation
is deliberate and shared, but its digital description is withheld.

**Novelty types used here:**

- **priority** — nobody has proposed this before;
- **combination** — the set of known elements is new, or only a specific
  intersection is new;
- **capability** — a new thing can be done (for example, cancelling dither
  without knowing its sequence);
- **characterisation** — a cost, limit or design rule is quantified for the
  first time;
- **algorithm** — a new estimator, not just a new composition of standard ones.

## 2. Prior art by building block

| Building block | Closest prior art | Consequence for novelty |
|---|---|---|
| Common random/global pulse injection | Ali (2013), Cao et al. (2024), Tao et al. (2024, 2026), Chung et al. (2026), Su et al. (2022), Tao et al. (2024 ISCAS), Zhang et al. (2024 CICC) | The injection idea, global sharing and pulse-edge timing are established. |
| Known calibration signal and known PN correlation | Cao et al. (2024), Tao et al. (2024, 2026), Liu et al. (2017), Xu et al. (2025), Baran (2022) | Sequence-aware or signal-aware calibration is mature; a synchronised digital copy is the usual interface. |
| Calibration without a per-sample reference | García et al. (2012), Elbornsson et al. (2005), Divi and Wornell (2009), Vogel (2006) | "Reference-free" alone is not a contribution. García changes the excitation between measurements. |
| Blind all-digital offset + gain + timing correction | Sun et al. (2023), Zhi et al. (2024), Zhang et al. (2026, SR-JET), Yu et al. (2026); Wang et al. (2026) adds polynomial nonlinearity | Broad "blind three-error calibration" is already occupied. |
| Delay from cross-spectral phase | Piersol (1981), Faerman et al. (2022), Holm and Ottesen (1986), Carter (1987), Weinstein and Weiss (1984) | The estimator itself is not novel. Conditional variance, bias and selection effects need their own analysis. |
| Offset from mean; gain from power ratio; FFT windowing/masking | Guo et al. (2014), Harris (1978), Smith (2007), standard DSP | Individual estimators are textbook; only the complete, restricted information regime can be positioned as new. |
| Dither removal | Tao et al. (2026) reports single-tap removal with a known sequence; generic ADC dither cancellation is long-standing | "First dither removal" is not defensible. Learning and removing pulses without a supplied sequence is a separate capability question. |

## 3. Closest-work comparison

All entries are from the source register (sources.md). New 2026 entries are
abstract-level checks; full-text reading is still required before detailed
method claims.

| Work | Excitation | What the digital side receives | Errors covered | Remaining difference from this work |
|---|---|---|---|---|
| Ali (2013) | Common random pulses | Injected values; output-to-dither correlation | Gain, timing, bandwidth | Correlator knows the dither values; no all-three-from-same-record claim. |
| Cao et al. (2024) | Shared PN-controlled ramp and pulse | Synchronised PN/ramp/pulse information | Offset, gain, skew | Sequence and stimulus are known; closest three-error converter. |
| Tao et al. (2024, 2026) | PRBS clock/global dither injection | PRBS; known sequence for single-tap removal | Skew; comparator offset separately | Known PRBS; timing only for inter-channel mismatch; removal uses known sequence. |
| Tao et al. (2024 ISCAS) | PRBS dither in a digital-mixing timing loop | PRBS | Timing skew | Known dither; timing only; behavioural 16-channel simulation. |
| Zhang et al. (2024 CICC) | Differ-based dither injection | Known injection; signal-independent timing loop | Timing skew | Known dither; timing only; 20-GS/s TI-SAR prototype. |
| Xu et al. (2025) | User-provided calibration signal | Known calibration signal in a calibration mode | Offset, gain, timing | Still supplies a calibration signal; no sequence-unaware shared pulse. |
| Chung et al. (2026) | DC-coupled current-mode global dither | Known global dither | Gain, offset | No timing; global dither for gain/offset is established. |
| García et al. (2012) | Wideband Gaussian noise, then band-pass noise | No sample-by-sample replica; controlled bandwidth only | Offset, gain, delay | Changes excitation between measurements; not one shared pulse train and same record. |
| Sun et al. (2023) | Natural input | Interleaved samples | Offset, gain, skew | No deliberate shared excitation; adaptive orthogonal correction coefficients. |
| Zhi et al. (2024) | Natural input | Output power in two bands | Offset, gain, skew | No injection; blind band-power search. |
| Zhang et al. (2026, SR-JET) | Natural input | Channel records; channel-wise statistical symmetry | Offset, gain, timing | Blind all-digital joint calibration without reference/pilot/known input waveform; no shared pulse injection reported. |
| Yu et al. (2026) | Natural input | Channel records; Hadamard-like orthogonal symbol modulation | Offset, gain, timing | Blind all-digital joint calibration; no shared pulse injection reported. |
| Wang et al. (2026) | Natural input | Channel records; spectral-aware polynomial model | Offset, gain, timing, nonlinearity | All-digital joint calibration; no shared pulse injection reported. |
| **This work** | **One shared band-limited pulse train** | **Two channel records, sample rate, nominal interleaving mode; no template, schedule or polarity** | **Relative offset, gain, effective delay** | **Candidate combination gap: no direct prior found in the checked register.** |

### What the comparison establishes

The table supports a **narrow combination claim**, not a priority claim. The
nearest known-sequence methods all correlate with a known sequence or use a
known calibration waveform. The nearest blind methods do not supply a shared
pulse train; their observables are natural-input statistics or aliasing
features. García's noise experiment is the closest precedent for using an
excitation whose sample-level waveform is not available to the estimator, but
it changes excitation across measurements and does not recover all three
relative estimates from one shared pulse record.

The table also exposes the main weakness: every individual ingredient is
already known. A reviewer can reasonably say "this is a known pulse dither plus
known spectral estimators under a new name." The novelty has to be argued at
the information-regime, capability or characterisation level, not at the level
of a new primitive.

## 4. Candidate novelty claims and verdicts

| ID | Candidate claim | Verdict | Basis |
|---|---|---|---|
| C1 | First random-pulse injection or pulse-edge timing calibration for TI-ADCs | **Reject** | Ali (2013), Cao et al. (2024), Tao et al. (2024). |
| C2 | First global-dither calibration | **Reject** | Cao et al. (2024), Tao et al. (2024, 2026), Chung et al. (2026). |
| C3 | First blind all-digital joint offset/gain/timing calibration | **Reject** | Sun et al. (2023), Zhi et al. (2024), SR-JET (2026), Yu et al. (2026); Wang et al. (2026) adds nonlinearity. |
| C4 | First "reference-free" TI-ADC calibration | **Reject** unless defined narrowly | Blind calibration is reference-free in the usual sense. Define the project's term precisely and never use it as the novelty by itself. |
| C5 | To our knowledge, the first study to use one shared pulse train, with template/schedule/polarity withheld, for all three relative errors from the same A/B record | **Conditional; no direct prior found** | No matching source in the 43-source register. This is a candidate combination/problem-level novelty, not a priority claim. |
| C6 | A new estimator algorithm | **Weak / reject** | Mean, power ratio and weighted cross-spectral phase slope are established components. The composition is the method, not a new primitive. |
| C7 | A quantitative accuracy–observation-time–injected-power trade-off and failure boundary for sequence-unaware operation | **Open; candidate characterisation contribution** | No direct prior found, but the theory and simulations do not yet exist. |
| C8 | Sequence-unaware learning and removal of repeated signed dither pulses on a separate frozen snapshot | **Conditional; strongest capability-level candidate** | No direct prior found in the checked sources; Tao et al. (2026) uses a known sequence. Current evidence is pulse-region energy only; whole-record validation is required. |
| C9 | Hardware implementation on AD9695/ZCU102 | **Engineering contribution, not novelty** | Substantial engineering, but one board corner and one output frame; it is not a novelty claim. |

### What remains defensible

**Problem / information regime.** The same pair of channel records supplies all
three relative estimates, with no auxiliary ADC and no digital copy of the
pulse template, event schedule or polarity sequence. A single pulse family
supplies the excitation. This is a particular information regime; the
comparison above supports the description of the implementation, not priority
or a performance advantage.

**Characterisation to test.** Quantify the errors, rejection probability and
observation time when the digital estimator gives up pulse information, and
identify the noise, bandwidth and mismatch region in which the restricted
estimator meets a declared target or fails. An adverse result would still
identify when synchronisation or a stronger input model is worth its cost.

**Capability to test.** After calibration, a separate snapshot can learn event
spacing, signs and opposite-group pulse profiles and suppress the dither
without a supplied sequence. This is conditional on a separable dominant tone
and stable sparse pulses; whole-record dynamic performance has not yet been
measured for this route.

## 5. The gap, stated precisely

The gap is not "blind three-error calibration", which exists, and not "pulse
dither", which exists. It is the **information budget** of a deliberate shared
excitation:

1. **One excitation for three errors.** A single shared band-limited pulse
   train is used for relative offset, gain and effective delay, without
   changing the stimulus between measurements.
2. **No digital pulse description.** The estimator receives only the two channel
   records, the channel sample rate and the nominal interleaving mode. It does
   not receive a template, event schedule, polarity sequence, tone frequency or
   reference converter.
3. **Finite-record cost.** The question is how much observation time and
   injected power are needed for a declared error and acceptance rate, and
   where finite-window leakage, tone masking, pulse spacing and mismatch make
   the regime fail.

The reviewed works establish every ingredient and several neighbouring
regimes. No direct study of this particular intersection was found. That makes
the gap **narrow but real enough to study**, provided the work is framed as a
characterisation rather than a new fundamental method.

## 6. Strongest capability-level candidate: sequence-unaware dither cancellation

The calibration-first framing has a structural weakness: "we withhold the
sequence" is an information constraint, not a capability. A reviewer can ask
why the generated sequence is not supplied to the digital side. The 2026 blind
joint-calibration works also occupy the "three-error without reference" space.

A stronger candidate is the output-side capability:

> Cancel a shared-pulse dither on a frozen post-calibration snapshot without a
> supplied pulse template, event schedule, polarity sequence or reference
> converter.

The current output stage learns tone frequency, event spacing, pulse shape and
every sign from the ADC samples. As a research claim this would be a capability
("we can remove the dither without ever being told the sequence") rather than
an information restriction, and it would address a different question from
blind calibration: blind methods estimate mismatch but do not remove an
injected dither; known-sequence dither cancellers (e.g. Tao et al., 2026)
assume access to the dither description. No direct prior was found for learning
and removing repeated signed pulses from a residual with no template, schedule
or polarity.

**Conditions and boundaries.** The supported class is a dominant single tone
plus sparse, equally spaced, stable-shape signed pulses. The output stage
rejects records that do not meet its validation gates and passes them through
with an explicit status. Any claim must carry those conditions.

**Status.** This is a candidate capability claim, not an established result.
Current evidence is a pulse-region energy reduction only: 48.62/49.52 dB on an
offline replay and 22.468/22.274 dB on one fresh board output frame. Whole-record
SNDR/SFDR/ENOB, tone amplitude/phase preservation, quiet-region behaviour and
pass-through rates have not yet been reported. The capability claim remains
conditional on that validation.

**One-sentence candidate claim.** "We show that a shared-pulse dither can be
cancelled without a supplied template, event schedule or polarity sequence by
learning event spacing, signs and channel-specific profiles from a frozen
snapshot and validating them across independent events."

## 7. Novelty strength summary

| Dimension | Assessment | Reason |
|---|---|---|
| Priority of a new mechanism | **Low** | Pulse/global dither, blind all-digital calibration and phase regression all exist. |
| Original information regime / combination | **Moderate** | No direct prior found for one shared pulse train with withheld template/schedule/polarity across all three relative estimates from the same A/B record. |
| Algorithmic method novelty | **Low** | Mean, power ratio, FFT and weighted phase slope are established; only the composition and gating are specific. |
| Quantitative characterisation potential | **Moderate–high** | No prior cost/boundary curve found; requires the proposed derivation and simulations. |
| Sequence-unaware dither cancellation | **Moderate–high potential; strongest capability-level candidate** | No direct prior found; a capability rather than an information constraint. Assumptions are restrictive and whole-record dynamic validation is missing. |
| System/hardware implementation | **Moderate engineering value, not novelty** | Two-channel 1.3-GS/s AD9695 platform; limited board statistics. |
| Priority confidence from current search | **Low–moderate** | 43 sources, several abstract-only; targeted not systematic; 2026 blind works were only found in a late follow-up. |

**Overall:** the work is a viable characterisation/engineering study, not a
priority claim. The calibration-only novelty is modest; the strongest
capability-level novelty candidate is sequence-unaware dither cancellation,
provided it is supported by whole-record dynamic validation. The calibration
information regime remains a narrower problem-level contribution.

## 8. Search limitations

- Search cut-off: 19 December 2026; 43 sources in the register (R01–R43).
- The follow-up pass found several 2025–2026 sources, including two relevant
  blind joint-calibration papers, after the first register was assembled. This
  shows the search is not saturated; treat "no direct prior found" as provisional.
- Sixteen of the 43 register entries are abstract-level checks. Full-text
  reading is needed, particularly for SR-JET, Yu et al. (2026), Wang et al.
  (2026), Tao et al. (2024 ISCAS), Xu et al. (2025) and Chung et al. (2026).
- No systematic patent or non-English database search has been performed.
- Absence of a matching source is not proof of absence; a "first" claim should
  not be made without a wider systematic search and a documented search protocol.
