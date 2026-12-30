# Exploring Venus

Run from the simulator root. The dedicated surface camera starts in daylight.

```cmd
Run-Sim2027.cmd --surface Venus
Run-Sim2027.cmd --entry venusentry --venus-day
Run-Sim2027.cmd --entry maxwell --venus-day
Run-Sim2027.cmd --orbit Venus --venus-view radar
```

Use **End** for a guided camera descent. In the orbital viewer this switches
to the default Venera 13 location. In a regional free camera it descends
where you are. **End** stops the descent. This is a camera ride, without
entry heating, aerodynamic braking or vehicle damage.

In **--surface Venus**, use WASD to walk, arrows to look, E/Q for altitude,
Shift for speed, L for daylight and Home to return to the landing site.
The **--entry** camera uses the normal simulator controls and selected UTC.
Add **--venus-day** to find daylight automatically for this session.

| Entry ID | Location |
|---|---|
| venera13, venera14 | Plains near the Soviet landing sites |
| maxwell, ishtar | Maxwell Montes and Ishtar Terra |
| maat, sapas | Volcanic summits |
| aphrodite, ovda | Aphrodite Terra and Ovda Regio |
| artemis, mead | Artemis Corona and Mead crater |
| venusclouds, venusentry | Around 55 and 120 km above mean radius at Venera 13 |
| orbitvenus | Orbital viewer |

Most regional entries start above local terrain. Choose the lander plains
for a ground vehicle. Actual surface features and lander positions have
uncertainties that exceed the dimensions of the simulated rocks.

## Inspection views

Use **I** in the dedicated orbital or surface viewer to cycle in the order
below. **--venus-view** also works at launch with regional entries.

| Value | Interpretation |
|---|---|
| natural | Default. Amber light beneath sulfuric acid clouds, ivory cloud tops from orbit |
| neutral | Unfiltered simulated rock colors with neutral illumination |
| radar | Contrast-stretched, resampled Magellan C3 mosaic |
| elevation | False color from blue lowlands through green and ochre to white highlands |
| thermal | Estimated temperature from height, with warmer ground in orange and yellow |
| uv | Enhanced contrast in simulated cloud patterns |
| clear | Surface illuminated by the local Sun with atmospheric obscuration removed |

The UV and thermal views are illustrations. The radar view requires
Venus.material for survey detail. From orbit, elevation uses the 64 m
quantized global grid. Close views include the local mesh. The neutral
palette follows the [Venera 13 color analysis](https://ntrs.nasa.gov/citations/19870039592).
Microwave properties weakly influence roughness and highland tints.
Highland mineral coatings are speculative. Radar brightness does not set
the terrain elevation or directly represent visible color.

## Data and reproducibility

Start with the Orbital Atlas Venus files including Venus.global. Keep the
Venera 13 authored patch and datum. From the root, run the following with
Python, NumPy, Pillow and curl.exe to build the optional datasets.

```cmd
python tools/terrain/venus.py --fetch
```

The build cache in build/venus-input uses about 3.3 GB. Rebuild from cache
by omitting --fetch. The script checks all measured GTDR posts against the
installed global terrain. The optional products in data/orbit total about
354 MiB. They can be omitted together for the original GTDR terrain with
procedural detail and neutral material inputs. Close the simulator before
replacing mapped files.

* **Venus.material** contains linear bytes for C3 SAR, microwave emissivity,
  Fresnel reflectivity and GTDR height. The two radiometry files have a
  one-cell north-west offset. Missing radar values receive neutral defaults.
  The 2,025 m mosaic is reduced to the 8,192 by 4,096 elevation grid.
* **Venus.stereo** contains tiled height differences from the global grid.
  The PDS mosaic has a 6,040,000 m radius offset. Four 600 m samples are
  averaged per 1,200 m cell. Large outliers are rejected and data edges
  feather over about 6 km. Only covered areas receive corrections. The
  local Venera 13 patch is outside stereo coverage.
* Rolling terrain pages feed both contact and drawing. Folds, fractures,
  rock colors and flow margins below survey resolution are procedural.
  Scattered stone geometry is visual detail without individual collisions.

Sources include [USGS Magellan global products](https://astrogeology.usgs.gov/search/map/venus-magellan-global-products)
and [Herrick, Stahlke and Sharpton stereo topography at NASA PDS](https://pds-geosciences.wustl.edu/missions/magellan/stereo_topography.htm).

## Atmosphere and verification

An approximate mean temperature profile drives hydrostatic pressure and
density. Winds in vehicle environments accelerate westward to about 100 m/s
near 70 km at the equator, with modest synthetic shear and gusts. Vehicles
must use the environment wind to respond. The model has no chemical
corrosion, pressure failure or thermal survival simulation.

The [cloud layer](https://link.springer.com/article/10.1007/s11214-025-01176-4)
uses a short spherical volume integration near the camera and an animated
map at long range. Visibility, scattering colors and cloud density are tuned
visually. This is an approximation of the observed atmosphere.

Run **Sim2027.exe --venus-test** from the root to check the datum, terrain
seams, atmosphere, destinations, inspection modes, cloud motion and stereo
rendering. This writes 1440 by 900 RGBA captures under build/venus-check-*.
The stereo measurements use two offscreen views on the GPU.

With the F-15D installed, **--venus-flight-test** replays a 9.6 km eastbound
cockpit route from Venera 13 at 1920 by 1080. Each frame advances eight
metres. The replay targets 60 frames per second and writes per-frame
timings to build/venus-flight.csv. The page flag marks a terrain handoff.
Compare total_ms as well as stream_ms because the GPU copies both height
grids during rendering. This isolates terrain and rendering from aircraft
dynamics, desktop presentation and input.
