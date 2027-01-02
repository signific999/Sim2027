# Performance capture

## Automatic session logs

Normal desktop and VR sessions write local files under `%LOCALAPPDATA%\Sim2027\Performance`. Open the latest Flight TXT after exiting normally. The matching CSV includes simulated coordinates. Nothing is uploaded. Set `SIM2027_PERF_LOG=0` before launch to disable logging or `1` to include utility flights such as `--smoke`. The separate detailed profiler below remains opt-in.

The TXT separates the first five seconds of the main loop, active driving or flying, and paused frames by display mode. Time is elapsed real time from loop startup. The CSV groups completed loops by end second and splits at mode or phase changes. Short windows can give noisy FPS. Skipped loops such as minimized desktop waits are excluded from measured time. FPS counts submissions per measured second.

1. Find a high `missed_slots` or `worst_ms` near the incident. OpenXR gaps are based on predicted display times between submissions. They cannot measure compositor reprojection, encoding or headset transport loss. Desktop has no OpenXR period.
2. Compare `gpu_peak_ms` and `gpu_over_period` to `period_ms` (12.5 ms at 80 Hz). Existing GPU timestamps can lag CPU activity. Zero valid samples means timing was unavailable. A peak near budget suggests investigating graphics load.
3. Check update, streaming, pacing or OpenXR wait, and presentation peaks. Waiting can be normal pacing. VR presentation here times the desktop mirror. The stages exclude some work such as render submission and fence waits. Peaks can occur on different frames. Columns from `worst_end_s` onward describe the longest loop in the window, including per-eye or desktop dimensions, location, weather configuration and surface history band count.

A below-normal priority worker drains a 4,096-frame queue. Full queues drop samples instead of waiting. Check the final drop count. A forced exit may leave only completed CSV windows and an unfinished summary. The worker keeps up to 12 recent session pairs and stops recording at approximately 32 MiB per CSV. Logging failures do not prevent flight.

Build the focused test using the command in `tests/performance/session_log_test.cpp`. Run `build\logtest.exe` without arguments for synthetic checks and a queue microbenchmark. An optional argument accepts the specific 48-second Provo capture with 88 startup gaps and one later gap.

The normal launcher does not enable profiling. Build the current source, then work from a simulator root containing the assets. For the first measurements the isolated executable was built in `build/source-check-ulkadz5j/build/Release`. The normal Release directory and public source snapshot were left alone.

## Capture a run

```powershell
.\build\Release\Sim2027.exe --profile-bench
python tools/diagnostics/performance_report.py
```

The benchmark runs at 2560 × 1440 offscreen. It reads the current scenery preferences, enables the normal weather and exposure paths and adds a valley comparison with cloud rendering disabled. The two valley cameras follow the same yaw sequence. Exposure history and GPU clocks can still differ. The first view has 120 additional settling frames. Each view discards ten warm-up frames and measures 200. The original --bench still produces its original GPU CSV and image dumps.

To record an interactive desktop or OpenXR session, use a process-local environment variable. Start the simulation, exercise a representative scene, then exit normally to flush the logs.

```powershell
$old = $env:SIM2027_PROFILE
try {
    $env:SIM2027_PROFILE = '1'
    .\build\Release\Sim2027.exe
} finally {
    $env:SIM2027_PROFILE = $old
}
python tools/diagnostics/performance_report.py
```

The flag also works with --vr, --vr-test, --route and --smoke. Use the same graphics settings and route for comparisons. Store the report with driver, headset, active scenario and other GPU workloads noted. No data is sent over the network.

## Outputs

Each run creates a directory under `build/profiles` named with the process ID and system tick count. Pass its path to the Python script to select a particular run. The script uses only the standard library.

| File | Interpretation |
| --- | --- |
| system.txt | Adapter, physical RAM, logical processors, graphics memory capacity and selected rendering settings |
| memory.csv | Startup milestones, large texture transfers, roughly one-second samples and benchmark scene boundaries. MiB units. Blank fields mean unavailable. Process and main thread CPU milliseconds are cumulative Windows accounting. Differences divided by elapsed milliseconds give equivalent busy cores |
| uploads.csv | D3D12 texture slot, dimensions, slices, mips, DXGI format, allocation and temporary upload buffer. An upload may replace an earlier resource. Do not sum these as resident memory |
| frames.csv | Frame wall time, update, world streaming, render preparation, submission and fence wait, desktop Present, and summed GPU times. The update column includes simulation, input and scene preparation in live runs. In the synthetic benchmark it covers camera/frame construction |
| passes.csv | GPU timestamps per rendered view. VR eyes are separate rows. Setup includes clutter generation. Auxiliary includes reflection and camera feeds. Terrain includes sky and stars. Objects includes opaque fields. Other stages cover shadows, ambient occlusion, clutter and lights, clouds, translucent effects, and postprocessing with HUD |
| gpu.csv | Benchmark-only compatibility log of measured GPU samples |
| summary.csv | Generated by tools/diagnostics/performance_report.py after checking pass totals. Median, nearest-rank p95 and p99, and maximum by case. Stereo phases are summed before percentiles |

The renderer already waits for a fence. The trace resolves its extra timestamps in the same command list without another wait. Submission and wait time overlaps GPU execution. Do not add the two. CPU-side elapsed intervals can include blocking and are not equivalent to on-core CPU time. Presentation and XR pacing may dominate wall time. XR runtime waits are included in wall time, not the desktop Present column. Live frames without rendered views are excluded from the per-view summary.

