# Lakes and wave controls

From the Sim2027 folder, start on a floating pontoon with
`Run-Sim2027.cmd --scenario DeerCreek.xml`. For a free camera, use
`Run-Sim2027.cmd --entry deerwater`. The existing `deercreek` entry is the road.

## Change the water during a session

* **Ctrl+F7** while the camera is over water cycles that body's target through 0 calm, 1 moderate, 2 choppy, 3 rough, 4 storm, then restores automatic or scenario conditions. Allow three seconds for the transition. The console prints the body ID and preset. One temporary preset can be active at a time. Over ocean, this affects all open ocean.
* **Ctrl+F8** applies [WaterLive.xml](../../WaterLive.xml) immediately, replacing the previous live rules and clearing the temporary preset. The supplied file makes Deer Creek rough. Save `<Water/>` and press Ctrl+F8 to restore the scenario. A failed parse leaves the last settings active. Live edits do not change startup settings.

## Directional swell

The Truman scenarios use incoming south-southeasterly swell off Oahu. To try a clean beam sea on the initial 090° course, put this in WaterLive.xml and press Ctrl+F8.

```xml
<Water>
  <Swell fromDeg="180" periodS="12.5" spreadDeg="0" lon="-157.94" lat="21.20"/>
</Water>
```

Use 90° for head seas, 270° for following seas or 135° for waves on the starboard bow. Leave the field fixed and turn the ship for a continuous change in encounter angle. Reloading a bearing or period replaces the wave phases immediately. A live file without Swell returns to the scenario spectrum.

