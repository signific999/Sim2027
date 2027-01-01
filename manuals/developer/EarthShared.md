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

## Installed airport starts

Both apps read sorted `airports/*/Airport.xml` definitions at startup. See
`airports/KOGD/Airport.xml` for an example. An optional `Entry` is the
destination ID of the first open runway start. Set `Name` to the display
name and `Zone` to a Windows time zone ID. The existing ICAO and runway
designators supply the rest of the label. Keep runway ordering stable.
Subsequent ends append their exact designator to Entry. Closed runways
are skipped. Omitting Entry leaves existing destinations unchanged.

Launch coordinates come from the same WGS84 strip frame as wheel contact.
The inset is 110 m beyond the displaced threshold, capped at one quarter
of usable length. Heading is true degrees, clearance 2.1 m and pitch -5
degrees. Default and installed ID collisions are errors. Existing personal
entries retain their indices and override installed IDs with a diagnostic.
Installed starts are read-only in World Editor. Restart after editing files.

## Airport pavement residency

Both renderers and World Editor use the same airport catalog. Strip profiles,
fixture geometry, contact heights and taxiway line records remain available.
CPU pavement masks use per-row runs with exclusive ends. Wheel queries
interpolate the same four samples as the expanded GPU mask. This preserves
the TXY1 rotated grid and TXY2 local metre frames without a recook.

Within 24 km of an airport's bounds the scheduler requests its ground map.
A resident map stays eligible to 32 km. Planning runs after roughly 0.005
degrees of movement on either axis or immediately on missing local contact.
Distances are horizontal and longitude wraps. Nearest fields enter first,
up to eight, with a stable height-ordered pack on 32 m boundaries.
The RG8 mask is cropped to the occupied rectangle within 8192 by 8192.
A map that cannot fit retains its runway rendering and CPU contact.
The segment texture is capped at 1024 by 16384 float4 records.

One worker uploads the table, mask, grades and segments to a private
queue. The frame thread discards stale plans and publishes all four views
together after completion. No coverage binds empty views and releases the
old textures. Teleporting directly onto an unloaded field may briefly wait
for its map. The simulator still keeps CPU data for each installed field.
The [airport lights](Airport-Lighting.md) use independent distance limits.
The procedural clutter pass checks the shared airport index in all regions.

Run `build\Release\Sim2027.exe --earth-renderer shared --airport-test northern-utah`
for the atlas, contact and launch checks. Use `--airport-test lighting`
for the long-range fixture checks.

### Coarse lake corrections

The optional `airports/WaterExclusions.txt` lists whitespace-separated
integer x, y and HydroLAKES ID, one record per line. Lines starting with
`#` are comments. Coordinates index the 240 cells per degree WGS84 grid
east from -180 and south from +90. An exclusion only removes an exact
one-cell run with the given ID before both CPU point queries and GPU
patch assembly. It supplies no height and does not override the higher
resolution regional reservoir survey. Unmatched records log a warning.
Invalid coordinates or IDs reject the overlay. With no file, the original
lake runs remain intact. Restart both apps after changes.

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

### Startup globe imagery

Install georeferenced ET01 files below `PlanetaryContent/Earth/Regions`
and restart. The launcher reads the same validated, priority-ordered
`planet::earth::tiles()` catalog as Shared Earth. No launcher raster entry,
region coordinate check or extra image copy is required. Keep destination
definitions and airport strips in their existing catalogs. An image alone
does not define a selectable place. Include the layers and provenance in
the intended installer group before testing an installed build.

The orthographic preview culls by the visible cap, chooses mip levels from
the projected pixel footprint and fades in layers from 24 to 6 source pixels
per display pixel. It filters across gutters, applies a 32-source-pixel edge
fade and composites by coverage. Transparent pixels reveal lower priorities,
then the existing regional or global preview. One mapped page address per
visible layer is cached for the draw. No simulator GPU residency is required.

