# Earth weather

## Ground seasons and local snow

Open **Weather & Environment > Ground**. Choose **Calendar snowline** and set a January date for a winter flight over the Wasatch. Choose **Fixed snowline** to place the middle of the snow transition at a particular elevation. In either mode, **Snow width (m)** sets the full vertical transition. At a fixed line of 1800 m and width of 200 m, snow starts at 1700 m and reaches the selected amount at 1900 m on flat ground. Use **Apply** before launching. **Off** is the default for existing installations. The World Editor offers the same settings under **Weather > Ground**.

For a local winter drive near Salt Lake City, try a fixed line of 1800 m, snow 1, wetness 0.35, plowing 0.8, latitude 40.70, longitude -111.70, radius 55 km and fade 12 km. This leaves much of the valley clear and increases snow on the climb. For wet ground without snow, set snow to 0 and increase wetness. Clouds can be off.

```powershell
.\build\Release\Sim2027.exe --start --entry runway --surface-weather 2 1800 1 0.35 0.8 40.70 -111.70 55 12
```

### Wet pavement and road traction

For an all-wet test, select **Fixed snowline**, **Snow 0**, **Wetness 1** and **Radius 0**, then **Apply**. Try the same road at wetness 0 and 1 with the sun low ahead. Damp asphalt darkens first. The effect builds faster at low wetness. At full wetness the shader reduces the diffuse color of asphalt by 70%, concrete by 45%, painted markings by 25%, gravel shoulders by 50% and compacted dirt roads by 55%. Reflections and exposure change the brightness you see on screen. As wetness increases, the road reflects more sky toward the horizon and shows a broken sun streak. Above 0.66, patches of the pavement texture develop a smoother, pooled appearance. Filtered aggregate, lane wear, the road crown and paint change the sheen. The reflection approximates daylight and haze. When local terrain data are available, three height samples along the reflected direction estimate how much sky nearby hills obscure. Trees, buildings and individual clouds do not appear in the reflection. The crown and drainage effects are visual and do not change the road mesh or tire forces. The pools are visual only. Clouds alone do not wet roads.

On Earth, road vehicles sample each tire on pavement, including bridges and paved airport surfaces. At the same load and slip, the model uses 100% of dry tire force on dry pavement, 70% on fully wet pavement and 35% on full snow cover. These are illustrative tuning values. Wetness reduces grip on exposed pavement and remaining snow blends toward the snow limit. This affects acceleration, braking and cornering. The normal load and brake hardware settings stay unchanged.

Snow follows contact elevation in metres MSL, snowline width, elapsed melt time and the geographic fade. Plowing clears the road interior and tapers over the outer 0.6 m of mapped pavement. Pavement without a mapped road edge uses the interior setting. A cleared lane remains wet if wetness is enabled. Melt does not set wetness automatically. Cosmetic tracks and texture grain do not change grip. Off preserves dry handling. Aircraft, off-road materials and moving carrier decks keep their existing physics.

On paved roads, loaded tires produce more spray as wetness and wheel speed rise. Wet braking adds a brief skid sound. Crossing into snow or slush produces a short crunch or splash. Dry tire squeal fades with wetness and snow cover. These sounds use each tire’s contact conditions, including plowing and melt. They do not require rain or clouds.

### Tire spray

With Particles enabled, try an exterior chase view on wet pavement with Snow 0 and Wetness 1. Loaded road tires begin throwing water above 2 m/s (4.5 mph) even when rolling without slip. The spray builds with speed up to about 26 m/s (58 mph). Higher particle settings add individual droplets close to the camera. The effect fades at distance and uses the same particle pool as smoke and dust.

Exposed wet pavement produces low spray. Increasing wetness suppresses dry skid smoke. Snow cover reduces both, and the visual pooling pattern does not trigger individual splashes. Wetness and snow are sampled per wheel.

### A changing Wasatch snowline

In calendar mode near 40.7° N the midwinter transition is centered around 1950 m (6400 ft), varying smoothly by up to 240 m over several days with the weather seed. The lower valley normally stays clear. Wetness is a separate setting. Leave it at zero for dry pavement below the snow.

