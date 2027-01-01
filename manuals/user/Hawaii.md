# Flying the Hawaiian Islands

Select Earth and an entry point, or run `Run-Sim2027.cmd --entry napali` to fly along the cliffs. The default is local noon. Midway uses UTC-11 and the other entries use Hawaiian Standard Time.

| Region | Entry IDs |
| --- | --- |
| Maui | `maui` (Kahului), `haleakala` |
| Oahu | `oahu` (Honolulu) |
| Kauai | `kauai` (Lihue), `napali` |
| Hawaii Island | `kona`, `hilo`, `maunakea` |
| Other main islands | `molokai`, `lanai`, `niihau`, `kahoolawe` |
| Northwestern islands, reefs and nearby Midway | `nihoa`, `necker`, `frigate`, `gardner`, `maro`, `laysan`, `lisianski`, `pearlhermes`, `midway`, `kure` |

## Driving on Molokai and Lanai

Try `Run-Sim2027.cmd --entry halawaroad --vehicle Corvette`. Molokai Airport connects to Halawa via HI 460 and HI 450 (56.8 km) and to Maunaloa via HI 460 (14.3 km). The mapped unpaved portion of Airport Loop uses compacted ground and dirt friction. Lanai Airport connects to Lanai City (6.6 km) and the Manele coast (16.7 km).

| Entry | Location |
| --- | --- |
| `phmkroad` | Molokai Airport |
| `molokairoad` | Kamehameha V Highway |
| `halawaroad` | East coast toward Halawa |
| `maunaloaroad` | Maunaloa approach |
| `phnyroad` | Lanai Airport |
| `lanairoad` | Lanai City |
| `maneleroad` | Manele Road |

The two islands share a scenery pack with about 318 km of selected roads, two separate bridge sections and 4,762 buildings. OpenStreetMap supplied 4,541 outlines and Microsoft detections added 221. Only 133 heights use mapped values or levels. All other heights are estimates.

## Driving on Kauai

Try `Run-Sim2027.cmd --entry waimearoad --vehicle Corvette`. Three graded routes leave Lihue Airport on Mokulele Loop. The north shore route follows HI 56 and HI 560 to Hanalei (49 km). The southern route takes HI 50 toward Poipu (23 km). The western drive continues along HI 50 and climbs HI 550 past Waimea Canyon toward Kokee (66 km).

| Entry | Location |
| --- | --- |
| `phliroad` | Lihue Airport |
| `hanaleiroad` | Hanalei approach |
| `poipuroad` | Poipu Road |
| `waimearoad` | Waimea Canyon Drive |
| `kokeeroad` | Kokee Road |

The pack includes about 1,006 km of selected roads and 13 separate bridge sections. The 20,905 simplified buildings combine 6,354 OpenStreetMap outlines with 14,551 [Microsoft detections](../../airports/NOTICE.md). Mapped outlines take priority over overlapping detections. Heights or floor counts inform 179 buildings. The rest use footprint area estimates. Imagery-derived outlines can miss or misidentify structures.

## Driving across Hawaii Island

Try `Run-Sim2027.cmd --entry saddleroad --vehicle Corvette`. The Kona to Hilo route runs 128 km from airport to airport via HI 190, HI 200 (Saddle Road) and HI 2000. Mauna Kea Access Road branches off HI 200 for another 22 km toward the observatories. The mapped compacted section uses a brown granular surface and the simulator's dirt friction model.

| Entry | Location |
| --- | --- |
| `phkoroad` | Kona airport exit |
| `saddleroad` | Saddle Road toward Hilo |
| `phtoroad` | Hilo airport approach road |
| `keabase` | Lower Mauna Kea Access Road |
| `keagravel` | Compacted switchbacks |
| `keasummit` | Paved upper approach |

The regional pack covers central Hawaii Island between 19.53 and 20.04 degrees north. It includes about 2,550 km of roads and 61,156 simplified buildings from [mapped outlines](../../airports/NOTICE.md). Height or level tags inform 811 buildings. Other heights are estimated from footprint area. Only the two main routes have continuous grade checks. Other areas retain their earlier scenery.

