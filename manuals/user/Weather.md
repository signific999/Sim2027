# Earth weather

## Surface wind

In **Weather & Environment > Wind & Water**, check **Set wind manually**, enter speed in knots (0–200) and the bearing the wind comes from (0–360° true), then choose **Apply**. The setting is saved. Uncheck it to use scenario wind or the manual sea state again. Zero knots explicitly selects still air and cancels cloud drift.

For a single launch, `--wind 30 270` gives a 30-knot wind from the west. This overrides a scenario's Water/Wind setting. A live Water/Wind edit takes precedence until restored. The same Earth wind drives [water](Water.md), aircraft, helicopters, cloud drift and airborne effects. Choose **Wind behavior** in Wind & Water or pass `--wind-mode dynamic`, `--wind-mode steady` or `--wind-mode uniform`.

| Model | Behavior |
|---|---|
| Dynamic (default) | Wind varies gradually in speed and direction. Local gusts and light horizontal and vertical turbulence use the weather seed, position and simulation time. |
| Steady | Same height profile, constant speed and direction at a given height. |
| Uniform (calibration) | Constant horizontal wind at every height, including the ground. This reproduces the earlier flight model. |

Dynamic and Steady use the selected speed as a reference 10 m above the local ground or water. The mean profile is `1.3 h / (h + 3)`, where h is height in metres. The dynamic gust and turbulence amplitudes also multiply by `h / (h + 8)`. Aircraft sample at their body origin, so a parked aircraft can still feel a breeze.

| Local height | Mean speed with 20 kt selected |
|---|---:|
| 0 m | 0 kt |
| 1 m | 6.5 kt |
| 2 m | 10.4 kt |
| 5 m | 16.3 kt |
| 10 m | 20 kt |
| 100 m | 25.2 kt |

This is a simulation tuning curve. Aircraft use terrain or water elevation, including at mountain airports. Wind over a carrier uses the sea surface. The model does not yet simulate terrain blocking, ridge lift or mountain waves. Clouds follow the prevailing flow aloft without individual gusts. Water uses the sustained 10 m wind for wave generation so turbulence does not change swell height from frame to frame.

* Fixed-wing airborne starts preserve airspeed. A crosswind changes the ground track. Scenario `speed` for airborne fixed-wing aircraft is in metres per second relative to the air. Hover starts and deck, surface and space velocities remain ground-relative.
* Aircraft instruments use air-relative speed for indicated airspeed and Mach. The flight-path marker and ground speed follow motion over the Earth.
* Smoke, dust, spray and flames respond to wind through drag. Fragments remain ballistic.
* With no wind selected anywhere, flight uses still air and clouds retain their own east and north settings. With shared wind active, cloud drift follows it. Turning cloud motion off freezes drift while weather evolution remains independently configurable.

For an in-flight change, put `<Water><Wind speedKts="15" directionDeg="270"/></Water>` in WaterLive.xml and press Ctrl+F8. This moves air eastward. Aircraft feel the change immediately and clouds continue from their current position. Load `<Water/>` to restore launch settings. A live file replaces all previous live rules.

## Atmospheric clarity

In **Weather & Environment > Visibility**, choose **Background clarity** and click **Apply**. At Salt Lake International try **Exceptional** for a crisp mountain view that retains blue distance scattering. **Off** removes the background aerosol contribution. Earth scattering still shows the effect of air molecules on the sky, terrain and objects. To isolate that effect, set the Earth atmospheric layer to **Standard** and disable any active regions. Clouds, fog and inversions remain separate.

The command line accepts `--clarity off|exceptional|clear|standard|hazy`. The four active choices scale aerosols by 0.06, 0.38, 1 (default) and 2.4 respectively. Aerosol density falls exponentially with elevation, reaching about 39% of sea level at 1,320 m. Looking down from altitude still includes the denser air below. When clouds are enabled, sparse cover reduces the baseline by up to 30%. Thick cover increases it, especially under low manual decks and near sunrise or sunset. Cloud cover approximates moisture. These are simulated conditions, independent of measured air quality.

Open **Weather & Environment** in the launcher. The ten illustrated presets combine a cloud layer, fog or haze, and Standard background clarity. Choosing one in Natural weather switches to custom clouds near departure. Choosing one in a scenario selects your own cloud, regional and lighting settings. The wind and sea state stay unchanged.

Use **Clouds** to check heights relative to the selected entry and terrain. Use **Visibility** to adjust background clarity, fog and haze. Choose **Custom layer** to edit distances or follow terrain. **Advanced** contains local radius, transition, density, drift, seed and evolution. Apply saves the changes. Cancel discards them, including a pending reset.

The initial radius is 150 km and the transition is 200 km.

