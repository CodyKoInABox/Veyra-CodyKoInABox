# Measurement harness

Agents use this directory to repeat the same calculations before and after a change. The process only reads the files you pass and only writes under `--work-dir`. It does not launch Veyra, open a user configuration directory, or change the driver, clocks, persistence, or capture format.

The GPU calculations mirror the product:

- `graphExecutionSpanMs` in `include/veyra/diagnostics/FrameMetrics.h`
- `enhancementProcessingMs` in `include/veyra/diagnostics/EnhancementProcessingTime.h`
- the P95 of `veyra::engine::TimingWindow` in `include/veyra/engine/TimingWindow.h`
- BT.709 luma and 8×8 SSIM from `scripts/acceptance/sr-visual-metrics.py`
- the `veyra-frame-trace/1` CSV read by `tools/frame_analyzer/veyra_frame_analyzer.py`

The report is written as `report.json`, schema `veyra-measurement-harness/1`.

## Quick start

**Original Veyra vs this fork, easiest route:** in the app, open Settings > Compare with original. Choose the original `veyra_qml_ui.exe`, press **Open original** and **Measure**, close it, then press **Measure this build**. The page shows both sides and the difference, and writes a session folder in `Documents\Veyra Compare\` in the layout below. The app samples per-process CPU and working set and a query-only `nvidia-smi` row once a second. When PresentMon is installed, it also records PresentMon.

**End-to-end delay (controller to screen) for both apps:** at the bottom of the same page, the **Slow-motion delay test** reads a phone slow-motion clip per app, finds each press and the first screen change after it, and writes the trials you keep to `<side>/photon-camera.csv`. That fills `phone_camera_click_to_photon_ms` in the table and in `compare-hosts`. See [docs/SLOWMO_DELAY_TEST.md](../../docs/SLOWMO_DELAY_TEST.md).

**Same thing from a terminal**, in one command (60 s per side by default):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\measurement_harness\compare-veyra.ps1 `
  -OriginalExe 'C:\Program Files\Veyra\veyra_qml_ui.exe' -ForkExe 'D:\VeyraFork\veyra_qml_ui.exe'
```

`compare-veyra.ps1` opens each install (unless `-NoLaunch` is passed) and waits for Enter so you can set up the same input. It then runs `collect-compare.ps1` for the original and for the fork, and writes and opens `host-compare.md`. Options: `-Seconds`, `-WorkDir`, `-PresentMon`, `-StartDelay`, `-NoOpen`, `-Python`.

**Full report for any session folder** (from the app or the script). `--original` and `--fork` default to `<work-dir>/original` and `<work-dir>/fork`:

```powershell
py -3 tools\measurement_harness\harness.py compare-hosts --work-dir "C:\Users\me\Documents\Veyra Compare\2026-12-06_10-00-00"
```

**Picture quality, original vs this fork.** The same page has a *Picture quality* section. Pause the game, then with the original Veyra showing the paused frame press **Grab original**, bring its video to the front during the start delay, close it, start the capture in this build on the same frame and press **Grab this build** (close Settings during the countdown). Each grab reads six frames of the program's window from the screen with DXGI Desktop Duplication, keeps the one most like the others and writes `image-quality/original.png` / `fork.png`. With both there the app scales the larger grab to the smaller size, finds the integer offset with the best normalised cross-correlation (±24 px), crops to the overlap and writes `aligned-original.png`, `aligned-fork.png`, `difference.png`, `image-quality.json` (schema `veyra-image-quality/1`, also embedded under `image_quality` in `in-app-compare.json` and `host-compare.json`) and `image-quality.md`.

Numbers: Gaussian SSIM (11×11, σ 1.5) and PSNR on BT.709 coded luma, changed pixels (> 3 levels), and per picture the Laplacian variance (sharpness), mean Sobel gradient (edge strength), Immerkær noise estimate, mean luma, luma standard deviation, Hasler–Süsstrunk colourfulness and clipped / crushed pixel shares. A change counts only above the unit floor, 2% and the frame-to-frame spread of both grabs. They are proxies, not perceived quality: SSIM/PSNR say how alike the pictures are, not which is better; sharpness also rises with over-sharpening, and the noise estimate counts fine texture. Desktop Duplication shows what Windows composes, so a difference made only by the display hardware's own scaler (PresentMon "Hardware Composed") may not appear. On an HDR desktop the PNGs are PQ-coded.

Recompute a session's numbers (Pillow reads the PNGs; `--original`/`--fork` also take P6 PPM):

```powershell
py -3 tools\measurement_harness\harness.py image-quality --work-dir "C:\Users\me\Documents\Veyra Compare\2026-12-07_10-00-00"
```

It writes `image-quality/image-quality-check.json` with an `app_agreement` block against the app's file. The rules live in `include/veyra/diagnostics/ImageQuality.h` and `image_compare.py`; `tests/unit/ImageQualityTests.cpp` and `test_harness.py` check both against the same values.

The rest of this file defines every number, as well as the trace, log, and image tools.

## How to run

From the repository root, with Python 3.10+ and NumPy:

```bash
python3 tools/measurement_harness/test_harness.py
python3 tools/measurement_harness/harness.py self-check --work-dir /tmp/veyra-measure-self-check
python3 tools/measurement_harness/harness.py measure \
  --work-dir /tmp/veyra-measure-run \
  --trace /path/private/frames.csv \
  --log /path/private/veyra.log \
  --telemetry /path/private/telemetry.csv \
  --reference /path/private/reference.ppm \
  --candidate /path/private/candidate.ppm
