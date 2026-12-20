# AGENTS history (archived 2026-11-24)

Full pre-compaction AGENTS.md, kept verbatim: dated status notes, bench
measurements and the long architecture rationale. The current, short agent
guide is the root AGENTS.md. Add new dated notes here, not there.

2026-12-19 R1 output-only simulation. See
`calibration_out/r1_cancellation_sweeps_20261219/README.md` for 104,100
production evaluations and the separate frequency-search diagnostic.
At 199.375 MHz, 120 ADC codes gave 98.8–99.6% cancellation on the
500-frame repeats per noise level. The production fit rejected every
250 and 575 MHz frame in the 120-code sweep. Evaluating both frequency
neighbours helped in a host-only copy. No firmware, bench or HOLD changes.

2026-12-02 stale TI firmware on follow-up runs 141427 and 141658. Both console
logs and a fresh COM5 status check lack `ti_output_cancel=1`; both logs show
the old hard-coded `reason=ti-dither-only`. The latest same-frame replay
detects 199.375 MHz and passes cancellation at 22.556/22.456 dB. The TI suite
now offers `--require-ti-cancel`: it checks capability before hardware setup
and grades the validated downloaded TI output separately from the HOLD result.
The workspace ELF with the capability marker has a named
`thesis_v3_loop_appl_ti_cancel.elf` copy for explicit Vitis selection.
On-board confirmation with that image is pending.

2026-12-02 TI tone + dither output. The initial TI implementation bypassed
output cancellation. Board snapshots 140509 and 140727 from
`axis_suite_20261202_*` reported `ti-dither-only` even with a visible tone.
Production-C replay on the latter returned `cancelled/validated` at
26.75/27.09 dB A/B pulse-region attenuation. Its estimated main-tone amplitude
changed by less than 0.02% on either channel. Replay of dither-only snapshot
135654 passed through as `no-tone`.
TI now calls the same canceller on the separate frozen output frame. It fits
each lane's tone phase and pulse shape independently and preserves the TI
time indices. Calibration feedback and HOLD remain dither-only. Board test
status reports `ti_output_cancel=1` in the new ELF. The revised output path
still needs a fresh board confirmation.

2026-12-02 first hardware TI joint point. After the host interruption,
Ctrl+C had left the board training, and the next
host run consumed the prior baseline's END as its own reply. The TI suite
now drains previous output until the read-only help response starts, then
reads status before setup. Regression covers stale rows and END markers.
The board reported verified TI mode, phase_fault=0 and a valid code-9
baseline. Run `axis_suite_20261202_ti_joint_resume` reused it. Injected
offset +16 on B, IFC B=14, and fine code 11 (+2). PRE means
+16.988 codes / -12.544% / +22.631 ps residual. TRAIN 600/600 returned to
code 9. Frozen HOLD 400/400 means +0.12786 codes / +263.07 ppm / +6.5791 ps.
All passed at score bounds 0.2008 code / 619.93 ppm / 7.039 ps, respectively.
The final restore succeeded and the separate snapshot is tagged interleaved.
Observed on one dither-only corner with the board estimator; no independent
timing metrology, full-band verification or repeatability test.

2026-12-02 hardware TI test path, offline validation. Use
`adc -cal loop test ti on` after normal skew bring-up. The transaction checks
divide-by-1 and manual phase, measures the fixed-clock delay before and after
setting only B's 0x0109 half-cycle bit, verifies readback, resets JESD and
requires fresh frames. A failed post-write check latches a fault. Both
measurements require 12/16 usable dither frames, SD below 0.05 samples and
the change within 0.15 samples of the intended half sample. This is coarse
mode admission, not precision. TI de-framing ranks splits by broadband phase
fit around B's intended half-step. The feedback estimator reports residual
delay after subtracting half a sample, and the existing joint TRAIN/HOLD
controller and fine skew transaction operate on that residual. Use
`suite --joint --require-ti` for separate joint injection and independent
HOLD results. The first experiment requires input dither below the individual
ADC Nyquist frequency; full-band folded spectra are outside this model.
The corrected output snapshot retains the interleaved dither samples for
validation and tags its A/B ordering. The TI path has no tone fit.
Two dither-only simulated joint cases with randomized DMA rotations and
opposite residual skew signs gave HOLD means of -0.266/-0.267 code,
36/25 ppm and +1.22/+4.40 ps. Firmware built, full simulator, golden replay
and host tests passed. Hardware phase action and precision still need bench
verification. Procedure: `firmware/thesis_v3_loop_appl/README.md`.

2026-11-25 dither-power ladder, start. The bench vector is
`dither_only/*_amp32767_dither_only_p130.txt` (65-sample spacing, 128 events),
not 260-spacing wave 3; `waveforms/dither_power/*_p130.txt` scale it exactly
(32767..1024, -6 dB steps). An earlier 260-spacing ladder was replaced after
one baseline at it (axis_suite_20261125_161338/161858) rejected 600/600
`phase-spread`. One DMA capture timeout (RECOVERY_REQUIRED at warmup, 162654)
required an ELF reload. Two baselines right after that reload failed:
163018 (HOLD gain SD x4 vs full scale, 21 % phase-spread, freeze 27 samples,
yield 79/100, gain -3677 ppm) and 163426 (SD x2, offset -0.581 code, gain
-2889 ppm). In both, TRAIN tail residuals were ~0 and HOLD walked away
monotonically (163426 offset -0.01 -> -0.39 -> -0.77, gain +109 -> -2675 ->
-3103 ppm); TRAIN-tail correction drift was 2-3x the successful 160344
(gain -841/-1028 vs -368 ppm per 100 frames). Reading: post-reload drift
(warm-up suspected, unconfirmed) plus lower dither SNR; neither is a clean
ladder point. Interleave a full-scale control between levels.
Sim: `adc_cal_sim --joint-dither LSB --joint-noise N` (ungraded) and
`checks/dither_power_sim.py`; joint test now uses 130-DAC spacing. Model
prediction: all 9 corners pass to ~300 ADC codes peak (300x noise), gain fails
first; the model has no phase-spread rejection or drift.

2026-11-25 first joint bench runs (one repeat each, baseline code 12, IFC 12).
axis_suite_20261125_151104: offset B +32, IFC 0, park 32. PRE +32.09 code,
-21.0 %, +302 ps (~15 ps/code). TRAIN 600: offset/gain inside ~40 frames, skew
walked 32 -> 12 in ~420 frames. HOLD 100: offset -0.093 code PASS, skew -2.2 ps
PASS, gain -895 ppm FAIL only on |mean|+1.96 SE (SD 4713 ppm; baseline HOLD
itself -662 ppm). axis_suite_20261125_153512: offset B +16, IFC 14, no skew,
HOLD 400: PRE +17.37 code / -12.45 %; HOLD offset +0.283, gain +147 ppm, skew
-1.3 ps, all PASS. Offset HOLD windows drift -0.64..+0.75 code while TRAIN tail
is within +/-0.1 (the known frozen offset bias). Dither output cancelled in both.
Viewer: joint suites now render one `joint` dataset (before -> after per axis,
plain-language phase/verdict text) instead of three per-axis sweeps.
`adc_cal_sim --run-joint` + `checks/plot_joint_sim.py` plot the sim trace.

2026-11-24 joint three-axis run, offline only (no hardware exercised).
Firmware `adc -cal loop test run all PRE TRAIN HOLD` (status `joint_run=1`):
isolation accepts offset, IFC and park together on one channel; TRAIN updates
all axes and freezes both training means as the baseline does; HOLD, output
snapshot and single-axis isolation are unchanged. Host `board_axis_test.py
suite --joint` runs the Cartesian product of the point lists (default corners
offset -32,32 x IFC 10,0 x absolute code 0,32) and grades each axis on the same
HOLD at the suite tolerances; PASS needs all three. Spies in
`sim_board_axis_tests.c`; host tests in `test_board_axis_suite.py`.
Physics check `test_joint_three_axis` (sim_loop_tests.c): tone -6 dBFS + dither
2400, reference-free, batch 20, deadband 10 ps, uniform 19.1 ps/code, TRAIN 600,
HOLD 100, offset +/-32, gain_b 0.779/1.169, skew +/-187.3 ps, eight corners plus
centre. All nine pass HOLD and truth: offset <= 0.03 code, gain <= 300 ppm,
skew 3.7 ps (quantisation). Truth 20-frame-mean convergence: offset/gain
<= 119 frames, skew 204 (ten single-code moves); skew is the bottleneck. Raw
LMS endpoint gain wanders up to ~1300 ppm; the training-mean freeze removes it.
Sim uses uniform ps/code; the bench is non-uniform. Do not claim bench joint
convergence until `--joint` has run on the board.

# AGENTS.md

2026-11-19 fresh board confirmation: dither_cancel_verify_v2_20261119_124959
completed 600/600 frames with code 13, no rejects or skew abort. Separate
frozen output reports output_revision=2, status=cancelled, reason=validated,
period=65, events=15, core=4, support=31, validation A/B=22.468/22.274 dB.
Signal JSON confirms dither_cancelled=true and source=frozen_board_signal_snapshot.
This validates output cancellation on this fresh board frame, not independent
tone metrology or three-axis precision: the 600-frame run has active feedback
and no independent HOLD. An earlier run dither_cancel_verify_v2 correctly
reported no-tone/tone-dominance; preserve that failed-admission record too.

