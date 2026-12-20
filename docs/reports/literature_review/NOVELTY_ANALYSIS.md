# Novelty analysis: sequence-unaware dither cancellation for two-channel TI-ADCs

**Prepared:** 19 December 2026  
**Search cut-off:** 19 December 2026; 52-source register  
**Status:** Internal working draft — for group discussion; not for external distribution.  
**Companion files (same folder):** README.md · sources.md · related_work.tex · references.bib · TCAS_II_PLAN.md

## 0. Summary

- **Known-sequence dither cancellation is prior art.** Tao et al. (2026) report a
  single-tap dither-removal mechanism in a globally dithered TI-ADC. Bruhns and
  Pursel's patent removes a known PRBS dither with a linear filter that emulates
  the analog path; Shu and Song (2006) describe PN-dither correlation and digital
  subtraction in a pipeline ADC; Speir et al. (2017) subtract a dither whose
  analog amplitude is measured; Gupta and Singh (2024) subtract a known digital
  multi-tone reference in a TI-ADC.
- **Blind all-digital calibration is not the same problem.** Recent methods such
  as SR-JET (2026), Yu et al. (2026) and Wang et al. (2026) estimate and correct
  offset, gain and timing mismatch from natural inputs without a reference ADC,
  pilot tone or known input waveform. They do not inject or remove a dither.
- **The candidate gap is capability-level.** No direct prior was found for
  learning event spacing, per-event signs and channel-specific pulse profiles
  from a frozen residual and cancelling a shared-pulse dither without a supplied
  template, event schedule or polarity sequence.
- **The novelty is not priority in a primitive.** Template-free event/profile
  learning is adjacent to blind sparse deconvolution (Ekanadham et al., 2011;
  Labat and Idier, 2006; Chi, 2016) and to periodic artifact removal (PARRM:
  Dastin-van Rijn et al., 2021, which uses a known exact stimulation period to
  reconstruct and subtract a repeating artifact). The specific two-channel
  TI-ADC setting, the equal-spacing/binary-sign pulse model, the tone-present
  residual and the cross-event validation are the distinguishing parts.
- **Evidence status.** Current cancellation evidence is pulse-region energy
  reduction only: 48.62/49.52 dB on an offline replay and 22.468/22.274 dB on one
  fresh board output frame. Whole-record SNDR/SFDR/ENOB has not yet been
  measured. The capability claim remains conditional on that evidence.

## 1. What is assessed

The object is the two-stage two-channel TI-ADC system at implementation
`7cee66d7`.

1. **Calibration front end.** Two channels sample a shared input. A shared
   broadband pulse train supplies excitation. The feedback estimator estimates
   relative offset, gain and effective delay from the two channel records, the
   channel sample rate and the nominal interleaving mode. It receives no pulse
   template, event schedule, polarity sequence or tone frequency. This front
   end is the enabling stage; its novelty has been assessed separately.
2. **Output stage.** On a fresh snapshot with calibration coefficients frozen, a
   dominant tone plus the injected sparse pulse train is present. The output
   stage learns the tone, event spacing, support, per-event signs and
   channel-specific pulse profiles from the residual, validates profiles on
   independent events, and subtracts the learned profiles.

**Reference-free** here means that the feedback path receives no supplied
reference ADC, pulse template, event schedule, polarity sequence or tone
frequency. **Blind calibration** in the literature usually means calibration
without a reference converter, pilot tone or known input waveform.
**Sequence-unaware dither cancellation** is the output-side capability studied
here: the dither is deliberately injected and shared, but its digital
description is not supplied to the canceller.

**Novelty types used here:**

- **priority** — nobody has proposed this before;
- **combination** — known elements are combined into a new setting;
- **capability** — a new thing can be done (cancel dither without knowing its
  sequence);
- **characterisation** — a limit, error or condition is quantified;
- **algorithm** — a new estimator, not just a new composition.

## 2. Prior art by building block