Run `python tests/world/launcher_map_test.py` after a Release build. It
installs a temporary nested catalog across the date line, checks all three
mips and tests alpha, priority and rejection of a malformed file. With
local scenery, add `--installed` to check the Swiss and Northern Utah
layers against source pixels and inspect the Hawaii and Utah fallbacks.
The diagnostic writes unmarked views, views with pins and a zoom log to
`build/launcher-map`. Open `index.html` there to review both versions.
Clicking a runway pin or selecting a runway entry fits the strip endpoints
when the current zoom is too wide. The route test follows grouped pins
from the world view and exercises the same final camera framing.
Include a new destination in the local test matrix
when accepting a region. Check approach scale, runway scale and the edge
of coverage in addition to the world view.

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

## Optional Utah roads

See the [offline cook](Utah-Road-Cook.md). Shared indexes 1/8-degree cells relative to the base Utah grid. It keeps the original bridge and cut references intact. Missing or invalid supplemental cells fall back to base coverage. The Heber airport cook uses KHCR/GradeExclusion.geojson to reduce apron grade blending along Airport Road.

The supplemental GPU set targets 64, 128, 256 or 512 MiB at policy thresholds of 5000, 8000 and 16000 MiB. Road detail levels 0 and 1 cap this at 64 and 128 MiB. Memory pressure lowers the tier. Uploads, retiring buffers and CPU staging can temporarily consume additional memory. Up to 24 nearby cells are selected. Above 35 km planning height the set clears. A low-altitude teleport to an unloaded cell can wait for publication.

Run the Release simulator with `--earth-renderer shared --airport-test roads` for surface probes, malformed data, selection and the I-80 seam. Generate the replay with `python tools/diagnostics/road_regions.py`, run the simulator with `--earth-renderer shared --earth-budget 4096 --earth-route build/road-regions.txt balanced roads`, then use `python tools/diagnostics/road_regions.py --report balanced`. Compare settled frame costs separately from teleport latency. The override tests policy on the installed GPU.

## Hawaii road residency

The existing regional worker replaces one island atlas at a time. The CPU still uses the original directory and contact records. In Shared, a negative width in the first float4 of t50 selects the compact t49 layout. Its absolute value is the longitude extent in degrees. One directory word per 8 by 8 block points to 64 row-major page keys, with zero meaning absent. Both levels use 1024 words per GPU row. The first level has 512 blocks per degree. Page keys still address the original spline, deck and stripe records. This preserves the existing geographic frame and sea-level heights. Positive widths retain the original directory format.

In Shared, island streetlights inside airport bounds are excluded on paved airport surfaces and within 150 m of runway axes from 1 km before the strip to 1 km beyond it. Water and elevation limits still apply. The streetlight file counts candidates before masking.

Use [Hawaii](../user/Hawaii.md) for data sources and recooking. With the pack installed run the following commands from the repository root.

```powershell
python tests/world/hawaii_streets_test.py
.\build\Release\Sim2027.exe --earth-renderer shared --airport-test hawaii-roads
.\build\Release\Sim2027.exe --earth-renderer shared --hawaii-test
python tools/diagnostics/road_regions.py --hawaii
.\build\Release\Sim2027.exe --earth-renderer shared --earth-budget 4096 --earth-route build/hawaii-roads.txt balanced hawaii-roads
python tools/diagnostics/road_regions.py --hawaii --report balanced
```

The surface test compares every packed directory entry with the CPU source. The replay checks residency, water and frame cost at 12 locations across six islands. It writes captures and timing logs under build-earth/hawaii-roads. Use ultra without the budget override for a native-budget comparison. Timings include the whole scene. Arrival latency includes terrain and imagery loading.

## Swiss city packs