| Goal | Settings |
|---|---|
| Clear takeoff with natural weather beyond the airport | Custom near departure, Clear preset, quality Balanced |
| Low instrument ceiling | Custom near departure, Low ceiling preset. Set the base above the local terrain elevation. |
| Control cloud amount by hand | Set Coverage from 0% to 100% and adjust Density independently |
| Use the generated systems everywhere | Natural. Change the date or randomize the seed to vary the systems. |
| Guarantee a clear planet | Custom everywhere at 0% or quality Off |
| Continuous cloud deck around Earth | Custom everywhere at 100% |
| Hold the same systems while clouds drift | Evolution 0, Cloud movement on |
| Freeze the whole weather field | Evolution 0, Cloud movement off. Hold the simulation date and time fixed. |

The local anchor is the selected entry point. Flying away leaves your selected weather behind. The transition has irregular edges. At the edge of a clear region or above it you may see weather outside the radius. A local ceiling is measured in metres above sea level, so high terrain can break through it. Intermediate coverage is a threshold on the density field, not a measured percentage of every view. Density changes extinction. The continuous overcast endpoint enforces a minimum optical depth.

**Graphics & Scenery > Cloud quality** controls rendering cost independently of coverage and vehicle detail. Balanced is the suggested starting point for VR. Low reduces angular resolution and probe count. Off bypasses all cloud layers. Disabling additional natural layers keeps the primary cloud field.

## Reproducible flights

Run these commands from the project root. The first leaves Salt Lake clear. The second selects natural weather even when the scenario specifies its own local sky. The last gives the entire planet a continuous deck.

```powershell
.\build\Release\Sim2027.exe --entry runway --clouds 2 --weather local --weather-area 150 200 --cloud-layer 3000 5000 0 1 8 2
.\build\Release\Sim2027.exe --scenario CloudFlight.xml --weather natural --weather-seed 2731 --date 2026-06-21 --time 12:00 --cloud-layers 1
.\build\Release\Sim2027.exe --weather global --cloud-layer 2000 3800 1 1.5 6 2
```

A scenario may have one primary cloud element. The World Editor preserves this element when editing supported scenarios. The extra natural layers are generated from the weather field.

```xml
<cloudLayer mode="local" base="3000" top="5000" coverage="0.45" density="1"
            east="8" north="2" radius="150" transition="200" seed="2027"
            evolution="1" seasonal="1" motion="1" layers="1"/>
```

| Option | Meaning |
|---|---|
| `--weather natural`, `local` or `global` | Choose geographic scope |
| `--weather-area R T` | Radius and transition width, each 1â€“10000 km |
| `--cloud-layer B T C D E N` | Base 0â€“16000 m, top at least 100 m higher up to 20000 m, coverage 0â€“1, density 0.05â€“5, signed east and north drift âˆ’150 to 150 m/s |
| `--weather-seed N` | Integer 0â€“99999999 |
| `--evolution X` | 0â€“20, default 1. Scales time for generated weather patterns. |
| `--seasonal 0/1` | Use a uniform climate factor or interpolate monthly geographic estimates |
| `--cloud-motion 0/1` | Stop or enable fine cloud advection |
| `--cloud-layers 0/1` | Disable or enable secondary natural layers |
| `--clouds 0/1/2/3` | Off, Low, Balanced, High |

Scenario weather takes precedence over saved defaults unless **Override weather specified by the scenario** is selected. Explicit switches take priority. An explicit six-number layer replaces the scenario weather and defaults to local mode unless you specify another mode. Natural mode uses generated coverage, density and heights.

## Offline data and lighting

The base field uses NASA Earth Observatory's [Blue Marble](https://science.nasa.gov/svs/blue-marble-2002/) two-day MODIS cloud mosaic. The [archived TIFF copy](https://github.com/voltura/voltura-worlds/blob/main/assets/orbit/earth-clouds-8192.tif) is verified against SHA-256 d137775d8966ab8d443fd5126dc6e7ad72072bc1ed50555c5818d221735daf0f. The runtime image is 4096 Ã— 2048, grayscale with mipmaps. Credit NASA Goddard Space Flight Center, Reto StÃ¶ckli and the MODIS team.