python3 tools/measurement_harness/harness.py export-run \
  --work-dir /tmp/veyra-latency-run \
  --input /path/private/diagnostic \
  --warmup 0
python3 tools/measurement_harness/harness.py compare-runs \
  --work-dir /tmp/veyra-latency-compare \
  --before /tmp/veyra-latency-before/latency-run.json \
  --after /tmp/veyra-latency-after/latency-run.json
python3 tools/measurement_harness/harness.py compare-hosts \
  --work-dir /tmp/veyra-host-compare \
  --original /tmp/veyra-host/original \
  --fork /tmp/veyra-host/fork
```

`--work-dir` must be absolute, outside the source tree, outside bare `/tmp`, `/etc`, `/usr`, `/proc`, `/sys`, and the home directory, and must not contain `AppData`, `Program Files`, or `VeyraVirtualCamera` in the path. The harness creates the directory mode `0700` and replaces `report.json` by rename. Inputs may be read from elsewhere; output never goes next to them.

Each test run stays under 300 seconds. The self-check spends about 150–200 ms in a loop only so the CPU meter moves, and marks `synthetic: true`. Those numbers are an arithmetic proof, not a board or game measurement.

Images accept binary P6 PPM with maxval 255. PNG is accepted only if Pillow is installed. This cloud image has NumPy and does not have Pillow.

## What each number means

### Frame latency (`frame_latency`)

Taken from the private trace. The host clock has 10 million ticks per second. The existing analyzer builds the intervals; the harness only copies the keys below and leaves the definition on that side.

| Field | Meaning |
| --- | --- |
| `output/ingress_to_present_return` | From the arrival stamp to Present return. Software latency. |
| `output/process_to_present_return` | From the engine process stamp to Present return. |
| `output/present_api` | Time inside the Present call, from entry to return. |
| `output/observed_ready_to_present` | From the CPU “ready” observation to Present entry. The GPU may have finished earlier. |
| `output/source_a_to_present_return` | From the A endpoint of the pair arriving until this Present. Includes the pair wait. |
| `output/present_entry_interval` | Interval between successive Present entries. |
| `output/present_return_interval` | Interval between Present returns. |
| `output/real_present_entry_interval` | The same interval, real frames only. |
| `source/ingress_interval` | Interval between accepted source arrivals. |
| `source/ingress_to_process` | From arrival to the process stamp. |
| `source/graph_submit` | Milliseconds recorded on the single `Submitted` event. |
| `source/decode_ready_to_process` | From the decode stamp to process, when both exist. |

`rate_fps` is the inverse of the mean of those intervals over the steady stretch. It is not a panel rate.

`--warmup` drops the first seconds of each session. Here the default is 0 so a short trace still produces a number. The standalone analyzer uses 2 seconds:

```bash
python3 tools/frame_analyzer/veyra_frame_analyzer.py frames.csv --output-dir /tmp/veyra-measure-run/analyzer
```

The linear distribution (`min`, `mean`, `p50`, `p95`, `p99`, `max`) is the analyzer's. `timing_window_p95` is the `(n - 1) * 95 / 100` index of `TimingWindow`, without the 1200-sample window and without age expiry. An empty list becomes `null`. In the app, an empty window returns 0, and that 0 is not a measured duration. The live window is also not cleared when the configuration revision changes; an old log line may still carry the previous configuration.

### Stage time (`stage_time`)

Each `Gpu` event with a stage name enters `per_stage_ms` via the trace `ms` field.

`enhancement_processing_ms` merges the ticks of Flow, Sr, Nr, NrLayer0–3, Residual, FgBatch, Aa, Beauty, BeautyDetect, and HUD. Overlapping or abutting intervals count once. Color must be `Measured`; if every enhancement stage was off, the value is 0. Fg1–Fg7, ColorNode, VideoDenoise, Blit, and VideoHdr stay out of that sum. An `Unavailable` stage or a mismatched frequency nulls the whole frame.

`graph_execution_span_ms` is the earliest begin to the latest end of stages measured strictly before Blit (Color through VideoDenoise), on the same queue clock. The gap between two stages enters that envelope; enhancement does not fill gaps. Blit, VideoHdr, layers, nodes, and HUD do not stretch the envelope, even if their tick runs past the end. A mismatched frequency or an inverted interval nulls the envelope.

Summing stage `ms` values double-counts the NR layer that is already inside the Nr slot. The self-check locks the case: Nr 3 ms with nested NrLayer0 of 2 ms plus Flow 1 ms yields enhancement 4 ms, and the envelope with Color 1 ms yields 5 ms. The 0.2 ms Blit stays outside.

The stage name is authoritative. The old numeric list inside `veyra_frame_analyzer.py` (`GPU_STAGES`, comment from commit `c6633121`) has no `VideoDenoise`, so the Blit index there is one unit smaller. A new trace records the name. The `test_legacy_numeric_stage_ids_are_shifted` test fails if those two lists coincide again without someone updating this text.

### Image quality (`image_quality`)

Error between two images you supply, at the same size.

| Field | Meaning |
| --- | --- |
| `changed_pixels` | Pixels where any RGB channel differs. |
| `max_channel_diff` | Largest absolute channel difference, in 8-bit levels. |
| `mae_rgb`, `mse_rgb`, `psnr_rgb` | Mean absolute error, mean squared error, and PSNR across the three channels. |
| `mse_y`, `psnr_y`, `mae_y` | The same on coded BT.709 luma (`0.2126, 0.7152, 0.0722`), without converting to linear light. |
| `psnr_y_capped_100` | Same as `psnr_y`, except identical luma becomes 100, the number printed by `sr-visual-metrics.py`. `psnr_y` is `null` in that case. |
| `ssim8x8` | Population SSIM on 8×8 blocks without a Gaussian window, with C1 `6.5025` and C2 `58.5225`. An image smaller than 8×8 leaves the field `null`. |
| `gradient_mae_y` | Mean absolute difference of the luma gradient, as in the SR script. |

This describes distance to the reference. It is not a subjective score, does not say whether NR got better, and does not authorize changing the product default.

### CPU (`cpu`)

On Linux the meter reads `/proc/stat` and `/proc/<pid>/stat` at two instants.

`process_cpu_percent_of_one_core` is 100 when the process occupied one logical core for the whole sample. It can exceed 100. `machine_cpu_percent` is `100 * (1 - (idle+iowait) / sum of the first eight cpu fields)`. `rss_kib` is VmRSS.

`--cpu-pid` points at another process. Without it, the sample is this Python process. `--cpu-burn` holds a loop in this process and records `synthetic_burn: true`. A short sample follows the kernel tick, typically 10 ms.

### GPU (`gpu`)

If `nvidia-smi` exists, the only invocation is a query:

`nvidia-smi --query-gpu=name,utilization.gpu,utilization.memory,memory.used,memory.total --format=csv,noheader,nounits`

That is adapter occupancy at the query instant. It is not a D3D12 timestamp, not Veyra's PDH “GPU Engine” counter, and it does not separate the process. `changed_driver_settings` stays false. `d3d12_timestamps_measured` stays false always: this process does not create a D3D12 queue.

### Log and telemetry

`--log` reads `player-timing`, `frame-rate`, `display-latency`, and `display-stats` lines and counts `gpu-stage-stall`. A negative value is the “absent” sentinel (the engine prints `-1` when the enhancement mean does not exist) and is dropped from the account.

A `player-timing` line is already a window aggregate. The mean in the report is the mean of those lines, not a new per-frame P95. `enhancementProcessingMs` on that line is the dashboard mean. The `*P95Ms` fields are already `TimingWindow` P95. `entryAbsP95Ms` and `returnAbsP95Ms` are media-clock deviation, in the engine's own wording.

`display-latency` is the DXGI Present-to-vblank statistic that showed the frame, on VSync and Automatic DXGI presents. The log itself says it is not a photon measurement.

`--telemetry` summarizes the Windows diagnostics sampler `telemetry.csv` (`cpu_total`, `cpu_veyra`, `gpu_*`, `nv_*`, `submit_fps`, `low1_fps`, …). `cpu_veyra` is the Veyra process in that sampler. `submit_fps` is submit rate, not panel FPS.

## What this harness does not measure

These four limits hold on any machine and appear in `limits`:

1. D3D12 timestamps. They are read only if the trace already carries them. The product GPU tests (`veyra` with `GpuTimer`, `tests/integration/GpuTimingTests.cpp`) remain a Windows build.
2. Latency to the eye, HDMI, or a photodetector. The trace stops at Present return. The DXGI log, when present, stops at vblank.
3. Quality of the NR, SR, FG, or XeSS models. No model is loaded or run.
4. User configuration and driver settings. Nothing is written there.

Physical capture, OBS virtual camera, audio, and the Qt application also do not run from here. The trace, log, and telemetry CSV must have been recorded on Windows with the product, in a private directory, with `VEYRA_PRIVATE_FRAME_TRACE_FILE` and `VEYRA_PRIVATE_FRAME_TRACE_MS` as in `docs/PRIVATE_FRAME_TRACE.md`.

## What this round's Linux cloud host did not measure

Verified on this host (no `/dev/dri`, no `/sys/class/drm`, no `nvidia-smi`, no Pillow):

| Measure | Why it does not come from here |
| --- | --- |
| Product GPU stage timestamp | No D3D12 device or queue to query. |
| GPU occupancy, VRAM, clock, power, and throttle | No NVML, PDH, or DRM node. The report marks `host_gpu_utilization` as unavailable. |
| `cpu_veyra` and the rest of `telemetry.csv` | The sampler is Windows. `/proc` here measures the harness Python, or the pid you pass. |
| `presentToScanout*` | Requires a DXGI swap chain. |
| Capture-card, display, or cable latency | No capture hardware or display. |
| Image error of a frame that went through NR/SR/FG | No NVIDIA/AMD runtime or model. The self-check synthetic PPM only checks the arithmetic. |
| PNG | Pillow is not installed. Use P6 PPM. |

The self-check still passes on this host: the synthetic-trace arithmetic, the PPM pair, and the `/proc` sample with burn do not depend on a GPU.

## Per-stage latency

`export-run` reads a `veyra-frame-trace/1` trace, an engine log, a diagnostics folder (`raw/trace.csv`, `raw/veyra-log.txt`), or a zip of that folder. It writes only under `--work-dir`: `latency-run.json` (schema `veyra-latency-run/1`) and `latency-run.md`. The `measure` `report.json` stays on schema `veyra-measurement-harness/1`.

`compare-runs` reads two `latency-run.json` files and writes `latency-compare.json` (schema `veyra-latency-compare/1`) and `latency-compare.md`. The delta is after minus before, in milliseconds. A null delta means the two sides are not the same kind of number.

The four stages, in this order, are `capture`, `decode`, `enhance`, and `present_return`. Each carries a `distribution` with `samples`, `min`, `mean`, `p50`, `p95`, `p99`, `max`, and `timing_window_p95`. `p50`/`p95`/`p99` are the frame analyzer's linear quantiles. `timing_window_p95` is the `(n - 1) * 95 / 100` index of `TimingWindow` applied to that same list. An empty list leaves those fields `null`.

| Stage | What enters when the trace has a sample | What does not enter |
| --- | --- | --- |
| `capture` | Host clock, from the `CaptureCard` arrival stamp to the process stamp, on accepted steady frames that are not holds. | Capture-card internal queue, HDMI, callback `entryToCopiedMs`, `File` source. |
| `decode` | `ms` field of the `Cpu` event named `Decode`. | The `Source` event `ms`, and a sum of GPU stages. |
| `enhance` | Merged GPU ticks from the enhancement list, once per frame. A nested NR layer counts once. Color must be `Measured`. 0 means Color was measured and enhancement was off. | Blit, VideoHdr, and the sum of log `gpu*P95Ms`. |
| `present_return` | Host clock, from arrival at the real submitted Present to Present return. Generated frames stay out. | Scanout, DXGI vblank, photon, display latency. |

present_return stops when the application Present call returns. It is not scanout, not a DXGI vblank, and not screen or photon latency.

The four numbers are not slices of one interval. Do not add them. `enhance` is GPU time; the others use the host clock.

`--warmup` here defaults to 2 seconds, matching the frame analyzer and the app diagnostics. A short trace needs `--warmup 0`. The `measure` command still defaults to 0.

When the trace has no sample for that stage, the log fills in, with `frame_quantiles: false`:

| Log field | Stage | What the quantiles describe |
| --- | --- | --- |
| `capture-timing` `readAgeMs` | `capture` (`log_line`) | One published age per line, about one per second. Not every callback. |
| `player-timing` `decodeP95Ms` | `decode` (`log_window_p95`) | The printed P95 is already a `TimingWindow`. The per-frame mean stays `null`. `printed_window` spreads those P95 values. |
| `capture-decode` `decodeMs` | `decode`, only if the P95 above is missing | Running decoder mean, not a per-frame sample. |
| `player-timing` `enhancementProcessingMs` | `enhance` (`log_window_mean`) | Ready-made window mean. Frame P50/P95/P99 stay `null`. |
| `capture-timing` `callbackToPresentReturnP95Ms` | `present_return` (`log_window_p95`) | Printed P95 from callback to Present return, including generated presents on the live scheduler. Not scanout. |

`present_call` lives in `accompanying_ms`: it is only time inside the Present call (`presentBeginHost` to `presentEndHost`, or `presentCpuP95Ms` / `presentP95Ms` in the log). `capture_callback_copy` is `entryToCopiedMs`. Neither replaces `capture` or `present_return`.

On Windows, with the diagnostics folder or zip:

```powershell
py -3 tools\measurement_harness\harness.py export-run --work-dir D:\tests\veyra-latency-before --input D:\diagnostico\VeyraDiagnostico.zip --label before
py -3 tools\measurement_harness\harness.py export-run --work-dir D:\tests\veyra-latency-after --input D:\diagnostico\depois --label after
py -3 tools\measurement_harness\harness.py compare-runs --work-dir D:\tests\veyra-latency-compare --before D:\tests\veyra-latency-before\latency-run.json --after D:\tests\veyra-latency-after\latency-run.json
```

A zip is unpacked under `--work-dir/diagnostic-input`, only with known names (`raw/trace.csv`, `raw/veyra-log.txt`, `raw/telemetry.csv`, and the same files at the root). A member with `..` or an absolute path is refused.

## Upstream and this fork on the same machine

The upstream app does not have this fork's diagnostics exporter. Comparing the two uses tools that do not know Veyra: PresentMon, `nvidia-smi`, and process CPU time. The script is `tools/measurement_harness/collect-compare.ps1`. It does not change clocks, persistence, or power limit, and does not request UAC on its own. If PresentMon ETW refuses access, open an elevated PowerShell yourself and run again.

The panel for this comparison is 2560×1440 at 200 Hz. One refresh is 5 ms (`1000/200`). That 5 ms is arithmetic from the declared value. The report marks `detected: false`. It is not a measured frame time and not display latency.

Both installs may be named `veyra_qml_ui.exe`. The script matches the full exe path and requires a single process. Close the other before collecting: `nvidia-smi` utilization, clocks, and VRAM are for the whole adapter.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\measurement_harness\collect-compare.ps1 `
  -App original -ExePath 'C:\Program Files\VeyraUpstream\veyra_qml_ui.exe' -WorkDir 'D:\tests\veyra-host'
