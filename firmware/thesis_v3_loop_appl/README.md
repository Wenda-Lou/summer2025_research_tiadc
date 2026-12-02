# thesis_v3_loop_appl

## Hardware time-interleaved joint test

Use only shared broadband dither below the 650 MHz single-channel Nyquist
limit. For the first experiment, load a 500 MHz low-pass copy of the p130
dither-only vector at the usual 2.6 GS/s DAC rate. The filter and the waveform
parameters are not estimator inputs. Keep the tone source off throughout.

Load the new ELF, complete the normal clock/link bring-up and enter:

```text
adc -c
adc -cal skew step 0
adc -cal loop test ti on
```

Check for `LOOP-TEST-TI-SHIFT` near `shift_cps=38462`,
`interleaved=1 phase_fault=0`, and `LOOP-TEST-END result=OK`.
The code is held fixed through the paired measurements. The coarse admission
window is ±0.15 ADC samples and does not score final skew precision.
If the write or its capture/phase verification fails, restart via Vitis and
inspect the diagnostics. The firmware latches the phase fault and does not
issue recovery writes.

Disconnect the terminal from COM5. This command builds a new TI baseline,
injects one combined mismatch and updates all three axes during TRAIN:

```powershell
python tools/board_loop/board_axis_test.py suite --uart COM5 --joint --require-ti --offset-points=16 --gain-points=14 --skew-mode relative --skew-points=2 --train 600 --hold 400 --execute
```

The reported skew is the residual around the 384.6 ps spacing. Read each
axis's separate verdict from the common frozen HOLD. The downloaded A/B
snapshot has `interleaved=1`. For a tone + dither output test, add a tone
below 650 MHz after verifying the TI clock mode. The firmware marked
`ti_output_cancel=1` applies the learned canceller only to the separate
frozen output snapshot. A successful result reports `cancelled/validated`.
Use `--require-ti-cancel` in place of `--require-ti` for tone + dither
verification. It requires the ELF capability before setup and reports
the downloaded snapshot verdict separately from the calibration HOLD.
Dither-only and other unsupported captures pass through with an explicit
non-cancelled status. The nominal output order is A0, B0, A1, B1 at 2.6 GS/s.
Returning to parallel mode requires
`adc -cal loop test ti off` and a fresh baseline. TI mode is opt-in. The
first board corner passed all three frozen HOLD checks with 400/400 frames.
See `docs/AGENTS_HISTORY.md` for the measured residuals and test scope.

2026-11-17 output stage: a completed closed `adc -cal loop N` now acquires one
fresh frame, applies the final frozen gain/offset coefficients, and learns and
subtracts the dither directly from that frame. No reference, waveform geometry,
frequency, or polarity sequence is provided. The output stage supports a
dominant main tone plus stable sparse periodic impulses; its robust tone fit
does not enter calibration feedback. `LOOP-OUTPUT status=cancelled` means both
channels passed validation on other pulse events. Ambiguous/unsupported inputs
retain their corrected samples and report a non-cancelled status.

`adc -cal loop output` reads that stored final A/B snapshot over UART. On the PC:

```powershell
python tools/board_loop/board_signal_output.py --uart COM5 --out calibration_out/signal.csv
```

The CSV/JSON include cancellation status; the downloader also generates/opens
an HTML waveform page in the existing loop viewer (`--no-viewer` skips it).
Existing CSVs can be opened with `tools/board_loop/loop_viewer_export.py`; keep
the same-stem JSON beside the CSV so the viewer can confirm cancellation.
This is one saved frame, not a new continuous PL output path. Ordinary UDP
still reads raw DMA. A new calibration capture invalidates the snapshot.
`loop test run AXIS PRE TRAIN HOLD` creates a snapshot on a separate fresh
frame AFTER HOLD, preserving its frozen state,
manual injection and all original scoring/budgets. `board_loop_log.py` reads an
advertised snapshot automatically and embeds the waveform with the three-stage
curves (`--no-signal` skips the download). Rebuild/download is required. This
stage is offline-tested only.

2026-10-28 current mode: **reference-free dither-only relative calibration**.
Run `adc -cal loop 300` or `adc -cal loop test baseline 600 100`; no `wave`
selection, reference upload, pulse template, or waveform parameters are needed.
The fixed 1.3 GHz ADC clock is hardware metadata, not a signal reference.
Both channels must observe the same broadband dither. Routes are
`dither_spectrum` / `dither_cross_spectrum`; common absolute errors cannot be
identified. The old `wave` command is a compatibility no-op. Older waveform and
template-route instructions below describe historical runs, not this mode.
Native checks pass and the Vitis ELF builds; new-mode hardware validation remains
pending. To save complete records and plots use `tools/board_loop/board_loop_log.py` with
`--uart` and `--cmd`, omitting `--wave`.

The original firmware (`../thesis_v3_500mhz_appl/`) plus one console command,
`adc -cal loop`, which runs the impulse-dither calibration loop **on the
Cortex-A53**. Before this app, the same loop ran only on the host PC
(`calibration_loop/`, Python) and pulled every capture over UDP.