| Building block | Closest prior art | Consequence for novelty |
|---|---|---|
| Dither injection and global-dither calibration | Ali (2013), Cao et al. (2024), Tao et al. (2024, 2026), Chung et al. (2026), Su et al. (2022), Tao et al. (2024 ISCAS), Zhang et al. (2024 CICC) | Dither injection and global-dither calibration are established. |
| Known-sequence dither cancellation / reference subtraction | Tao et al. (2026), Bruhns and Pursel (2006), Shu and Song (2006), Speir et al. (2017), Gupta and Singh (2024), US 2025/0219652 A1 | Dither removal with a known sequence, template or reference is established. |
| Analog-response calibration for dither removal | Bruhns and Pursel (2006), Speir et al. (2017) | Estimating the analog path or dither amplitude is prior art; the sequence is still known. |
| Blind all-digital multi-mismatch calibration | Sun et al. (2023), Zhi et al. (2024), Zhang et al. (2026), Yu et al. (2026), Wang et al. (2026) | Broad "blind calibration" is occupied, but these methods do not remove an injected dither. |
| Calibration with unknown or broadband excitation | García et al. (2012), Elbornsson et al. (2005), Divi and Wornell (2009), Vogel (2006) | Unknown/non-template excitation is precedent for calibration; not dither cancellation. |
| Blind sparse pulse/template learning and periodic artifact removal | Ekanadham et al. (2011), Labat and Idier (2006), Chi (2016), Dastin-van Rijn et al. (2021) | Adjacent methodology; PARRM uses a known exact period and a repeating artifact. Assumptions differ from the two-channel TI-ADC unknown-spacing signed-pulse setting. |
| Unknown-sequence dither cancellation | None found in the checked 52-source register | Candidate capability gap. |

## 3. Closest-work comparison

All entries are from the source register (sources.md). Patent entries and
several 2026 entries are indexed-excerpt or abstract checks; detailed method
claims require full-text reading.