The bearing is measured clockwise from true north toward the source, following the [NDBC swell convention](https://www.ndbc.noaa.gov/waveobs.shtml). Supply the reference longitude and latitude near the operating area. Live overrides inherit these from the scenario. The five components use deep-water dispersion with a dominant period of 7–22 seconds and a directional half-spread of 0–60°. The optional moderateHsM sets significant swell height at Moderate (0–3 m, default 1.25 m). The five presets multiply height by 0.075, 1, 2.35, 3.6 and 5. The renderer and buoyancy use the same long waves. Short surface detail remains visual. Coastal shelter scales the spectrum locally. There is no wave refraction or forecast data.

## Coastal shelter and wind

In **Weather & Environment > Wind & Water**, enable **Set wind manually** or launch with `--wind 30 270` for 30 knots from the west. A live Wind element overrides that setting for water, aircraft, helicopters, clouds and airborne effects. See [Earth wind](Weather.md). Without an override, the scenario Wind applies. Without either, sea state controls surface roughness and the ocean uses average exposure for chop.

The terrain loader measures open water out to 10 km along eight grid directions. Open coasts admit more swell from the sea than from behind land. Nearby land and enclosure reduce wave height, and short waves respond separately to upwind exposure. The renderer and vessel buoyancy interpolate the same cached shelter using the dominant swell direction. The global grid is about 463 m north to south. It can miss narrow channels, jetties and small islands, even where detailed imagery shows them.

With an explicit Swell, the sea-state setting controls offshore swell height while wind drives short waves and whitecaps. Try `--scenario Truman.xml --sea-state 3 --wind 0 0` for rough swell with little local chop. Without a Swell element, wind still controls both offshore strengths for compatibility. Global, Body and Region rules adjust both before ocean shelter is applied.

## Author a scenario

Put one Water block directly under the scenario element. The same block can be the whole live file. Look up named water bodies in [the ID list](../../data/lake-names.tsv). IDs distinguish lakes with the same name. Use Ctrl+F7 to identify unnamed lakes.

```xml
<Water>
  <Wind speedKts="18" directionDeg="205"/>
  <Body id="0" state="2.5"/>
  <Body id="112084" roughnessMultiplier="1.25"/>
  <Region lat="40.45737" lon="-111.48270" radiusM="180" blendM="90" state="0.35"/>
</Water>
```

The sustained 10 m wind sets local chop before overrides. Flight gusts and near-ground damping do not change this reference speed. Its bearing points upwind, clockwise from true north. The artistic tuning uses one state per ten knots, capped at four. Without Wind, the launcher or `--sea-state 0..4` sets the base and fetch is sampled northward. Inland exposure samples the body ID along that bearing at increasing distances from 40 m to about 10 km. Shorter fetch reduces wave energy. This is an approximation that can skip narrow barriers. Short waves drift downwind. The long waves keep their own directions and periods.

Apply up to 15 Global, Body or Region rules across scenario and live files combined. They run in document order, scenario first. Use `<Global state="1"/>` for uniform forcing, Body for one ID and Region for a circle in metres. Each can set a fractional state from 0 to 4, multiply the incoming state by 0 to 10, or do both. The result is clamped to 0–4. A region fades inward from its edge over blendM (default 20% of its radius). State 0 retains faint motion. Existing inland damping remains in effect. Water detail and whitecaps are visual settings.

| Location | ID |
|---|---:|
| Open ocean | 0 |
| Great Salt Lake | 67 |
| Utah Lake | 788 |
| Bear Lake | 778 |
| Jordanelle | 9181 |
| Strawberry | 9194 |
| Pineview | 111822 |
| Echo | 111920 |
| East Canyon | 111936 |
| Rockport | 111972 |
| Deer Creek Reservoir | 112084 |

## Offline data

The streamed Earth patch uses HydroLAKES v1.0 polygons at 240 cells per degree. Cells are selected by their centres. 1,303,375 IDs have at least one cell before terrain rejection. The distant overview uses Natural Earth. Small features can disappear at either resolution. The detailed Utah interior uses Great Salt Lake and Utah Lake elevation thresholds plus 20 locally fitted masks on a roughly 20 m grid. A polygon constrains each search for connected 3DEP flats. A terrain height check rejects raised ground. Surface levels are fixed and submerged bank depths are estimates. These data are unsuitable for navigation.

To regenerate with the existing terrain files, use Python 3.12 and install numpy, Pillow, scipy and pyshp. Run `python tools/terrain/water.py` to build the overview, legacy shorelines, bank depths and ripples. Download the [HydroLAKES v1.0 shapefile](https://data.hydrosheds.org/file/hydrolakes/HydroLAKES_polys_v10_shp.zip) and extract under build so the .shp is at `build/HydroLAKES_polys_v10_shp/HydroLAKES_polys_v10.shp`. Run `python tools/terrain/hydrology.py`, then `python tools/packaging/manifest.py --create` and `python tools/packaging/manifest.py`. See [NOTICE.txt](../../NOTICE.txt) for attribution. Existing runtime installations need only the generated data.

Run `build\Release\Sim2027.exe --water-test` to check Oahu wind and swell shelter, Utah masks, scenario overrides, shore crossings, floating and sinking, stereo rendering and temporal stability. The storm harbor and Deer Creek captures are `build/oahu-harbor.rgba` and `build/deerwater.rgba` (2560 × 1440). Run `build\Release\Sim2027.exe --carrier-test --seakeeping` for directional ship motion.

The same water test holds the Pacific waves and exposure fixed with the sun 2° above the horizon. It writes 2560 × 1440 RGBA8 captures to `build/sun-water-<height>-<cover>.rgba` for 5 and 1200 m, with the cloud cover control at 0, 55 and 100 percent. It reports median GPU time for 51 frames at Balanced cloud quality and checks the drop in peak reflected brightness under overcast at all three cloud qualities.

For the World Editor comparison, the test uses its Earth preview settings with clouds on and fog off. A 3–5 km deck at 45 percent coverage stays fixed as the camera and sun rotate together through the four cardinal headings. Each `build/editor-sun-<height>-<heading>.rgba` capture has a median and 95th percentile GPU time in the test log. At 5 m the west view checks for excessive glare under cloud and the south view checks that sunlight through a gap still produces glitter.