powershell -NoProfile -ExecutionPolicy Bypass -File tools\measurement_harness\collect-compare.ps1 `
  -App fork -ExePath 'D:\VeyraFork\veyra_qml_ui.exe' -WorkDir 'D:\tests\veyra-host' -Compare
```

Same scenario on both sides: the same Ripsaw input, the same format, the same window or fullscreen mode, the image already moving, the same duration (`-Seconds`, default 60, between 5 and 1800). `-Launch` opens the exe and does not close it. Without `-Launch`, the process must already be running. PresentMon, if on PATH or passed as `-PresentMon`, writes `presentmon.csv` with `--process_id` and session `VeyraHostCompare`. This repository does not ship the PresentMon binary.

Each folder (`original/` and `fork/`) receives:

| File | Contents |
| --- | --- |
| `presentmon.csv` | PresentMon CSV, when the executable exists. |
| `gpu.csv` | One row per second: `unix_s,utilization_gpu_percent,utilization_memory_percent,clock_sm_mhz,clock_mem_mhz,memory_used_mib,memory_total_mib,power_w,temperature_c`. |
| `cpu.csv` | `unix_s,pid,process_name,cpu_percent_of_one_core,working_set_mib`. 100 means one logical core busy for the whole step. It can exceed 100. It is not `cpu_veyra` from `telemetry.csv`. |
| `photon-camera.csv` | Header `trial,camera_fps,frames_from_marker_to_panel`. The script does not fill counts and does not watch the video. The in-app slow-motion test (Settings > Compare with original) fills the file with accepted trials and appends informative columns after those three (`delay_ms,method,video,press_frame,response_frame`); readers look up columns by name. Rejected trials stay only in `slowmo/slowmo.json`. |
| `collect-manifest.json` | Schema `veyra-host-collect/1`. `changed_driver_settings` stays false. |

