# Shared regional elevation surveys

The Swiss survey covers 5.75° to 10.75° E and 45.70° to 47.95° N. It
includes Zürich, the Swiss Alps and adjoining terrain. Copernicus GLO-30
is a surface model. Buildings, forest canopy, snowy ridges and the limited
horizontal sampling affect apparent heights. Narrow peaks can be much lower
than their surveyed summits. No peak silhouettes are added procedurally.

## Reproduce the Swiss pack

Run from the simulator root with Python, NumPy, Requests, Rasterio and
pyosmium installed. Use the same [Swiss OSM extract](https://download.geofabrik.de/europe/switzerland.html)
as the cities and airport in `build/switzerland.osm.pbf` and the existing
[HydroLAKES run file](../user/Water.md) in `data/hydrolakes.bin`. Close the
simulator and editor before replacing the mapped file.

```powershell
python tools/terrain/swiss_water.py
python tools/terrain/swiss_dem.py --fetch --cook
python tests/world/swiss_dem_test.py
.\build\Release\Sim2027.exe --earth-renderer shared --airport-test swiss
```

The terrain cook reads 18 one-degree COGs in `build/swiss-dem`. Reuse
the downloaded data with `--cook`. Missing or invalid source samples fail
the cook before it publishes a new survey. The Python test checks the
extent, original tile joins and representative water and land posts.
The simulator test requires the rest of the Swiss scenery. It checks a
malformed header, longitude wrapping, edge blending, representative terrain
heights and D3D12 readback of both elevation levels.

## DEM1 layout and streaming

Shared discovers up to 32 optional `data/surveys/*.dem` files on first
use. Restart to change coverage. Avoid overlapping packs. The deepest
interior wins and sorted file order resolves ties. Keep neighboring
survey footprints at least 3° apart because the GPU holds one selection.
The main global DEM and water remain available without a survey. Invalid
headers or file lengths generate a warning and the file is skipped.

The 32-byte little-endian header is `<4siiidd` with magic `DEM1`, width,
height, posts per degree and the west and north coordinates of the
first post. The WGS84 longitude and latitude grid is north first. The
Swiss grid has 18,000 × 8,100 posts at one arcsecond. Heights use the
EGM2008 geoid. Signed 16-bit words encode sixths of a metre with the low
bit reserved for water, giving one-third metre increments within each
class. Every post is valid. There is no no-data sentinel. The overview
immediately follows the fine grid and represents 5 × 5 boxes. Its wet
majority cells average only the wet samples.

CPU samples use the mapped fine grid. The existing Shared elevation worker
uploads an R16_SNORM atlas in t105 with a 4096 × 4096 window above the
overview. It swaps both the frame metadata and the texture after fencing.
The Swiss texture uses 44.66 MiB, with temporary overlap during replacement.
The worker requests a new window after a 1,024-post shift. Gradients and
heights blend to the overview from 1,600 to 2,046 posts from the window
centre. The outer 160 posts of survey coverage blend into the parent DEM.
The survey is applied before road and airport grades. Shadows, terrain
normals, clutter placement and light occlusion use the same elevation source.

OSM polygons define the near shoreline. Flat half-metre Copernicus water
tables near HydroLAKES cells fill gaps, particularly across national
borders. A dominant level in a mapped lake extends to its near shore.
Flowing water can retain a slope. The nearest post determines water
inside the full-weight survey. Raised terrain five metres above that
level stays dry. The transition band uses global water. A generic
12 m water depth is an estimate and is unsuitable for navigation.

### Local river and bank refinement

Shared Earth reads optional RIV1 patches from `data/surveys` inside the
full-weight portion of a DEM1 survey. Interlaken is the first example.
The 48-byte little-endian header (`<4siii4d`) gives magic, width and height
(both 2048), flow flag (0 or 1), first post longitude and latitude in WGS84
degrees, then positive posts per degree east and south. Three north-first
signed 16-bit planes hold EGM2008 surface height in sixteenths of a metre,
signed distance to shore in decimetres (positive in water), and estimated
depth in centimetres. On dry land the last plane is a negative percentage
of allowed bank grading. Zero protects buildings and transport corridors.
With flow enabled, two more signed 512-square planes give east and north
surface drift in cm/s at the centres of 4×4 groups of posts. OSM line
direction guides a visual estimate on rivers and canals, independent of
vehicle forces. The water shader crossfades two six-second ripple phases.
The 129 additional packed rows use about 1 MiB.

Missing files, rejected headers, or any zero height in the four-post
interpolation footprint leave DEM1 in charge. The outer 32 posts blend to
the underlying heights. A mapped channel replaces the coarse wet mask.
The bed approaches the waterline near shore. Dry grading eases back to
terrain between 4 and 16 m inland. Raised decks keep independent contact
above the channel. Survey ground, road grade and bank grade can differ on
steep approaches. This is an illustrative bed, without hydraulic simulation.

At mixed shoreline cells the dry grading percentage is normalized over
dry taps only. Wet taps supply depth per metre of inward distance, tapered
to the zero contour with a 2 cm minimum depth. CPU contact, GPU terrain
and offline bridge supports use the same rule.

The Shared renderer draws a separate near water surface using the first
terrain ring's 512×512 index pattern. Its vertices read water elevations
at roughly 8 m spacing. Pixels use the 2 m shore field and depth test
against the graded banks. Shallow water blends over the bed and writes
depth before the bridge and vehicle passes. Near geometry transitions to
the terrain water material between 2.2 and 3.8 km using the largest
camera-relative axis distance. There is no additional river texture.
The river shares the lake Fresnel response and cloud reflection field.
Reflected rays use the valley height map for mountain visibility and
two shore probes at 6 and 15 m above the water for approximate foliage
colour. These probes use the same imagery as land cover. They cannot
resolve individual trees or the underside of a bridge. Wet road surfaces
and water use the direct cloud transmission for sun highlights.

For a read-only visual comparison of an Earth surface checkpoint, run
`build/Release/Sim2027.exe --earth-renderer shared --session-view`.
This overwrites `build/session-view.rgba` (1280×720 RGBA8). Preserve
the first frame before repeating the command after a shader change.
The capture freezes the saved camera, simulation and water clocks while
streaming settles. Graphics quality comes from the current desktop profile.

The regional worker uploads one nearby patch with the DEM window, using
3,073 extra rows of the 4,096-wide R16 atlas (24 MiB plus one row).
The first two planes sit side by side and the third folds at row 1,024
with a repeated filter row. The three overlapping Oberland grids share
2 m post and 8 m flow alignment. Selection maximizes the angular margin
to the nearest edge. CPU contact selects per point and the GPU selects
at the quantized streaming anchor. Only one grid is resident on the GPU.
The periphery can switch to DEM1 when the anchor changes. Do not assume
simultaneous coverage of neighbouring grids. The independent channel
surface fades into the lake material from 48 to 112 m offshore. Clutter
stays 1.5 m back from the signed waterline at half weight and above.

Run `python tools/terrain/swiss_rivers.py` after cooking the Swiss survey,
city caches and initial DEM-only bridges. Use the initial deck report as
the input, before adding the river-specific spans. Rebuild the Oberland
bridges with the staged river as described in [EarthShared](EarthShared.md).
The staged file is `build/swiss-rivers/interlaken.riv`.
Run `python tests/world/swiss_rivers_test.py` and copy the verified file
to `data/surveys`. Restart the application after replacing assets.
Cook each additional site with the matching bridge reports in place.

```powershell
foreach ($site in 'thun-delta','brienz-inlet','limmat','reuss') {
    python tools/terrain/swiss_rivers.py --site $site
    if ($LASTEXITCODE) { throw "Failed to cook $site" }
}
python tools/diagnostics/swiss_waterways.py --root build/swiss-rivers
```

After reviewing clearance, install the four staged files beside
`interlaken.riv`. Run the [Swiss road finishing pass](EarthShared.md)
from the original road baseline with the Thun grid present. The final
`swiss_quay.py` step joins the crossing on OSM way 1327245552 to the
five existing edge posts of the first deck, then follows the road spline
onto the far bank. The 38 m extension is estimated from the mapped way
and the grading controls. Keep the finished roadside file with the roads.
Check `tests/world/swiss-delta-crossing.txt` after cooking.
Run `python tests/world/swiss_waterways_test.py` and
the native Swiss airport test. The route files `swiss-delta-view.txt`
and `swiss-waterways-view.txt` in `tests/world` exercise both mouths
and the urban grids. The audit writes `build/river-view/crossings.csv`
and `shoreline.csv`. The latter screens mapped polygons of at least
5,000 m² at roughly 25 m intervals across the Swiss extract. Counts
identify areas to inspect for coarse edges, not confirmed defects.
Run `python tools/diagnostics/swiss_crossings.py --root data` for the
five-pack crossing review. Its overlap counts describe clipped road ways
and the original DEM mask. A reported overlap requires inspection.
The Swiss airport test checks contact and reads the packed GPU planes back.
Use `tests/world/interlaken-river.txt` with the Shared Earth route runner
for views at the bridge, along the bank and above the valley.

Reproduce the low Brienzstrasse view and check the projected banks with

```powershell
.\build\Release\Sim2027.exe --earth-renderer shared --earth-route tests/world/river-view.txt ultra
python tests/world/river_view_test.py build-earth/phase5/ultra/shared
```

This daylight replay uses the saved eye pose, without the player vehicle.
The colour test is a proxy for shoreline errors. Inspect the upstream and
downstream views, near approach and foliage shadows alongside its results.

## Sources and attribution

Produced using [Copernicus WorldDEM-30](https://registry.opendata.aws/copernicus-dem/)
© DLR e.V. 2010–2014 and © Airbus Defence and Space GmbH 2014–2018,
provided under COPERNICUS by the European Union and ESA, all rights
reserved. The cook mosaics, crops and quantizes the heights, adjusts
water surfaces and creates a filtered overview.

Water geometry includes © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)
via Geofabrik under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
The derived hydrography also uses [HydroLAKES v1.0](https://www.hydrosheds.org/products/hydrolakes),
[Messager et al. (2016)](https://doi.org/10.1038/ncomms13603) under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