| Work | What is known to the digital side | What is removed or corrected | Remaining difference from this work |
|---|---|---|---|
| [Tao et al., 2026](https://doi.org/10.1109/JSSC.2026.3677867) | Global PRBS sequence; related timing-skew calibration | Single-tap dither removal | Known sequence; removal mechanism; does not learn an unknown pulse schedule and signs. |
| [Bruhns and Pursel, 2006](https://patents.google.com/patent/US7015851B1/en) | Known single-bit PRBS; analog path estimated | Known dither removed by correlation and adaptive digital filter | Sequence known; analog response unknown/adaptive. |
| [Shu and Song, 2006](https://doi.org/10.1109/VLSIC.2006.1705388) | Known PN-dither sequence | PN-dither correlation and digital subtraction in a pipeline ADC | Known sequence; pipeline ADC; not TI-ADC or unknown-sequence. |
| [Speir et al., 2017](https://patents.google.com/patent/US9654133B2/en) | Known dither sequence/timing; analog dither measured | Dither subtraction after calibrating/measuring analog amplitude | Analog nonideality is addressed; sequence still known. |
| [Gupta and Singh, 2024](https://patents.google.com/patent/US20240137034A1/en) | Known digital multi-tone reference | TI-ADC skew correction and digital reference subtraction | Known reference; not unknown-sequence pulse cancellation. |
| [US 2025/0219652 A1](https://patents.google.com/patent/US20250219652A1/en) | Known dither signals | Dither-removal circuitry | Known dither; no sequence-unaware learning. |
| [Cao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454350), [Tao et al., 2024](https://doi.org/10.1109/ISSCC49657.2024.10454299) | Known PN/ramp/pulse | Mismatch calibration | Dither calibration context; not the removal capability. |
| [Sun et al., 2023](https://doi.org/10.3390/electronics12245042), [Zhi et al., 2024](https://doi.org/10.1049/ell2.70030), [Zhang et al., 2026](https://doi.org/10.1109/TCSII.2026.3734270), [Yu et al., 2026](https://doi.org/10.1109/TIM.2026.3754135), [Wang et al., 2026](https://doi.org/10.1109/TIM.2026.3652743) | Natural input and/or channel statistics | Blind multi-mismatch calibration | No injected dither; no cancellation. |
| [García et al., 2012](https://web-archives.iram.fr/TA/backend/signalprocessing/8Ghzspectro.pdf) | Noise with controlled bandwidth | Mean/variance and image-power calibration | Unknown excitation but no pulse-template/sign learning or dither removal. |
| [Ekanadham et al., 2011](https://proceedings.neurips.cc/paper_files/paper/2011/hash/e0ec453e28e061cc58ac43f91dc2f3f0-Abstract.html), [Labat and Idier, 2006](https://doi.org/10.1109/ICASSP.2006.1660729), [Chi, 2016](https://doi.org/10.1109/JSTSP.2016.2543462) | Data only | Blind sparse deconvolution / spike-train identification | Adjacent; not two-channel TI-ADC with a dominant tone, equal spacing, ±1 signs and cross-event validation. |
| [Dastin-van Rijn et al., 2021](https://doi.org/10.1016/j.crmeth.2021.100010) | Exact known stimulation period; repeating artifact | PARRM builds and subtracts a high-fidelity artifact template | Adjacent other-field precedent; known period and repeating waveform, not unknown-spacing signed pulses. |
| **This work** | **Two channel records; no template, event schedule or polarity** | **Learned signed-pulse cancellation in a frozen snapshot** | **Candidate capability: no direct prior found in the checked register.** |

### What the comparison establishes

The table supports a **narrow capability claim**, not a priority claim. Dither
removal is not new: it is well established when the dither description is
known, and even estimating an unknown analog response is prior art. The
unoccupied combination is: **learn the event schedule, signs and channel-specific
pulse profiles from the residual alone, validate them on independent events, and
cancel without any supplied dither description.**

The comparison also exposes the weakness. Every ingredient is known; removing
the known sequence could be viewed as an incremental simplification unless the
capability is validated at whole-record level and its boundary is characterised.
The novelty must be argued at the capability and characterisation level.

## 4. Candidate novelty claims and verdicts

| ID | Candidate claim | Verdict | Basis |
|---|---|---|---|
| C1 | First dither removal or dither subtraction in an ADC | **Reject** | Tao et al. (2026), Bruhns and Pursel (2006), Shu and Song (2006), Speir et al. (2017), Gupta and Singh (2024), US 2025/0219652 A1. |
| C2 | First dither cancellation with an unknown analog response or dither amplitude | **Reject** | Bruhns and Pursel (2006) use an adaptive digital filter emulating the analog path; Speir et al. (2017) measure/calibrate the analog dither before subtraction. |
| C3 | First dither cancellation with a known digital reference in a TI-ADC | **Reject** | Gupta and Singh (2024) add known digital multi-tone references and subtract them at the output; Tao et al. (2026) single-tap removal. |
| C4 | First blind all-digital multi-mismatch calibration | **Reject** | Sun et al. (2023), Zhi et al. (2024), Zhang et al. (2026), Yu et al. (2026), Wang et al. (2026). |
| C5 | To our knowledge, the first sequence-unaware cancellation of a shared-pulse dither by learning event spacing, signs and channel profiles from the residual | **Conditional; no direct prior found** | No matching source in the 52-source register. Candidate capability, not priority. |
| C6 | A new algorithm for joint event-grid, sign and profile learning from a residual | **Conditional** | Adjacent blind sparse deconvolution and periodic artifact removal (PARRM) are prior art; the specific two-channel equal-spacing ±1-sign + tone model and cross-event validation are the distinguishing parts. |
| C7 | A new identifiability/sign-decision/profile-error analysis for the canceller | **Open; candidate characterisation contribution** | No direct prior found; not yet derived or validated. |
| C8 | A measured whole-record SNDR/SFDR/ENOB benefit from sequence-unaware cancellation | **Not yet established** | Current evidence is pulse-region energy reduction only. |
| C9 | The sequence-unaware shared-pulse calibration front end | **Background / enabling stage; not this novelty claim** | Already covered by the calibration review; calibration and cancellation are separate problems. |
| C10 | Hardware implementation on AD9695/ZCU102 | **Engineering contribution, not novelty** | One board output frame; not a novelty claim. |

### What remains defensible

The output stage can learn a pulse train from data and subtract it without a
supplied sequence description. The strongest defensible claim is the
**capability and its conditions**, supported by whole-record measurements:

> We show that a shared-pulse dither can be cancelled without a supplied
> template, event schedule or polarity sequence by learning event spacing,
> signs and channel-specific profiles from a frozen snapshot and validating
> them across independent events.

**Conditions.** The supported signal class is a dominant single tone plus
sparse, equally spaced, stable-shape signed pulses with integer sample spacing
and at least six complete events. The strong pulse core must occupy at most one
third of the period; the learned support must leave a quiet region and cover at
most three quarters of the period. Records that fail validation pass through
with an explicit status rather than being altered.

## 5. The gap, stated precisely

The gap is not "dither removal", which exists, and not "blind calibration",
which occupies a different problem. It is the **information condition** of the
canceller:

1. **No dither description is supplied.** The canceller receives the corrected
   A/B records, not a template, event schedule, polarity sequence or copy of the
   DAC stimulus.
2. **The signal class is structured.** The residual contains a dominant tone
   plus a sparse, equally spaced train of signed pulses whose shape differs
   between channels and between odd and even events.
3. **Learning must be validated.** The canceller must identify event grid,
   signs and per-channel profiles, decide whether the learned model is
   trustworthy, and either subtract it or pass the record through.

The reviewed works establish every ingredient and several neighbouring regimes.
No direct study of this intersection was found. That makes the gap **narrow but
real enough to study**, provided the work is framed as a capability and
conditions claim rather than a new fundamental method.

## 6. Target claim and its conditions

The target contribution is **sequence-unaware dither cancellation**, not a
claim of priority over pulse injection, known-sequence cancellation, blind
calibration or sparse deconvolution.

**What would make it a capability claim:**

- the learned event grid, signs and profiles are validated on independent
  events rather than on the events used to fit them;
- records that fail are passed through with an explicit non-cancelled status;
- the cancellation improves **whole-record** SNDR/SFDR/ENOB on a frozen
  snapshot, with tone amplitude/phase and quiet-region error reported;
- a known-sequence cancellation oracle and a no-cancel control use the same
  frames;
- the failure boundary is reported as a function of event SNR, number of
  events, spacing/support, profile variation and tone separation.

**Current evidence.** The offline production-C replay reports 48.62/49.52 dB
pulse-region reduction; one fresh board output frame reports 22.468/22.274 dB.
No whole-record SNDR/SFDR/ENOB has been reported. The capability claim therefore
remains conditional until that measurement is available.

**What would weaken the claim.** If a known-template/known-sign oracle offers no
meaningful improvement over the learned pipeline, or if cancellation only
improves pulse-region residual without whole-record dynamic performance, the
contribution becomes narrower: a robust pulse-region canceller rather than a
sequence-unaware cancellation capability.

## 7. Novelty strength summary

| Dimension | Assessment | Reason |
|---|---|---|
| Priority of dither removal | **Low** | Known-sequence and known-reference removal is established in papers and patents. |
| Priority of blind multi-mismatch calibration | **Low** | 2023–2026 blind all-digital methods already cover it. |
| Original capability: sequence-unaware cancellation | **Moderate** | No direct prior found for learning spacing, signs and channel profiles from a residual with no supplied sequence. |
| Algorithmic method novelty | **Moderate–low** | Adjacent sparse deconvolution and periodic artifact removal exist; the contribution is the constrained two-channel TI-ADC model, sign/profile learning and validation. |
| Identifiability/error-analysis potential | **Moderate–high** | Sign-decision error, profile error versus events, and gate trade-offs are not addressed by the checked sources. |
| Measured whole-record evidence | **Not yet established** | Only pulse-region energy reduction exists; SNDR/SFDR/ENOB and tone preservation are missing. |
| Priority confidence from current search | **Low–moderate** | 52 sources, 20 abstract-level, targeted not systematic, patents and adjacent literature not exhaustively searched. |

**Overall:** with known-sequence cancellation and blind calibration occupying
the obvious claims, the defensible novelty is a **narrow, capability-level
contribution**: sequence-unaware dither cancellation with validated learned
profiles and measured whole-record performance. It is a claim to earn, not a
priority claim.

## 8. Search limitations

- Search cut-off: 19 December 2026; 52 sources in the register (R01–R52).
- The cancellation-focused follow-up found no direct prior for sequence-unaware
  cancellation, but added only eight sources. It was targeted, not a systematic
  review; patent, non-English and forward-citation searches are not exhaustive.
- Twenty of the 52 entries are abstract-level checks. Full-text reading is
  still required, particularly for Tao et al. (2026), Shu and Song (2006) and
  the patent entries.
- Some patents are cited from their public pages rather than from granted
  claim construction; their relevance is limited to what the cited passages
  describe.
- Absence of a matching source is not proof of absence; a "first" claim should
  not be made without a wider systematic search and a documented search protocol.