The seasonal component uses NASA EOSDIS GIBS MODIS Terra Cloud Fraction Day and its [NASA color scale](https://gibs.earthdata.nasa.gov/colormaps/v1.3/MODIS_Cloud_Fraction.xml). We sample the 3rd, 10th, 17th and 24th of each month in 2023 and 2024, discard missing observations, filter valid totals and counts across the dateline, then use the annual field to stabilize sparse areas. The twelve 720 Ã— 360 maps approximate seasonal differences. They are sampled estimates, not official monthly climatologies.

The seed and UTC start date set the phase of the moving mosaic. Latitude-dependent flow and slowly changing distortion move the fronts. Geographic cloud probability stays tied to the surface. This produces synthetic weather. It does not reconstruct the weather that occurred on a particular day. There is no network activity during flight.

The main deck uses volumetric sampling. Natural areas also have approximate spherical layers for marine stratus (600â€“1850 m), convective development (5000â€“9100 m) and cirrus (9700â€“11600 m). Their types and relative amounts are inferred. The secondary layers are optical approximations with simplified lighting and intersections. They do not each run a full volumetric march. Between 18 and 65 km altitude the primary volume blends to a cheaper orbital representation using the same coverage field. This preserves regional openings and fronts while individual details change. Terrain shadows and reflections approximate the primary layer. No storm physics, turbulence, precipitation, live forecast or network service is included.

## Build and tests

The offline pack contains `data/clouds.r8` and `data/climate.r8`. Run `python tools/terrain/weather_data.py` to rebuild from the cached observations in `build/weather`. Missing source files are downloaded only by this build step. The script uses Python, Pillow, NumPy and curl.exe. The bootstrap and package manifest include the two generated files.

Run `--weather-test` for settings persistence, local versus global coverage, a 450 km translation, seeds, seasonal variation, freeze, extra layers and orbital views. Read [manuals/developer/Rendering.md](../developer/Rendering.md#clouds) for the stability tests and the headset-free stereo benchmarks.

## Local haze, fog and volumetric lighting

In **Weather & Environment > Visibility > Regional weather**, choose one of four slots. Switch slots to populate additional regions, then choose **OK** and **Apply**. Disable a slot to remove its effect. Leave **Fog and haze layer** on **None** for normal visibility outside the regions. An additional global layer can fill the background. Where layers overlap, the strongest local extinction wins.

- **Departure area** anchors the region at the selected Earth entry on each launch.
- **Fixed coordinates** keeps the supplied latitude and longitude. Use **Use departure** to copy the current entry as a starting point.
- **Connected basin** fills low terrain reachable from the center without crossing its ceiling. Select a valley-floor point below that ceiling. Low passes can connect neighboring valleys. The maximum basin radius is 90 km.
- **Favor sheltered terrain** further weakens the layer over exposed ground. Turn it off for uniform fog within the boundary.
- **Ceiling** is metres above mean sea level. With zero ceiling, depth is measured from the underlying terrain, or from the seed's basin floor in connected mode. Transition is the vertical thickness of the soft upper edge. Radius includes the horizontal fade.

The regional dialog and scenario values use metric units. Visibility, radius and fade are in kilometres. Height, depth and transition are in metres. The terrain analysis samples roughly 1.85 km north to south per cell. Very narrow passes and small fog banks may be smoothed. These regions remain geographically fixed while flying. The renderer evaluates the nearby air column out to 105 km and fades it between 35 and 60 km altitude.

In **Graphics & Scenery > Volumetric lighting**, **Off** retains layer extinction without the extra lighting. Low, Balanced and High sample at quarter, third and half resolution per axis with 12, 22 and 34 integration steps and up to 2, 4 and 8 local lights. Cloud shafts require cloud quality Balanced or High. The terrain option follows existing ridge-shadow coverage. Local beams use finite light cones, runway lamps use an expanded scattering halo and city glow follows the night radiance map. The final pass uses the opaque scene depth, so glass and mirrors are approximate. No timed formation or dissipation is simulated.

With **City Glow** enabled, low clouds can pick up light from cities at night even in clear air. The glow spreads and fades with altitude. Switch volumetric lighting to **Off** to disable city illumination in both haze and clouds.

### Try the Salt Lake and Utah Valley example

Run `scripts/launch/Run-Valley-Lights.cmd` or `scripts/launch/Run-Valley-Lights-Night.cmd`. Append `--vr` for OpenXR. Leave **Override weather specified by the scenario** unchecked to use the scenario's regions and clouds. The example puts a 1,800 m ceiling over Salt Lake Valley and a second, shallower patch near Provo.

Scenario children can include up to four **airRegion** records and one **volumetrics** record. The first region replaces the saved region list for that flight.

```xml
<airRegion mode="basin" lat="40.70" lon="-111.95" radius="29" fade="6"
           visibility="6" ceiling="1800" depth="650" transition="85" valleys="0"/>
<volumetrics quality="2" terrain="1" clouds="1" cities="1" lights="1"/>
```

Command-line examples

```text
Run-Sim2027.cmd --entry slc --atmosphere standard --air-region basin 40.70 -111.95 29 6 6 1800 650 85 0 --volumetrics 2
Run-Sim2027.cmd --entry runway --atmosphere standard --air-region departure 0 0 12 3 1.5 0 150 50 0
```

Use mode `departure`, `fixed` or `basin`, then latitude, longitude, radius, fade, visibility, ceiling, depth, transition and valley preference (0 or 1). Repeat the switch to combine regions. Departure ignores both coordinates. Quality ranges from 0 (Off) to 3 (High). For the regional and stereo render checks run `build\Release\Sim2027.exe --weather-test`.
