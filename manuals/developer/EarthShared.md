# Shared Earth renderer

Shared is the default in Sim2027 and WorldEditor. For a single comparison
session choose **Classic** under **Graphics & Scenery > Earth renderer** or
use `--earth-renderer classic`. Pass the WorldEditor switch first. An explicit
renderer argument locks that choice in the launcher for the session.
No body IDs, save formats, destinations or physics settings change.

```powershell
cmake -S . -B build-earth -G "Visual Studio 17 2022" -A x64
cmake --build build-earth --config Release --target Sim2027 WorldEditor PlanetSurfaceTests ResidencyTests
.\build-earth\Release\Sim2027.exe --earth-renderer shared
.\build-earth\Release\WorldEditor.exe --earth-renderer shared
```

## Scope and ownership

The shared path uses the existing Earth mesh, atmospheric model, water,
airport, shadow, lighting and contact algorithms. It has a separate terrain
pixel shader permutation and replaces how Earth detail is read, scheduled,
uploaded and retired. Earth policy and tile selection live under
`src/planetary`. Earth-specific staging remains in World and D3D12. Titan
continues to use its existing renderer.

Shared maps the immutable base and local elevation, road directories and
Hawaiian DEM. The 240 samples per degree DEM patch retains the existing
cell centres, metre heights, Earth datum, longitude wrapping, polar limits,
coast and lake processing. Regional surveys retain their existing precedence.
A change of imagery quality never scales the contact grid. While a patch
loads, the original edge blend and coarse globe remain available. The
active patch can differ between runs at the same instant. When the camera
leaves the full 2048-sample footprint Shared retires that patch, even when
every pending load has been overtaken. Longitude wraps across the date line.
The CPU and frame constants then use the same out-of-range sample origin,
so the old patch cannot reappear on a later orbit. Static regional surveys
and the water atlas remain available. A fresh patch restores local coverage. An optical page
cannot change elevation, water, pavement or collision.

Three single-flight tasks prepare regional imagery/roads, the DEM and
optional optical detail independently. Each has a private D3D12 queue,
fence and up to two 4 MiB staging buffers, each with a command allocator and
list. A worker fills one buffer while a previous copy executes. The final
fence covers both. During a regional arrival with at least 12000 MiB of
policy budget and 6144 MiB free, one additional worker can stage geometry
concurrently with imagery. On a full-resolution island arrival the satellite
array starts transferring before the DEM worker begins. This staggers
the two largest allocations. Local road updates use the estimated time to
arrival to limit their lookahead. A superseded road set is rejected as a
unit without discarding valid regional terrain and imagery. A region change can cancel a superseded
transfer at a staging boundary. Already submitted work drains before release. CPU copies and GPU waits
run on workers during streaming. Only the frame thread changes live views.
It rechecks location, publishes fenced resources between complete frames
and limits deferred retirement to one batch. Old work can finish and be
discarded. Initialization, rapid body changes and destruction can still wait.
Do not remove the previous frame fence without adding explicit deferred
descriptor and resource lifetime tracking across both eyes.

The scheduler uses optical zoom, altitude, recent motion, regional hysteresis,
quality and local DXGI memory. After three consecutive descending samples it
projects up to 1.25, 1.75 or 2.25 seconds ahead, based on the GPU budget.
The forecast holds its finest target during a sustained descent and resets
when the descent stops, the camera jumps or the sampling interval is invalid.
Only the current and prior observations are used. An early DEM load waits
for the actual camera altitude divided by optical zoom to fall below
250 km before a new patch can be published. Existing coverage still
retires on geographic exit. A reversal drains the pending request. Pressure above 90 percent reduces detail.
Recovery below 65 percent has a ten-second delay. The policy override
`--earth-budget 4096` limits planning to 4096 MiB on a larger card. It
does not constrain driver allocations or simulate storage or system RAM.
Active, pending and retiring resources overlap. The 4, 6, 8 and 12 tile
window widths cap each optical set at 16, 36, 64 and 144 pages respectively.
Camera motion in the central half of the current window reuses resident pages.
For a window change the worker holds a reference to the previous optical
array. Unchanged layer and cell coordinates copy all three levels directly
on the GPU. Only new pages pass from the mapped file through the upload
buffer. The active array stays in combined shader-read and copy-source
state while the replacement is assembled. This still needs a second array
until publication. The CSV reports cumulative published page counts.
Discarded work and padding slices are excluded.
Existing Utah/Hawaii region imagery still streams by mip and Hawaiian
terrain still uses a full sparse island array. Road records and some source
indexes have process lifetime. This is not a hard whole-process memory cap.

