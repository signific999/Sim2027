# Airport surfaces and lighting

Select Earth and one of the airport entries in the launcher. The existing Salt Lake City runway entry still starts near the centre of 16L/34R.

| Command | View |
| --- | --- |
| `Run-Sim2027.cmd --entry kslc16l --vehicle F15D` | Asphalt facing 16L |
| `Run-Sim2027.cmd --entry kslc34l --vehicle Corvette` | Jointed concrete facing 34L |
| `Run-Sim2027.cmd --entry kslc35` | Past the displaced threshold of 35 |
| `Run-Sim2027.cmd --entry kslc34r` | Free camera on final, about 1.6 km south of 34R |

**Scenery settings > Runway detail** controls surface shading. Low keeps the major markings, pavement, joints, weathering and touchdown deposits. Balanced adds aggregate, repairs and fine cracks. High adds microtexture, transverse grooves and normal variation. The equivalent command line option is `--runway-detail 0`, `1` or `2`. Geometry, tire contact and markings are independent of the quality setting.

Runway and approach lights now fade between 22 and 32 km of slant range. In clear daylight, approach aids remain active while runway edge lamps stay off. Beam direction, terrain and reduced visibility can shorten the useful range. See [airport lighting](../developer/Airport-Lighting.md) for details.

## Northern Utah

Use the Earth destination list in Sim2027 or World Editor. For example, run `Run-Sim2027.cmd --entry kogd` to face Ogden runway 03. Starts are on the centreline beyond the landing threshold, including any displacement. These airports use Mountain Time.

| Airport | Runway ends and entry IDs |
| --- | --- |
| Ogden-Hinckley | 03 `kogd`, 21 `kogd21`, 17 `kogd17`, 35 `kogd35` |
| South Valley Regional | 16 `ksvr`, 34 `ksvr34` |
| Skypark | 17 `kbtf`, 35 `kbtf35` |
| Logan-Cache | 17 `klgu`, 35 `klgu35`, 10 `klgu10`, 28 `klgu28` |
| Heber Valley | 04 `khcr`, 22 `khcr22` |
| Brigham City Regional | 17 `kbmc`, 35 `kbmc35` |
| Spanish Fork Municipal | 12 `kspk`, 30 `kspk30` |
| Morgan County | 03 `42u`, 21 `42u21` (unlit runway) |
| Tooele Valley | 17 `ktvy` (MALSR and right PAPI), 35 `ktvy35` |
| Wendover | 08 `kenv`, 26 `kenv26`, 12 `kenv12`, 30 `kenv30` |

These fields include mapped taxi routes, aprons, markings, lighting and simplified airport buildings. Survey coverage varies. Ogden, Logan, Brigham City, Morgan County and Wendover lie beyond the original Salt Lake elevation inset. Runway interiors and taxi grades are interpolated. See [data sources and limitations](../../airports/NOTICE.md).

The shared Earth renderer can stream optional aerial insets from `PlanetaryContent/Earth/Regions/NorthernUtah`. Without them the existing regional or global imagery remains visible. Run `python tools/terrain/northern_utah_imagery.py` from the repository root to download and cook the ten insets and wider approach imagery. Append `--fields KBMC KSPK 42U KTVY KENV` to cook just the second group. Restart the apps after changing scenery. Verify starts and capture runway and overhead views with `build\Release\Sim2027.exe --airport-test northern-utah`.

## Provo Municipal and Utah cities

Launch with `Run-Sim2027.cmd --entry kpvu` for runway 13 at Provo. Use `kpvu31`, `kpvu18` or `kpvu36` for the other ends and `provo` for an aerial view downtown. All five use Mountain Time.

The Provo inset covers 111.746?W to 111.630?W and 40.196?N to 40.256?N. Four July 2024 USDA NAIP tiles supply 60 cm photography on the existing USGS 3DEP elevation grid. The map is color matched to the surrounding Sentinel imagery and compressed as BC7 with nine mip levels. Both runways have graded profiles, markings, pavement and lights. Taxiway widths, lighting placement and intermediate grades are estimates. The KPVU site includes 247 mapped building models.

**Scenery settings ? City buildings** controls mapped buildings around Provo and central Salt Lake City. Off hides the city layer, Low draws the largest quarter of each tile, Balanced draws the largest three quarters and High draws all eligible footprints. Airport structures stay visible. The city layer includes 19,401 Provo-area and 10,545 central Salt Lake footprints. Of these, 1,081 have usable height or storey information. Other heights are estimated from area. Models have flat roofs, simplified walls and no collision. Coverage is limited to mapped closed ways, excluding small outbuildings and complex multipolygon relations.

