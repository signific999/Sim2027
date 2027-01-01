# Zürich and the Swiss Alps

Select **Shared**, then choose a destination or pass an entry ID to the simulator. Start with `Run-Sim2027.cmd --earth-renderer shared --entry zurichfield` for the crossing runways and terminal area. The scenery is local and works offline after installation. Restart after adding or replacing packs.

## A flight from Kloten to the Alps

| Entry | View |
|---|---|
| `kloten` | Short final for Zürich runway 16 |
| `zurichfield` | Airport panorama from the southeast |
| `zurich` | Across the lake toward the Old Town and Limmat |
| `lucerne` | Lake Lucerne with Pilatus on the skyline |
| `lauterbrunnen` | South into the glacial valley |
| `eiger` | North face and the surrounding ridge |
| `aletsch` | Down the glacier from the high snowfields |
| `matterhorn` | Northeast face above Zermatt |
| `furka` | Furka Pass and the Rhône Glacier |
| `gotthard` | Old Tremola road and its hairpins |

The six LSZH pavement starts are `lszh` for 16, `lszh34`, `lszh14`, `lszh32`, `lszh10` and `lszh28`. Try a night arrival for the approach lights and city lighting. Runway profiles, taxiways and aprons are graded. Some lights and signs use approximate positions or presets. The grass helicopter strip is omitted. See [LSZH sources](../../airports/LSZH/Sources.md).

For a road start select a car and choose `seestrasse`, `furkaroad` or `tremola`. These are individual starting points. Road surfaces do not provide turn-by-turn guidance. Mountain roads may be steep or discontinuous, tunnels are omitted and some stacked crossings share the ground. Zürich, Lucerne, the Bernese Oberland and Gotthard include 82 raised spans with estimated deck heights and piers. Guardrails follow mapped barriers and include estimated stretches on exposed Gotthard bends. Road grading can produce deep cuts and high embankments in steep terrain. The three starts have local contact checks. The entire network has not been driven.

## Coverage and scale

The survey covers 5.75–10.75° E and 45.70–47.95° N. The one arcsecond elevation grid includes rooftops and tree canopy. It smooths sharp summits and can shift building bases and roads on steep slopes. Water boundaries follow mapped polygons at survey resolution outside the Interlaken refinement. Depths are illustrative.

### Swiss rivers and lake approaches

Look along the Aare from the Beau-Rivage-Brücke on Brienzstrasse (46.69018° N, 7.86514° E). The water passes beneath the deck. The road and the riverbed have separate contact surfaces. Goldswil-Viadukt, Mattenstrasse and Aegertenstrasse also have raised crossings. The wooden Aegertenstrasse crossing is represented by an open deck.

Follow the channels southwest to Lake Thun. At 46.67080° N, 7.83495° E the two channels run alongside a wooded strip. Fly northeast through Interlaken toward Lake Brienz to see the opposite end of the valley. Central Zürich and Lucerne also have detailed water near the lake outlets.

The simulator streams one 4.096 km square of 2 m shoreline samples at a time. More distant banks and smaller tributaries may still show coarse edges. Mapped river and canal directions guide surface ripples. The depth and flow are estimates. Currents do not push vehicles downstream. Vehicles can leave the road and enter water. Previously submerged saves may settle at a new bed height.

Eight streamed imagery layers range from about 26 m per pixel across Switzerland to 3.3 m over selected cities and mountain areas and 0.8 m at LSZH. The Italian frontier south of the Matterhorn blends in 10 m Sentinel-2A photography from September 2023. Snow cover and sharpness can still vary between sources.

Zürich, Lucerne, the Bernese Oberland, Zermatt and Gotthard use five geographic road and building packs. The simulator loads one at a time. The roughly 4,988 km of visual streets overlap about 2,236 km of graded roads. The packs contain 94,038 simplified buildings. Mapped heights or levels inform 17,884 of them. The remainder use estimates. The largest footprints and taller buildings receive priority. Streetlights are simulated and filtered against water and airport surfaces. Base scenery remains available outside these packs.

Local road grading smooths residential streets, bridge approaches and selected mountain routes. Tight hairpins and sustained climbs can still be steep. The road heights and retaining structures are estimates. On narrow riverside streets, stay on the paved surface. Some banks drop sharply into the water.

## Attribution

Source: Federal Office of Topography swisstopo, [SWISSIMAGE](https://www.swisstopo.admin.ch/en/orthoimage-swissimage-10). Contains modified Copernicus Sentinel data (2023). Produced using [Copernicus WorldDEM-30](https://registry.opendata.aws/copernicus-dem/), © DLR e.V. 2010–2014 and © Airbus Defence and Space GmbH 2014–2018, provided under COPERNICUS by the European Union and ESA, all rights reserved. Elevations were cropped, quantized and adjusted for water.

Road, building, airport and water data include © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) via [Geofabrik](https://download.geofabrik.de/europe/switzerland.html) under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Hydrography also uses [HydroLAKES v1.0](https://www.hydrosheds.org/products/hydrolakes), [Messager et al. (2016)](https://doi.org/10.1038/ncomms13603), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

See the [survey](../developer/Regional-Survey.md), [imagery](../developer/Swiss-Imagery.md) and [Shared renderer](../developer/EarthShared.md) notes for data preparation and tests.
