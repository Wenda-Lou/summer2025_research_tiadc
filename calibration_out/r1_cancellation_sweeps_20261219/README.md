# R1 output cancellation sweeps

[One-page results](sweeps.pdf) · [Amplitude and noise](amplitude_noise.png) · [Input frequency](frequency.png) · [648 MHz comparison](edge_648.png)

At 199.375 MHz and a peak of 120 ADC codes, the algorithm cancelled dither in
98.8–99.6% of frames across six noise levels (500 fresh frames per level). Of 58 test tones at
that peak, 51 met the descriptive 95% cancellation target at both σ = 1 and
σ = 8 codes. At 250 and 575 MHz every frame passed through unchanged. The
frequency search accounts for much of this dependence.

Use 120 codes as a test point for this model. Smaller pulses also worked at
lower noise. This experiment does not establish an optimum for a calibration
loop, a DAC amplitude setting, a continuous usable band or board performance.

## Amplitude and noise

At each noise level the first 100-frame scan located the first peak with
at least 95 cancellations. The next run used independent seeds at that peak,
its neighbours and selected common peaks. The 95% threshold is a screening
choice. The per-cell Wilson intervals in the CSV quantify sampling uncertainty.

| Noise σ (codes) | First peak at ≥95/100 | Repeat at that peak | Repeat at 120 codes | Mean gain at 120 (dB) | Mean gap at 120 (dB) |
|---:|---:|---:|---:|---:|---:|
| 0.25 | 6 | 498/500 | 495/500 | 36.82 | −0.44 |
| 0.5 | 8 | 498/500 | 494/500 | 33.18 | −0.47 |
| 1 | 16 | 498/500 | 496/500 | 28.23 | −0.30 |
| 2 | 24 | 474/500 | 496/500 | 22.54 | −0.25 |
| 4 | 48 | 483/500 | 496/500 | 16.70 | −0.20 |
| 8 | 96 | 484/500 | 498/500 | 11.04 | −0.11 |

The σ = 2 result at 24 codes fell to 94.8% on repeat. At 32 codes it was
498/500. Among the common peaks 120 and 160, 120 used less injected power
and had equal or better observed acceptance at every noise level. At σ = 1,
16 codes produced 54.60 dB after cancellation, 120 produced 54.41 dB and 600
produced 53.71 dB. A larger improvement from a more contaminated input need
not give a better final output.

For 120 codes, the mean gap among accepted frames alone was −0.071 to
−0.066 dB across noise levels. The table includes every rejected frame.
Rejections at this setting were all `pulse-spacing`. Across the six
500-frame groups, the largest within-group 95th percentiles of absolute
amplitude and phase differences from the oracle were 0.0078% and 0.0048°
(rounded up). The corresponding maxima were 0.185% and 0.0872°.

## Input frequency and diagnostic

The main sweep used 0, 60 and 600 codes with σ = 1. At 60 codes, 52 of 58
test frequencies reached ≥95/100 cancellations. At 600 codes, 51 did.
A separate grid checked 120 codes at σ = 1 and 8 with 200 new frames per
cell. These are the seven points below 95% in that grid.

| MHz | Production, σ = 1 | Production, σ = 8 | Both directions, σ = 1 | Both directions, σ = 8 |
|---:|---:|---:|---:|---:|
| 2 | 25 | 25 | 25 | 25 |
| 80 | 187 | 189 | 198 | 200 |
| 199.31640625 | 99 | 99 | 197 | 200 |
| 250 | 0 | 0 | 198 | 200 |
| 575 | 0 | 0 | 197 | 199 |
| 646 | 58 | 59 | 197 | 200 |
| 648 | 0 | 0 | 0 | 0 |

The 1,020-sample lane gives a 512-point FFT for the initial frequency.
250 and 575 MHz correspond to bins 98 + 6/13 and 226 + 6/13. At both
frequencies even the no-dither control returned `tone-fit` for 100/100 frames.
At 60 codes the extra scan found zero cancellations at every tested fractional
bin position from 0.42 through 0.495 above bins 78, 98 and 226. Points at
0.50 had 49–54 successes per 100. These observations describe discrete samples.