## Phase 3 interplanetary transfers

Shared skips speculative inner-world preload. On transfers into or out of
an atlas world, SpaceFlight may prepare one destination on a private D3D12
queue. The destination uses its existing World initializer and assets.
GPU resources, CPU terrain and the active survey change together at the
reference-body switch, after the previous render and the upload have
fenced. A background task releases the old data. Earth-only descriptors
become typed null views on departure. The existing inner-to-inner cache
and Classic initialization remain available.

| Destination | Free local policy budget | Available host memory |
|---|---:|---:|
| Earth | 4096 MiB, or 3072 MiB at imagery quality 0 or 1 | 4096 MiB |
| Other inner worlds | 2048 MiB | 2048 MiB |
| Atlas worlds | 1024 MiB | 1024 MiB |

If host memory cannot be queried, speculative staging is skipped.
These are admission checks at departure. DXGI usage can change during a
transfer. A budget denial uses synchronous initialization after unloading
the previous world. If preparation is incomplete at the handoff, the
simulation waits for it. Both paths can cause a visible pause.

Known landing coordinates, in degrees east and north, let an atlas prepare
its regional tiles and local chart before publication. Without a site the
default atlas origin is available. Jumping to a distant unannounced site
can still involve synchronous regional uploads. During orbital flight above
90 km the globe uses the observer basis independently of the terrain page.
After transit, between 500 and 90 km the next grid can build in the
background. Contact and close views retain the normal coverage checks.

```powershell
.\build-earth\Release\Sim2027.exe --earth-renderer shared --journey-test
python tools/diagnostics/planet_journey.py build-earth/journey/shared-0
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-budget 4096 --journey-test
python tools/diagnostics/planet_journey.py build-earth/journey/shared-4096
```

Each run visits Salt Lake, Caloris, Maxwell, Jezero, Huygens and Salt Lake
three times in one process. The diagnostic uses high detail by default and
the lowest launcher graphics preset for overrides of 4096 MiB or less.
It isolates terrain with an offscreen 1280 x 768 free camera, no vehicle
or headset and utility cloud rendering disabled. The camera starts each
leg at 900 km after a short ascent. Each 36-second transfer advances
in 288 steps with 8 ms pacing. Orbital capture is followed by repositioning
above the named site and a scripted descent. Timings exclude pacing, capture
readback and ownership checks. Per-visit memory is sampled after settling.
The diagnostic checks retired owners, texture slots, Earth coverage and
height. The Python check uses Pillow, compares repeated captures byte for
byte and writes report.md and summary.json. Archive the output directory
before repeating the same configuration.

## Imagery packages

```powershell
python tests/world/earth_package_test.py
python tools/planetary/earth_package.py
python tools/planetary/earth_package.py --image example.png --bounds -112 41 -111 40 --priority 10 --output PlanetaryContent/Earth/Regions/Example/layer.etile
python installer/pack.py --check
```

The default cook reads the first three original airport levels in
`data/aerial.rgba`. It leaves the full legacy chain intact. The generated
Utah airport package adds about 953 MiB on disk. Setup includes it when
present alongside its JSON sidecar. Other locally added packages stay local.
Restart after changing packages. Missing or rejected stock refinement uses
the original chain. Preserve all selected scenery regardless of hardware.

ET01 uses a little-endian 52-byte header (Python `<4sIIi4dI`) with magic,
column and row counts, signed priority, west, north, longitude span, latitude
span and stock-refinement flag. Longitude is east-positive, latitude is
north-positive and bounds are pixel edges in degrees. Split at the date line.
Rows run north to south. Each page stores sRGB RGBA8, alpha zero for no data,
with 512 interior pixels and a four-pixel gutter on each side, then the
260 and 130 pixel levels. Packets are row-major. No vertical datum applies
to color. Higher priority wins within the page budget. Equal-priority overlaps
of the same kind are rejected in sorted path order. The stock flag requires
the original airport footprint and dimensions. The JSON records provenance
and SHA-256. The installer checks integrity, the runtime checks structure.

## Regression workflow

```powershell
ctest --test-dir build-earth -C Release -R "PlanetSurfaceCore|ResidencyPolicy" --output-on-failure
.\tools\diagnostics\check_earth.ps1 -Suite quick
.\tools\diagnostics\check_earth.ps1 -Suite matrix
.\tools\diagnostics\check_earth.ps1 -Suite approach
.\tools\diagnostics\check_earth.ps1 -Suite windows
.\tools\diagnostics\check_earth.ps1 -Suite forecast
.\tools\diagnostics\check_earth.ps1 -Suite quick -Budget 4096
.\build-earth\Release\Sim2027.exe --earth-renderer shared --mercury-transfer-test
.\build-earth\Release\WorldEditor.exe --earth-renderer shared --smoke
```

