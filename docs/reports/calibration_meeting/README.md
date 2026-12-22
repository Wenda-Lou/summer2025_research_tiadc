# TI-ADC whiteboard meeting · 20 December 2026

The question for discussion is how to reduce the number of captures to a
validated, frozen state while keeping all three accuracy limits unchanged.

| Use | Material |
|---|---|
| Draw the signal path and derive the estimators | [Whiteboard](01_Whiteboard.pdf) |
| Discuss why each parameter is set this way | [Settings](03_Parameters.pdf) |
| Compare timing batches and decide on a stopping experiment | [Simulations](02_Convergence.pdf) |
| Rehearse privately | [Chinese notes](../../../calibration_out/calibration_meeting_20261220/meeting_notes_zh.pdf) · [Offline calculator and notes](../../../calibration_out/calibration_meeting_20261220/meeting_notes_zh.html#control) |

## Where to look in the implementation

| Question | Source |
|---|---|
| Which route runs on the board? | [Board options](../../../firmware/thesis_v3_loop_appl/loop_waveform.h#L17) and [reference-free initialization](../../../calibration_loop_c/adc_calibration_loop.c#L1791) |
| Why 1,020 lane samples and a 512-point spectrum? | [DMA length](../../../firmware/thesis_v3_500mhz_appl/baxidma.h#L8), [transfer](../../../firmware/thesis_v3_loop_appl/butils_loop.c), [split into complete groups](../../../calibration_loop_c/adc_calibration_loop.c#L445), [FFT length](../../../calibration_loop_c/adc_calibration_loop_blind.h#L52) |
| How are the channels ordered? | [TI rotation and polarity check](../../../calibration_loop_c/adc_calibration_loop.c#L592) and [parallel route](../../../calibration_loop_c/adc_calibration_loop.c#L654) |
| Where do the gain, offset and phase equations come from? | [Window and bin selection](../../../calibration_loop_c/adc_calibration_loop_blind.h#L55) and [weighted slope and relative residuals](../../../calibration_loop_c/adc_calibration_loop_blind.h#L110) |
| Which defaults can the test override? | [Core defaults](../../../calibration_loop_c/adc_calibration_loop.c#L1364), [test settings](../../../firmware/thesis_v3_loop_appl/butils_loop_test.c#L140) and [host suite](../../../tools/board_loop/board_axis_test.py#L877) |
| Which coefficients change after acceptance? | [State equations](../../../calibration_loop_c/adc_calibration_loop.c#L1450), [dispatch](../../../calibration_loop_c/adc_calibration_loop.c#L1987) and [timing batch](../../../calibration_loop_c/adc_calibration_loop.c#L1636) |
| When are the coefficients frozen? | [Training tail and reset on code change](../../../firmware/thesis_v3_loop_appl/butils_loop_test.c#L287) and [host grading](../../../tools/board_loop/board_axis_test.py#L137) |
| What has run on hardware? | [One TI joint point](../../AGENTS_HISTORY.md#L39) and [bench pulse settings](../../../waveforms/dither_only/w06adc_e04_t04_amp32767_dither_only_p130.json) |

## What each number measures

The default [joint regression](../../../calibration_sim/sim_loop_tests.c#L1022)
at revision `9ff901a9` reports worst zero-based indices of 119, 116 and 204.
The first nine runs therefore needed at most 120, 117 and 205 frames for
offset, gain and skew respectively. The expanded study adds four more seeds
per corner. Its corresponding maxima are 137, 123 and 205 for batch 20.
This crossing time is available only after observing the training trace.

### Parallel captures

[All 270 runs](../../../calibration_out/calibration_meeting_20261220/batch_study.csv)
use the original joint model. The eight sign and gain corners plus a centre
have offset B minus A of ±32 codes, B gain of 1.59/2.04 or 1.59/1.36, and
skew of ±187.3 ps. The centre has zero mismatch. Seeds are 7000 + corner +
9 × repeat, with five repeats. Stimulus is a −6 dBFS tone with 2,400 DAC-code
pulses, 130 DAC samples apart, and one ADC code RMS of white noise. The test
uses a deterministic polarity pattern. The code step is uniform at 19.1 ps.
A 4,096-byte model capture can give either 512 or 1,024 FFT points. The
board's 4,095-byte path always gives 512 under the current split rule.

| Batch | TRAIN | Latest move | Latest stable frame | Minimum frames averaged | Joint checks | HOLD bounds |
|---:|---:|---:|---:|---:|---:|---:|
| 20 | 600 | 200 | 205 | 100 | 45/45 | 45/45 |
| 10 | 600 | 100 | 107 | 100 | 45/45 | 45/45 |
| 5 | 600 | 50 | 60 | 100 | 45/45 | 45/45 |
| 20 | 320 | 200 | 205 | 100 | 45/45 | 45/45 |
| 20 | 240 | 200 | 205 | 40 | 5/45 | 45/45 |
| 10 | 240 | 100 | 107 | 100 | 45/45 | 45/45 |

The three limits are 0.5 code, 1,000 ppm and 10 ps. The native joint
checks include true residuals, new HOLD means, freeze length, yield,
unchanged state, actuator safety and a settling deadline before the
100-frame tail. The last column independently applies only the numerical
host rule |mean| + 1.96 SE to the 100 simulated HOLD estimates, without
the board protocol checks. All captures were accepted. The 40 failures
in the 20/240 group missed the settling deadline. Their HOLD bounds passed.
A shorter training budget changes which draws enter HOLD. The pairing
preserves the trajectory prefix across budgets and the input stream at
fixed budget. Runs across settings share seeds.

### Interleaved captures

[All 90 runs](../../../calibration_out/calibration_meeting_20261220/ti_study.csv)
use the [native TI fixture](../../../calibration_sim/sim_loop_tests.c#L1425),
with five seeds 187–191 and both skew directions. The B polarity changes
with direction. This setup uses an intentional half-sample delay, ±78 ps
additional skew, B gain 1.12, A/B offsets 14/24 codes, 0.5-code noise and
dither only. Pulses use 8/6/8 DAC samples, 10,000 DAC codes peak and 260 DAC
samples per event. It is a different experiment from both the p130 bench
vector and the parallel matrix.

Each batch size (20, 10, 5) has three paired arms. The original 180-frame
endpoint freezes the last update. The other arms use 180 or 120 attempts and
apply the shared joint regression's input-domain means over the last 90 or
60 attempts, resetting on a code move. All training captures were accepted.
Both variants keep the original TI checks through 40 fresh HOLD frames,
including rotation, true residual skew and mean errors. There is no claim
of independent three-axis accuracy. For each batch, seeds 189 and 190
in both directions exceeded the offset tolerance at the raw endpoint.
Max absolute offset mean fell from 1.030 to 0.151 code with the 180-frame
tail. With 120 attempts the tail keeps 40 frames at batch 20 and 60 frames
at batches 10 and 5. All 10 cases per setting passed with averaging.

## Decision for the next study

Compare fixed 5, 10 and 20 against a rule that collects a short batch when
the direction is clear and extends it near the deadband. Keep one code
per physical write and preserve the direction guard. Use separate tuning
and evaluation seeds, add low excitation, thermal drift, rejected frames
and a nonuniform delay map. Check whether an adaptive rule still beats the
best fixed setting. Select any stopping rule on training data alone, then
use a fresh, fixed HOLD once. Report failed runs, median and 95th percentile
attempts, accepted updates, writes and elapsed time through validation.

## Reproduction

Run the following in the repository root with Python, GCC and Matplotlib.
The probe builds a temporary copy of the two test functions against the
unchanged controller. It writes fresh CSVs under `build/cal_meeting`.
The figure script uses the saved CSVs linked above and checks the reported
counts before producing the three English sheets.

```powershell
python checks/calibration_meeting_probe.py
python checks/plot_calibration_meeting.py
```

For the unmodified checks run `adc_cal_sim --run-joint` and
`adc_cal_sim --run-loop-tests` in separate output directories. Both passed
on this machine with 6,445 and 10,213 assertions respectively. No firmware
or board settings were changed. The simulation does not time JESD recovery,
DMA, SPI or processor execution on the target.
