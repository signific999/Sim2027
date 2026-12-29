# Airport scenery data

KPVU Layout.json, Buildings.geojson, Ground.bin, Scenery.txt, data/utah-buildings.bin, data/roads.bin, data/roadside.bin and the Utah `data/*-route.bin` files contain (c) OpenStreetMap contributors data via the [Geofabrik Utah extract](https://download.geofabrik.de/north-america/us/utah.html). These databases are distributed under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). See [OpenStreetMap attribution](https://www.openstreetmap.org/copyright) and [rebuild instructions](../manuals/user/Airports.md#provo-municipal-and-utah-cities). Runway dimensions, surveyed ends and marking classes are based on [AirNav KPVU](https://www.airnav.com/airport/KPVU). Photography comes from [USDA NAIP via Microsoft Planetary Computer](https://planetarycomputer.microsoft.com/dataset/naip), Utah 2024, quadrants 4011151 NW and NE and 4011143 SW and SE.

Hawaiian Layout.json and Buildings.geojson files contain (c) OpenStreetMap contributors data, extracted via [Geofabrik Hawaii](https://download.geofabrik.de/north-america/us/hawaii.html). See [OpenStreetMap attribution](https://www.openstreetmap.org/copyright). The Hawaiian Layout.json and Buildings.geojson files and derived Ground.bin and Scenery.txt databases are available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Retain this attribution with distributions. Each layout row contains the aeroway class, width, reference, area tag and WGS84 coordinate list. The accompanying island_airports.py and regional terrain files reproduce the map build.

The [taxiways](https://services6.arcgis.com/ssFJjBXIUyZDrSYZ/arcgis/rest/services/AM_Taxiway/FeatureServer/0) and [aprons](https://services6.arcgis.com/ssFJjBXIUyZDrSYZ/arcgis/rest/services/AM_Apron/FeatureServer/0) at Honolulu and Salt Lake City include FAA Air Traffic Organization, Aeronautical Information Services airport mapping polygons.

Salt Lake City footprints use the [FAA airport buildings layer](https://services6.arcgis.com/ssFJjBXIUyZDrSYZ/arcgis/rest/services/AM_Building/FeatureServer/0). The airport_scenery.py generator simplifies these outlines and the Hawaiian building data.

The runway XML uses published runway and lighting information for [Kahului](https://www.airnav.com/airport/PHOG), [Honolulu](https://www.airnav.com/airport/PHNL), [Lihue](https://www.airnav.com/airport/PHLI), [Kona](https://www.airnav.com/airport/PHKO), [Hilo](https://www.airnav.com/airport/ito/), [Molokai](https://www.airnav.com/airport/PHMK), [Lanai](https://www.airnav.com/airport/PHNY) and [Salt Lake City](https://www.airnav.com/airport/KSLC). Interior elevation profiles use USGS 3DEP data adjusted to the published end elevations. See [Hawaii.md](../manuals/user/Hawaii.md) for the regional imagery and elevation credits. Lighting colors use the [FAA visual aids reference](https://www.faa.gov/air_traffic/publications/atpubs/aim_html/chap2_section_1.html).

Geometry, fixture placement, markings, surface materials and grades include simulation approximations. These files are unsuitable for real-world navigation.

## Maui roads and buildings

The data/hawaii files roads.bin, roadside.bin, hana-route.bin, summit-route.bin, kihei-route.bin, buildings.bin and building-mask.bin use (c) [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) via [Geofabrik Hawaii](https://download.geofabrik.de/north-america/us/hawaii.html). The OpenStreetMap data and derived road databases are covered by the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).

[Maui County Building Footprints circa 2023](https://www.arcgis.com/home/item.html?id=4246525e32a444ccae1a8da9b3988f51) by Peter Gehring, GIS Analyst V, County of Maui, Enterprise GIS Section, Department of Management, County of Maui, Hawaii, 2024. These outlines represent roofs and are suitable for general mapping only. They are unsuitable for accurate floor area calculations or navigation. The county provides no warranty.

## Kauai, Molokai, Lanai, Oahu and Hawaii Island roads and buildings

The data/hawaii/molokai-lanai, data/hawaii/kauai, data/hawaii/oahu and data/hawaii/big road, route, roadside, building and roof mask databases use (c) [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) via [Geofabrik Hawaii](https://download.geofabrik.de/north-america/us/hawaii.html) under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Retain attribution with distributions. See [Hawaii.md](../manuals/user/Hawaii.md) for reproduction steps and coverage.

Building models and roof masks for all six mapped islands, including Maui, also include [Microsoft US Building Footprints](https://github.com/microsoft/USBuildingFootprints) from the Hawaii extract under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The generator filters overlapping outlines, airport structures, street conflicts and small detections.