2026-11-19 output revision 2 supersedes the initial half-period support fix.
The fresh dither_cancel_verify snapshot had a 4-sample strong core and 33-sample
ringing region at period 65, so the integer half-period cap still rejected it.
Now core sparsity (<= period/3) and learned ringing support (<= 3*period/4) are
separate gates, retaining a quarter-period of quiet data and all independent-
event checks. Both 30- and 33-sample recorded cases are regression fixtures;
the fresh case passes offline replay at 25.86/26.51 dB reduction. Board status,
output and signal headers report output_revision=2 and output reason/core/
support diagnostics. New firmware built; loading/rerunning is still required
for on-board validation. Original non-cancelled captures remain unchanged.

2026-11-19 direction-guard follow-up: a baseline run stopped at code 20 when
two batch means changed 67.113 -> 67.223 ps after a negative step. Their SEs
were 2.493 and 1.963 ps, so the +0.110 ps change did not identify direction.
The C guard now also requires the opposite-signed change to exceed three times
the combined batch SE before latching. The existing expected-step discrepancy
test and unconditional failed-ACK stop remain; unavailable SE retains the old
fail-closed rule. Tests retain the one-move stop on a clearly reversed bench.
The board test fault still requires a real firmware restart/bring-up to clear;
no host retry or automatic recovery writes are introduced. Updated ELF built,
3400 native checks passed; no new bench validation of this guard yet.

2026-11-19 output follow-up: support learned pulse/ringing regions up to half
the inferred spacing (previously one third), while retaining opposite-event
validation, the quiet-region check, and all calibration/HOLD isolation. The
five saved final-skew snapshots now pass offline production-C replay with
23.1--26.9 dB pulse-region energy reduction. This is archived-frame replay,
not new on-board validation. `calibration_sim/fixtures/output_wide_impulse.csv`
is the regression fixture; `adc_signal_replay INPUT.csv OUTPUT.csv RATE_HZ`
exports separate CSV/JSON with source=offline_production_c_replay. No reference,
tone or waveform parameters enter calibration feedback. Original captures and
HOLD scores remain unchanged; unsupported data still pass through explicitly.

2026-11-18 skew-sweep follow-up: manual `loop test quality PHASE_MRAD` and suite
`--acquire-phase-mrad` permit an explicit 150--750 mrad spectral phase RMS gate
for PRE/TRAIN only. Default is 150; baseline, HOLD and output stay at 150.
De-framing margin, excitation gates, ACK/direction checks and HOLD precision
remain unchanged. Final bench run axis_suite_20261118_180755 passed all five
skew points 16,20,24,28,32 at strict independent HOLD, each reaching code 12.
This is one repeat per point, without independent timing metrology or output
cancellation confirmation. Across separate runs offset passed 47/65 and gain
0/7 at their unchanged statistical limits. Do not claim full three-axis precision
or joint convergence. Batch=20 means
at most 15 single-code moves in 300 attempts; use TRAIN=600 for code 32 toward
the observed baseline code 12. See docs/bench/COMBINER_REJECTION_DIAGNOSIS.md.

Latest user workflow request (2026-11-18): automate all three mismatch tests.
`tools/board_loop/board_axis_test.py suite --uart COM5 --execute` now builds one
valid baseline, then restores/injects/runs offset, gain and skew independently,
downloads each advertised frozen output, and restores at normal completion.
The default is plan-only; `--reuse-baseline` validates the existing baseline
without rewriting config. Latest corrected scan defaults: B offset +32 down to
-32 by one code; all IFC full-scale settings 1.36 to 2.04 Vpp in code order
10,11,12,13,14,15,0; latest skew correction is absolute hardware codes 0 through
32, step one (33 points), not baseline offsets. One round has 105 points and
no unreachable defaults. Metadata records absolute target and baseline-relative
offset separately. `--skew-mode relative` explicitly enables relative custom
points, with unreachable targets recorded as SKIP and never clamped. The suite gain acquisition gate
defaults to 600000 ppm to cover the IFC span; HOLD precision is unchanged.
One repeat, PRE/TRAIN/HOLD 40/300/100. Completed acquisition-quality rejection
and ordinary HOLD failure are recorded as FAIL and the next point continues;
hardware/communication faults stop without automatic recovery writes.
No hardware was exercised for this host automation change. Procedure/options:
`docs/bench/RF_COMBINER_MANUAL_TEST.md`; tests `test_board_axis_suite.py`.

Latest output requirement (2026-11-17): after calibration, cancel the injected
dither from the corrected signal while preserving the main tone. This stage
must also be reference-free: learn pulse spacing, shape and signs from ADC
samples. `adc_calibration_loop_output.h` is OUTPUT ONLY; its automatic robust
tone fit must never enter calibration feedback. The board takes a new frozen-
coefficient frame after a completed closed run, stores output_a/b, and reports
LOOP-OUTPUT. Manual single-axis `loop test run AXIS PRE TRAIN HOLD` also takes
this separate snapshot AFTER independent HOLD, with the same frozen state and
manual injection. It never changes HOLD scores/budgets or tunes on HOLD data.
`adc -cal loop output` reads that snapshot without capture/writes;
`tools/board_loop/board_signal_output.py` saves CSV/JSON and opens a self-contained
HTML waveform page in the existing loop viewer (`--no-viewer` skips the page).
`board_loop_log.py` also downloads advertised snapshots read-only, adding
`<stem>_signal.csv/json` to the calibration viewer; `--no-signal` skips it.
The viewer plots A/B time traces, A-B and spectra, and only labels cancellation
successful when the same-stem JSON explicitly confirms it. Require identifiable
single-tone + sparse periodic impulses and independent-event validation, or
pass corrected data through with an explicit non-cancelled status. Ordinary
UDP still sends raw DMA bytes. This output stage has offline validation only.

Guidance for AI coding agents working in this repository. Read this before
touching anything.

Latest user requirement (2026-10-28): board calibration must use dither only,
with NO supplied reference, waveform parameters, template or polarity sequence.
The board now enables `reference_free` in `calibration_loop_c`; details and scope
are at the top of `calibration_loop/CALIBRATION_LIMIT_HANDOFF.md`. `wave` is a
legacy no-op. Older template/tone defaults in this document are historical and
must not be restored to the board. The new relative A/B spectral estimator has
offline validation only; do not claim the older bench results validate it.

## Project Overview

This is a research repository (University of Toronto, summer 2025) for the
**Time-Interleaved (TI) ADC calibration project**. The goal is a hardware
calibration algorithm that corrects timing, gain, offset, and bandwidth
mismatches in high-speed TI ADCs, using a reference **dither signal** injected
into each channel plus a negative-feedback loop.

The target bench is:

- **ZCU102** (Zynq UltraScale+ MPSoC, ARM Cortex-A53 PS + PL fabric)
- **AD9695** dual ADC (JESD204B interface)
- **AD9164** DAC driven by a DPG pattern generator (provides the reference tone
  plus impulse dither)

The repository mixes four kinds of code that support that bench:

1. **Firmware** (`firmware/thesis_v3_500mhz_appl/`) — bare-metal C on the
   Zynq PS, built with Vitis. Runs the five-stage calibration pipeline, UART
   command console, lwIP UDP data offload, AXI DMA capture, SPI register
   control of the AD9695.
2. **Desktop C simulator/test harness** (`calibration_sim/`) — compiles the
   production firmware estimator modules on a host PC (Linux/WSL) with CMake
   and runs unit tests, scenarios, pipeline integration tests, and stress
   seeds. **This is the primary test suite.**
3. **Python calibration loop** (`calibration_loop/`) — a self-contained
   impulse-dither closed-loop calibration package that drives the bench over
   UART/UDP from a host PC (generate DPG vectors, simulate, probe, close the
   loop). Runs against the existing firmware unchanged.
4. **RTL** (`rtl/axi_lite_wrapper/`, `rtl/axi_full_wrapper/`) — Verilog
   modules with SystemVerilog testbenches (Vivado xsim).

## Repository Layout