Use the same settings, asset set and adapter for each pair. For an independent
repeatability check, save each Shared frames.csv and run
`python tools/diagnostics/earth_replay.py repeat --logs first.csv second.csv`.
This checks all subpoints at all altitudes, even while pages are loading.
The report is saved as `build-earth/repeatability.json`. Runs overwrite
`build-earth/classic`, `shared` and the comparison report. Open
`build-earth/comparison.html` for a wipe comparison and amplified difference.
Check captured frames, local memory, GPU timings, CPU stream cost, frame
tails and readiness separately. Frame time includes offscreen rendering and
its GPU wait. It excludes dump, pacing and explicit settlement waits.
These are 1280 by 720 single-view camera replays without flight dynamics.

Quick flies both directions between Salt Lake and Oahu at 400 km and performs
accelerated approaches. Matrix adds twelve heights from 100 through 35,786 km,
both directions, zoom sweeps, oblique circular tracks with Earth rotation,
polar and date-line crossings. The inter-site arcs are synthetic camera paths.
Approach adds 20 ms of pacing per moving sample and near-surface checkpoints.
Windows moves across the airport page grid and back at fixed animation
time, then evicts and reloads the optical window. With the stock refinement
enabled it checks reuse and measures image error against the reload.
Forecast exercises lateral approaches from outside both regions, vertical
accelerated descents and an abandoned descent. The last checkpoint verifies
regional imagery has drained. For spike analysis, stream, camera, command
recording, submission and completion times sum to CPU frame time. GPU
timestamp duration overlaps completion, which includes waiting for the
queue, fence and readback. Do not add GPU time to the CPU intervals.
Each route row has case, east longitude, latitude, altitude in metres, yaw,
pitch in degrees, hour, zoom, animation seconds, capture flag (0 none, 1 live,
2 wait for detail) and optional pacing milliseconds. The motion predictor
observes wall time. Compare tracks with different pacing separately.

Low-altitude and settled probes fail on a water classification difference
or a surface level difference over 5 cm. The report records remote orbital
subpoint differences in `orbital_probes.json`. Review those against patch
centres and `patch_active`. For inactive Shared patches the report independently
samples the raw 30 samples per degree grid in `data/base.bin`. Raw base
heights exclude static surveys, lakes and grading, so the report keeps
all Classic differences, including differences explained by the fallback. The probes measure CPU surface levels only. They do not establish
GPU depth, collision, shadows or stereo parity.

## Sustained F-15D flight

Run from the repository root with the native F15D assets installed. Repeat
for `oahu` and `classic`. The optional `low` argument applies the launcher's
lowest graphics preset in memory. The separate budget switch constrains the
Shared planner. Neither option changes the installed scenery or saved defaults.

```powershell
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight slc desktop 90
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight slc stereo 60
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-budget 4096 --earth-flight slc desktop 90 low
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight slc xr 60
python tools/diagnostics/earth_flight.py --seconds 90 build-earth/flight/shared-slc-desktop.csv
python tools/diagnostics/earth_flight.py --seconds 60 build-earth/flight/shared-slc-stereo.csv
```

Supply multiple files after `--compare` to verify the same fixed-step route
across renderers and presets. The checker compares every sample within
0.0000001 degrees horizontally, 0.01 m vertically and 0.01 m/s in speed.
Use `--budget 4096` for the reduced-budget Shared logs to check the planner.

Each run overwrites its renderer, site, view and preset CSV. Archive logs
before changing budgets or hardware. Use the same saved graphics options
for comparisons. The jet starts in airborne trim, then the regular scene
update advances the vehicle with neutral controls. Salt Lake starts at
2,850 m heading 285 degrees and Honolulu at 1,700 m heading 290 degrees.
Altitude is relative to the Earth reference surface. AGL uses the cockpit
position and the local surface. Speed is the magnitude of body velocity.
A loss of clearance, speed below the 100 m/s threshold or a stationary
camera fails the test.

Desktop renders offscreen at 1920 x 1080 with a 60 Hz simulation step.
Stereo uses synthetic head motion and two 1648 x 1776 views at a 90 Hz
simulation step with second-eye shadow reuse. Both run uncapped, so the
wall-clock streaming predictor can see accelerated travel. Timings include
scene update, streaming and synchronous rendering. They exclude logging,
DXGI sampling, presentation and compositor work. The summary retains
the maximum from the first two simulated seconds separately.

