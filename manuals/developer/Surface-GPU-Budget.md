# Surface detail GPU budget

Run these commands from the repository root, one at a time on an idle GPU.

```powershell
.\build\Release\Sim2027.exe --surface-budget
.\build\Release\Sim2027.exe --surface-budget --supersample
.\build\Release\Sim2027.exe --surface-budget --desktop
```

The default renders 2160 × 2160 per eye. Supersampling uses 3200 × 3200 per eye. Both use simulated OpenXR views with asymmetric frusta, 64 mm eye spacing, shared placement and shared shadows. Desktop renders 2560 × 1440 once per frame. No headset is required.

The test uses fixed daylight cameras 1.7 m above the terrain and density 2. It first checks that the adaptive distance controller contracts, holds and recovers. Measurements then hold reach at its maximum. The diagnostic validates that the equipped renderer changes visible pixels, checks instance capacity and compares the two eyes’ counts. Lunar and Martian checks also compare submitted fragment centres to CPU terrain, verify base exclusions and cross the antimeridian while changing detail.

All scenes use clear skies except `jungle-stress`. This repeats the Hilo view facing a low sun at 5.74° elevation with cloud quality 3 and 85% configured coverage between 1,800 m and 3,800 m. Even the Off observation retains those exact clouds, isolating the added cost of surface detail under cloud load.

Each scene rotates the rendering order of Off, Light, Standard and High. Each cycle contains all four levels. The first 16 cycles warm the renderer and the next 100 supply measurements. Off keeps legacy scenery at the same density. GPU time includes the complete scene and both eye draws in stereo. It excludes presentation, simulation, live streaming during travel, headset runtime, and image and counter readback.

## Reading the results

- `build/surface-budget-WIDTH.csv` records the individual eye times in milliseconds, including negative warmup indices. Add the two columns for stereo.
- `build/surface-budget-WIDTH-summary.csv` reports total median, p95 and p99 and the median and p95 of paired changes from Off. The reported change subtracts the Off observation in the same cycle before computing percentiles. Use the total times to evaluate frame deadlines. At 90 Hz the entire frame has 11.11 ms and at 120 Hz it has 8.33 ms.
- The final columns count Earth canopy cards (near meshes for special planetary populations), gravel, fragments and blocks. These exclude older clutter groups and shadow copies. Europa uses indexed terrain geometry and therefore leaves these columns blank.
- `build/surface-SCENE-0.rgba` and `build/surface-SCENE-2.rgba` are unmodified 1280 × 720 desktop RGBA8 frames for visual review. Each run replaces the previous captures.

The forest scene is in the Wasatch and the jungle scene is inland from Hilo. The jungle skips when regional Hawaii data is absent. Moon and Mars use the Copernicus impact field and Jezero channel bank. Europa uses the fracture plain. The ice and crystal fixtures substitute artificial materials on the same Jezero relief. The alien fixture renders the mixed population loaded by the GPU from `scenarios/CrystalGrove.txt`. The separate `--session-test` checks that a launch command selects this file, enables the Mars population and rejects an explicitly requested missing file.

## Incremental stereo targets

| Scene | Standard ms | High ms |
| --- | ---: | ---: |
| Moon | 0.40 | 0.80 |
| Mars | 0.50 | 1.00 |
| Europa or ice fixture | 0.70 | 1.40 |
| Crystal fixture | 0.90 | 1.80 |
| Forest | 1.20 | 2.00 |
| Jungle or mixed alien fixture | 1.50 | 2.50 |

These are targets for the **median cost of all added surface detail together** across the stereo pair. The diagnostic prints `OVER` for excess cost. Hardware-dependent timing alerts are advisory. Missing image differences, anchor errors above 25 mm and failed readback checks produce a failing exit code. A pass still requires separate checks under weather, movement, traffic and actual headset load before drawing conclusions about live frame pacing.

## Solid worlds beyond Earth

Run `build\Release\Sim2027.exe --surface-budget --rocky` then
`python tools/diagnostics/ground_views.py --rocky`. Open
`build/ground-views-rocky.html` for Off and Standard comparisons and six
additional views per surface. See `build/surface-budget-3200-rocky-summary.csv`.
Moon and Mars retain their own limits. Other catalogue surfaces use Europa's
0.70 ms Standard and 1.40 ms High per stereo pair.

Moon and Mars use 112° E, 12° N with the local patch disabled. Outside surveys
the angular grid transitions to polar stereographic mapping from 60° to 65°.
Native atlas tests use the first surface site per body offset by 0.015° east
and 0.006° north. Material coordinates use site metres with the page origin
reduced modulo 128 m. The scan is illustrative and affects neither elevation
nor collision. Missing scans retain procedural geology. Surface detail Off,
zero ground population and zero material opt out of the extra grain.

## Historical measurements before photographic ground cover, 31 December 2026

Release build, NVIDIA GeForce RTX 4090. Each cell is in milliseconds. The first four columns of times show median paired increments relative to Off. The last three show **whole-scene GPU time** at Standard, 3200 × 3200 per eye. All stereo medians were within the incremental targets on this machine.

| Scene | Standard desktop Δ | Standard 2160 Δ | Standard 3200 Δ | High 3200 Δ | Total median | Total p95 | Total p99 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Moon | 0.063 | 0.112 | 0.211 | 0.213 | 3.483 | 3.574 | 3.639 |
| Mars | 0.061 | 0.111 | 0.212 | 0.213 | 3.449 | 3.518 | 3.627 |
| Ice fixture | 0.063 | 0.114 | 0.216 | 0.219 | 3.458 | 3.525 | 3.650 |
| Crystal fixture | 0.063 | 0.112 | 0.217 | 0.219 | 3.473 | 3.513 | 4.185 |
| Crystal Grove | 0.344 | 0.681 | 1.265 | 1.334 | 4.189 | 4.391 | 4.755 |
| Europa | 0.134 | 0.279 | 0.578 | 0.577 | 3.452 | 3.515 | 3.524 |
| Forest | 0.189 | 0.411 | 0.741 | 0.869 | 5.950 | 6.047 | 6.570 |
| Jungle | 0.186 | 0.341 | 0.638 | 0.710 | 4.484 | 4.502 | 5.226 |
| Jungle, low sun and clouds | 0.615 | 0.772 | 1.260 | 1.396 | 8.781 | 9.219 | 9.444 |

The cloud stress scene is the limiting case. At 3200 its Standard median exceeded the 120 Hz interval by 0.45 ms and the p95 **increment** reached 1.67 ms. At 2160 the same scene took 6.02 ms median and 6.14 ms p95 for both eyes. Reducing eye resolution offers more headroom here than lowering surface detail from Standard to Light, which only saved 0.08 ms at 3200 in this run.

All three runs passed the geometry checks. Maximum CPU–GPU fragment anchor discrepancies were 7.03 mm on the Moon and 4.98 mm on Mars. The crossing retained all 129 lunar and 96 Martian reference fragments as the level increased from Standard to High.