The Shared renderer uses the layouts in src/world/scenery/city_layouts.inl. Each row specifies the directory dimensions in 1/4096 degree pages, southwest WGS84 corner in degrees, metres per degree east and north, folder and divider marking style. The regional worker stages one city pack at a time. Installed coverage takes precedence over nearby preload margins. Missing required files leave base coverage in use. City layouts use a negative quality code in t50, encoded as minus one minus the quality setting. The first five words in t49 hold the local metre scales, directory dimensions and divider selector. White uses dashed lane dividers on marked segments. DoubleYellow is the default for the older packs. Block offsets include this prefix. The 8 by 8 packing, surface contacts, 1/16384 degree grade posts and terrain interpolation otherwise follow the island path.

See [Swiss scenery and attribution](../user/Switzerland.md), [regional elevation](Regional-Survey.md), [imagery](Swiss-Imagery.md) and [LSZH](../../airports/LSZH/Sources.md). Use the same Geofabrik Switzerland PBF throughout. Place it at build/switzerland.osm.pbf. Fetch the 18 Copernicus tiles as described in the elevation guide. Extract water polygons before preparing the elevation mosaic. Prepare LSZH before city geometry so the terminal footprints are excluded.

```powershell
python tools/terrain/swiss_water.py
python tools/terrain/swiss_dem.py --cook
python tools/scenery/swiss_cities.py --extract
python tools/scenery/swiss_cities.py
python tools/scenery/swiss_bridges.py --extract --dest data
python tools/terrain/swiss_rivers.py
python tools/scenery/swiss_bridges.py --only oberland --river build/swiss-rivers/interlaken.riv --dest data
python tests/world/swiss_rivers_test.py
python tests/world/swiss_bridges_test.py --river build/swiss-rivers/interlaken.riv
Copy-Item build/swiss-rivers/interlaken.riv data/surveys/interlaken.riv
python tools/diagnostics/swiss_crossings.py --root data
python tests/world/swiss_cities_test.py
python tools/diagnostics/swiss_grades.py --root data --max-grade 15
python tests/world/swiss_road_audit_test.py
python tools/scenery/swiss_road_audit.py --root data
.\build\Release\Sim2027.exe --earth-renderer shared --airport-test swiss
python tools/diagnostics/swiss_tour.py
.\build\Release\Sim2027.exe --earth-renderer shared --earth-budget 4096 --earth-route build/swiss-tour.txt balanced swiss
.\build\Release\Sim2027.exe --earth-renderer shared --earth-route build/swiss-tour.txt ultra swiss
```

The city cook uses osmium, NumPy, SciPy, rasterio, Pillow and Shapely 2.1 or later. For parallel cooks run one process per layout with --only and the folder stem, then cook bridges last. The city pass regenerates roadside.bin. OSM tunnels and access-restricted streets are omitted. The street layer has no independent contact. Selected surface roads use the EGM2008 survey and cubic road atlas. The cook clips crossing ways at the 60 m inset. After blending intersections it fits the shared height controls between upper and lower slope envelopes on an eight-neighbour graph. Constraints relax on outer shoulders to preserve switchbacks. Corrections taper to zero within 30 m of the pavement edge. Zero elevation controls remain missing. Check both tire splines and rendered triangles along the clipped centrelines at intervals of at most 3 m. This check excludes water, airport and deck overrides. For road-only work use --roads-only --output with a staging directory containing the matching surveys/switzerland.dem. Run swiss_bridges.py with --source and --dest pointing there and verify both files together before installing. The bridge cook adds estimated raised spans at selected river crossings in Zürich, Lucerne, the Bernese Oberland and Gotthard. Wheel contact checks the elevated surface from above and leaves water in place below. Building meshes are ranked by approximate volume and limited to 620,000 faces per pack.

For a reviewed residential continuation, record the two OSM endpoint IDs,
half width and landing distance in metres in `tools/scenery/swiss_approaches.json`.
The abutment ID fixes direction even for a reversed way. The south end of
Brienzstrasse uses an 8 m landing, two vertical curves and a level exit at
Höheweg. This is an estimated profile on the existing road lattice. The
unmarked asphalt shares the deck's pavement material, with the stripe
transition applied to aligned approaches. Rebuild the road and bridge
packs together and replay the saved location with `--session-view`.