To start just after a storm, set **Fixed snowline** to 1200 m, **Melt rise** to 800 m and **Melt time** to 6 hours. The transition center climbs from 1200 m to 1600 m after three hours and reaches 2000 m after six hours. This clears the valley before the high slopes. Use the simulation hour controls to preview the retreat. The rise eases in and out, then holds. It applies to both modes, so the calendar baseline can keep changing underneath it. Elapsed time starts at session launch, includes clock adjustments and resumes from saved time. In the editor the reference time is the entry's starting hour. Zero rise disables this extra retreat.

```powershell
.\build\Release\Sim2027.exe --start --entry runway --surface-weather 2 1200 1 0 0.75 40.70 -111.70 55 12 --snow-width 200 --snowmelt 800 6
```

The nine `--surface-weather` arguments follow the first nine attributes below. Optional `--snow-width` sets the full vertical interval in metres. Optional `--snowmelt` takes rise in metres and duration in hours. Use one optional direct child of `scenario`. Explicit command-line surface settings take priority over the scenario, which takes priority over saved preferences unless scenario weather is ignored.

```xml
<surfaceWeather mode="2" line="1200" snow="1" wet="0" cleared="0.75"
                lat="40.70" lon="-111.70" radius="55" fade="12" rise="800" meltHours="6" snowWidth="200"/>
```

| Field | Meaning and limits | XML default |
|---|---|---|
| mode | 0 off, 1 calendar, 2 fixed | 1 when element present |
| line | Fixed snowline in metres above mean sea level, -1000 to 10000 | 1800 |
| snow, wet, cleared | Independent fractions from 0 to 1. Plowing clears pavement interiors and leaves snowy shoulders. | 1, 0, 0.65 |
| lat, lon | Geographic degrees, north and east positive, ±90 and ±180. Required for a local area. | Ignored globally |
| radius | 0 for global, otherwise 0.1 to 10000 km | 0 |
| snowWidth | Full elevation interval in metres, 1 to 10000 | 60 |
| rise | Additional post-storm rise in metres, 0 to 3000 | 0 |
| meltHours | Time for the full rise, 0.1 to 168 hours | 6 |
| fade | Inner feather width in km, 0.1 to 10000, at most the local radius | 8 |

The date controls vegetation in both enabled modes. Calendar mode estimates the snowline from latitude and date, reverses the cycle south of the equator and reduces seasonal variation in the tropics. At the default width, snow coverage increases from zero 30 m below the snowline to the selected amount 30 m above it, a total elevation change of about 197 ft. Steep slopes shed snow and pole-facing slopes retain more. The local area uses great-circle distance on a 6371 km sphere and wraps across the date line. Outside it, normal scenery remains visible.

This is an illustrative visual model. It uses rendered terrain elevation and existing imagery, so photographed snow remains visible. It does not model precipitation history, regional moisture, physical snow depth or hydroplaning. Wheel paths are procedural. Water keeps its existing surface. Ground settings are independent of seasonal cloud distribution and cloud evolution. Relaunch to apply changed scenario XML in the simulator. Editor controls preview immediately.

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

To see your aircraft’s shadow, try the last example in bright daylight with **Cloud quality** set to **Balanced**. Fly at about 3,900 m above sea level, 100 m above the deck, and look down with the Sun behind you. Bank gently to see the silhouette change. The shadow softens with distance and fades out by 640 m measured along the sunlight. A low Sun can put the shadow out of range even when you are close to the cloud tops.

This effect requires detailed vehicle shadows and direct sunlight on Earth’s main volumetric cloud layer. **Cloud quality** controls shadow sampling automatically. **Off** and **Low** disable vehicle shadows on clouds, **Balanced** uses four samples and **High** uses eight. The additional natural layers do not receive the vehicle shadow.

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

The ground portion of `--weather-test` writes 1440 × 900 RGBA8 captures under `build/weather-surface-*` and `build/weather-canyon-*`. It compares dry and snowy ground, clearing, wetness, calendar changes and region boundaries. The `build/weather-snowline-*` captures test the default 60 m width and a wider 200 m transition over the same runway. It times a clear daytime airport view with surface effects off and on, alternating order for 16 warmup pairs and 100 measured pairs. The enabled case uses a 900 m snowline, full snow, 0.4 wetness, 0.8 clearing and a 35 km region with 8 km fade. Desktop renders at 2560 × 1440. The simulated stereo result sums both 2160 × 2160 eyes and excludes headset presentation. The paired delta measures the cost of enabling the effect within the current build. It cannot measure the overhead of the new code when disabled.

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
