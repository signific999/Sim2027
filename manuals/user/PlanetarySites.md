# Copernicus and Jezero

Choose **Copernicus Base** or **Jezero Base** in the launcher. Both entries start in the air facing the settlement. UTC noon can be dark on either body. These desktop examples use daylight at the sites.

```powershell
.\Run-Sim2027.cmd --entry copernicus --date 2026-12-29 --time 15:00 --zone UTC
.\Run-Sim2027.cmd --entry jezero --date 2026-12-23 --time 23:00 --zone UTC
```

## Copernicus station

Use scripts/launch/Run-Copernicus-VR.cmd for OpenXR or scripts/launch/Run-Copernicus.cmd for the desktop. Both start the Copernicus.xml scenario on foot, facing the south airlock in daylight. The EV is parked to your left. The Surface location alone is a camera start. Select the scenario for an on-foot visit.

| Action | Default Actor1 | OpenXR sticks |
|---|---|---|
| Walk | Up and down arrows | Left stick |
| Turn | Left and right arrows | Right stick sideways, 30 degrees per deflection when unbound |
| Cycle the nearby door or board and exit the rover | Tab | Left stick click |
| Recenter VR | F10 or Enter | Right stick click |

Walk to within about 2.9 m of the outer door and activate OPEN. Move through the threshold and approach the inner door. Activate OPEN again. The outer leaves close first. The chamber cycles over five simulation seconds between 0 and 101 kPa. The indicator turns amber during motion and pressure changes. A filtered hiss plays through the suit audio. Either door can be sealed manually with the same button. After twelve seconds clear of the threshold, it closes automatically. A blocked threshold keeps the opposite door locked. This is a scripted pressure cycle with a simulated gauge.

From arrivals, face north. Take the left flight up or the right flight down. Turn on the landing and follow the opposite flight back to complete each storey. Both flights use continuous walking heights under visible steps. The stair shaft passes through the terrain into an enclosed lower habitat.

| Deck | Height above the pad | Use |
|---|---:|---|
| 03 | 12.16 m | Observation gallery |
| 02 | 8.16 m | Control stations |
| 01 | 4.16 m | Science benches |
| 00 | 0.16 m | Arrival lockers and pressure lock |
| B1 | -3.84 m | Crew bunks |
| B2 | -7.84 m | Utility tanks and distribution pipes |

The hub is walkable. The rebuilt hangar, habitat annexes and connecting passages have exterior geometry and approximate barriers. The other industrial assets and far-distance model are inherited. Furniture and consoles are scenery. This is a simulation layout with no structural, shielding or life-support validation.

Run python tools/planetary/copernicus.py from the Sim2027 root to rebuild data/moon/copernicus.mesh using NumPy, Pillow and Windows Consolas Bold. The 43 mesh groups include the moving leaves, display states and pressure digits. Recreate the data manifest after cooking. The station is used by the Moon scene in addition to the original industrial assets. The --planet-test switch walks all decks, cycles both doors, verifies obstruction protection, boards and exits the EV, and measures offscreen stereo GPU time. The benchmark excludes the headset compositor.

## Close surface detail

On the Moon and Mars, nearby fragments have actual geometry and smaller grains use filtered shading. Nearby larger boulders use simplified collision probes. With effects enabled, loaded rover tires stamp a bounded history of 16,384 samples shared between the wheels, rendered on a 5 cm grid around the camera. Resetting or reloading the scene clears the history. Dust uses ballistic fragments on the Moon and wind-influenced particles on Mars. The tread marks affect surface appearance only.

## Exploration drives

The following shortcuts start the electric ArmoredCar in daylight. You can also select these destinations under Surface.