The broader audit writes `build/swiss-road-audit/flags.csv` and `summary.json`.
Its review thresholds are 15% grade, 10% crossfall across 3 m and an
8 percentage point change between successive intervals of up to 5 m.
Check the local streets around a changed shoulder as well as the approach.
Use `--only oberland --near 7.865233 46.690016 100 --dest build/road-grade/local`
for a 100 m half-width box at the south landing. The audit excludes deck
footprints. Terrain-only and partially graded streets can follow steep
DEM slopes. Inspect flags against vehicle contact before changing profiles.

### Local street and bridge approach finishing

After the Swiss base road and bridge cooks, keep a clean copy of the five
`swiss/<area>/{roads,roadside}.bin` pairs, span reports and initial audit
in the same baseline directory. Keep the OSM extraction and water polygons
unchanged between passes. Use a fresh output directory each time. The
following commands assume the baseline is in `build/network-grade/before`.

```powershell
$base = 'build/network-grade/before'
$work = 'build/network-grade/cook'
python tools/scenery/swiss_road_audit.py --root $base --reports $base --dest $base
python tools/scenery/swiss_road_finish.py --source $base --reports $base --work $work
$out = "$work/final"
python tools/diagnostics/swiss_grades.py --root $out --max-grade 15
python tools/diagnostics/swiss_road_delta.py --before $base --after $out --dest $out
python tools/diagnostics/swiss_approach_review.py --before $base --after $out --dest $out
python tools/scenery/swiss_mountain_review.py --before $base --after $out --dest $out
python tools/scenery/swiss_road_audit.py --root $out --reports $base --dest $out
python tests/world/swiss_road_banks_test.py --root $out
python tests/world/swiss_quay_test.py --root $out
python tests/world/swiss_road_audit_test.py
```

The initial review uses the original runs within 75 m of a deck end.
OSM endpoint IDs and WGS84 review locations in `swiss_approach_sites.csv`
identify the priority corridors. The broad pass fits connected local streets
on the existing cubic lattice before the constrained approach pass adjusts
shared controls. The signs of the grades matter when checking a crest.
Retain tight turn apexes and sustained mountain climbs. Review new flags
and main-road triangle errors alongside the total flagged distance.

City road page header w is an optional numeric 16-bit dry-bank mask.
Bit x + 4y identifies a height post on the 4×4 page, from the southwest.
At the nearest 1/16384° post, a set bit suppresses coarse DEM1 water.
RIV1 still takes precedence. Zero restores the existing survey behaviour.
Missing or invalid heights on set bits are rejected at load. Both contact
and the shared renderer read the same page. The shoreline cook requires
the mapped landward side of the road along the reviewed Lucerne corridors.

At Bahnhofstrasse in Interlaken, the surveyed Aare reaches inside a wheel
path. The final cook adds RDS1 driving triangles and edge support while
retaining the river. The dry approach uses an estimated 9% rise. The
fixed-run review interpolates the added surfaces and records underlying
terrain separately in the CSV. At site 25 the terrain reaches 16.3%,
the driving surface reaches 10.3% over the reviewed intervals and the
change between adjacent grades still exceeds the 8 percentage point limit.

Install the verified final road pairs together. Run the native Swiss test
after installation. It writes `build/swiss/road-contact.csv` at fixed
intervals from the original 42 runs, including water and deck overrides.
The full audit excludes intervals touching elevated decks. Compare the
original samples as well as this new scan. Daylight replays are in
`tests/world/swiss-road-view.txt`, `swiss-bank-view.txt` and
`swiss-quay-view.txt`. Use the Shared Earth route runner at ultra quality.

The 20-view replay, including four views across the Matterhorn imagery transition, writes to build-earth/swiss. Each case starts with a stationary readiness check, then two warm-up frames and 27 moving frames. Log arrival latency separately from the settled GPU time. The 4096 override only tests memory policy.