`compare-hosts` writes `host-compare.json` (schema `veyra-host-compare/1`) and `host-compare.md` under `--work-dir`. The delta is fork minus original. Each metric has `mean`, `p50`, `p95`, and `p99` when both sides have a sample.

| Metric | What it is | What it is not |
| --- | --- | --- |
| `presentmon_frame_time_ms` | `MsBetweenPresents` (or `msBetweenPresents` in CSV 1.x): interval between Present calls. | The 5 ms refresh, scanout, display latency. |
| `presentmon_present_api_ms` | Time inside the Present call (`MsInPresentAPI`). | Scanout, display latency. |
| `presentmon_until_displayed_ms` | `MsUntilDisplayed`, when the cell is a number. `NA` is dropped. OS estimate of when the frame was shown. | Photodetector, phone-camera count, Veyra `present_return`. |
| `presentmon_click_to_photon_ms` | `MsClickToPhotonLatency`: from the mouse click PresentMon associated with the frame to its display time. | Slow-motion camera count, lab photodetector. |
| `phone_camera_click_to_photon_ms` | `frames_from_marker_to_panel / camera_fps * 1000`, from the press to the first screen change, counted by the in-app slow-motion test or by hand. | `MsUntilDisplayed`, `present_return`. One camera-frame error (4.2 ms at 240 fps) stays inside the number. |
| `gpu_utilization_percent`, clocks, `gpu_memory_used_mib`, power, and temperature | Adapter sample, query only. | D3D12 stage time, process-only VRAM. |
| `process_cpu_percent_of_one_core` | Process CPU-time delta over wall step. | Product sampler `cpu_veyra`. |
| `present_mode` | Count of `PresentMode`. Says how the frame was delivered to the desktop. | Milliseconds, and it does not say a photon left the panel. |

The `capture`, `decode`, `enhance`, and `present_return` stages remain fork-only. `compare-hosts` reads `latency-run.json` inside the fork folder, or `--fork-latency`. The original side stays `available: false`: upstream has no exporter, and PresentMon does not reconstruct those stages. A `latency-run.json` left in the original folder is ignored.

Phone, optional: film the click marker (keyboard LED, finger, or a flash) and the preview in the same frame. Count camera frames to the first panel change. Write the camera's real fps; do not assume 240. At 2560×1440 and 200 Hz the panel advances in 5 ms steps; the camera is not locked to that clock.

The tests in this directory run on Linux with synthetic CSV. They do not measure the RTX 4060 Ti, the Ripsaw, the PS5, or the 200 Hz panel, and they do not produce a measured latency.
