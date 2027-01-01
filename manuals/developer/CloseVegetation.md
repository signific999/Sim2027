# Close vegetation

Run `build\Release\Sim2027.exe --entry wasatch --density 2 --surface-detail 2`.
Density determines how many candidates survive. Surface detail determines
which survivors have geometry nearby. At level zero Earth keeps the previous
billboards and brush. The surface budget comparison uses this level as its
baseline.

| Earth detail | Bent fronds | Fallen leaves | Fallen wood |
| --- | ---: | ---: | ---: |
| 1 | 16 m | 6 m | 36 m |
| 2 | 32 m | 12 m | 48 m |
| 3 | 48 m | 18 m | 60 m |

Ordinary Earth trees stay in the original camera-facing canopy atlas at
every distance. The two eyes share a placement pass and the shadow pass
uses crossed cutouts. Only explicit alien fans on Earth and special
planetary populations can request a separate tree mesh. The rendering
budget test reports Earth canopy instances in the flora column and checks
that Earth benchmark scenes submit zero close tree meshes. The controller
can reduce undergrowth reach under load.

## Population and placement

The optional `scenarios/surface-populations.txt` file is read during renderer
initialization. Restart after changes. On Earth flora mode 1 uses the existing
imagery and altitude filters. Within 24 degrees of the equator below 1,200 m
it uses broadleaf crowns over large fronds. This is an
illustrative rule and does not identify surveyed vegetation. Mode 2 requests
that tropical mix wherever the other Earth filters allow it. Mode 3 uses
purple fan-shaped plants with faint luminous veins after dusk. Mode 0 suppresses the tree population at positive
detail levels. Dry scrub and rocks remain independent.

Earth uses east-positive longitude, north-positive latitude and the same
surface heights in metres as the scenery shader. Candidate coordinates
use 1/16384 degree cells for trees and quarter cells for brush. Longitude
keys wrap while offsets remain local. Existing road, water, airport and
building exclusions still take precedence. Missing regional imagery falls
back to coarse global color. Forest litter and moss use an estimated canopy
pattern and filtered surface variation below road and paving materials.
They do not change terrain height. Trunks, roots, brush and fallen wood
are visual scenery and do not supply collision.

The alien test loads `scenarios/CrystalGrove.txt` on Martian terrain. Its population
uses the planetary lattice and radial fade instead of Earth atlas proxies.
It is fictional and leaves the installed settings unchanged.

## Photographic surface detail

The six-slice array in `scenarios/ground-cover.rgba` contains three sets
of albedo, occlusion, normal, roughness and height data. See
`scenarios/ground-cover.md` for sources and the offline cook. The 32 MiB
library loads once, independent of geographic extent. Missing or truncated
libraries select the existing procedural ground. Material height is a
blend control only and does not displace contact or surveyed elevations.

Earth uses the existing vegetation, airport and water exclusions. Fixed
east/north fractional cells wrap every 64 cells. The primary patches are
roughly two metres wide in temperate woods and three in the humid low
latitudes. A rotated layer and relief-weighted blend break up repetition.
Normals, roughness and occlusion change local shading. The scan fades
from 13 to 44 m and by projected footprint. Snow, roads and paving apply
afterwards. On the Moon and Mars the local metre chart uses a 3.1 m
mineral analogue with the body's own colour, fading from 12 to 35 m.
Tire tracks take precedence. These are illustrative materials, not surveys.

Understory plants bend five fronds across four sections each, using 20 quads per plant. The closest cascade shadows the same cutouts. Patch density varies
on a fixed world lattice. Only unoccupied eligible cells can add fallen
leaves. These follow the local terrain gradient, fade under snow and do
not add individual shadow draws. At positive detail, a second grid of 1/131072 degree cells covers the
nearest 6, 12 or 13 metres depending on level. These low clumps use the
same vegetation and street exclusions, and share the existing draw buffer.
The five optional photographic cutouts
in `scenarios/undergrowth.rgba` share the extended foliage atlas with a
broadleaf scan in `scenarios/broadleaf.rgba`. See `scenarios/Undergrowth.md`
for credits and rebuild instructions.
The fallback is generated at startup. Restart after changing textures.

One local source can displace low plants. A loaded main
rotor supplies an approximate radial wash based on hub load and rotor
radius. A vehicle with loaded, moving wheels supplies a footprint based
on body radius and wheel ground speed. A walker can also bend nearby plants.
The displacement eases away with distance and height. It leaves no trail,
adds no forces and does not move the tree trunks.

## Checks

From the repository root in PowerShell, with the Windows SDK compiler on PATH
or an explicit `-Dxc` path, run