XR uses the runtime's views and predicted period. It counts submitted pairs,
includes the runtime wait in frame time and reports missed predicted slots.
A stopped session or 15 seconds without submissions fails the run. Use the
exit status as well as the CSV duration check. Synthetic stereo cannot
qualify a headset. Repeat on physical low-memory hardware and record the
adapter, available RAM and local GPU budget alongside the results.

## Phase 1 desktop and streaming regression

Build the parallel Release executable first. From the repository root use
`python tools/diagnostics/earth_phase1.py run` to run the suite and create
`build-earth/phase1/index.html`. Use `python tools/diagnostics/earth_phase1.py report`
to check an existing run. The report requires Pillow. Archive the directory
before repeating a measurement. The suite overwrites its own logs and images.

Each renderer runs at the saved settings and again at the lowest launcher
preset. Only Shared accepts a 4096 MiB planner ceiling in the low comparison.
These invocations keep the optional prewarm and stereo experiments off.
The five F-15D flights start in trim. For cloud entry and final approach the
test rotates velocity and attitude together once. Subsequent motion comes
from the native simulation at a fixed 60 Hz presentation step. No landing
or pilot input is attempted. Example commands for individual fixtures follow.

```powershell
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight downtown desktop 20
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight wasatch desktop 25
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight coast desktop 24
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight deck desktop 20
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-flight kslc34r desktop 20
```

The same process alternates between Oahu and Salt Lake three times per
renderer and preset in a separate camera replay. Each transfer uses a
great-circle arc at 400 km followed by a two-second simulated descent to
2500 m with 5 ms of extra pacing per descent sample. Arrival is recorded
before a separate streaming completion check and 30 resident frames.
The last column of the replay file is optional pacing in milliseconds.
Passing `normal` or `low` after the route filename isolates output from
the standard route suite. Full and low use the same installed data.

The checks cover frame counts, progression, speed, clearance, trajectory
agreement, surface and water agreement after arrival, missing patches,
resident imagery and the planning limit. Review RGB differences and
frame-time outliers separately. Timings exclude image captures and the
explicit readiness check. A short sequence of DXGI local memory samples
cannot establish a leak or demonstrate long-term stability.

## Phase 4 hardware and installer qualification

Run from the source root with the parallel Release build, local scenery
and the .NET Framework compiler installed.

```powershell
python tools/diagnostics/earth_hardware.py --flights
.\build-earth\Release\Sim2027.exe --session-test
ctest --test-dir build-earth -C Release -R "PlanetSurfaceCore|ResidencyPolicy" --output-on-failure
python installer/pack.py --check
```

Without `--flights` the script only builds an isolated setup CLI, exercises
a miniature catalog and checks the serialized hardware profiles. The
catalog includes required, selected and unselected files. Repair preserves
the existing seed and reassessment preserves personal settings. The session
test covers precedence, stereo selection, legacy seeds and invalid extensions.

Each run writes its own directory under `build-earth/phase4`. With flights,
the installer seed is passed to `--earth-flight` using `--install-profile DIR`.
This fixture reads settings only from DIR and writes the CSV there. Oahu
desktop and Salt Lake synthetic stereo run for five simulated seconds per
case. The 4 and 24 GiB cases also reverse the two display modes. The summary
reports local usage during flight, the last regional mip and GPU p99 after
two seconds of warmup. It checks the graphics selection, duration, memory
budget and expected imagery detail. A pressure warning above 90 percent
indicates limited headroom even when the run fits.

The planning ceiling uses 85 percent of nominal VRAM as a test assumption,
or 3072 MiB for the unknown adapter case. Available DXGI budget can reduce
this further. At Shared Earth initialization the persistent global color
map starts at mip 2 through 3072 MiB, mip 1 through 4096 MiB and mip 0
above that. This saves about 278 or 222 MiB of source texels without changing
regional mip selection, contact elevations or installed data. Classic keeps
the full global texture. The installer tiers are documented in
[installer notes](../../installer/README.md).

These short flights measure the executing GPU. The synthetic cases exercise
choices only. They cannot establish frame rates on other GPUs, physical RAM
pressure, OpenXR compositor cost, upload peaks during startup or cold disk
performance. Repeat on the target machines before changing the default.

## Phase 5 readiness checks

Use the parallel build. These commands overwrite their own diagnostic logs
and captures. Archive any runs needed for comparison first.