| Shortcut | Entry ID | Drive |
|---|---|---|
| scripts/launch/Run-Rover-Impact.cmd | coprim | Head east about 80 m to reach the near rim of a synthetic 140 m crater. |
| scripts/launch/Run-Rover-Dunes.cmd | jezdrive | Drive south-southeast from Jezero Base across broken ridges. Compare coasting in loose sand with the apron. |
| scripts/launch/Run-Rover-Delta.cmd | jezdelta | Explore the western Jezero survey around 18.44 N, 77.45 E. The simulated base lies outside this survey. |

The base layers span 6.144 km square each. They store signed height corrections at 3 m spacing and 1/128 m precision. Copernicus uses the [JAXA SELENE DTM tile](https://data.darts.isas.jaxa.jp/pub/pds3/sln-l-tc-5-sldem2013-v1.0/lon339/data/DTM_MAP_01_N10E339N09E340SC.img) at about 7.4 m spacing, filtered to reduce metre quantization. The second Mars area spans 16.384 km square and stores absolute heights at 8 m spacing and 1/8 m precision from the [USGS Mars 2020 CTX DEM mosaic](https://astrogeology.usgs.gov/search/map/mars_2020_science_investigation_ctx_dem_mosaic) at 20 m spacing. Finer output spacing accommodates synthetic relief. All tiles blend back into the parent terrain.

Crater bowls and rims, dunes, sand exposure and clustered rocks are synthetic. The car uses hub contact probes for larger rocks. Small stones are decorative. The loose sand mask reduces tire forces up to 24 percent and adds up to 0.04 to rolling resistance. These are gameplay estimates. Ground deformation and persistent tracks are absent.

To rebuild, put the JAXA image in build/cop339N09E340.img and the USGS GeoTIFF in build/jezero.tif. After generating the regional grids, run python tools/planetary/exploration.py and then python tools/packaging/manifest.py --create. The optional relief.bin files and Mars delta.bin add 24 MiB. Without them, the regional terrain remains available. Run build/Release/Sim2027.exe --planet-test for terrain continuity, EV starts, off-pad wheel loads, boulder contact, sand coverage and rendering checks.

## Lunar ground starts

Choose Moon and then Surface in the launcher. For a direct drive, open Run-Rover-Moon.cmd. To use another start, substitute its ID in the command below. The five original entries below start the camera 2.1 m above the terrain. The vehicle settles to its wheel height.

| Entry ID | View |
|---|---|
| `cophangar` | East across the apron toward the hangar |
| `cophabs` | West toward the habitat modules |
| `copnorth` | South toward the base from the northern perimeter |
| `copsouth` | South-southwest toward open terrain |
| `tranquilityground` | East-southeast across the Sea of Tranquility |

```powershell
.\Run-Sim2027.cmd --entry copsouth --vehicle ArmoredCar/ArmoredCarEV.veh
```

Choose Above surface to return to the previous lunar overviews.

## Data and credits

The local PCFS90 BE240 grids supply 2,592 five-degree tiles per body. Each planet streams a 2048-square window of 240 samples per degree and uses a 40-sample-per-degree overview beyond it. The 16-sample-per-degree NASA grids remain in use for the launcher and for installations without the optional data pack. The source grids and FBX assets are separate from Git.

| Site | Regional survey | Graded elevation | Center latitude, longitude |
|---|---|---|---|
| Copernicus | 512 samples per degree, about 59 m | -3495 m | 9.73909722, -20.11145000 |
| Jezero | 50 m source resampled to 1200 samples per degree | -3844 m | 19.06196111, 79.56052222 |

Lunar elevation uses the [LOLA and SELENE Terrain Camera merged model SLDEM2015](https://pgda.gsfc.nasa.gov/products/54) by NASA GSFC, MIT and JAXA, with LROC WAC GLD100 and LOLA polar coverage in the legacy global data. The Mars regional DEM comes from [Mars Express HRSC HMC30 MC13E](https://hrscteam.dlr.de/public/data/HMC30/quads.php?quad=mc13e), ESA/DLR/FU Berlin (G. Neukum), areoid product HMC_13E20_da5. The closer-spaced USGS Jezero CTX mosaic does not extend to the PCFS90 facility.

Both regional DEMs are 1536-square, north-first, signed 16-bit meters. The source terrain is held at the authored elevation under each facility and its connecting aprons, then blended over 400 m. Surface color combines orbital imagery, terrain lighting and fine procedural soil variation. The renderer loads static meshes from local Area and object XML, using the legacy placement units and baked Blender rotation. The switch to the combined distant mesh occurs at 4 km. The replacement Copernicus station supplies separate near-field geometry, doors and walking surfaces.

## Rebuild from local assets

Run from the repository root with NumPy and Pillow installed. The downloads are only needed for cooking. Retain the exact byte range for the lunar strip.

```powershell
New-Item -ItemType Directory -Force build | Out-Null
curl.exe -fsSL -r 879206400-1030201343 https://pds-geosciences.wustl.edu/lro/lro-l-lola-3-rdr-v1/lrolol_1xxx/data/sldem2015/tiles/float_img/sldem2015_512_00n_30n_315_360_float.img -o build/moon_strip.img
curl.exe -fsSL https://hrscteam.dlr.de/public/data/HMC30/MC13E/HMC_13E20_da5.tif -o build/HMC_13E20_da5.tif
python tools/planetary/planetary.py <path-to-planet-inputs>
python tools/packaging/manifest.py --create
.\build\Release\Sim2027.exe --planet-test
```

Use `--regional-only` on the Python command to regenerate the graded regional files once the global grids and site assets are installed. The full conversion adds about 15.4 GB. No legacy directory is required to run the cooked simulator. The native mesh loader creates a local geometry and texture cache on first approach.

## Orbital imagery

The optional imagery pack uses one 16384 by 8192 global sRGB texture per body with two 4096-square monochrome layers for each region. The shader blends the survey detail into the global color and keeps fine ground variation linked to fixed terrain coordinates. Original map lighting can still be visible in some landforms. These are display colors, not radiometrically calibrated measurements.

- Moon global color comes from [NASA Goddard's CGI Moon Kit](https://svs.gsfc.nasa.gov/4720/), LROC WAC, NASA/GSFC/Arizona State University. The Copernicus region uses the [JAXA SELENE Kaguya Terrain Camera seamless ortho map](https://data.darts.isas.jaxa.jp/pub/pds3/sln-l-tc-5-ortho-map-seamless-v2.0/lon339/data/) at 3600 samples per degree. The central crop spans about 34 km at roughly 8.4 m per pixel.
- Mars global color uses the 1 km derivative of the [USGS Viking MDIM 2.1 colorized mosaic](https://astrogeology.usgs.gov/search/map/mars_viking_colorized_global_mosaic_232m). The area around the authored Jezero base uses [Caltech Murray Lab Global CTX Mosaic V01](https://murray-lab.caltech.edu/CTX/index.html), tile E076_N16, NASA/JPL-Caltech/MSSS. See the [mosaic paper](https://doi.org/10.1029/2024EA003555). The central crop spans about 20 km at 5 m per pixel.

Run these commands after the elevation conversion. The Python code uses Rasterio from the same dependencies as the Earth cooker. It accepts an extracted CTX mosaic as build/ctx.tif, or extracts that file from the ZIP if absent.

```powershell
curl.exe -fsSL https://assets.science.nasa.gov/content/dam/science/cds/svs/a000000/a004700/a004720/lroc_color_16bit_srgb_16k.tif -o build/lroc.tif
curl.exe -fsSL https://astrogeology.usgs.gov/ckan/dataset/7131d503-cdc9-45a5-8f83-5126c0fd397e/resource/5ea881c6-01b3-41fa-a7af-42d2131b54f1/download/mars_viking_mdim21_clrmosaic_1km.jpg -o build/viking.jpg
curl.exe -fsSL https://data.darts.isas.jaxa.jp/pub/pds3/sln-l-tc-5-ortho-map-seamless-v2.0/lon339/data/TCO_MAPs02_N12E339N09E342SC.img -o build/TCO.img
curl.exe -fsSL https://murray-lab.caltech.edu/CTX/V01/tiles/MurrayLab_GlobalCTXMosaic_V01_E076_N16.zip -o build/CTX076.zip
python tools/planetary/planet_color.py
python tools/packaging/manifest.py --create
```

The global and regional textures add 1.52 GB total to the offline package. Only the selected planet's images are uploaded. With the imagery pack absent the simulator retains height-based color.

## Traverse geology

tools/planetary/exploration.py bakes fictional landforms into the regional survey overlays used by the renderer, tire queries and survey instrument. Copernicus includes a sinuous trough and asymmetric ejecta relief near the impact field. Jezero includes a branched channel and stepped mesa, with a rotated and stretched regional variant in the western delta. The overlays are local to the existing survey coverage. These features and the slope-dependent exposed bedding shader are visual and driving scenarios, not mapped discoveries. See manuals/vehicles/Rover.md for the three Kestrel approaches.

## Exploring Copernicus on foot

Use scripts/launch/Run-Copernicus.cmd or Run-Copernicus-VR.cmd. Use Tab or the left stick click at each airlock door. Descend one storey using the DN flight in Arrivals. On B1 walk around the stairs to the east or west portal.

- East leads to Science 02. Turn north at the underground intersection for Comms 05. Above ground the two short enclosed links from Science lead north to Crew 01 and south to Growth 03.
- West leads to a north turn for Hangar 04. The first south branch serves Process 06 to the east and Storage 07 to the west. Continue south and turn east for the long gallery to Power 08.
- At the west bay doors use Tab or the left stick click within four metres. Opening isolates the B1 access first. Close the bay to unlock B1 again. You can also request closure at the tunnel shutter. Obstructions interrupt closure. The interlock models access sequencing only, without gas flow or suit simulation.
- The three pads, service plant, solar field and tracking dishes are outside. The distant legacy model takes over at 4 km.

Run python tools/planetary/copernicus.py after changing the station. It generates data/moon/copernicus.mesh, src/world/planetary/station_layout.inl and shaders/terrain/station_cuts.hlsli together. Rebuild both Sim2027 and WorldEditor before launching with a changed mesh header, and update the offline manifest.

## Meridian House at Jezero

Start on foot at the west airlock with scripts/launch/Run-Jezero.cmd or Run-Jezero-VR.cmd. A Kestrel is parked southwest of the entrance. The existing Jezero Base entry keeps its aerial approach.

Walk up to the outer doors and press Tab or click the left stick. Step fully into the vestibule, approach the second door and repeat. Allow time for the pressure cycle. The title bar gives the lock state. On the return trip use the same sequence in reverse.

- Meridian House has a south-facing two-storey glass front. To reach the upper lounge, cross the commons, turn around the far end of the stair rail by the north wall and climb south. The ground-level promenade also reaches the glass.
- The north exit labelled Galleries descends seven metres. At the signed junction go east (right when facing north) for Canal Court and west (left) for Orchard. Turn south at either end to climb back to the surface through the rock.
- Canal Court has six open residential studios, a shared promenade and tables by the end window. Orchard houses a research greenhouse and sample benches. Both routes return through the central junction to the Commons.
- The exterior utility vessels, antennas, photovoltaic field and landing target are scenery. The dwellings and vegetation are static. Airlock operation models pressure sequencing, not environmental life support.

Meridian uses the existing graded Jezero datum. Its architecture, rock sections and furnishings are fictional. Run python tools/planetary/meridian.py from the simulator root to regenerate data/mars/meridian.mesh and src/world/planetary/meridian_layout.inl together. Rebuild Sim2027 and WorldEditor and verify the asset manifest. The --planet-test route captures both eyes and checks the walk from the airlock to the upper lounge and both wings and back.