DXGI local and nonlocal usage and budgets are process-specific for adapter node zero. Local memory on a discrete GPU is useful for tracking VRAM pressure. On unified-memory hardware, interpret both segments with the adapter type in mind. Working set is resident RAM. Private bytes are committed memory and may include driver allocations. These figures overlap and should not be added. Peak working set is an OS high-water mark. GPU and private-memory maxima are sampled and can miss short spikes.

For the current Earth renderer, slots 0 and 1 hold elevation, 2 and 3 global and Utah color, 6 Salt Lake aerial imagery, 11 water banks, 13–15 Hawaii terrain and imagery and 30 Provo imagery. Compare scene-ready usage to post-pipeline usage and inspect the largest allocations before changing quality defaults. The offscreen benchmark does not exercise vehicle physics, populated carrier decks or headset submission.

## Initial RTX 4090 comparison

Windows x64 Release, 32 logical processors, 65,371 MiB physical RAM, 24,142 MiB dedicated graphics memory. Both runs used 2560 × 1440, cloud and volumetric quality 3, AO 1, density 2/2/2 and road, runway and water detail 2. The full workspace and separate Earth installation differ in installed content, so their total difference is observational. The three texture allocations are directly attributable to Hawaii.

| Measurement | Full workspace | Earth installation without Hawaii |
| --- | ---: | ---: |
| DXGI local usage after world initialization | 5,679 MiB | 3,713 MiB |
| Maximum sampled DXGI local usage | 5,833 MiB | 3,866 MiB |
| Peak resident working set | 3,824 MiB | 3,182 MiB |
| Maximum sampled private commit | 8,736 MiB | 6,108 MiB |
| Valley median GPU time | 4.93 ms | 4.94 ms |
| Valley p99 GPU time | 5.27 ms | 5.50 ms |
| Valley median cloud pass | 3.69 ms | 3.69 ms |
| Valley median GPU time with clouds disabled | 1.08 ms | 1.09 ms |

Hawaii slots 13, 14 and 15 allocated 718.81, 565.13 and 597.38 MiB respectively, even in Utah. These were absent in the second run. The Salt Lake aerial texture alone allocated 939.13 MiB in both. Investigate region-aware residency and texture mip selection first for low-memory boards. Cloud work accounted for about 75% of valley GPU time at quality 3. Test intermediate cloud settings before choosing presets.

The two runs covered 4,800 measured frames. Each measured GPU total matched the sum of the ten phases within 0.001 ms. The initial cold validation run showed a startup clock ramp, so the reported comparison uses the additional 120 settling frames. No minimum hardware requirement or expected interactive frame rate can be inferred from these measurements alone.

## Regional imagery and resolution

Graphics & Scenery now includes **Earth imagery**. This changes regional color textures only. The global Earth map, elevation grids, collision samples, vehicles, instruments and navigation markings retain their original resolution. Older scenery.txt profiles default to Full. Select an overall quality preset to apply its associated resolution, or choose the imagery setting independently. The command-line override is `--imagery 0` through `--imagery 3`.

| Overall preset | Earth imagery | CLI value | Peak local GPU usage | Valley median GPU | Initialization |
| --- | --- | ---: | ---: | ---: | ---: |
| Ultra | Full | 3 | 3.86 GiB | 4.94 ms | 5.53 s |
| High | 1/2 | 2 | 2.38 GiB | 4.99 ms | 3.70 s |
| Balanced | 1/4 | 1 | 2.01 GiB | 4.93 ms | 3.45 s |
| Low | 1/8 | 0 | 1.92 GiB | 4.92 ms | 3.23 s |

The measurements vary only the imagery override, keeping all other settings fixed. They are not full-preset comparisons. Each row is a 2560 × 1440 offscreen run on the RTX 4090 with Hawaii installed, clouds at 3 and density 2/2/2. Initialization measures the trace start through the world_gpu event and is sensitive to file caching. The earlier full-workspace measurement was 5.70 GiB. Individual runs are recorded in build/profiles/imagery-comparison.csv. These numbers exclude cockpit and carrier workloads.

The GPU drops the Hawaii terrain and imagery arrays outside an expanded island coverage area. The island page index becomes an ocean fallback. While away from Utah, four Utah color layers keep a small overview rather than the high-resolution levels. Both regions use wider exit thresholds than entry thresholds. The system loads directly from the existing mip chains and adjusts explicit shader lookups to account for the missing levels. No asset conversion or separate download is needed. CPU-side Hawaiian elevation is loaded on first use and kept for subsequent physics and map queries.

Region changes are synchronous and may pause rendering on entry. A teleport can expose the entire upload cost. This is a memory-saving mechanism, not an assertion of seamless background streaming.

### Verification

Run from the simulator root with cooked data installed.

```powershell
.\build\Release\Sim2027.exe --imagery-test --imagery 1
.\build\Release\Sim2027.exe --profile-bench --imagery 2
python tools/diagnostics/performance_report.py
```

The imagery test checks Utah to Hawaii and back, including the date line, retention margin, reduced mip dimensions, and local lighting sample. The Hawaii regression also accepts the override. The launcher test checks the four preset assignments, custom selection and persisted value.