To recreate the pack, fetch the [Utah OSM extract](https://download.geofabrik.de/north-america/us/utah.html) as `build/utah.osm.pbf`. Run `python tools/scenery/provo.py`, `python tools/scenery/city_buildings.py`, `python tools/scenery/airport_scenery.py KPVU`, then `python -c "from island_airports import cook,Path; cook(Path('airports/KPVU'))"`. Run `python tools/terrain/provo_imagery.py` with the Utah base imagery installed, then `python tools/packaging/manifest.py --create`. The tools use osmium, Shapely 2.1+, NumPy, SciPy, Pillow, rasterio, requests and ispc_texcomp. A newer extract may change the counts. See [source credits](../../airports/NOTICE.md).

## Hawaiian runway starts

The airport code starts at ground level. The original island entries remain available for aerial views. Each new location defaults to Hawaiian Standard Time.

| Airport | Entry | Runway |
| --- | --- | --- |
| Kahului | `phog` | 2 |
| Honolulu | `phnl` | 8R, the Reef Runway |
| Lihue | `phli` | 3 |
| Kona | `phko` | 17 |
| Hilo | `phto` | 8 |
| Molokai | `phmk` | 5 |
| Lanai | `phny` | 3 |

Try `Run-Sim2027.cmd --entry phog --vehicle F15D` or `Run-Sim2027.cmd --entry phnl --time 21:00`. The fourteen paved strips include different marking classes, widths and displaced thresholds. Honolulu's two water routes remain water. At intersections the earlier runway in Airport.xml has elevation priority and blends into the crossing profile.

Hawaiian GroundMap="Local" airports use a north-up TXY2 map with local dimensions, projection scale and elevation datum. Run `python tools/scenery/island_airports.py` with NumPy, Pillow, SciPy, Shapely 2 and the regional Hawaii elevation pack to regenerate Ground.bin from the bundled Layout.json and GeoJSON files. See [source credits and license](../../airports/NOTICE.md). Taxiway widths, shoulders, hold locations and apron boundaries include estimates. Minor pavement and parking detail varies with map coverage.

## Lighting and signs

Runway edge, threshold, end and selected centreline lights fade on at dusk. The displayed colors depend on viewing direction. Blue taxiway edge lamps and red runway identification signs use generated locations. These are visual aids for the simulator. They do not cast dynamic illumination. Try `Run-Sim2027.cmd --entry kslc34r --time 22:00` to see the approach lights.

Each Start or End element can specify `PAPI="left"` or `PAPI="right"` and a `Slope` in degrees. A four-lamp array shows four red lights below the path, two white and two red on the path and four white above it, with intermediate one- and three-white indications. The simulator estimates the longitudinal position for a 15 m threshold crossing and levels the lamps above local ground. Hilo 03 uses a two-bar `VASI`. The optional `Approach` attribute supports ALSF2, MALSR, MALSF and ODALS patterns. White sequenced flashes move toward the threshold. Closed strips receive no guidance. The layouts approximate published equipment. Beam offsets, obstacle restrictions, exact light positions and airport-specific activation rules are not modeled.

Yellow signs point toward selected named taxiways. The simulator searches the verge before each junction and skips placements on pavement. Lanai has no named taxiways in the supplied map. Signs and buildings are visual scenery without collision geometry.

## Airport buildings

The simulator reads Scenery.txt beside Airport.xml on startup. Run `python tools/scenery/airport_scenery.py` with Shapely 2.1 or later to regenerate the files from Buildings.geojson and the taxiway layouts. The first records describe roof triangles and wall segments in local east/north metres relative to a longitude/latitude anchor. Direction candidates follow the buildings. Building heights are estimates. Terminal windows, roof details and hangar panels are procedural. There are no modeled interiors or jet bridges.

Run `build\Release\Sim2027.exe --airport-test` to check the colors of all four PAPI lamps from three fixed 16L approach heights. The test saves build/papi-0.rgba through build/papi-2.rgba in order from low to high.

## Taxiways and aprons

| Command | View |
| --- | --- |
| `Run-Sim2027.cmd --entry kslch11` | Facing the holding position on H11, near 16L |
| `Run-Sim2027.cmd --entry kslcapron --vehicle Corvette` | Terminal taxilane and parking leads |
| `Run-Sim2027.cmd --entry kslcfoxtrot` | Taxiway F toward the G and H intersections |

The KSLC GroundMap in Airport.xml loads Ground.bin. Its one-metre signed distance grid gives the pavement outline to both tire queries and the terrain shader. The same filtered 3DEP elevation grid provides the underlying taxiway and apron grade. The engineered runway cross-section takes priority at exits. Runway detail also adjusts taxiway and apron materials.

Pavement outlines use the FAA Air Traffic Organization, Aeronautical Information Services [taxiway](https://services6.arcgis.com/ssFJjBXIUyZDrSYZ/arcgis/rest/services/AM_Taxiway/FeatureServer/0) and [apron](https://services6.arcgis.com/ssFJjBXIUyZDrSYZ/arcgis/rest/services/AM_Apron/FeatureServer/0) layers, filtered to FAA_ID SLC in WGS84. The source polygons and the [airport diagram](https://aeronav.faa.gov/d-tpp/2609/00365AD.PDF) can differ from the older background imagery. These layers identify hard surfaces. Specific material finishes, parking leads, curved paths and hold positions are simulated. Some minor routes and painted markings are omitted.

To edit the ground layout, update the GeoJSON files and the path/hold definitions in taxiways.py. Coordinates in that script are metres along the locally rotated airport grid. Run `python tools/scenery/taxiways.py` from the simulator root with NumPy, Pillow, SciPy, Shapely 2 and data/slc.bin available. The generated data contains a 32 m spatial index for the marking segments. No Python packages are required to fly. The airport test samples the H11 crossing at 10 cm intervals and saves additional images under build/taxi-*.rgba.

## Authoring

The simulator loads `airports/*/Airport.xml` at startup. Edit [KSLC](../../airports/KSLC/Airport.xml) and restart to see changes. A straight Runway uses a local east/north frame with distance measured from Start toward End. All distances are metres. The designations use two digits with an optional L, R or C.

- **Start and End** elements give decimal WGS84 Lon and Lat and Elevation in metres above mean sea level. Displaced moves the landing threshold inward. Pad extends the graded area beyond the runway end for chevrons.
- **Profile** provides Quarter, Mid and ThreeQuarter centre elevations at 25%, 50% and 75% of the physical length. Omitted values use a linear interpolation of the endpoint heights. A cubic Hermite curve joins the five stations.
- **Width** excludes the Shoulder width on each side. Crown specifies the average centre-to-edge drop per metre of half width. A value of 0.008 on a 45.72 m strip drops about 18 cm at either edge. Zero gives a flat cross section.
- **Material** selects Asphalt or Concrete. Wear and Rubber are strengths from 0 to 1. Seed offsets the texture patterns. Closed replaces active markings with yellow crosses.
- The renderer evaluates grade on the existing planetary mesh. The physics engine samples the continuous profile and uses its gradient through World::contact. Pavement, shoulders and pads use the existing pavement friction class. Grade blends back to the local DEM over the verge. Computer-generated grooves, joints and cracks affect shading only.
- Markings and EndMarkings select precision, nonprecision or basic paint. The two-digit XML identifiers omit leading zeros on the pavement.

## Data and checks

Endpoint coordinates, elevations, widths, surface types and the 324 ft displaced threshold at 35 use [published KSLC airport data](https://www.airnav.com/airport/KSLC). The airport [announced the retirement of 14/32](https://www.linkedin.com/posts/slc-international-airport_the-end-of-an-era-today-slc-officially-activity-7472323549064769536-Q555). The old strip remains visible with simulated closure markings. Marking conventions follow the [FAA airport markings reference](https://www.faa.gov/airports/resources/advisory_circulars/index.cfm/go/document.current/documentNumber/150_5340-1).

Intermediate elevations approximate the local USGS 3DEP terrain. Crown, shoulders, blast pads and wear are artistic estimates. This scenery is for simulation only.

The shared 512-square mip chain ships in airports/pavement.rgba. Regenerate with `python tools/scenery/pavement.py` using NumPy and Pillow. RGB stores stone, binder and cracks. Alpha stores custom stencil glyphs. The shader uses explicitly filtered paint in local metres with 16x anisotropic material sampling.

Run `build\Release\Sim2027.exe --airport-test` for KSLC profile, tire surface and vehicle checks plus 1440x900 captures under build/kslc-*.rgba. The timing comparison disables the runway table for the same camera frames. It measures the incremental cost of drawing local surfaces within the updated shader. For motion stability, run `build\Release\Sim2027.exe --runway-sweep` followed by `python tools/diagnostics/runway_check.py`.

## Recommended drives

In the launcher, select Earth, choose Utah or Hawaiian Islands, then Surface. Select a location beginning with `Drive -` and a car. For a direct start, run `Run-Sim2027.cmd --entry centerstreet --vehicle Corvette` and substitute any entry ID below.

| Entry | Location | Drive |
| --- | --- | --- |
| `centerstreet` | Provo | Easy two-lane start east toward town |
| `university` | Provo | Wide avenue north toward the canyon |
| `slceast` | Salt Lake City | I-80 east toward the mountains |
| `riverbend` | Provo Canyon | Divided US 189 through the valley |
| `cottonwood` | Big Cottonwood Canyon | Forested two-lane climb on SR 190 |
| `kalakaua` | Honolulu | Kalakaua Avenue toward Waikiki |
| `mauisouth` | Maui | Open divided highway toward Kihei |
| `kuhio` | Kauai | Westbound on the north shore |
| `molokaicoast` | Molokai | East along the south coast |

The starts favor straight approaches with low changes in grade along the next 1.6 to 3 km. Expect sharper bends and intersections farther along each route.

## Utah freeway and Alpine Loop drives

Choose a car and a Drive entry, or run `Run-Sim2027.cmd --entry afcanyon --vehicle Corvette`. These are starting positions. There are no turn prompts.

| Start | Drive |
| --- | --- |
| `kpvuroad` | From Provo Municipal follow Mike Jense Parkway, Lakeview Parkway, Lakeshore Drive and Center Street to I-15 north. Take I-215 north on the west side to Terminal Drive at KSLC. About 81 km. |
| `kslcroad` | From Salt Lake International take I-80 east to I-215 south, then I-15 south to Center Street and the Provo airport access roads. About 81 km. |
| `i15orem`, `i15draper` | Stay on I-15 north through downtown to North Salt Lake. |
| `i15south`, `i15provo` | Head south from North Salt Lake or start closer to Utah County. |
| `beltwest`, `belteast` | Follow I-215 south on the west side or east along the south side. Both directions of the 46 km belt are mapped between northern I-15 and eastern I-80. The belt is open at the northeast. |
| `beltreturn` | Follow the belt back toward the airport. |
| `sr92`, `afcanyon`, `alpineloop` | Start east of I-15 in Lehi, at American Fork Canyon or on the Alpine Loop. The full 46 km drive follows the I-15 northbound frontage connection to Timpanogos Highway, climbs the canyon and descends past Sundance to US 189. |

### Two-level Utah crossings

| Start | Crossing |
| --- | --- |
| `stacknorth`, `stacksouth` | I-15 over I-215 in either direction |
| `stackeast`, `stackwest` | I-215 below both I-15 carriageways |
| `airportover`, `airportunder` | I-215 south over I-80 or I-80 east under I-215 |
| `sandynorth`, `sandysouth` | I-15 approaching 9000 South in Sandy on the mainline |

From south to north, I-15 passes under 10600 South, then over Sego Lily Drive, 9000 South, Wasatch Street, Center Street and 7200 South. The airport route follows parallel collector lanes for parts of this section. The separate I-15 reference paths cover both mainline directions from south of 10600 South through North Salt Lake.

Both directions of I-15 also cross above 5300 South and 4500 South. I-215 crosses above California Avenue. At these eleven sites the upper surface generally rises approximately 7.4 m with 200 m approach transitions. At 10600 South the upper surface connects the existing elevated approaches. Both levels have pavement and vehicle support. The simulator chooses the deck by footprint and height. Upper wheels follow the deck triangles, while lower wheels follow the ground spline. The offline generator removes the terrain humps over the arterial roads. Elevations and columns are estimates. Connector ramps and express lanes do not all have independent levels.

## Salt Lake City roads

Choose KSLC - Terminal Drive (`kslcroad`) and a car. The airport exit connects to three sampled routes. Distances include the shared airport and freeway sections.

| Mountain entry | Route from KSLC | Approximate distance |
| --- | --- | --- |
| `parleys` | Follow I-80 east through Parleys Canyon and over Parleys Summit toward Kimball Junction | 52 km |
| `bigwood` | Follow I-80 to I-215 south and east, then SR 190 up Big Cottonwood Canyon to Brighton | 57 km |
| `littlewood` | Follow I-80 to I-215, Highland Drive, Bengal Boulevard and 3500 East to SR 210 toward Alta | 53 km |

These routes cover selected city streets, freeway ramps and canyon roads. Complex urban interchanges generally share a single surface. The simulation has no turn-by-turn prompts or AI traffic.

## Provo Canyon roads

Choose KPVU - Mike Jense Parkway and a car. From the airport access road take Lakeview Parkway, Lakeshore Drive and Center Street. Follow Freedom Boulevard north to 800 North, turn east to University Avenue and head north into Provo Canyon. Follow US 189 past Deer Creek Reservoir to 1200 South and Main Street in Heber. The test route measures about 51 km. Use a canyon entry for a shorter drive. No navigation prompts are drawn.

Scenery settings > Road detail (or `--road-detail 0`, `1`, `2`) changes the distance fade and fine pavement texture. All settings keep the same wheel contact, grades and friction. The local atlas stays resident at about 110 MiB on the GPU. The renderer looks up only the nearby segments for each terrain patch. The renderer triangulates the grade samples. Wheel contact evaluates a tensor-product cubic B-spline over the same samples at 240 Hz. This keeps height, slope and curvature continuous across the grid, including intersections. Contact normals use analytical derivatives within the grade field and finite differences where terrain or airport grades blend in. Shoulders transition into USGS terrain. Airport grading and markings take priority.

The offline road generator smooths side streets across junctions in Utah and Hawaii. It averages neighboring elevation samples in six passes, then limits the height change to one metre and holds the main route contact samples fixed. The renderer and tire solver share the adjusted elevations. The runtime format and sampling cost are unchanged. Airport surfaces retain their own grades. Regenerate roadside objects after rebuilding roads so rail and sign heights follow the new surface.

Coverage includes selected paved roads around the test routes. Width, lane markings, crown, surface type and vertical profiles are approximations. Outside the eleven two-level crossings, selected I-15, I-215, Center Street, US 189 and Salt Lake canyon bridges use separate decks. The spline grade continues across them. Terrain underneath is recessed by up to 6.5 m for simulation clearance. Deck edges, piers, underpass terrain and lane counts are approximations. These recessed underpasses use dirt contact. It does not reconstruct the actual intersecting freeway, railway or waterway. The generator pairs overlapping spans on opposing freeway carriageways and leaves unmatched or conflicting crossings at grade.

Mapped crossings along the route receive painted crosswalks and stop lines. Speed signs follow mapped road limits. Curve warnings and additional rails are inferred from curvature. The new scenery uses 512 m tiles and the Road detail range control. Guardrails and concrete parapets react to wheel hubs with a spring and damper. This simplified contact model does not simulate deformation or full vehicle body impacts. Signs and piers are visual only. Traffic signals, turn restrictions and navigation are outside this pass.

### Rebuild and verification

Use the [Utah extract and license](../../airports/NOTICE.md) at build/utah.osm.pbf and the existing data/slc.bin terrain. With osmium, NumPy and SciPy installed, run `python tools/scenery/roads.py --extract` to refresh build/utah-roads.json.gz. Later runs of `python tools/scenery/roads.py` reuse this statewide cache. The corridor graph connects shared node IDs, respects one-way direction and retains layer tags. The generator writes data/roads.bin and the eleven `data/*-route.bin` files. Run `python tools/scenery/roadside.py --extract` after updating the Utah extract. For subsequent road builds, run `python tools/scenery/roadside.py` after `python tools/scenery/roads.py` to regenerate data/roadside.bin with Shapely 2 and the cached features in build/utah-roadside.json. For a preview, pass `--stage-utah` to both generators in order and inspect the files in build/utah-stage/. Road page offsets must match the same road build. Refresh checksums with `python tools/packaging/manifest.py --create`.

Run `build\Release\Sim2027.exe --airport-test` to sample the eleven Utah routes every two meters and capture entry views in build/. The Components test starts the Corvette and checks tire surface and acceleration at each entry. It also compares the spline with the visible centerline mesh and runs a controlled Corvette suspension test on a 285 m section of each route at 12, 22 and 30 m/s. The test prescribes horizontal speed and measures vertical acceleration, suspension compression and wheel loads after two seconds of settling.

## Northern Utah road expansion

With the optional Utah roads pack installed, restart the simulator and use Shared. Try Airport Road at Heber, I-80 across the salt flats or US 89 in Logan Canyon. The simulator loads nearby sections automatically. Reducing road detail limits how much stays loaded. If the pack is absent the original roads remain available.

Selected highways and airport approaches have graded driving surfaces. Smaller streets can be visual only. Streetlights and speed signs are approximate. Some crossings share a surface even where the real roads pass above one another. The pack adds no new navigation routes.
