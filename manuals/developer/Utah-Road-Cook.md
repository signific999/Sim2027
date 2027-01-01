# Supplemental Utah road cook

The Shared renderer can use the optional directory `data/utah-roads`.
The base Utah survey, route points and original road files stay in place.
The supplement adds surface geometry and visual streets around airports
and along selected portions of I-15, I-80, I-84, US 89, US 91, US 189,
US 40, SR 36 and SR 39. It does not establish end-to-end route connectivity
or grade-separated traffic at every mapped crossing.

## Rebuild

Use the simulator root and Python with NumPy, SciPy, osmium and the existing
scenery tool dependencies. Keep the same [Geofabrik Utah extract](https://download.geofabrik.de/north-america/us/utah.html)
for all stages. Place it at `build/utah.osm.pbf`. These derived databases
contain © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)
data, licensed under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
Keep attribution and source information with the data.

```powershell
python tools/scenery/roads.py --extract --routes
python tools/scenery/utah_road_regions.py
python tools/scenery/utah_street_regions.py
python tools/scenery/utah_roadside_regions.py --extract build/utah.osm.pbf
python tests/world/utah_street_regions_test.py
python tests/world/utah_roadside_regions_test.py
.\build\Release\Sim2027.exe --earth-renderer shared --airport-test roads
```

The first step refreshes `build/utah-roads.json.gz` without replacing the
base pavement files. Skip it when reusing an existing graph. The last cook
can reuse `build/utah-roadside-regions.json` if its extract is unchanged.
Each of the three supplemental cooks accepts `--output build/road-preview`.
Use the same fresh output directory for all three when testing revisions.
Restart the simulator and World Editor after installing the completed set.
Only entries named by `index.txt` are considered. Missing optional data
falls back to the original coverage.

## Coordinates and precedence

The text index contains signed integer x and y per line, one folder
`x_y` per tile. Longitude increases east and latitude increases north,
in WGS84 degrees. The southwest corner is
`(-112.03125 + x/8, 40.1875 + y/8)`. Road geometry uses the base origin
`(-112.03125, 40.1875)` and 84,900 m and 111,060 m per degree respectively.
The same 1/16,384 degree grade lattice continues across tile boundaries.

Each `roads.bin` starts with a row-major 512 by 512 little-endian uint32
directory. Zero means use the base page, or unmodified terrain if absent.
Other entries index float4 records after the directory. Each page has a
header with the segment count, four rows of four height samples, then two
float4 records per segment. A zero height carries no displacement. Page
grades use metres in the Earth DEM vertical frame. Keep the base
`data/roads.bin` and `data/roadside.bin` together when recooking.
The supplement copies the original heights and segments on overlapping
pages, omits duplicate parallel lanes and leaves cut, crosswalk and
bridge areas to the base renderer. A 32 m guard surrounds deck triangles.

The cook samples `data/earth/76.bin` at 240 samples per degree and blends
`data/slc.bin` at the original survey edge. It rejects coordinates outside
the available DEM. Elevations are estimated from this surface. The road
network uses shortest-path envelopes targeting 6.3% longitudinal grades
on major roads and 10.5% on others before lattice interpolation. Terrain
blending, intersections and higher-priority airport surfaces may change
final contact grades.

At shallow mapped lake crossings, I-15, I-80, US 89 and US 91 can use
estimated embankments. The cook allows up to 1.5 m below the nominal lake
at the source midpoint and targets 6 m above the coarse lake level, which
includes 5 m of classification tolerance. This does not represent a measured
bridge or a waterway through the embankment. Other wet segments are skipped.
In this cook those omissions total about 18.6 carriageway km, chiefly Bird
Refuge Road and Wendover Cut-off. New bridge decks and tunnels are not
modeled. A paved centreline alone does not establish vertical clearance.

## Visible streets and fixtures

`street-pages.bin` uses 64 m pages and endpoints quantized to 0.125 m
relative to the tile. Existing visual coverage takes precedence.
`streetlights.bin` contains two uint32 words per lamp. Local centres use
0.3125 m steps. The upper 12 bits of the first word encode
`clamp(round(height * 1.6) + 32, 1, 4095)` for height in metres. The cook
uses packed road triangles where available (31,619 of 141,669 lamps in
this cook) and the DEM elsewhere. Lamps above 2,530 m and lamps
classified as wet are omitted. Neither layer changes contact.

`fixtures.bin` uses the RDS1 format with signed 512 m blocks relative to
the base Utah origin. Guardrails use mapped `barrier=guard_rail` ways.
Speed signs use mapped mph limits and estimated right-shoulder positions.
The cook interpolates the final graded terrain triangles, so rerun it
after changing road grades.