## Driving on Oahu

Try `Run-Sim2027.cmd --entry waikikiroad --vehicle Corvette`. Five starts cover the airport, the freeway and three destination corridors.

| Entry | Location |
| --- | --- |
| `phnlroad` | Rodgers Boulevard at Honolulu airport |
| `h1road` | H-1 eastbound |
| `nimitzroad` | Nimitz Highway near downtown |
| `waikikiroad` | Kalakaua Avenue, Waikiki |
| `paliroad` | Pali Highway heading toward Kailua |

Oahu has about 4,341 km of selected roads. Follow H-1 west to Kapolei, H-2 toward Mililani or HI 83 on the North Shore. Three graded routes start at Rodgers Boulevard. Take HI 92 toward downtown (8 km), H-1 and Kalakaua Avenue toward Waikiki (14.9 km), or H-1 and HI 61 to Kailua (25.7 km). Five bridge sections have separate decks. The Pali tunnels use open cuts and most stacked freeway crossings share one surface. Speed sign positions are estimated from mapped limits. The expansion adds no new guided routes.

The 85,138 simplified building models use [OpenStreetMap and Microsoft footprints](../../airports/NOTICE.md). Heights or level counts inform 3,928 models. The remaining heights are estimated by area. Coverage varies with mapped outlines. The generator excludes small buildings and intersections with road centerlines or existing airport structures.

## Driving on Maui

Try `Run-Sim2027.cmd --entry hanaroad --vehicle Corvette`. Use `phogroad` for the Lanui Circle exit at Kahului Airport, `summitroad` for upper Crater Road or `kiheiroad` for Kihei.

About 1,797 km of selected roads include three continuous routes from the airport to Hana (82 km), the Haleakala summit (61 km) and Kihei (21 km). These routes use spline tire contact. Bridge decks are modeled separately at 35 crossings. Guardrails and advisory signs are inferred. Road detail and building density follow Scenery settings.

The 56,524 building models follow [county roof outlines and supplemental Microsoft footprints](../../airports/NOTICE.md) with simplified flat roofs and colors sampled from imagery. Most heights are estimates based on roof area. Mapped height or level counts inform 997 models. Small structures and some overlaps are omitted. A footprint mask suppresses vegetation under buildings.

## Regional loading

The [offline road smoothing pass](Airports.md) covers side streets throughout the mapped regions. Utah and all six mapped islands share GPU space for regional roads, roadside objects and city geometry. The simulator preloads each island pack near its boundary and keeps the last island resident while crossing the channel. Shared prepares regional uploads in the background and packs the road index into small blocks. A direct jump to another island can still pause while the new pack loads. CPU road data stays cached after first use. The renderer culls city geometry in 0.01-degree batches.

The six islands share about 9,169 km of visual streets, including public service roads and terminal connectors. These overlap the graded network. A visible street can follow the underlying terrain without a dedicated driving surface. Streetlights are simulated from map data. Shared excludes airport paving and protects runway approaches from streetlight placement.

## Detail and limitations