```powershell
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-budget 3481 --journey-test balanced
python tools/diagnostics/planet_journey.py build-earth/journey/shared-3481-balanced
python tools/diagnostics/earth_phase5.py run
```

The explicit Balanced journey overrides the automatic Low test preset.
The 3481 MiB policy ceiling represents 85 percent of 4 GiB. Compare the
Earth staging count and switch duration with the automatic Low run. At
least 3072 MiB of **free** local budget and 4096 MiB of available system
RAM are still required for Balanced Earth staging. A busy adapter can
therefore fall back to loading at the switch. The measured free-camera
journey omits cockpit and headset resources.

The Phase 5 replay uses explicit launcher presets without personal
settings. Balanced Shared uses the same 3481 MiB ceiling. Ultra uses
the available DXGI budget. Classic uses its own memory policy. Each
combination runs in three fresh processes. Time to first frame includes
process launch, asset initialization and the first offscreen render.
The first two trials stop after warmup. File and driver caches persist,
so a fresh process does not establish cold-storage performance.

In the third process Shared makes twelve round trips between Salt Lake
and Oahu at each preset. Classic makes three per preset for reference.
The route follows the Phase 1 descent profile. It adds midpoint orbital
captures and private process memory samples. Frame timings exclude
intentional pacing, the stationary readiness wait, image readback and
memory sampling. Check arrival readiness separately from resident quality.
Shared retains one completed D3D12 command queue per active upload type
(regional detail, parallel geometry, optical pages and survey patches).
The World owns those queues. Allocators, staging buffers and old textures
retire with their batches. Queue reuse starts only after the respective
worker completes. The report flags a steady increase in local usage on
every visit to one site exceeding 1 MiB total over twelve visits.

The comparison checks the first three circuits across renderers and
compares every resident return against the first visit within its process.
A change of more than one mean 8-bit RGB level on repeat visits triggers
review. Results include per-visit memory samples for each location.

Use `python tools/diagnostics/earth_phase5.py report` to recheck the saved
data under `build-earth/phase5`. Read `report.md` for timing and memory
summaries, open `index.html` for first-circuit pairs
and inspect `results.json` for timings, image differences and memory.

## Shared stereo experiments

```powershell
.\build-earth\Release\Sim2027.exe --earth-renderer shared --earth-prewarm --earth-vr-clouds balanced --earth-flight slc stereo 60
python tools/diagnostics/earth_flight.py --compare --seconds 60 build-earth/flight/shared-slc-stereo.csv build-earth/flight/shared-slc-stereo-balanced-warm.csv
```

Add the same switches to a Shared flight with `--vr` to try the headset path.
The default cloud setting is `full`. The optional `balanced` mode reduces
the high cost of rendering the directional cloud grid twice. Its angular
sample count per solid angle scales by 1.15/1.90 before rounding. Both eyes
retain their own depth clipping, volume integration and full-resolution
composite. Very narrow zoom can fall back to screen space as before. The
setting leaves non-stereo views, Classic and cloud quality controls alone.
Check the horizon, cloud edges against the canopy and motion inside a deck
on a real headset before considering a default change.

`--earth-prewarm` draws a stationary view before the first physics step
in Shared Earth vehicle or scenario sessions and flight regressions. A
temporary target uses the window or first eye dimensions. If optical pages
are resident, warm-up also creates one direct queue for subsequent optical
uploads. Only one optical job runs at a time. The queue belongs to the
world and holds no retired scenery between jobs. The nominal
headset pose is never submitted. The loop stops after two consecutive
GPU draws under 7 ms for one eye or 12 ms for desktop, after 32 draws,
or after 350 ms checked between draws. The log reports added loading time.
A later resize, change of pose or different field of view can still incur
work. Include this cost in startup comparisons.

Set `SIM2027_PROFILE=1` in the process environment for per-eye timestamps.
The flight log gains a `-profile` suffix. Pass the printed profile directory's
`passes.csv` to `earth_flight.py --passes` with that log. It checks frame and
eye counts and the GPU total before summing the views. Loading draws have
frame number zero. Offscreen profiles save the last desktop or right-eye
frame in the profile directory as raw RGBA8 `final.rgba` after timing.
The clouds interval includes march, atmospheric integration
and composite. For isolation the final flight argument can also be
`no-clouds`, `no-ao` or `no-clutter` instead of `low`.

Keep Classic available for regression comparisons. Outstanding checks
include physical low-memory systems, cold storage, intermediate detail
boundaries and the remaining Ultra frame spikes during Oahu descents.
The low-memory override alone cannot qualify a machine.