The app keeps every command of the original firmware, including the five-stage
`adc -cal`. Bench-validated 2026-10-14: the closed loop converged at 199.375 MHz
and 399.375 MHz, 300/300 qualified samples each, with every skew transaction
`result=OK` (see [Reference runs](#6-reference-runs-2026-10-14)).

Build details, Vitis traps and the bench checklist are in section 7 of
[`calibration_sim/README.md`](../../calibration_sim/README.md).

Vitis 2025.1 compatibility (2026-10-28): the app's 2025.2 template calls
`print_build_info_target`, absent from a 2025.1 BSP. The user-editable
`src/UserConfig.cmake` includes `cmake/vitis_compat.cmake`, which loads the
selected BSP helpers and supplies only the missing build-information printer.
A newer BSP's native helper takes precedence. The generated main CMakeLists,
platform export, linker script and calibration choices are not patched by this
compatibility hook. A full compile/link with the installed Vitis 2025.1 A53
toolchain now succeeds; the ELF is `build/thesis_v3_loop_appl.elf`.

Update 2026-10-28: `adc -cal loop wave 3` selects the dither-only 32767-code w06
vector, with `dither_mag` gain and fractional `dither_phase` timing. Both the
regular loop and `adc -cal loop test` require this dither route. Wave 3 is the
boot default; tone configurations are refused before any capture or actuation.
Alignment uses only time-domain correlation and pulse templates; no tone fit,
purity, phase or tone-metric function is called. Rebuild/download
the ELF first. This extension passes desktop native and Python replay tests;
the user subsequently ran 300/300 qualified dither-only frames with no rejects
or skew abort. Frozen offset precision and the new logging/export interface
remain unverified on the bench. The single-axis procedure and vector are in
[`CALIBRATION_LIMIT_TEST.md`](../../calibration_loop/CALIBRATION_LIMIT_TEST.md).

For a regular dither-only calibration, load the wave 3 TXT on the DPG, complete
bring-up, then run the single command `adc -cal loop 300` (wave 3 is the boot
default). Wave selection and status queries are optional configuration/diagnostic
commands, not additional calibration stages. The closed loop checks the actuator's zero-step ACK
before capture. Gain uses `dither_mag`, offset uses polarity-decoupled pulse
windows, and skew uses `dither_phase`; raw ADC clipping is rejected. The START
row reports these routes without unused carrier metadata; rows omit `tone_ppm`.
Gain/offset corrections are digital coefficients;
skew moves the hardware delay. `loop test baseline` adds a separate frozen
holdout qualification; it is not required to start the regular calibration.

Normal UART logs show one progress line per 20 accepted frames, important
events/rejections, a last-20 RESULT and final status. Test baseline/run/step now
also default to compact phase/window/summary output. PC tools append a one-shot
`full` option to collect every record while keeping console/log output concise.
Single-axis CSV/JSON/PNG/SVG files distinguish PRE/TRAIN/HOLD and frozen statistics.

For all frame records and automatic plots, close the serial terminal and run
from the repository root (replace COM5 with the actual port):

```powershell
python tools/board_loop/board_loop_log.py --uart COM5 --out calibration_out/dither_run.log
```

The PC sends one calibration command, `adc -cal loop 300 stream`. Every frame
record, including rejects, is saved to CSV as it arrives, without a RAM-history
limit. Bulk data is excluded from the compact human UART log. After validating
row counts/run IDs the PC creates:

- `.csv`: all residuals, coefficients, alignment, clipping and actuator actions.
- `.json`: final state, settings, counts, statistics and plot paths.
- `.png` / `.svg`: the entire trace of three residuals, A/B gain/offset corrections
  and actuator code; all accepted points, 20-frame means and rejection marks.
- `.log`: concise progress/events and results, without bulk data.

CSV/figures use ADC codes, ps and gain coefficients/percent. Feedback-active
residuals are identified explicitly. Reused stems get timestamp suffixes to
preserve previous runs. A timeout retains the CSV records already received.

The optional read-only `adc -cal loop export` snapshot remains available but
is not needed for this workflow. Its RAM snapshot keeps the latest 4000 rows
(~2 MiB) until reset or the next regular loop, with dropped-row accounting.
This snapshot limit does not apply to live PC streaming. Export does not
capture or write hardware. Test commands do not overwrite the regular-run snapshot.

Full streaming/plotting requires the matching new ELF, pyserial and matplotlib.
`--no-export` selects UART progress only. Implementation: `butils_loop_results.c`,
`tools/board_loop/loop_result_export.py`, `tools/board_loop/loop_result_plot.py`. Protocol/plot tests:
`python tools/board_loop/test_loop_result_export.py`; set `LOOP_C_EXPORT_FIXTURE` to a native
test_summary.txt to also decode the actual production C packet.

---

## 1. Old vs new

The old loop runs on the PC and drives the board one command at a time; the
new loop runs entirely on the board after one command. Orange = PC, blue =
board, grey = a link between them.

```mermaid
flowchart LR
    subgraph OLD["OLD: thesis_v3_500mhz_appl + Python loop on the PC"]
        direction TB
        O0["PC: python -m calibration_loop.run_calibration bench"]
        O1["UART, PC to board:<br/>dma -d / dma -w"]
        O2["board: DMA one frame<br/>into RxBufferPtr"]
        O3["UDP, board to PC:<br/>udp ships the frame"]
        O4["PC, Python:<br/>estimate gain, offset, skew<br/>update gain + offset"]
        O5{"20 accepted<br/>frames?"}
        O6["UART, PC to board:<br/>adc -cal skew step +/-1<br/>PC parses SKEW-TXN result=OK"]
        O0 --> O1 --> O2 --> O3 --> O4 --> O5
        O5 -- no --> O1
        O5 -- yes --> O6 --> O1
    end

    subgraph NEW["NEW: thesis_v3_loop_appl, adc -cal loop N"]
        direction TB
        N0["console: adc -cal loop N<br/>one command, then no host"]
        N1["board: board_loop_capture()<br/>called by adc_cal_loop_run()"]
        N2["board: adc_capture_frame()<br/>DMA one frame into RxBufferPtr"]
        N3["board: memcpy RxBufferPtr<br/>no network"]
        N4["board, C:<br/>adc_cal_loop_step()<br/>estimate gain, offset, skew<br/>update gain + offset"]
        N5{"20 accepted<br/>frames?"}
        N6["board: adc_skew_transaction(+/-1)<br/>loop reads ok from a struct"]
        N0 --> N1 --> N2 --> N3 --> N4 --> N5
        N5 -- no --> N1
        N5 -- yes --> N6 --> N1
    end

    OLD ~~~ NEW

    classDef pc fill:#fde2c8,stroke:#c26a1b,color:#222
    classDef board fill:#d6e6fb,stroke:#2f6db5,color:#222
    classDef link fill:#e6e6e6,stroke:#777,color:#222
    class O0,O4,O5 pc
    class O2,N0,N1,N2,N3,N4,N5,N6 board
    class O1,O3,O6 link
```

Unchanged in both ELFs: `adc -cal`, the five-stage pipeline. It is not a loop
over frames; each stage finishes before the next one starts.

```mermaid
flowchart LR
    P1["1 Timing alignment"] --> P2["2 Offset"] --> P3["3 Gain"] --> P4["4 Skew"] --> P5["5 Performance"]
```

| | `adc -cal` (old, still here) | Python host loop (old) | `adc -cal loop N` (new) |
|---|---|---|---|
| Where it runs | A53 | host PC | A53 |
| Algorithm | five stages in sequence; each stage finishes before the next starts | impulse-dither loop: all axes estimated from every frame | same loop as the Python one, ported to C |
| Gain / offset | one stage each | updated every frame | updated every frame |
| Skew | stage 4 | batch decision every 20 frames, max 1 code per move | same |
| Data path | DMA → firmware | DMA → UDP → PC | DMA → `RxBufferPtr` |
| Skew write | firmware | UART command, PC parses `SKEW-TXN` | `adc_skew_transaction()` returns a struct |
| Rejected frames | — | ~20 %, mostly torn UDP frames | 0 of 300 on the bench (no UDP) |
| Code | `adc_calibration_pipeline.c` + `butils_calibration.c` | `calibration_loop/*.py` | `calibration_loop_c/adc_calibration_loop.c` + `butils_loop.c` |

`calibration_loop_c` reproduces the Python loop. It is checked against it by
`calibration_sim --run-loop-tests` and the `--loop-golden` replay, and on live
data (board `loop open 20` against host `probe`, same state: margin 17.0 / 17.4,
skew +171.6 / +172.0 ps).

---

## 2. Where the code lives

```mermaid
flowchart TB
    subgraph APP["firmware/thesis_v3_loop_appl (this folder, board-only)"]
        BU["butils.c<br/>copy of the original, 3 changes:<br/>adc_skew_transaction(), loop dispatch, include"]
        BL["butils_loop.c<br/>board adapter: hooks, console, printing"]
        LW["loop_waveform.h<br/>table of known DPG vectors"]
    end
    subgraph LC["calibration_loop_c (BSP-free, also built into calibration_sim)"]
        L["adc_calibration_loop.c<br/>de-framing, estimator, LMS update, batch skew decision"]
    end
    subgraph ORIG["../thesis_v3_500mhz_appl (referenced, not copied)"]
        M["main.c, butils_calibration.c, baxidma.c,<br/>bjesdlink.c, ad9695*.c, ethernet.c, ..."]
    end

    BU -- "includes at end of file" --> BL
    BL --> LW
    BL -- "adc_cal_loop_run(capture hook, request_steps hook)" --> L
    L -. "calls the hooks" .-> BL
    BU --> M
    BL --> M
```

- **Shared sources are referenced, not copied.** `src/UserConfig.cmake` points
  at `../../thesis_v3_500mhz_appl/*.c`, so any change there changes this ELF too.
- **`butils.c` is a copy.** A change to the original `butils.c` must be merged
  here by hand.
- **The loop knows nothing about the board.** It gets frames and moves the skew
  only through two function pointers, so the same file runs in `calibration_sim`.

---

## 3. One run of `adc -cal loop 300`

```mermaid
sequenceDiagram
    participant U as UART console
    participant B as butils_loop.c
    participant L as adc_calibration_loop.c
    participant H as DMA + JESD + AD9695
    U->>B: adc -cal loop 300
    B->>H: adc_skew_transaction(0)<br/>learn the actuator code
    H-->>B: ok, code_after
    B->>U: LOOP-SKEW-TXN steps=+0 ... / LOOP-START
    loop until 300 qualified samples (or 20 rejects in a row)
        L->>B: capture hook
        B->>H: adc_capture_frame()
        H-->>B: fresh frame (generation advanced)
        B-->>L: 4095 bytes
        Note over L: prepare, correct, estimate,<br/>accept/reject, update gain+offset
        opt every 20th accepted frame, batch error outside the 10 ps deadband
            L->>B: request_steps(+1 or -1)
            B->>H: adc_skew_transaction()<br/>write, JESD reset, warm-up, fresh check
            H-->>B: ok, code_after
            B-->>L: ack
        end
        L->>B: row callback
        B->>B: save row in RAM
        opt every 20 accepted frames, event or rejection
            B->>U: progress / diagnostic
        end
    end
    B->>U: LOOP-END + LOOP-STATUS
```

---

## 4. The important parts of the C code

### 4.1 What happens to each frame

```mermaid
flowchart TD
    A["board_loop_capture()<br/>DMA one frame, refuse a stale buffer"] --> B["adc_cal_loop_prepare_capture()<br/>unpack words, pick the A/B split by correlation, align n0"]
    B --> C["state_apply()<br/>apply current gain and offset corrections"]
    C --> D["adc_cal_loop_estimate_block()<br/>per channel: tone fit, dither windows,<br/>gain, offset, skew"]
    D --> E{"reject_reason()"}
    E -- "rejected" --> R["row logged with reason<br/>does not count toward N"]
    E -- "accepted" --> F["adc_cal_loop_state_update()<br/>offset and gain LMS step, every frame"]
    F --> G["skew_decision()<br/>add the frame to the batch"]
    G --> Q{"20 frames<br/>in the batch?"}
    Q -- no --> NX["next capture"]
    Q -- yes --> S["adc_cal_loop_skew_batch()<br/>batch mean, outliers dropped"]
    S --> DC{"last move shifted the error<br/>the predicted way?"}
    DC -- no --> X["skew_abort = 1<br/>skew latched off for the run"]
    DC -- yes --> DB{"error outside<br/>the deadband?"}
    DB -- no --> NX
    DB -- yes --> MV["request_steps(+/-1)<br/>adc_skew_transaction()"]
    MV --> AK{"ACK ok?"}
    AK -- no --> X
    AK -- yes --> NX
```

The gain and offset loops keep running after `skew_abort`, because they only
change the digital correction state.

### 4.2 Functions to read, in order

**Board side (this folder)**

| Function | File | What it does |
|---|---|---|
| `handle_adc_loop_cmd()` | [butils_loop.c](butils_loop.c) | parses `adc -cal loop N / open N / status / export / wave K` |
| `board_loop_run()` | [butils_loop.c:203](butils_loop.c#L203) | loads the waveform config, zero-step transaction (closed only), `adc_cal_loop_init()`, `adc_cal_loop_run()`, prints `LOOP-END` |
| `board_loop_capture()` | [butils_loop.c:104](butils_loop.c#L104) | capture hook: `adc_capture_frame()`, checks `dma_capture_generation()` advanced, copies `RxBufferPtr` |
| `board_loop_request_steps()` | [butils_loop.c:130](butils_loop.c#L130) | skew hook: calls `adc_skew_transaction()`, returns its `ok` and `code_after` as the ACK |
| `board_loop_on_row()` | [butils_loop.c](butils_loop.c) | records every row, prints 20-frame progress and important events/rejections |
| result recorder/exporter | [butils_loop_results.c](butils_loop_results.c) | bounded RAM history, final snapshot and read-only CSV transport |
| `adc_skew_transaction()` | [butils.c:3402](butils.c#L3402) | the single sanctioned skew write: neutral init if needed → write + readback → warm-up capture → fresh-frame check |
| `loop` dispatch | [butils.c:2910](butils.c#L2910) | `adc -cal loop ...` → `handle_adc_loop_cmd()` |
| include of the adapter | [butils.c:3634](butils.c#L3634) | `#define BUTILS_LOOP_FRAGMENT 1` + `#include "butils_loop.c"` |
| `k_loop_waveforms[]` | [loop_waveform.h](loop_waveform.h) | known DPG vectors: 0 = 199.375 MHz, 1 = 399.375 MHz |

**Loop algorithm (`calibration_loop_c/adc_calibration_loop.c`)**

| Function | Line | What it does |
|---|---|---|
| `adc_cal_loop_run()` | [1656](../../calibration_loop_c/adc_calibration_loop.c#L1656) | outer loop: capture → step until N qualified; stops after 20 rejects in a row or 3 capture failures |
| `adc_cal_loop_step()` | [1591](../../calibration_loop_c/adc_calibration_loop.c#L1591) | one frame, the flowchart above |
| `adc_cal_loop_prepare_capture()` | [569](../../calibration_loop_c/adc_calibration_loop.c#L569) | de-framing and alignment (`n0`, `rotation`, `align_margin`) |
| `adc_cal_loop_estimate_block()` | [976](../../calibration_loop_c/adc_calibration_loop.c#L976) | the estimator: gain, offset, skew for both channels |
| `reject_reason()` | [1548](../../calibration_loop_c/adc_calibration_loop.c#L1548) | acceptance filter: margin < 6, < 2 events, NaN, skew > 0.25 sample, gain off by > 20 % |
| `adc_cal_loop_state_update()` | [1216](../../calibration_loop_c/adc_calibration_loop.c#L1216) | LMS update of `offset_a/b` and `gain_corr_a/b` |
| `skew_decision()` | [1400](../../calibration_loop_c/adc_calibration_loop.c#L1400) | batch, yield check, direction check, deadband, move, ACK |
| `adc_cal_loop_error_to_steps()` | [1277](../../calibration_loop_c/adc_calibration_loop.c#L1277) | error → 0 or ±1 code, respects code limits |

The core of the update, gain/offset every frame:

```c
state->offset_a += mu_offset * e_off_a / gain_corr_a;        /* same for B */
const double mean_g = 0.5 * (ga + gb);                       /* tone amplitudes */
state->gain_corr_a *= 1.0 + mu_gain * (mean_g / ga - 1.0);
state->gain_corr_b *= 1.0 + mu_gain * (mean_g / gb - 1.0);
```

and the skew move, once per batch:

```c
steps = (int)nearbyint(-error_ps / step_ps);   /* clamped to -1..+1, 0 inside the deadband */
loop->act.request_steps(ctx, steps, &ack);     /* -> adc_skew_transaction() */
if (!ack.ok) { skew_abort = 1; }               /* a failed ACK latches skew off */
```

### 4.3 Defaults

| Parameter | Value | Where |
|---|---|---|
| `mu_offset`, `mu_gain` | 0.35 | `adc_cal_loop_default_state()` |
| gain observable | tone ratio | `adc_cal_loop_default_options()` |
| skew batch | 20 frames, min yield 0.4 | `adc_cal_loop_default_options()` |
| direction tolerance | 8 ps | `adc_cal_loop_default_options()` |
| deadband | 10 ps | `adc_cal_loop_default_actuator()` |
| `step_ps` | 19.1 ps/code (only sizes the move; every move is clamped to 1 code) | `adc_cal_loop_default_actuator()` |
| code range | 0..48 | `adc_cal_loop_default_actuator()` |
| min alignment margin | 6.0 | `adc_cal_loop_default_options()` |
| stop after | 20 consecutive rejects | `adc_cal_loop_default_options()` |
| N | 1..2000 | `BOARD_LOOP_MAX_SAMPLES`, `butils_loop.c` |

All of these are compiled in. Changing one means rebuilding the ELF.

---

## 5. Running the loop and recording a log

`adc -cal loop test run all PRE TRAIN HOLD` (status `joint_run=1`) is the joint
form: offset, IFC and park may all be injected on one channel, TRAIN updates
every axis and freezes both training means, HOLD stays frozen. Offline (sim
spies and physics matrix) only; not bench-validated.

For isolated offset/gain/skew limits, register perturbations, paired clock steps
and frozen independent holdout, use `adc -cal loop test help` and
[`CALIBRATION_LIMIT_TEST.md`](../../calibration_loop/CALIBRATION_LIMIT_TEST.md).
The experiment configuration is runtime-selectable; ordinary `loop N` and
`loop open N` retain their defaults. `open` still learns gain and offset.

### 5.1 Console commands

```
adc -cal loop wave [K]   list/select the DPG vector (3 at boot; dither-only 2/3)
adc -cal loop open N     N qualified samples, skew measured only (no actuator writes)
adc -cal loop N          N qualified samples, closed loop (skew moves, ACK-checked)
adc -cal loop status     state of the last run
adc -cal loop [help]     usage
```

### 5.2 Before every run

1. Load this ELF, then do the usual bring-up.
2. Load `waveforms/dither_only/w06adc_e04_t04_amp32767_dither_only.txt` on the DPG
   and select `--wave 3`. The DAC/ADC rates must remain 2.6/1.3 GS/s.
   The 32767-code w06 geometry and polarity table must match `loop_waveform.h`.
   Legacy tone vectors and other dither geometries are not interchangeable.
3. After a firmware reload, initialise the actuator once on the console:
   `adc -cal skew step 0`. Expect `neutral_initialized=YES` and code 24.
4. **Close the serial terminal** (Tera Term, PuTTY, the Vitis serial monitor).
   The logging script needs the COM port to itself.
5. Use `COM5` for the current bench console.
   Check Device Manager on another PC.

### 5.3 Run with a log

Run from the **repository root**, with `pyserial` installed (`pip install pyserial`):

```powershell
cd C:\TIDIAC\summer2025_research_tiadc

# quick check, no actuator writes (~20 s)
python tools/board_loop/board_loop_log.py --uart COM5 --wave 3 --cmd "adc -cal loop open 20" --out calibration_out/closed_loop/open20_dither.log

# full closed loop, 300 samples; duration depends on the estimator/bench
python tools/board_loop/board_loop_log.py --uart COM5 --wave 3 --cmd "adc -cal loop 300" --out calibration_out/closed_loop/run_dither_board.log
```

What [`tools/board_loop/board_loop_log.py`](../../tools/board_loop/board_loop_log.py) does:

1. Opens the port at 115200 baud.
2. With `--wave K`, sends `adc -cal loop wave K` and waits for `LOOP-WAVE`.
3. Sends `--cmd` (default `adc -cal loop 300`), prints compact progress and saves all UART lines.
4. At `LOOP-STATUS`, automatically reads `loop export` when supported, then writes CSV/JSON.
   Older verbose rows can be converted directly. Errors/timeouts retain the UART log.

Exit code 0 requires a completed, healthy run and complete history for automatic
exports. Incomplete runs can still produce diagnostic CSV/JSON with exit 1.
Transport errors/timeouts retain `# STOPPED: error` or `# STOPPED: timeout` in the log.

### 5.4 Where the log goes

| Case | Location |
|---|---|
| `--out <path>` given | that path, relative to the directory you ran the command from. Missing folders are created. |
| `--out` omitted | `calibration_out/board_loop_<YYYYMMDD_HHMMSS>.log`, relative to the current directory |
| convention for kept runs | `calibration_out/closed_loop/<stem>.log`, e.g. `run7_board_w06.log` |

Run from the repository root, or the default lands in a `calibration_out/` under
whatever folder you are in. Use a new stem for every run: the script overwrites
an existing file without asking.

The plain-text header contains `# cmd:`, `# port:` and `# start:`. Optional
waveform selection output and the UART transcript follow it. Matching
`.csv`/`.json` files are written beside it unless `--no-export` is used.

### 5.5 Reading the log

```
LOOP-SKEW-TXN steps=+0 result=OK code_after=... stage=-
LOOP-START mode=closed samples=300 waveform=w06adc_e04_t04_amp32767_dither_only ... export=1 run_id=...
LOOP-PROGRESS accepted=20/300 window=20 code=... gain_ppm=... offset_mc=... skew_cps=...
...
LOOP-PROGRESS accepted=300/300 window=20 code=... gain_ppm=... offset_mc=... skew_cps=...
LOOP-RESULT window=20 feedback=active gain_ppm=... gain_sd_ppm=... offset_mc=... offset_sd_mc=... skew_cps=... skew_sd_cps=...
...
LOOP-END qualified=300/300 captures=... rejected=... code=... skew_abort=0 elapsed_ms=... compute_ms_avg=...
LOOP-STATUS mode=closed waveform=... qualified=300 captures=... rejected=... code=... ...
```

`xil_printf` has no floating point, so values are scaled integers, or `nan`.

| Field | Meaning | Converged value |
|---|---|---|
| `gain_ppm` in PROGRESS/RESULT | controlled dither magnitude ratio error × 1e6; signed window mean | near 0 |
| `offset_mc` in PROGRESS/RESULT | signed offset residual mean × 1000 ADC codes | near 0 |
| `*_sd_*` in RESULT | sample SD, same scaling as the corresponding mean | reported, not a bias |
| `st` in diagnostic/test rows | `ok` or the reject reason (`margin`, `events`, `a_nan`, `b_nan`, `skew_range`, `gain_range`, `capture`, `clipping`) | `ok` |
| `margin_x100` | alignment margin × 100 | ~1700 for `w06`; much lower means the wrong vector |
| `used_gain_ppm` in diagnostic/test rows | controlled dither magnitude ratio error × 1e6 | near 0 |
| `gain_ppm` in diagnostic/test rows | older pulse-window gain cross-check | not the controlled magnitude observable |
| `doff_mc` | (offset_B − offset_A) × 1000, in codes | → 0 |
| `skew_cps` | skew in 0.01 ps (`-706` = −7.06 ps) | inside ±1000 |
| `corr_*_ppm`, `off*_mc` | applied gain correction − 1 (ppm), offset state × 1000 | settle |
| `batch=u/n bmean_cps act=` | only on a batch decision: frames used, batch mean, action (`move:OK±1`, `inside-deadband`, `abort-direction`, ...) | `inside-deadband` |

Things to check first:

- **`LOOP-START`**: `waveform=` matches the dither-only vector on the DPG.
- **`LOOP-END`**: `skew_abort=0`, `qualified=N/N`.
- **Skew transactions**: every `LOOP-SKEW-TXN` has `result=OK`.
- **Actuator code**: `code=-1` in an open run means the actuator was not
  initialised. Run `adc -cal skew step 0`.

---

## 6. Reference runs (2026-10-14)

Both runs: `adc -cal loop 300`, closed loop, tone route, `w06` pulse (edge 4 /
top 4 DAC samples, 5190 LSB), logged with `tools/board_loop/board_loop_log.py`. The
firmware was reloaded (a new bring-up) between the two runs.

### 6.1 Summary

| | 199.375 MHz | 399.375 MHz |
|---|---|---|
| Log | `calibration_out/closed_loop/run7_board_w06.log` | `calibration_out/closed_loop/run8_board_f399.log` |
| DPG vector / `--wave` | `w06adc_e04_t04_amp5190_tone_m1p5` / 0 | `w06adc_e04_t04_amp5190_tone_m1p5_f399p375` / 1 |
| Start | 2026-10-14 16:14:06 | 2026-10-14 16:38:42 |
| Qualified / captures / rejected | 300 / 300 / 0 | 300 / 300 / 0 |
| Skew moves | 11 × −1, all `result=OK` | 11 × −1, all `result=OK` |
| Code | 23 → 12 | 24 → 13 |
| First batch mean skew | +174.6 ps | +83.5 ps |
| Final batch mean skew | −7.1 ps (held 4 batches) | +5.6 ps (held 4 batches) |
| `skew_abort` | 0 | 0 |
| Skew, last 80 frames | −7.06 ± 0.05 ps (per frame 0.42 ps) | +5.62 ± 0.08 ps (per frame 0.74 ps) |
| Tone ratio B/A, last 80 frames | 0.999973 ± 0.000049 | 0.99989 ± 0.00024 |
| dOffset B−A, last 80 frames | +0.01 ± 0.17 codes | +0.04 ± 0.15 codes |
| Skew scatter, first 20 frames | 14.2 ps | 16.6 ps |
| Final `corr_a` / `corr_b` | +8425 / −6998 ppm | +7429 / +3409 ppm |
| Final `offa` / `offb` | −5.845 / −11.160 codes | −3.056 / −8.285 codes |
| Elapsed / A53 compute per frame | 236.2 s / 0.678 s | 235.4 s / 0.676 s |
| Average step over the run | 16.5 ps/code | 7.1 ps/code |

`±` is the standard error of the mean over the last 80 frames (iterations
220–299); "per frame" is the standard deviation.

### 6.2 Batch decisions, 199.375 MHz (`run7_board_w06.log`)

Columns, per batch of 20 frames:

- **Skew**: the batch mean the decision used, in ps, with the number of frames
  that survived the outlier filter.
- **Gain: tone B/A** and **Offset: B−A**: the residual mismatch, i.e. what the
  estimator still sees *after* the current correction is applied (mean of the
  20 frames' `tone_ppm` and `doff_mc`). Converged = 1.00000 and 0.
- **Gain corr B/A applied** and **Offset B−A learned**: the correction state at
  the end of the batch, `gain_corr_b / gain_corr_a` and `offset_b − offset_a`
  in codes (`corr_*_ppm`, `off*_mc`). These are what the loop has learned about
  the native mismatch; the correction is `(raw − offset) · gain_corr`.

| Batch | Iterations | Skew, batch mean (used) | Gain: tone B/A | Offset: B−A | Gain corr B/A applied | Offset B−A learned | Action | Code after |
|---|---|---|---|---|---|---|---|---|
| 1 | 0–19 | +174.59 ps (19/20) | 1.00190 | −0.64 | 0.98727 | −4.49 | move −1, OK | 22 |
| 2 | 20–39 | +157.68 ps (20/20) | 0.99916 | −0.02 | 0.99336 | −4.55 | move −1, OK | 21 |
| 3 | 40–59 | +146.71 ps (20/20) | 1.00153 | −0.19 | 0.98306 | −5.85 | move −1, OK | 20 |
| 4 | 60–79 | +132.47 ps (20/20) | 1.00061 | +0.30 | 0.97911 | −3.74 | move −1, OK | 19 |
| 5 | 80–99 | +112.68 ps (20/20) | 0.99901 | −0.08 | 0.98601 | −4.31 | move −1, OK | 18 |
| 6 | 100–119 | +94.13 ps (20/20) | 0.99988 | −0.04 | 0.98696 | −4.55 | move −1, OK | 17 |
| 7 | 120–139 | +83.83 ps (19/20) | 1.00088 | +0.04 | 0.98096 | −4.27 | move −1, OK | 16 |
| 8 | 140–159 | +66.19 ps (20/20) | 0.99987 | −0.19 | 0.98191 | −5.58 | move −1, OK | 15 |
| 9 | 160–179 | +49.45 ps (18/20) | 0.99997 | −0.05 | 0.98214 | −6.01 | move −1, OK | 14 |
| 10 | 180–199 | +29.55 ps (20/20) | 0.99994 | −0.03 | 0.98259 | −6.28 | move −1, OK | 13 |
| 11 | 200–219 | +10.93 ps (19/20) | 0.99980 | +0.10 | 0.98396 | −5.57 | move −1, OK | 12 |
| 12 | 220–239 | −7.11 ps (20/20) | 0.99984 | +0.04 | 0.98507 | −5.22 | inside deadband | 12 |
| 13 | 240–259 | −7.12 ps (20/20) | 1.00004 | +0.07 | 0.98477 | −4.81 | inside deadband | 12 |
| 14 | 260–279 | −6.87 ps (20/20) | 0.99998 | −0.23 | 0.98490 | −6.46 | inside deadband | 12 |
| 15 | 280–299 | −7.15 ps (20/20) | 1.00003 | +0.16 | 0.98471 | −5.32 | inside deadband | 12 |

### 6.3 Batch decisions, 399.375 MHz (`run8_board_f399.log`)

| Batch | Iterations | Skew, batch mean (used) | Gain: tone B/A | Offset: B−A | Gain corr B/A applied | Offset B−A learned | Action | Code after |
|---|---|---|---|---|---|---|---|---|
| 1 | 0–19 | +83.51 ps (20/20) | 1.00794 | −0.67 | 0.94906 | −4.85 | move −1, OK | 23 |
| 2 | 20–39 | +78.95 ps (20/20) | 0.99659 | −0.22 | 0.97413 | −6.30 | move −1, OK | 22 |
| 3 | 40–59 | +68.69 ps (17/20) | 1.00280 | +0.09 | 0.95746 | −5.63 | move −1, OK | 21 |
| 4 | 60–79 | +60.56 ps (20/20) | 0.99892 | −0.33 | 0.96588 | −7.91 | move −1, OK | 20 |
| 5 | 80–99 | +53.24 ps (19/20) | 0.99865 | +0.02 | 0.97607 | −7.83 | move −1, OK | 19 |
| 6 | 100–119 | +49.94 ps (20/20) | 1.00230 | +0.05 | 0.96148 | −7.61 | move −1, OK | 18 |
| 7 | 120–139 | +44.29 ps (19/20) | 0.99806 | +0.00 | 0.97538 | −7.39 | move −1, OK | 17 |
| 8 | 140–159 | +32.86 ps (19/20) | 0.99890 | +0.12 | 0.98344 | −6.62 | move −1, OK | 16 |
| 9 | 160–179 | +26.96 ps (20/20) | 0.99963 | −0.12 | 0.98630 | −7.50 | move −1, OK | 15 |
| 10 | 180–199 | +20.33 ps (20/20) | 0.99970 | +0.20 | 0.98856 | −6.13 | move −1, OK | 14 |
| 11 | 200–219 | +12.57 ps (20/20) | 0.99938 | −0.01 | 0.99294 | −6.26 | move −1, OK | 13 |
| 12 | 220–239 | +5.50 ps (20/20) | 0.99927 | +0.08 | 0.99805 | −5.73 | inside deadband | 13 |
| 13 | 240–259 | +5.69 ps (20/20) | 1.00000 | +0.30 | 0.99806 | −3.66 | inside deadband | 13 |
| 14 | 260–279 | +5.73 ps (20/20) | 0.99983 | −0.37 | 0.99925 | −6.26 | inside deadband | 13 |
| 15 | 280–299 | +5.56 ps (20/20) | 1.00047 | +0.15 | 0.99601 | −5.23 | inside deadband | 13 |

### 6.4 Notes

- **300 samples = 15 batches = at most 15 skew moves.** Both runs needed 11 and
  had 80 frames left at the end. If the starting error needs more codes than
  that, run more samples (`adc -cal loop 600`), or park closer first with
  `tools/skew/skew_park.py --verify-frames 0`.
- **Gain and offset converge in the first batch; skew takes eleven.** The
  residual columns are within 0.8 % (gain) and 0.7 codes (offset) of zero from
  batch 1 on, because `mu = 0.35` per frame settles in ~10 frames. The *learned*
  columns keep moving: the offset by about ±1 code from batch to batch (per-frame
  noise ~1.5 codes times `mu`), and at 399 MHz the gain correction followed the
  skew, 0.949 → 0.998 as the skew went +84 → +6 ps. The converged values match
  the native mismatch (gain B/A 1.0154 at 199 MHz and 1.0020 at 399 MHz, offset
  B−A about −4 to −5 codes), so read gain and offset from the last batches.
- **Per-frame scatter shrinks with |skew|.** At 199 MHz the skew scatter fell
  from 14.2 ps to 0.42 ps as the skew went from +175 ps to −7 ps. A noisy
  open-loop reading at large skew does not by itself mean the bench is noisy.
- **399 MHz stopped at +5.6 ps.** One more code (~7 ps at this tone) would
  have reached about −1.5 ps. The 10 ps deadband is wider than the step here;
  a deadband of about half a step would take it. Not changed yet.
- **The two tones agree on the zero, not on the step.** The null interpolates
  to code ~12.4 at 199 MHz and ~12.2 at 399 MHz, but the step is 16.5 against
  7.1 ps/code, i.e. both read ~0.21 rad at code 24. That looks like a constant
  phase rather than a pure delay. Because of the reload between the runs this
  is not yet separated from bring-up drift; the test is `loop open 20` with
  `--wave 0` and `--wave 1` in one bring-up, switching only the DPG vector.
- **The working point depends on the bring-up.** This bring-up nulls near code
  12 (the loop walks down); the September sessions nulled near 35 (walked up).
  Compare runs across bring-ups with that in mind.