All eight main islands have approximately 10 m elevation and satellite imagery. Seven aerial insets cover Kahului, Honolulu, Lihue, Kona, Hilo, Molokai and Lanai airports. The 60 cm source photos are resampled to about 0.6 to 0.8 m and feathered into the surrounding imagery. Aircraft visible in photography are part of the image. Outside the six mapped islands and mapped airport scenery, buildings are procedural. Broadleaf trees dominate the lowlands. The six evergreen shapes used in the Salt Lake mountains become more common in upland forests, with the mix varying between stands. The [airport surface system](Airports.md#hawaiian-runway-starts) adds graded pavement, markings, lights and runway starts at all seven airports.

The outer islands use local satellite crops and available 30 m surface elevations resampled onto the regional grid. Narrow pinnacles and sandbars can be missing or too low. Reef colors are visual cues only. Maro is an offshore view. The water uses the simulator's ocean model.

## Offline data and reproduction

Keep the four base files and seven Maui road and building files together in data/hawaii. The seven Oahu files live in data/hawaii/oahu. The six Hawaii Island files live in data/hawaii/big. The seven Kauai files live in data/hawaii/kauai. The eight shared Molokai and Lanai files live in data/hawaii/molokai-lanai. Each of the five regional folders also contains street-pages.bin and streetlights.bin. The complete local Hawaii pack occupies about 2.52 GB. The simulator uses 423 indexed tiles and shares elevation samples between the renderer and ground contact. The base pack occupies about 1.91 GB and uses about 1.78 GiB of GPU memory plus 660 MiB of CPU terrain storage during Earth sessions. The offline ZIP contains the finished files. A source checkout without the pack falls back to global coverage.

To rebuild from the project root with Python, use the following commands. The first data step downloads multiple gigabytes to data/hi-source. Keep the cache for repeat builds. Clear obsolete per-airport BC7 cache files before changing airport extents.

```powershell
python -m pip install requests numpy rasterio Pillow ispc_texcomp
python tools/terrain/hawaii.py --fetch --outer --optical --air
python tools/terrain/hawaii.py --build --aerial
python -m pip install osmium scipy "shapely>=2.1"
python tools/scenery/roads.py --maui --extract
python tools/scenery/roadside.py --maui --extract
python tools/scenery/maui_buildings.py --metadata
python tools/scenery/maui_buildings.py --fetch
python tools/scenery/maui_buildings.py
python tools/scenery/roads.py --oahu
python tools/scenery/roadside.py --oahu --extract
python tools/scenery/maui_buildings.py --oahu
python tools/scenery/roads.py --big
python tools/scenery/roadside.py --big --extract
python tools/scenery/maui_buildings.py --big
python tools/scenery/roads.py --kauai
python tools/scenery/roadside.py --kauai --extract
python tools/scenery/maui_buildings.py --kauai
python tools/scenery/roads.py --molokai-lanai
python tools/scenery/roadside.py --molokai-lanai --extract
python tools/scenery/maui_buildings.py --molokai-lanai
python tools/scenery/street_pages.py --hawaii
python tools/scenery/streetlights.py --hawaii
python tools/packaging/manifest.py --create
.\build\Release\Sim2027.exe --hawaii-test
```

Save the [Microsoft Hawaii archive](https://minedbuildings.z5.web.core.windows.net/legacy/usbuildings-v2/Hawaii.geojson.zip) as `build/Hawaii.geojson.zip` before generating any island buildings. Save the [Geofabrik Hawaii extract](https://download.geofabrik.de/north-america/us/hawaii.html) as `build/hawaii.osm.pbf` before running the road generators. Omit `--extract` to reuse caches. Build roads before buildings for street filtering.

The test checks route continuity on all six mapped islands and region switching in addition to the original 22 entry locations and the seven airport starts, writes RGBA captures to build/hi-*.rgba and measures three views at 1440 by 900. Configure CMake after creating the pack to include the test in CTest.

## Sources and attribution

- [USGS 3DEP](https://www.usgs.gov/3d-elevation-program) one-third arc-second elevation, cropped, resampled and quantized to one-sixth metre.
- [USDA NAIP via NOAA Digital Coast](https://coast.noaa.gov/htdata/raster7/imagery/HI_NAIP_2021_9668/) Hawaii airport imagery, reprojected and compressed.
- [ESA WorldCover](https://esa-worldcover.org/en/data-access) 2021 v200 Sentinel-2 annual RGBNIR composites, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). RGB channels were cropped, color adjusted and compressed.
- Contains modified Copernicus Sentinel data (2021, 2024, 2025). Outer island scenes selected through [Earth Search](https://earth-search.aws.element84.com/v1) are listed in [hawaii_scenes.txt](../../hawaii_scenes.txt) and combined by median.
- Produced using [Copernicus WorldDEM-30](https://registry.opendata.aws/copernicus-dem/) © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA, all rights reserved. The elevation data were reprojected, resampled and quantized.