[The production fit](../../calibration_loop_c/adc_calibration_loop_output.h#L71-L85)
tries the lower neighbour first and stops at the first reduction in squared
error. [The diagnostic](../../checks/cancellation_fit_probe.py) copies the C
source to an isolated host build, evaluates both directions from the same
centre and takes the lower error. It uses the same 23,200 inputs as the
120-code frequency sweep. Cancellations rose from 21,008 to 22,303. This
change alone left failures at 2 and 648 MHz.

### Upper edge follow-up, 20 December 2026

The [second comparison](candidate/edge_probe.csv) kept the two-direction fit
and extended the initial 512-point FFT search from bin 254 (644.922 MHz)
to bin 255 (647.461 MHz). The per-lane Nyquist frequency is 650 MHz. Only
the 800 paired frames at 646 and 648 MHz were replayed with this change.

At 648 MHz, cancellation rose from 0/400 to 398/400. The two remaining
frames failed the pulse-spacing check and passed through unchanged at σ = 1.
The mean gaps to the oracle, including rejections, were −0.35 dB at σ = 1
and −0.07 dB at σ = 8. At 646 MHz the count stayed at 397/400 and the
mean scores were unchanged. The 2 MHz case remains open. Both diagnostics
ran in isolated host builds and left production code and firmware unchanged.

## Measurement and limits

- The bridge calls `adc_cal_loop_cancel_dither` with lane samples, length and
  sample rate. The input is a synthetic matched pair with nominal half-period
  interleaving, 1.3 GS/s per lane, 2.6 GS/s combined, 1,020 samples per lane.
- One 800-code peak sine, raised-cosine signed pulses (2 samples rise, 2 flat,
  2 fall, 65 samples apart per lane), independent additive Gaussian noise
  before 14-bit rounding. Fractional grid origin, signs and tone phase vary
  by seed. Both ends include partial events. No rail was reached.
- A seed fixes the random draws across conditions within a grid. Grids use
  disjoint seed ranges. Counts are frame evaluations, with pairing across
  cells. They cannot be pooled as independent trials of one success rate.
- Fit one DC, cosine and sine to all 2,040 interleaved samples at the simulated
  frequency, used for scoring only. The score is 10 log10 of centred fitted
  tone energy over residual energy. Report arithmetic means of per-frame dB
  scores. Gain is after minus before. Gap is after minus the ideal oracle.
  The oracle subtracts the true sampled dither from the rounded mixture,
  retaining the mixture's quantization error. It knows the analog waveform.
- Rejected records contribute their unchanged scores. A cancellation means
  C status `cancelled`. This is distinct from a ground-truth sign decision.
  Amplitude and phase errors compare the fitted output to the oracle, with
  phase wrapped to ±180°. No formal board SNDR, SFDR or ENOB was measured.
- All 19,800 zero-injection evaluations passed through sample for sample.
  None of the 68,356 accepted frames reported a wrong period. Across all
  104,100 stock evaluations, none lost more than 0.1 dB against the input.
  These checks cover the specified signal class only. No board was used.

## Reproduction

Run from the repository root with Python, NumPy, Matplotlib, GCC on PATH
and the native `adc_signal_replay` target built. The commands write fresh
results and keep the original directory intact. Supply `--exe PATH` to each
sweep if the executable is outside `build/cloud-7cee66d7-native`.

```powershell
$out = 'calibration_out/r1_cancellation_sweeps_repeat'
python checks/cancellation_sweeps.py --out $out --trials 100 --seed 4825000
python checks/cancellation_sweeps.py --grid offset --out "$out/offset" --trials 100 --seed 5825000
python checks/cancellation_sweeps.py --grid validation --out "$out/validation" --trials 500 --seed 6825000
python checks/cancellation_sweeps.py --grid candidate --out "$out/candidate" --trials 200 --seed 7825000
python checks/cancellation_fit_probe.py "$out/candidate"
python checks/cancellation_fit_probe.py "$out/candidate" --edge
python checks/plot_cancellation_sweeps.py $out
```

| Production grid | Cells | Frames per cell | Results |
|---|---:|---:|---|
| Amplitude × noise and frequency (three shared anchors counted once) | 309 | 100 | [Summary](summary.csv) · [Trials](trials.csv.gz) |
| Fractional FFT bin | 315 | 100 | [Summary](offset/summary.csv) · [Trials](offset/trials.csv.gz) |
| Amplitude repeat | 37 | 500 | [Summary](validation/summary.csv) · [Trials](validation/trials.csv.gz) |
| 120-code frequency repeat | 116 | 200 | [Summary](candidate/summary.csv) · [Trials](candidate/trials.csv.gz) |

Each directory contains `run.json` with source hashes and parameters.
[Search-order comparison](candidate/fit_probe.csv) records the isolated
variant separately. The stock bridge was checked against the CSV executable
on 20 records per grid, including exact output arrays and decisions. All
summaries were checked against the trial records. An additional 48 frames
were checked with CSV replay and an independent least-squares calculation.