```powershell
.\tests\rendering\flora_test.ps1
.\build\Release\Sim2027.exe --canopy-test
.\build\Release\Sim2027.exe --tree-profile-test
python tools/diagnostics/tree_profile.py --check
.\build\Release\Sim2027.exe --evergreen-test
python tools/diagnostics/evergreen.py
.\build\Release\Sim2027.exe --surface-budget --desktop
.\build\Release\Sim2027.exe --surface-budget --supersample
python tools/diagnostics/ground_views.py
```

The ground viewer in `build/ground-views.html` shows six views per site.
The budget diagnostic captures these at 1.7 m eye height, outside the
timing loop, looking down 16 and 39 degrees along three bearings.

The profile test walks 32 m from the canyon start toward the roadside
trees with detail off and standard. It also renders six evergreen tiles
and one broadleaf at 34 m from two directions and 16 m from one direction.
Two additional views at 7.9 m use a wider field of view to fit the complete
crown. Their area tolerance is 15% and their maximum mean channel change
is 8/255. `build/tree-profile/branches.csv` records their silhouette overlap
as a diagnostic only because the gaps between shoots vary with bearing.
These isolated pairs deliberately enable the shelved meshes under fixed light without shadows. The NumPy check
at 34 and 16 m requires silhouette intersection over union of at least 0.93, area within
7% and a maximum mean channel change of 4/255. Save a baseline capture
directory including profiles.csv and pass its path with `--before` for a
visual report in `build/tree-profile/report.html` (requires Pillow).

The evergreen test follows four fixed Wasatch routes from 49 to 2 m and
checks continuous billboard coverage and absence of ordinary tree meshes. It needs
local Wasatch imagery. The Pillow viewer in `build/evergreen/report.html`
uses 1600 × 1000 RGBA8 captures and the GPU mesh fractions. To compare
revisions, save `build/evergreen` before rerunning and supply the saved
directory to `evergreen.py --before`. It rejects mismatched route logs.

The shader test evaluates constant inputs for trunk seams, fixed roots,
folded fronds, alpha cutouts, longitude wrapping and three disturbance
states. The renderer tests check stationary images, translation, population
counts and timing. Compare `build/surface-forest-2.rgba`,
`build/surface-jungle-2.rgba` and `build/surface-alien-fixture-2.rgba` with
their level-zero counterparts as 1280 × 720 RGBA8. The jungle view requires
local Hawaiian coverage. Read paired GPU deltas separately from total
frame time. Offscreen stereo excludes the headset runtime and compositor.

## Provo Canyon roadside check

After rebuilding Sim2027, run `build\Release\Sim2027.exe --surface-budget --roadside`
and `python tools/diagnostics/ground_views.py --roadside`. Open
`build/ground-views-roadside.html`. The two US 189 cameras start 9 m right
of the canyon and riverbend entry points at 1.7 m above terrain. Check
the road edges in both directions for vegetation on pavement. The benchmark
looks along each entry heading at 8 degrees down. It checks visibility against
Off and uses the forest targets of 1.2 and 2 ms per stereo pair at standard
and high detail. See `build/surface-budget-3200-roadside-summary.csv`.

Warm exposed ground reuses the mineral scan and keeps local imagery colour.
The close grid shares cells between grass and small stones with a 1.5 m
road buffer. Larger brush retains 2 m clearance. Green non-valley terrain
in the local survey can carry understory below 1550 m. These are visual
effects only. Road height and vehicle contact remain unchanged.

## Global land fallback

Run `build\Release\Sim2027.exe --surface-budget --global` followed by
`python tools/diagnostics/ground_views.py --global`. The diagnostic retires
the local survey patch for five remote views, renders from 1.7 m and compares
Off with enabled detail at 3200 square pixels per eye. Check
`build/ground-views-global.html` and `build/surface-budget-3200-global-summary.csv`.

On Earth the final imagery colour guides the choice between forest litter,
tropical litter and a colour-preserving mineral texture. Bright terrain uses
less relief. Unknown coverage defaults to mineral grain. These are illustrative
materials only. The elevation source, vertical datum, water and contact tests
do not change. Surface detail and ground population must be enabled. Open water,
cut surfaces and airport footprints retain their dedicated rendering.

The ground material fades between 13 and 44 m and with pixel footprint.
At 60–65 degrees latitude the angular chart transitions to a polar stereographic
chart on the 6371000 m sphere. The CPU supplies a 128 m repeating phase and
local derivatives for both eyes. Beyond the 65 degree object grid limit only
the material remains. Missing scan data uses procedural surface variation.