| Path | Contents |
|---|---|
| `firmware/thesis_v3_500mhz_appl/` | Main Vitis firmware application (production C code). See module list below. |
| `firmware/final_ver_1/` | Vitis platform project (FSBL, hw handoff). |
| `firmware/final_ver_1.0.xsa` | Exported hardware specification for Vitis. |
| `calibration_sim/` | Host C simulator + test harness (CMake). Reuses production firmware sources. |
| `calibration_loop/` | Python impulse-dither calibration package (`python -m calibration_loop.run_calibration`). `fix_skew_export.py` repairs pre-2026-08-16 skew CSV labels from recorded board data (does not invent truncated frames). |
| `calibration_loop_c/` | C port of `calibration_loop` (tone route: de-framing, estimator, block LMS, batch skew decision), BSP-free; compiled into `calibration_sim` and `firmware/thesis_v3_loop_appl`; tested by `calibration_sim --run-loop-tests` and against the Python loop with `export_golden.py` + `--loop-golden`. See its README. |
| `firmware/thesis_v3_loop_appl/` | Vitis 2025.2 app: the original firmware (most sources referenced from `thesis_v3_500mhz_appl/`) plus `adc -cal loop`, which runs `calibration_loop_c` on the A53. Local files: modified `butils.c`, `butils_loop.c` (board adapter, `#include`d), `loop_waveform.h` (table of known DPG vectors, selected at run time with `adc -cal loop wave K`: 0 = 199.375 MHz, 1 = 399.375 MHz). Bench-validated 2026-10-14: closed loop converged at both tones, all transactions `OK` (see the on-board loop note under Architecture Notes). Overview, code map, logged runs and the 2026-10-14 reference results: its `README.md`. Design, build traps and bench procedure: last section of `calibration_sim/README.md`. |
| `calibration_out/` | Run outputs only (CSV, JSON, logs, plots), one folder per run or experiment: `closed_loop/` (host and board closed-loop runs, with the run1/run2 console logs), `professor_update/` (figures), `axis_*`/`gain_skew_*` (single-axis sweeps, each with its runner log), `dither_*`/`frames_*`/`pulse_sweep/`/`amplitude_sweep/` (excitation studies and archived frames), `combiner_*` (2026-11-04 RF-combiner tone-tolerance runs), `lockup_fix_backup/` (frozen-frame regression data), `misc/` (old default-name outputs of `calibration_loop`). `_direction_check/` and `_qualified_test/` are ignored scratch output of the checks. |
| `checks/` | Offline proofs and session-figure scripts, run from the repo root (`python checks/_gain_loop_test.py`); they find the repo as their parent's parent and read data from `calibration_out/`. Moved from `calibration_out/` on 2026-11-05; `loop_direction_check.py` and `test_dither_only.py` (offline proofs, no bench access) moved here from `tools/` the same day. |
| `tools/` | Bench/host scripts, grouped by what they work on (index: `tools/README.md`): `board_loop/` runs and exports the on-board loop (`board_loop_log.py`, `board_axis_test.py`, the result/plot/viewer exporters and their tests), `skew/` drives the actuator through the sanctioned transaction, `dither/` studies the excitation, `frames/` diagnoses DMA frames and de-framing, `console/` finds and talks to the board console. Run from the repo root (`python tools/board_loop/board_loop_log.py ...`), with `PYTHONPATH=.` for scripts that do not set up their own `REPO` path; scripts that do find the repo three levels up. `prepare_capture_truth_check.py` and `live_before_after.py` grade de-framing/channel ordering against `BenchModel` truth or live bytes; `half_group_lag_impact.py`, `deframe_rotation_table.py`, `compare_reconstruction.py` quantify extraction errors. `skew_step_characterize.py` measures the actuator's step response, `skew_close_loop.py` converges it with the batch decision, `skew_park.py` returns it to a chosen control code through the ACK-checked firmware transaction, and `loop_direction_check.py` proves the loop's direction guard offline against `BenchModel` for the tone route **and both dither routes**; `timing_route_check.py` compares the two tone-free timing routes against known actuator codes for whichever waveform is loaded (the loop's route choice is made from its output, not assumed). `dither_vs_tone_gain.py` compares the dither and tone routes to the gain mismatch on the same frames (and `--save-frames` archives the captures so a state can be re-analysed without bench time); `dither_raw_evidence.py` reads gain, offset and timing straight off the folded impulse replicas of tone-free captures — folding must be polarity-corrected (the balanced ± train cancels a sign-blind fold) and timing comes from the slope projection, readable as a difference between fixed states, not per frame. `dither_ladder.py` turns a ladder of captured states (16000 → 24000 → 30000 LSB) into the amplitude-linearity answer and a figure, and `dac_vs_adc_plot.py` overlays one capture on the DAC vector it came from. `board_loop_log.py` runs one `adc -cal loop ...` command on `thesis_v3_loop_appl` (optionally `--wave K` first), echoes the console and saves it as a log, stopping at `LOOP-STATUS` or on a `Command Error`. Each run is saved in its own folder (`--out calibration_out/x.log` → `calibration_out/x/x.log`, `.csv`, `.json`, `.png`, `.svg`, `.html`; a reused name becomes `x_<timestamp>/`; `--flat` restores the old side-by-side layout). `--park-after CODE` sends `adc -cal loop test park CODE` after a calibration run that ended cleanly (never after a timeout, error or `RECOVERY_REQUIRED`) and trusts it only if every `LOOP-SKEW-TXN` is `result=OK` and the last `code_after` is CODE; a failed park exits 1 but keeps the run's export. `--waveform-frames N` (default 2, 0 disables) captures raw ADC frames over the console/UDP path (`dma -d`, `dma -w`, `udp`; read-only) after a clean run and before the park, and again after a successful park; `final_waveform.py` de-frames them with `calibration_loop.estimator.deframe` (B negated when corr < 0, as the board does), applies the run's final correction on the PC and writes `<stem>_waveform.csv`/`.png`, which the viewer shows as a final-waveform section (A/B corrected, A-B before/after, RMS). Needs the NIC at 192.168.1.100; missing frames do not fail the run. After an export it also writes `<stem>.html` beside the CSV and opens it (`--no-viewer` skips): `loop_viewer_export.py` copies `loop_viewer.html` (offline, drag-and-drop viewer for run CSVs, verbose `LOOP it=` logs and `axis_*`/`gain_skew_*` sweep folders) with that data embedded; run it by hand on any CSV or sweep folder. |
| `rtl/axi_lite_wrapper/`, `rtl/axi_full_wrapper/` | AXI Lite / AXI Full master wrapper Verilog with SystemVerilog testbenches (Vivado xsim); `axi_lite_wrapper/ip_repo/` is the packaged Vivado IP. |
| `docs/` | Project documents. `bench/CALIBRATION_STARTUP.md`: bench start-up checklist for the on-board loop (RF combiner setup). `bench/BENCH_SESSION_DITHER_ONLY.md`: dither-only bench session record (§7 closed loop, §F full-scale ladder). `reports/`: professor updates and meeting notes. `TIADC_definitions.md`: glossary (Chinese). `data/frequency_sweep.xlsx`: DAC output-vs-frequency sweep. |
| `archive/` | Superseded material, kept for reference only; see `archive/README.md`. `legacy_reports/`: older reports. `legacy_host/`: the 2025 host/platform experiments (`py_UDP_interface/` UDP capture script, `py_to_matlab_module/` MATLAB bridge, `lwip_platform/` standalone lwIP Vitis app) — not used by the current firmware or tools. |
| `waveforms/` | Generated DPG DAC vectors, one signed integer per line, each with a `.json` of its `DitherConfig`. `impulse_dither.txt` is the generator default (edge 16 / top 32 DAC samples, 2000 LSB) — **not** the vector the on-board loop assumes. `tone_dither/` holds the tone+dither vectors the loop uses: `w06adc_e04_t04_amp5190_tone_m1p5` (199.375 MHz) and `..._f399p375` (399.375 MHz, `--sig-cycles 2556`). `pulse_ladder/`, `scale_check/`: dither-only amplitude/width ladders. |
| `BOARD_TEST_PLAN.md` | **Removed** in `ea96ba9`; recover with `git show ea96ba9~1:BOARD_TEST_PLAN.md`. The current bench procedures are `calibration_loop/BENCH_GUIDE.md` and, for the on-board loop, section 7 of `calibration_sim/README.md`. |
| `fpga/skew_actuator/`, `adc_calibration_output_example_log.log` | **Removed** in `12e6640` (RTL fractional-delay skew actuator + TCL scripts; example `adc -cal` UART log); recover with `git show 12e6640~1:<path>`. |

### Firmware modules (`firmware/thesis_v3_500mhz_appl/`)

- `main.c` — init UART/SPI/GPIO/DMA/lwIP, AD9695 bring-up, main loop.
- `butils.c` / `butils_calibration.c` — UART command parser and board-side
  calibration orchestration/adapters (Xilinx BSP dependent, **not** compiled
  into the desktop simulator).
- `adc_calibration_pipeline.c` — shared five-stage sequencer (timing → offset
  → gain → open-loop skew → performance). Hardware-independent.
- `adc_calibration_dither.c`, `adc_calibration_skew.c`,
  `adc_calibration_performance.c` — shared estimator modules.
- `calibration.c`, `timing_alignment.c`, `reference_buffer.c`,
  `adc_frame.c` — offset/gain loop, lag/correlation timing alignment,
  reference upload/finalize, DMA frame reconstruction.
- `calibration_pending.h` — invalidation hooks implemented by board code.
- `ad9695*.c/h` — AD9695 SPI API and register map.
- `baxidma`, `bjesdlink`, `bjesdphy`, `peripherals`, `ethernet` — BSP-level
  drivers.
- `helper_functions/` — Python host GUI/CLI (`udp_receiver.py` entry point)
  for receiving UDP captures, plotting CSVs, IFC sweeps, and uploading DAC
  reference TXT files. Uses `pandas`, `tkinter`, `numpy`, `matplotlib`.
- `waveform_generation/generate_dac_waveform.py` — generates AD9164 DPG
  vectors (plain text, one signed 16-bit integer per line, length divisible
  by 256).
- `adc_data/` — recorded DMA captures used as replay fixtures by the simulator.

## Build and Test Commands

### Desktop simulator (primary test suite)

```sh
cd calibration_sim
cmake -S . -B build
cmake --build build
```

Run tests (process exits 0 only if everything passes):

```sh
./build/adc_cal_sim --run-unit-tests          # unit tests of production APIs
./build/adc_cal_sim --run-controller-tests    # synthetic closed-loop controller tests
./build/adc_cal_sim --run-pipeline nominal    # one shared-sequencer integration case
./build/adc_cal_sim --run-all-pipeline-scenarios
./build/adc_cal_sim --run-all                 # everything
./build/adc_cal_sim --stress-seeds 100        # stochastic seeds 1..N, continues on failure
./build/adc_cal_sim --list-scenarios
```

Optional sanitizer build:

```sh
cmake -S . -B build-asan -DADC_CAL_ENABLE_SANITIZERS=ON
cmake --build build-asan
```

Results land in `calibration_sim/output/` (`test_summary.txt`,
`unit_test_results.csv`, `calibration_iterations.csv`, `performance.csv`,
`stress_summary.csv`). Start with `test_summary.txt` when a test fails.
`output_*/` directories at the top of `calibration_sim/` are saved runs from
past debug sessions — do not treat them as source.

### Python calibration loop

No packaging files exist; install dependencies ad hoc:

```bash
pip install numpy matplotlib pyserial
```

```bash
python -m calibration_loop.run_calibration gen --out waveforms   # generate DPG vector
python -m calibration_loop.run_calibration sim --iterations 60   # no-hardware sanity run
python -m calibration_loop.run_calibration probe --uart COM3 --frames 10 --plot
python -m calibration_loop.run_calibration bench --uart COM3 --iterations 300
```

The `sim` mode is the required pre-flight check before any bench work: it must
end with gain ratio near 1.0000, offset mismatch under 0.1 LSB, skew under
1 ps. There is no pytest suite in the Python code.

### Firmware

Built with **Xilinx Vitis** from `firmware/final_ver_1.0.xsa` (import the
XSA, build the platform + `thesis_v3_500mhz_appl` application). There is no
command-line build checked in; the `src/CMakeLists.txt` is Vitis-generated.
Do not hand-edit Vitis-generated files (`src/`, `_ide/`, `vitis-comp.json`,
`compile_commands.json`, `lscript.ld`).

### RTL

Verilog testbenches (`rtl/*/tb.sv`) run under Vivado xsim. The removed
`fpga/skew_actuator/` (recover from `12e6640~1`) also had Vivado TCL scripts
(`integrate_skew_actuator.tcl`, `finalize_and_synthesize_skew_actuator.tcl`)
that patch a block design — note they contain hard-coded absolute paths
(`C:/thesis_v3/...`) and must be adjusted before use.

### Board testing

Follow `calibration_loop/BENCH_GUIDE.md` (bench bring-up procedure) and, for the
on-board loop, section 7 of `calibration_sim/README.md` (`BOARD_TEST_PLAN.md`, the
old staged `adc -cal` plan, was removed in `ea96ba9`). These are manual hardware
procedures; do not attempt them without the bench.

The current bench console uses `COM5`, and host tools default to `COM5`.
The COM port is per machine; check Device Manager and pass `--uart` explicitly
when using another PC.
The host NIC must carry the static `192.168.1.100`; a link-local `169.254.x.x`
address shows up as every capture failing with `no UDP frame`.

On-board loop runs, with the console disconnected from the port first:

```powershell
python tools/board_loop/board_loop_log.py --uart COM5 --wave 0 --cmd "adc -cal loop open 20" --out calibration_out/closed_loop/<stem>.log
python tools/board_loop/board_loop_log.py --uart COM5 --wave 0 --cmd "adc -cal loop 300"     --out calibration_out/closed_loop/<stem>.log
```

`--wave` must name the vector the DPG is playing (the firmware resets it to 0 at boot).

## Architecture Notes That Matter

- **Shared estimators**: the same production C files
  (`adc_calibration_pipeline.c`, `adc_calibration_dither.c`,
  `adc_calibration_skew.c`, `adc_calibration_performance.c`,
  `calibration.c`, `timing_alignment.c`, `reference_buffer.c`, `adc_frame.c`)
  are compiled both into the firmware and into `calibration_sim`. When you
  change one of them, you change both targets — keep them free of Xilinx BSP
  dependencies. Board-only glue stays in `butils*.c`.
- **DMA frame layout**: `w0..w3` are Channel A samples, `w4..w7` are Channel B
  samples; samples are signed 14-bit values left-aligned in `int16_t`.
- **Channels are parallel, not interleaved**: A and B sample the same instant.
  Combined metrics alias Channel A. True 2× interleaving is impossible in the
  current clocking configuration (needs roughly 8 cm external coax delay at
  1.300 GSPS).
- **De-framing is decided by physics, not by a stored DC level**: the DMA restart
  puts the `[A A A A B B B B]` boundary at an arbitrary phase, and the two
  candidates `r` and `r + 4` *both* yield spectrally clean channels. Only one of
  them puts the two converters on the same instants, so `deframe()` picks the
  split by `|corr(ch_a, ch_b)|` (~1 for the aligned pair, `cos(2*pi*4*f0)` = 0.756
  for the shifted one) plus an explicit half-group lag test. Never re-split at
  `rot + 4` to "swap" the channels: that split slides the pair four samples apart,
  and `n0` is a single value `estimate_block()` slices **both** channels with, so
  the dither windows of one channel stop lining up with its own impulses.
- **The dither polarity of the bench path is a session constant**, not a per-frame
  measurement: this bench presents the impulses inverted with respect to
  `polarity_sequence()`, so `polarity_anchor()` measures the sign once from
  channel A and `pin_polarity` pins the reported gain sign to it. The anchor
  scales the estimator's polarity *model* (`p[k] -> sign * p[k]`) and never the
  captured data — the DC offset is a measurement in ADC codes, so flipping the
  record would flip the offset and invert the loop's offset feedback.
- **Every ADC sample-clock delay write resets the JESD link.** `ethernet.c`'s
  remote delay handler ends with `jesdlink_reset()`, and the firmware's own skew
  path does the same — `butils_calibration.c` states why: *"Changing either ADC
  sample-clock delay disrupts JESD framing"*, so the receiver link must re-sync
  (`bjesdlink.c` asserts and releases the JESD204C reset bit, ~2 ms plus
  re-alignment).  A capture taken inside that window comes back dead or
  half-synced: `dma -w` times out, `RxBufferPtr` keeps the *previous* frame and
  `udp` ships it, so every metric repeats exactly — a 296-iteration bench run
  "converged" on one frozen frame that way while its skew integrator walked the
  actuator to the rail (the integrator is unclamped).  The firmware also does not
  put the chip into a known actuator state first: it runs a *neutral* setup
  (`mode 0x04`, `0x0112=0x60`, `0x0114=0x60` on both channels) before enabling
  fine-delay mode, and `adc -cal diagnose skewprep MODE` exists to isolate that
  preparation — the host path writes `0x0110`+`0x0112` only, never `0x0114`, and
  performs the mode transition itself.  That raw host path is now **frozen in code**
  (`AdcClockDelay.allow_writes=False`); the sanctioned route is the firmware
  transaction `adc -cal skew step +/-N`, which the host drives through
  `capture.SkewActuator` and believes only via its `SKEW-TXN ... result=OK` ACK.
- **Skew actuation, as validated on the bench (2026-09-17)**: the firmware
  transaction is repeatable — 20+ transactions, every one `result=OK`, no
  `RECOVERY_REQUIRED`, no reboot, and a zero-step request leaves the code
  unchanged.  Measured differential step: **7.4 ps per control code** on a
  single-step characterization taken near neutral (nominal 13.8; ~half, cause
  unconfirmed — either one channel's taps dominate or the tap is ~0.9 ps), but
  **~4.8 ps per code across the whole working range**: two independent traversals
  between the neutral code 24 and the converged code 31 (a closed-loop run walking
  up, a `tools/skew/skew_park.py` walk down) both measured 4.8–4.9 ps/code end to end.
  The step is therefore not uniform; `SkewActuator.HOST_STEP_PS = 7.4` sizes the
  moves from the single-step number, which is harmless because every move is
  clamped to one code, and the direction check's 8 ps tolerance absorbs the 1.5×
  disagreement (run1 never tripped it).  **Initialize to neutral after every
  bring-up** (`adc -cal skew step 0`): doing so cuts the per-frame skew scatter
  from 18.9 ps to **3.1 ps**, six times better, and the first transaction
  legitimately shifts the operating point by ~57 ps.  With that done, the A-B
  difference spur goes from −24.6 dBc to **−38.6 dBc**, and that state is stable:
  over 340 s of read-only measurement it drifted **+0.01 ps/minute** (slope
  uncertainty ±0.20 ps/min) with the spur spread at 0.57 dB, so no periodic
  re-convergence is needed on a minutes timescale.  A full 300-capture closed-loop
  run (300-sample curve in `run1_300_from_log.csv` — that CSV was later overwritten by a
  shorter run reusing the stem and the curve was recovered from its console log;
  243 accepted frames) walked the code
  24 → 31 in seven batch moves — every transaction `result=OK` — and stopped at
  −9.70 ps, holding −8.7 to −9.8 ps over the remaining four batches.  The matched
  no-cancellation control (`run2_nocancel.csv`, parked at code 24 first) reproduced
  that trajectory exactly — same seven moves, same codes, deadband first reached at
  the same iteration 159, −9.44 ± 1.37 ps — while the digital loop degraded only
  mildly (gain residual 2.6 % → 3.1 %, offset per-frame scatter 0.85 → 1.08 LSB, rejected
  frames 57 → 64 of 300).  So the skew curve is not what cancellation is visible in:
  one code per 20-frame batch is quantisation-dominated rather than
  noise-dominated, which is the point of the batch decision.  In the loop,
  skew is a **batch** decision (`LoopOptions.skew_batch_frames`, deadband
  `skew_deadband_ps`) — never per frame, because one code moves more than the
  residual error near convergence.  That logic lives in
  `CalibrationLoop._skew_decision` and is guarded by a direction check
  (`LoopOptions.skew_direction_tol_ps`): after a move the next batch must shift the
  error the way the calibrated step predicts, or skew actuation latches off for the
  rest of the run — a failed ACK latches it too (the digital loop keeps running,
  since it is host-side).  `checks/loop_direction_check.py` proves both outcomes
  offline against the bench model: an honest bench never latches, a lying one
  latches after exactly one move.  Use `tools/skew/skew_park.py` (sanctioned transaction
  path, one code at a time, ACK-required) to put the actuator back at code 24
  before a repeat run — a run that inherits code 31 is not a matched pair with one
  that started from 24.
  **Caveat added 2026-09-20: re-measure the step at the code you use.**  A tone-mode cross-check
  (`tonezero_check`, tone+dither waveform, at the code a dither-only run had parked on) moved one
  control code and the tone-phase residual went −16.90 → +2.63 ps, i.e. **19.5 ps per code** at the
  working point, against these 4.8–7.4 ps/code figures — and the 7.4 was measured with the same
  tone route.
  **Resolved the same afternoon**: `tools/skew/skew_step_characterize.py --code 34 --frames 55 --execute`
  (which now takes a base code, drives to it through ACK-checked single steps, and refuses to run
  on the wrong timing route) ran the paired sequence 34 → 35 → 34 → 35 → 34 and measured
  **+19.08 ± 0.06 ps/code** — baseline −16.45 / restores −16.36 and −16.62 ps, stepped +2.60 and
  +2.62 ps, repeat signs agreeing, the restores reproducing the baseline to 0.26 ps, ~318σ; the two
  tone-route readings also reproduce the earlier cross-check to 0.4 ps.  So the step is **~7 ps/code
  near neutral and ~19 ps/code where the loop parks — a factor 2.6 within one actuator**;
  `SkewActuator.HOST_STEP_PS` is now 19.1 (the working-point value) with both measurements in its
  docstring, and it should be re-measured per code rather than extrapolated.  Note what that
  constant is *for*: every move is clamped to one code, so an inaccurate step does not affect
  convergence, and the direction check only latches when the error moves the *wrong way* (a
  step-size disagreement alone does not trip it, by construction).
- **Which A-B spur to quote**: a converged run yields three different numbers and
  only the first is skew-limited.  (1) The raw channel difference, measured
  read-only *without* dither subtraction: **−38.8 ± 0.6 dBc**, matching the
  analytic `20log10|2 sin(pi f dt)|` to 0.7 dB (and to 0.22 dB across run1's 84
  post-convergence frames).  (2) The loop's `raw_difference_dbc` column — the same
  records with the per-frame dither estimate subtracted: the same level (−38.6 dBc)
  at 3–4× the scatter (± 1.9 dB), because the ~2.2 % per-frame gain-estimate wobble
  enters the metric.  (3) The loop's `cal_difference_dbc` column, with the host
  gain/offset correction applied: only **−35.1 dBc** while the gain loop was driven by
  the dither ratio, and that gap is *not* skew.  After the gain-observable fix it is
  **−38.12 dBc**, i.e. the two columns agree to 0.01 dB (see the gain-loop bullet).
  It is the applied gain-correction ratio error, `1 − gain_corr_b/gain_corr_a` =
  1.26 %, which alone is a −38.0 dBc term; power-combining it with the skew term
  predicts −35.4 dBc against −35.1 dBc measured (0.3 dB), and the per-frame model
  tracks the column (corr 0.69).  **Quote (1).**  The disagreement is now measured
  directly rather than inferred (`tools/dither/dither_vs_tone_gain.py`, read-only, both
  routes on the same frames): they are two measurements of one gain mismatch and
  they do not agree.  Over three runs the dither route read 1.010–1.014 (mismatch
  −37 to −40 dBc, per-frame scatter 2.3 %) while the tone route read 1.0004–1.0010
  (**−62 to −67 dBc**, scatter 0.25 %); the paired difference is −1.1 to −1.4 %
  with t = −2.7 to −3.3, which reproduces the 1.26 % and 2.05 % seatings the two
  runs imply — three independent estimates agreeing.  Two consequences.  The tone
  route is ~10× more precise and is the one that matters for a spur at f_in, and
  its native mismatch (~0.08 %) sits far below the skew term — the independent
  reason the raw column is skew-limited.  And the loop equalises the *dither*
  route, i.e. the noisier and ~1 % offset proxy, so it seats the gain correction
  1.1–1.3 % away from the point that would null the tone; that is what caps any
  corrected metric.  That is now fixed by making the tone ratio the controlled
  observable — see the gain-loop bullet below.
- **Gain loop observable (fixed 2026-09-17)**: the gain correction used to integrate
  the **dither** pulse-window ratio, which on the bench left `g_B/g_A` at 2–3 %
  (against 0.04 % in the model) *and* seated the correction ~1.2 % away from the point
  that nulls the tone — capping the corrected A-B spur at −35.1 dBc while the raw one
  reached −38.6 dBc, because the dither ratio and the tone ratio are two estimates of
  one mismatch that disagree by that much.  It now integrates the **tone** ratio
  (`LoopOptions.gain_observable`, default `"tone"`; `--gain-observable dither` restores
  the old behaviour): the coherent main-tone fit is what the f_in spur is made of and
  is ~10× quieter (0.25 % per-frame scatter against 2.3 %).  Consequences to expect:
  `tone_ratio` (logged, and drawn as the solid line in the gain panel) goes to 1.0000,
  while `g_B/g_A` settles at ~1.012 *by design*; `gain_source` in each row records
  which observable was actually used, so a silent fallback cannot look like
  convergence.  Offline proof: `checks/_gain_loop_test.py` — with
  `BenchModel.pulse_gain_a/_b` reproducing the bench's 1.2 % disagreement, the dither
  route leaves the tone 1.18 % out and the corrected spur at −38.0 dBc, the tone route
  nulls it and reaches −46.9 dBc (the model's skew limit, +8.9 dB), and the sim's own
  corrected image spur improves from −66.9 to −75.3 dBc.  Bench-confirmed
  (`calibration_out/closed_loop/run3_gainfix.csv`: 300 qualified samples from 380
  captures, after a board bring-up): the applied gain ratio nulled to 0.076 %, the
  corrected A-B spur went from −35.07 ± 3.66 to **−38.12 ± 1.43 dBc** against a raw
  −38.13 ± 1.41 dBc — the two columns now agree to 0.01 dB, the power balance closes
  to 0.25 dB with the applied-ratio term at −62.4 dBc, and the per-frame model tracks
  the column at corr 0.96 (was 0.69).  The cost of the choice is explicit: the
  correction is now ~1.0002 on both channels, i.e. it nulls f_in and deliberately
  leaves the ~2.1 % *broadband* (dither) mismatch alone — that is the meaning of
  ``gain_observable``, not a defect.
- **Offset loop: verified, not broken (2026-09-17)**: reading a `|dOffset|` row made
  this look like the gain loop's disease — a loop stalled 0.7-1.1 LSB from zero.  It
  is not: that number is the *per-frame scatter* (a mean of absolute values).  The
  signed residual after convergence is **−0.05 to −0.18 codes** in all three runs, so
  the loop does drive the DC mismatch to ~0.1 LSB, and its controlling observable
  (`ChannelEstimate.offset_codes`, the flat-top mean of the polarity-decoupled window
  profile) is not biased the way the gain one was.  On 40 archived bench frames the
  pulse-window route reads **−3.907** codes against **−3.975** (whole-record tone-fit
  DC) and **−3.977** (plain record mean) for the same mismatch: agreement to 0.07
  codes, per-frame correlation +0.92
  (`checks/_offset_routes_test.py`).  Two traps cost time here, both worth
  remembering: **(a)** two logged columns use *opposite* sign conventions —
  `cal_dc_difference_codes` is `mean(A) − mean(B)` while the loop's `dOffset` (and
  `offset_b_codes − offset_a_codes`) is `B − A`, so correlating them as-is yields
  −0.92 where the true agreement is +0.92; **(b)** `|dOffset|` rows and
  `_analyse_run.py`'s "offset mismatch" columns are scatter, never a bias — check the
  sign before calling a loop stalled.  Per-frame offset scatter is ~0.9-1.5 codes
  against a 3.9-code native mismatch, and `mu_offset = 0.35` settles it in ~10
  samples, so this axis needs no observable change.
- **Dither-only excitation (what the impulses do without the tone)**: `gen --amp-dbfs -120`
  gives a waveform with the tone at 0 LSB and the identical pulse train
  (`waveforms/impulse_dither_only.txt`).  Anything running the loop with it **must** pass
  `--tone-free` (equivalently `--gain-observable dither_mag --skew-observable dither_phase
  --no-cancellation`): the tone routes become noise integrators and the loop collapses (bench
  model: 1 of 21 captures accepted, offset residual tens of LSB).  With the tone-free routes the
  loop converges on all three axes — measured 2026-09-20 in the model: gain magnitude 1.0000,
  offset 0.08 codes, skew +0.18 ps on `dither_fold` and −0.59 ps on `dither_phase`, **0 of 40
  captures rejected** on either (before the fixes below, a live run qualified 16 of 84) — and on
  the bench, where the first dither-only closed loop ran 300 qualified samples from 300 captures
  with 0 rejected, closed the skew from −71.4 ps to inside the deadband in ten ACKed single-code
  moves, and improved the raw coherent A−B dither power by 18.1 dB (see
  `docs/bench/BENCH_SESSION_DITHER_ONLY.md` §7).  Alignment, offset and gain behave identically to the tone
  case (offset scatter +0.670 ± 2.313 against +0.668 ± 2.297 codes; gain +1.001 ± 0.004 both), so
  the impulses carry those three on their own.

  **The earlier claim that skew has no usable route without the tone is superseded.**  It was
  true of the tone-phase and centroid routes.  Two tone-free routes now exist, both in
  `calibration_loop/dither_raw.py`, both fed from the *folded* replicas and both sharing the
  loop's convention (positive = channel B samples later):

  * **`dither_phase`** (what `--tone-free` selects) fits each channel's replica against the
    template at a **fractional sampling phase** and differences the two phases.  In the model it
    is unbiased to ±2 ps over ±400 ps where the projection reads 86.6 ps for a true 103.6, and on
    the bench it is the route whose *scale* matches the shape-independent tone route.
  * **`dither_fold`** projects the folded A-B difference onto the pulse slope.  It needs no
    template fit, so it is the *quieter* of the two on a reshaped bench pulse, but its scale runs
    low — 2.8× on 2026-09-20 — which is why it is the cross-check rather than the driver.

  Which route to drive the loop with is a hardware question, so it is measured, not assumed:
  `tools/dither/timing_route_check.py` fits each route's ps/code against known actuator codes and, when
  the captures hold a tone, against the tone-phase route as the scale anchor (refusing the anchor
  when the fitted tone amplitude says the captures have no tone).  **Measured on the bench
  2026-09-20, `w06` 16000 LSB, 200 frames per state, alignment margin 8.1 against a 6.0 floor:
  `dither_phase` +18.2 ps/code at 4.8 ps per frame, `dither_fold` +6.5 ps/code at 3.1 ps per
  frame, and the tone route +19.5 ps/code measured the next hour at the same working point.  The
  fold projection is the quieter route and the one with the wrong *scale* -- 2.8x low.**  That is
  not academic: the dither-only run driving `dither_fold` parked at code 34 reading -7.5 ps
  (inside its 10 ps deadband) while the tone route measured -16.9 ps at that code and the raw A-B
  spur at f_in, minus the known 1.5 % gain term, implied 17.7 ps -- a scale-biased route stops
  with a real residual ~2.8x its own deadband.  The *zero points* agreed to 0.31 code throughout
  (fold 35.18, phase 35.03, tone 34.87 -- each refitted from its own run's batch decisions by
  `checks/_session_figures.py`), so the fault is scale, not offset.  The tone route also
  gives the best end state this bench has produced: a tone-mode run started at that parked code
  (`tonezero_check`, 80 qualified samples from 100 captures, `gain tone` / `skew phase`,
  cancellation on) needed exactly one code (34 -> 35) to reach **+2.63 +- 0.05 ps** and held it for
  three batches, with the corrected A-B spur at **-48.4 dBc** against a raw -37.0 dBc (the raw one
  is gain-limited), DC mismatch -0.02 codes, SNDR 37.1 dB, SFDR 41.2 dB.  It was scoped as a
  zero-crossing check, so **no full-length tone closed loop has been run since `run3_gainfix`
  (2026-09-17, 300 samples, corrected -38.12 dBc)**.  Therefore `--tone-free`
  selects `dither_phase` (a 20-frame batch has 1.1 ps of standard error against the 10 ps
  deadband) and `dither_fold` is the quieter cross-check.  **The 4.85 and 7.4 ps/code
  characterizations are not an independent anchor**: both were measured with the tone route
  (`tools/skew/skew_step_characterize.py` takes `est.skew_phase_ps`), and today's tone reading of
  19.5 ps/code at the working point disagrees with them, so the step where it is used must be
  re-measured.  The archived 2026-09-19 captures show the same 2.3-2.8x phase/fold disagreement
  (`w06` 16000 LSB: phase 17.5 against fold 7.6 ps/code; `w32` 2000 LSB: phase 18.3 against fold
  6.5).  Two traps paid for on 2026-09-20:

  **(a) the sign is the sampling-instant convention**, and the index-domain shift is the negative
  of it; a route written in the index convention closes the loop *backwards* — in the model the
  commanded delay ran 0 → +390 ps while the true residual grew to −371 ps, every transaction
  ACKed `OK`, with 81 % of captures rejected on the way.  Check any new timing route against a
  known delay before trusting it; a converging-looking trace does not catch this.
  **(b) a template fit needs a basin guard**: an unconstrained search over a whole sample lands in
  a neighbouring basin on a degraded frame (1512 ps of scatter on a state whose real scatter is
  tens of ps), so `replica_phase` seeds from the first-order estimate when that estimate is sane
  and falls back to the full range when it is not (the 32-sample pulse's flat top makes the
  projection itself read ±8 samples).

  The loop's acceptance filter, its log and the value it integrates all follow the *route in
  use* (`skew_used_ps`, `skew_observable`, `gain_source`; a gain-observable fallback is itself a
  rejection in a tone-free run).  Gating on the estimator's tone fields, which stay finite on a
  tone-free capture because the fit latches onto a dither comb line, threw away 45 % of good
  frames in the model and 81 % in the first live run.  Offline proofs:
  `checks/_tone_free_loop_test.py` (both routes against known delays and closed-loop,
  acquisition from a +200 ps mismatch, old-gate comparison) and `checks/loop_direction_check.py`
  (batch decision and direction latch, run for the tone route and both dither routes).  Bench
  procedure: `docs/bench/BENCH_SESSION_DITHER_ONLY.md` §7.

- **Full-scale dither ladder (stage F, measured 2026-09-20)**: the excitation has two knobs —
  pulse width and amplitude.  Width is spent: the generator's floor is the 6-sample pulse
  (`waveforms/pulse_ladder/w06adc_e04_t04_amp*.json`, all six widths measured 2026-09-19 with no
  plateau in FWHM).  Amplitude was what was left, and the ladder ran to it:
  `w06adc_e04_t04_amp24000` (73.2 % of DAC full scale) and `w06adc_e04_t04_amp30000` (91.6 %),
  300 frames per state at code 35, 300/300 aligned at margin 16.6.  `tools/dither/dither_ladder.py`
  is what reads a captured ladder: per state it reports the **folded** replica peak-to-peak,
  FWHM, slope, `B/A mag`, `DC(B−A)` and the per-frame timing scatter on both routes, and across
  states it compares each measured amplitude ratio with the commanded one — a ratio that falls
  short *is* the compression knee, and it is the answer, not a failed run.  Two things to carry:
  quote the **folded** replica amplitude (the per-event range is noise-biased at low amplitude —
  the model reads 48.8 codes for a 25-code replica at 2000 LSB, which fabrication-invents a
  compression at the bottom of the ladder), and remember the ADC is never the limit here (a
  701-code replica at amp30000 is 8.6 % of ±8192) while the **DAC is** (91.6 % of its own full
  scale).
  **Result**: no compression knee below 91.6 % FS — commanded ×1.5 → ×1.498, ×1.25 → ×1.250,
  ×1.875 → ×1.873 (≤ 0.1 % short) with the replica FWHM unchanged at 3.68–3.69 samples; the
  per-frame timing scatter falls 3.39 → 2.29 → 1.89 ps for 374 → 561 → 701 codes, ratios
  0.68 / 0.82 against 1/replica's 0.67 / 0.81, so the timing route is **slope-limited** and
  amplitude buys precision 1:1 (at 30000 LSB one working-point code is ~10σ per frame, and a
  20-frame batch has 0.42 ps of standard error); `B/A mag` is amplitude-independent
  (0.9873 / 0.9873 / 0.9876, constant to 0.03 %), which retires the 2026-09-19 worry that gain
  figures need an amplitude qualifier on this setup; and stage A's IFC known step
  (B: 0x0C → 0x0D) measures **−6.647 ± 0.044 % at amp16000 against −6.713 ± 0.022 % at
  amp30000** (nominal 1.59/1.70 = −6.47 %), i.e. the differential gain chain is
  amplitude-independent to 0.066 % — an upper bound, since the two states also sit at different
  actuator codes — while the measured step is 0.24 % *larger* than nominal, so the nominal Vpp
  table is not ground truth at that level.  ADC-side scale: 1 code = 97.05 µV differential at
  1.59 Vpp FS, so amp16000/24000/30000 are 374 / 561 / 701 codes = 36.3 / 54.4 / 68.0 mVpp
  = 2.28 / 3.42 / 4.28 % of the ADC span, and the DAC's own ceiling (32767 LSB = 100 % FS,
  extrapolated on the measured 0.023358 codes/LSB) is **765 codes = 74.3 mVpp = 4.67 %**.  The
  DAC budget is shared with the tone: a −1.5 dBFS tone is ~27 570 LSB, leaving only ~5 200 LSB
  (15.9 % FS) for the dither before the vector clips — the 30000 LSB excitation is a *tone-free*
  option.  Instrument check, including a deliberately compressing ladder that must fail:
  `python checks/_dither_ladder_test.py`.  Figures, numbers and procedure:
  `calibration_out/professor_update/session_fullscale.png` and `docs/bench/BENCH_SESSION_DITHER_ONLY.md` §F
  (which holds every ladder table).

- **Sample accounting in the loop**: `CalibrationLoop.run(N)` collects N *qualified*
  samples.  A capture the acceptance filter rejects is logged with its reason and
  retried, so it never consumes a slot; `plot()` draws qualified rows only, so a
  learning curve can never show the filter's rejects as loop behaviour; and `save()`
  records `samples_qualified` / `captures_attempted` / `captures_rejected` in the meta
  JSON, because the CSV deliberately keeps the rejected rows for forensics.  Measured
  rejection rate is ~20 % (almost all `align_margin` on torn UDP frames), so a
  300-sample run takes ~370 captures, and `LoopOptions.max_consecutive_rejects = 20`
  stops a run whose bench has stopped producing usable data at all.  Offline proof of
  all of it: `checks/_qualified_budget_test.py`; a run saved before this rule
  existed can be redrawn from its qualified rows with
  `checks/_replot_qualified.py <run>.csv`.

- **Skew on the firmware path**: `adc -cal skew` measures only (no register
  writes).  `adc -cal skew step +/-N` **is** implemented — it is the single
  sanctioned write path, routed through `handle_adc_skew_transaction_cmd()` (see
  the actuation note above), and it takes *relative control codes*, never
  per-channel ps or raw register values.  The RTL skew actuator
  (`fpga/skew_actuator/`, removed in `12e6640`) remains a separate, not-yet-integrated effort (Q8
  fractional delay, AXI GPIO controlled, reset code 256).
- **On-board loop (`thesis_v3_loop_appl`), bench 2026-10-14**: `calibration_loop_c`
  run on the A53 against live captures, tone route, `w06` pulse (edge 4 / top 4,
  5190 LSB).  **Same bring-up, same code 24, same vector, board `loop open 20` against
  host `probe`**: margin 17.0 / 17.4, skew +171.6 / +172.0 ps, per-frame scatter 18 /
  17.7 ps, offset B−A −4.2 / −4.7 codes — the port agrees with the Python loop on real
  data, not only on the golden replay.  Closed runs (logs in `calibration_out/closed_loop/`):

  | run | tone | codes | batch means | after convergence (80 frames) |
  |---|---|---|---|---|
  | `run7_board_w06.log` | 199.375 MHz | 23 → 12, 11 moves −1 | +174.6 → +10.9 → **−7.1 ps**, held 4 batches | skew −7.06 ± 0.05 ps, tone ratio 0.999973 ± 0.000049, dOffset +0.01 ± 0.17 codes |
  | `run8_board_f399.log` | 399.375 MHz | 24 → 13, 11 moves −1 | +83.5 → +12.6 → **+5.6 ps**, held 4 batches | skew +5.62 ± 0.08 ps, tone ratio 0.99989 ± 0.00024, dOffset +0.04 ± 0.15 codes |

  Both 300 qualified from 300 captures, every transaction `result=OK`, `skew_abort=0`,
  ~236 s per run (A53 compute 0.68 s per frame with the loop source at `-O2`, ~0.79 s
  per iteration with the capture).  What these runs taught:
  * **Per-frame scatter scales with |skew|.**  In run7 the skew scatter fell 14.2 →
    0.45 ps and the tone-ratio scatter 1.2 % → 0.04 % as the skew went +175 → −7 ps
    (~8 % of the skew per frame), so a noisy-looking open-loop state at large skew is
    not evidence of a noisy bench.  Likely mechanism (unproven): the skew makes the A
    and B pulse replicas differ, and which events a capture holds changes how much of
    that leaks into the tone fit.
  * **The two tones agree on the zero, not on the scale.**  The null interpolates to
    code ~12.4 at 199 MHz and ~12.2 at 399 MHz, but the step is 16.5 ps/code against
    7.1 ps/code, i.e. both read ~0.21 rad at code 24 — a constant *phase*, where a pure
    delay would give the same ps at both tones.  The firmware was reloaded (a new
    bring-up) between the runs, so this is not yet separated from bring-up drift; the
    test is `loop open 20` at one code with `--wave 0` and `--wave 1` in the same
    bring-up (switch the DPG vector only).  If the radians match, the skew must be
    calibrated at the tone it is used at.
  * **The working point moved.**  This bring-up nulls at code ~12 (the loop walks
    down); September nulled at ~35 (walked up), and the native tone gain is now B/A
    1.0154 at 199 MHz (1.0020 at 399 MHz) against B smaller by ~1.3 % in `run6`.  Host
    and board agree on all of it, so it is the bench state; compare across bring-ups
    with that in mind.
  * **10 ps deadband vs a 7 ps step.**  run8 stopped at +5.6 ps where one more code
    would have reached ~−1.5 ps.  At 399 MHz a deadband of about half a step would
    take it; not changed yet.
- **Two correction conventions exist**: `calibration.c` documents
  `corrected = raw * gain + offset`; the integrated `butils_calibration.c`
  path uses `final_code = round(gain * (raw + offset))`. The simulator mirrors
  the integrated convention in pipeline captures. Do not "unify" these
  casually.
- **Networking**: static IPv4 — board `192.168.1.10`, host `192.168.1.100`,
  gateway `192.168.1.1`. UDP offload on ports 5002/6666 depending on the
  script. No authentication, no encryption: lab-bench research code, keep it
  on an isolated network segment.
- **UART console commands** (firmware): `adc -cal` full staged flow plus
  `timing`, `diagnose`, `offset`, `gain`, `skew`, `skew diagnose`, `status`,
  `export`, `reset`, `help`; also `dma -r/-w/-d/-c`, `adc -ref`, register
  peek/poke. See `butils.c` help printer for the authoritative list.
  `thesis_v3_loop_appl` adds `adc -cal loop [open] N`, `adc -cal loop status` and
  `adc -cal loop wave [K]` (help in `butils_loop.c`).

## Code Style Guidelines

**Dither-only update (2026-10-28):** the C loop now implements `tone_free`
(`dither_mag` gain, fractional-template `dither_phase` timing, no tone fitting,
purity, phase, cancellation or carrier metrics anywhere in this path).
Offset uses polarity-decoupled pulse windows and alignment uses dither templates.
The dither equations match commit `d22d23ff6753b4503c54157529ad8396483cb006`'s
unchanged `dither_raw.py`. Firmware wave 3 is the boot default and matches
`waveforms/dither_only/w06adc_e04_t04_amp32767_dither_only.txt` (sig_cycles=0,
DAC peak full scale). Wave 2 retains the 5190-code dither comparison.
Board loop/test commands refuse tone configurations before capture or actuation.
`board_axis_test.py` accepts dither-only waves 2/3 and defaults to 3, grades `used_gain_ppm` and checks route
tags. Offset stays polarity-decoupled flat-top. Rebuild/download the ELF before
bench use. The user subsequently completed 300/300 dither-only frames with no
rejects or skew abort; frozen offset precision remains unresolved. Follow the updated limit
test procedure below. Older tone-only scope statements are historical.
Native tests count zero tone-fit/purity calls. `python checks/test_dither_only.py`
forbids every tone helper and verifies convergence, missing-dither rejection and
invariance under changes of unused carrier metadata.
DAC rail samples are legal in a full-scale reference; waveform metadata records
`touches_dac_rails` separately from overflow (`clipping`). The ADC clipping guard
is unchanged. Full DAC scale does not establish full-scale ADC input voltage.
Vitis 2025.1 app build is now verified (2026-10-28). The user-editable
`firmware/thesis_v3_loop_appl/src/UserConfig.cmake` includes the app-local
`cmake/vitis_compat.cmake`, which supplies the missing 2025.2 build-info printer
only when the selected BSP lacks it. Do not hand-edit the generated main
CMakeLists or regenerate the platform to resolve that helper mismatch.

Read
`calibration_loop/CALIBRATION_LIMIT_HANDOFF.md` before continuing the individual
offset/gain/skew limit experiments. It records implementation status, waveform,
verified checks, unverified bench work and the next steps. Detailed procedure:
`calibration_loop/CALIBRATION_LIMIT_TEST.md`.

Single-axis limits: `adc -cal loop test ...` in `thesis_v3_loop_appl` saves a
baseline, perturbs one channel, trains one axis and freezes all feedback for
independent holdout. `tools/board_loop/board_axis_test.py` plans by default (`--execute`
enables bench access). Procedure: `calibration_loop/CALIBRATION_LIMIT_TEST.md`.
Test baseline/run/step now also default to compact phase/window/summary output.
PC tools automatically append per-command `full`, retain all rows in CSV, and
generate PNG/SVG with PRE/TRAIN/HOLD phases and frozen HOLD statistics.
The flag resets after each command; estimator/feedback are unchanged.
`tools/board_loop/axis_result_export.py` handles single-axis export/plots. Each sweep point
and repetition gets its own CSV/JSON/PNG/SVG; Console retains partial records
on faults and sends no automatic recovery writes. A new ELF clears RAM baseline.
The immediate user priority is single-command dither-only calibration: load the
wave 3 TXT, complete bring-up, then run only `adc -cal loop 300` (boot default
wave 3). Wave/status commands are optional configuration/queries. A test baseline
is not a prerequisite. Both board entry points reject ADC clipping. Board output
omits unused carrier metadata and tone_ppm; waveform selection accepts only
dither configurations. The user's
first test baseline was rejected for a -1.623-code frozen offset mean, with an
increasing offset bias across HOLD windows; its physical cause is unresolved.
Baseline CHECK/WINDOW diagnostics do not update feedback or relax thresholds.
Regular loop logs now show 20-accepted-frame progress and a last-20 RESULT.
`adc -cal loop export` reads the last regular run's saved metadata/rows without
capture or writes. `butils_loop_results.c` keeps a separate RAM snapshot and
the latest 4000 rows, with explicit dropped-row accounting. Reboot or a new
regular run clears it; test commands do not overwrite the saved snapshot.
`python tools/board_loop/board_loop_log.py --uart COM5 --out calibration_out/run.log`
runs one `adc -cal loop 300 stream` command, incrementally saves ALL records
in CSV, then creates JSON and full-run PNG/SVG curves. Bulk data is excluded
from the compact human UART log; streaming is not limited by the RAM snapshot.
Plot every accepted point, mark rejects, and show A/B correction histories and
actuator code. Reused stems become unique; interrupted CSV data is retained.
The user explicitly does not want the already-completed old run exported;
`--cmd "adc -cal loop export"` only downloads. Tests: native board spies plus
`tools/board_loop/test_loop_result_export.py` (LOOP_C_EXPORT_FIXTURE points to a native
test_summary.txt for actual C-packet decoding). This logging/export revision
is built and offline-tested, not yet bench-tested. Estimator/feedback unchanged.
Offset ladders are explicitly post-ADC software injections; `dcfilter` only
toggles the chip filter. IFC writes are bank-scoped/readback-checked; clock
parking still uses the sanctioned skew transaction. Native command/SPI spies
are in `calibration_sim/sim_board_axis_tests.c`; grading/protocol tests run with
`python tools/board_loop/test_board_axis_test.py`. Keep these green when changing the
experiment workflow. Never grade training residuals as independent precision.

- **Firmware/simulator C**: C11, no compiler extensions. The simulator builds
  with `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`; keep it warning-clean.
  Hardware-independent modules must not include Xilinx headers.
- Many files use **CRLF** line endings (Windows workflow). Match the existing
  file's line endings when editing.
- **Python**: plain stdlib-style modules, type hints used sparingly
  (`from __future__ import annotations` in newer files). Follow
  `calibration_loop/` module layout — configuration dataclasses validate
  themselves (e.g. `DitherConfig.validate()`).
- **Determinism**: simulator scenarios must be reproducible from
  `random_seed`; prefer seed-controlled changes when adding scenarios.
- Documentation tone is terse, factual engineering English. Keep READMEs and
  this file in sync when you change structure, commands, or conventions.

## Testing Instructions

1. Any change to the shared estimator/pipeline modules **must** keep
   `adc_cal_sim --run-all` green (and ideally the sanitizer build).
   Changes to `calibration_loop_c/` or to the Python code it mirrors must keep
   `adc_cal_sim --run-loop-tests` green and a fresh
   `python calibration_loop_c/export_golden.py` replay (`--loop-golden`) at
   0 failures.
2. Adding a simulator scenario: add the name to `k_scenarios` in
   `calibration_sim/sim_tests.c`, add its signal configuration in
   `sim_signal_configure_scenario()`. Keep it deterministic via
   `random_seed`.
3. Boundary tests record hard pass/fail rows plus `KNOWN_GAP` rows for
   robustness issues that require production changes — do not silently
   convert `KNOWN_GAP` into PASS.
4. Performance tests use monotonic relationships (e.g. more noise ⇒ lower
   SNDR), not exact metric numbers.
5. For `calibration_loop`, run `sim` mode before and after changes; it prints
   recovered parameters against ground truth. `sim` exercises only the
   bench-model branch of `CalibrationLoop.step()`, so the decision logic that
   lives on the hardware branch (the batch skew decision and its direction latch)
   has its own offline proof: run `python checks/loop_direction_check.py` after
   touching `_skew_decision` — it covers the tone route and both dither routes.
   Gain-loop changes have one too: `python checks/_gain_loop_test.py`, which
   uses `BenchModel.pulse_gain_a/_b` to reproduce the bench's dither-vs-tone
   disagreement and checks that the chosen observable actually nulls the tone.
   Anything touching the tone-free routes (`dither_raw.py`, `skew_batch_dither`, the
   route-dependent gates in `_reject_reason`) must also keep
   `python checks/_tone_free_loop_test.py` green: it closes the loop on both
   dither routes and is the only check that catches a timing route with the wrong
   sign (a loop closing backwards still produces a smooth-looking learning curve).
   When a route choice depends on the hardware — as the two tone-free timing routes
   do — settle it with `python tools/dither/timing_route_check.py` against known actuator
   codes rather than from the model.  Ladder/amplitude tooling has its own instrument
   check, including a deliberately compressing ladder that must fail:
   `python checks/_dither_ladder_test.py`.
   Session-level figures come from `python checks/_session_figures.py`, which
   reads **only** committed run outputs and prints the numbers each panel carries (the
   three `calibration_out/professor_update/session_*.png` figures; the full tables stay in
   `docs/bench/BENCH_SESSION_DITHER_ONLY.md` §7 and §F).  If a figure and a doc disagree, the figure
   script is the reproducible side, so fix the doc.
6. Hardware behavior is validated on the bench (`calibration_loop/BENCH_GUIDE.md`;
   for the on-board loop, section 7 of `calibration_sim/README.md`), not by the host
   simulator — the simulator explicitly does not cover JESD,
   DMA hardware state, cache coherency, SPI registers, or analog noise.

## Known Issues and Gotchas

- `ad9695_adc_super_fine_delay()` was reported to write
  `AD9695_CLK_FINE_DELAY_REG` (0x0112) instead of the super-fine register, so the
  0.25 ps field is never programmed. **Re-check before relying on either claim**:
  in the tracked `firmware/thesis_v3_500mhz_appl/` copy `ad9695_registers.h` maps
  `AD9695_CLK_SUPER_FINE_DELAY_REG` to 0x0111 and the function writes that macro,
  so the mismatch is not present there — it may apply to the tree the board is
  actually built from. `calibration_loop` uses the 1.725 ps fine step by default
  regardless (`--super-fine` is opt-in).
- `xemacif_input()` runs after the blocking `uart_get_line()` in `main.c`, so
  incoming UDP packets are not serviced until the next console line;
  `calibration_loop/capture.py` works around this by sending a bare newline.
- The dither scheme requires `fs_dac / fs_adc` to be an **integer** (bench
  default: DAC 2600 MS/s, ADC 1300 MS/s, ratio 2). Non-integer ratios smear the
  averaged pulse replica and bias the gain estimate.
- First UDP transfer after boot often times out — retry before debugging.
- The committed replay fixtures `firmware/thesis_v3_500mhz_appl/adc_data/adc_capture_*.csv`
  are noise-dominated and were captured on an older geometry: their tone sits
  where the current `DitherConfig` does not look, so a tone fit reports residual
  RMS of 350–500 codes against a tone amplitude of 2–29. They are **not** a
  usable baseline for de-framing or channel-order questions. Verify that class of
  change against `BenchModel` (`tools/frames/prepare_capture_truth_check.py`) or live
  frames (`tools/frames/live_before_after.py`).
- `python -m calibration_loop ...` hardware modes (`probe`, `bench`) need the
  bench powered and the DPG waveform loaded; use `sim` otherwise.
- **A wrong DPG vector is not rejected.**  With `impulse_dither.txt` (edge 16 / top 32,
  2000 LSB) on the DPG while the on-board loop assumed `w06` (edge 4 / top 4, 5190 LSB),
  every frame was still accepted — the polarity sequence and slot geometry match — but
  the margin read 7.8 instead of 17 and the skew scattered ±22 ps with the tone ratio
  moving with it (correlation 0.96).  A wrong `sig_cycles` is worse: the margin stays
  normal and the tone is fitted at the wrong frequency.  Check `LOOP-START`'s
  `waveform=`/`tone_mhz=` against the file loaded, and the margin (~17 for `w06`).
- **Exactly 400 MHz (and 200 MHz) cannot be generated**: `sig_cycles` 2560 advances the
  tone a whole number of cycles per 130-sample slot, every impulse sees the same phase
  and `DitherConfig.validate()` refuses it (2557–2563 all fail).  2556 = 399.375 MHz has
  the same phase step (0.9375), coherence (0.067) and gcd (4) as the bench 1276; 2564 =
  400.625 MHz is the same on the other side.
- **`tools/skew/skew_park.py` verifies with the default `DitherConfig()`** (edge 16 / top 32),
  so with a `w06` vector on the DPG its verification frames are meaningless: park with
  `--verify-frames 0` and measure with `adc -cal loop open 20` (or a `probe` with the
  matching `--dither-*`).
- **After a firmware reload the actuator is uninitialised**: `adc -cal loop open` then
  reports `code=-1`, and the skew came out bimodal (two clusters 24 ps apart).  Run
  `adc -cal skew step 0` (expect `neutral_initialized=YES`, code 24) before any loop run.
- Git: active work happens on `main` (personal branches such as `hans` merge into it
  by PR); the bench guide references the `HG_Loop` branch for the loop code history.
  Opening the project in Vitis 2025.2 regenerates the 2025.1 platform
  `firmware/final_ver_1/` (~1900 modified files) and rewrites the original app's
  `app.yaml`/`vitis-comp.json` paths — never commit those; stage files explicitly or
  mark them `--skip-worktree` locally.

## Security Considerations

- Bench-only research code: UART console accepts raw register peek/poke, UDP
  services have no authentication, and IP addresses are hard-coded. Never
  expose the board network to untrusted networks.
- Python host scripts open UDP sockets and serial ports with broad timeouts;
  they trust whatever the board sends (packet sizes are expected constants).
- Do not commit bitstreams, ELF files, or large capture CSVs beyond the
  existing replay fixtures; `.gitignore` already covers `/build`, `/export`,
  logs, `.bin`/`.pdi`.
