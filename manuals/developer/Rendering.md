# Rendering objects

Use [Apron.xml](../../scenarios/Apron.xml) as a working example. A scenario can include several areas. Each area is anchored to terrain at an east/north offset from the entry, or at lat/lon in degrees. Use small areas to approximate slopes and segment long roads. Place the centre of each box with offset in east, north, up metres from that anchor. Size is full width, depth and height. Heading rotates clockwise in degrees. Combine boxes for building shells, bridge decks, piers and road segments.

The area range bounds its entire group. Items are active from near (inclusive) to far (exclusive), in metres from the area anchor. Near defaults to zero, far to the area range. Use adjacent bands to substitute simpler geometry. Optical magnification extends effective range on desktop. Geometry changes discretely. Area definitions stay in memory and textures load on first use.

## Materials

- rgb is a linear multiplier. emission adds a self-lit component. A texture can use alpha cutouts at 0.25. Set opacity below 1 for blended surfaces with no depth writes or shadow casting. Overlapping transparent objects can show sorting artifacts.
- For a textured box specify texture, width, height and optional levels. Use up to eight distinct files in scenarios, each with consistent dimensions. Supply tightly packed RGBA8 sRGB rows with linear alpha and consecutive mip levels, largest first, at most ten levels. Each face maps the full image. On the south face U points up and V east.
- ribs sets the number of procedural corrugations. bump specifies signed relief in metres for corrugations and image luminance. Use the vehicle attribute bump for textured F-15 exterior batches. Default zero keeps painted markings flat.
- Local reflections are enabled by default. Launch with `--reflections 0` to compare with the analytic environment or `--reflections 1` to enable them. The switch is per launch. Focused Earth vehicles within 160 m of the camera and below 8.5 km AGL use a world-aligned 256 x 256 RGBA16F scenery cubemap per renderer. The first frame captures all faces. Subsequent frames update one face before the first eye, with a full refresh after large position or sun changes. A moving vehicle can see up to five frames of lag. Sky and cloud lighting remain procedural.
- The capture includes terrain, water, airport geometry, roads, nearby trees and buildings, and opaque procedural parts outside the focus vehicle. Mesh draws are excluded to prevent recursive sampling. Other imported vehicles, cockpit instruments, dynamic light sprites and particles do not appear. Clearcoat uses a wider filter. Near the ground a flat plane approximates parallax. Paired acrylic accounts for both interfaces on the outer sheet while local reflections are active. The inner sheet retains its dim cabin approximation. Vehicle Editor studio mode keeps the analytic preview.
- Mounted glass on the occupied vehicle uses a separate seat-centred 256 x 256 HDR cube of its opaque meshes. Empty rays use a dim cabin tint. The probe uses the same range, refresh cadence and stereo sharing as the scenery probe, with a full refresh on vehicle or substantial seat changes. With local reflections disabled or unavailable, cabin glass uses the dim fallback. Raceta retains its baked cabin lighting. Gauges, lenses, HUD combiners and mirror cameras keep their specialized paths. This is a directional approximation with no exact reflection parallax. The extra pass draws one face per frame after initialization.
- For double skins in one FBX node, list the node in the root ShellGlassNodes attribute, separated by semicolons. Normals must point away from the glass on each sheet. Separate inner and outer meshes can use InnerGlassNodes and OuterGlassNodes. Leave single-sheet windows two-sided.
- Run build\Release\Sim2027.exe --cockpit-glass-test from the project root to write build/cockpit-*.rgba (1280 x 720, bottom-up RGBA8). The Apache exterior-light control deliberately routes the same mounted camera through exterior shading. It is a diagnostic comparison. Both eyes share one probe update. The test checks cockpit tagging, resets on exterior views, disabled reflections, independent eye views and update cadence.
- The glass test reports median GPU times over 31 samples after six warmup frames for runway and terminal apron views. The initial six-face refresh is reported separately. It checks six successive parked frames for identical output and verifies that both simulated eyes share the capture.
- Mesh vertices supply smooth normals, albedo and UVs. The importer marks emissive atlas materials so alpha drives emission. Positive material W selects reflective glass, zero selects opaque or cutout shading, negative values specify blended opacity for transparent batches.
- Ordinary glazing uses 4% normal-incidence Fresnel reflectance, a filtered shadowed solar highlight and sky/cloud reflections above an approximate ground gradient. Native glass vertices encode reflection scale, roughness scale and neutral absorption in RGB. Negative vertex alpha codes -21 through -25 identify ordinary, outer, inner, instrument and lens profiles in the glass pass. Outward normals matter because back faces use a dim cabin approximation. The HUD retains its own coating and optical projection. Run `build\Release\Sim2027.exe --glass-test` for fifteen paired 1280 x 720 RGBA8 captures (`build/static-N.rgba` and `build/glass-N.rgba`). Views 9 and 10 are instrument close-ups and 11 through 14 are exterior apron views. Each preceding group of three covers front quarter, side and pilot views, first at 02:48 UTC, then 19:00 UTC, then with a fixed sun direction. The HUD stroke layer accepts clip-space endpoints through GPU::hudLine. Clear GPU::hud after rendering all views. Only the diagnostic night image uses strokes. Actual avionics and collimation are deferred.

## Lights and shadows

Point and spot lights take a range in metres and linear rgb intensity with softened inverse-square attenuation. Direction points along the beam in east, north, up coordinates. Cone is the spot half-angle in degrees. Directional lights have no distance attenuation. Positive size draws a luminous core with radius in metres for local lamps or tangent of angular radius for directional lights. Set size to zero for illumination alone. Up to 64 active lights are processed in submission order. Dynamic code can append GPU::Light entries after scene submission, using camera-relative east, up, north coordinates in renderer order.

Point, spot and directional emitters share a soft core and additive halo with airport lighting. The visible size accounts for the apparent angular radius, and the halo fades with range and spotlight angle. Ground illumination retains its own falloff. Runway lamps reduce halo energy with distance to keep the far end of a runway from washing out. PAPI and VASI use tighter profiles to preserve guidance colors. The visual-only airport fixtures still do not illuminate pavement.

The main eye uses a source-local optical pass for the sun and visible scene emitters. Each quad samples five positions across the source in that eye's reverse-Z depth buffer to estimate visibility. The bright center, inner and outer halos, low-contrast veil and diffraction are evaluated analytically. A visible emitter can scatter light across foreground edges. Covering its source suppresses that scatter. Mirrors retain compact emitter sprites. The sky and reflections retain the physical solar disc and forward scattering. No full-screen blur, history buffer or extra scene render is needed. Airport guidance lights keep their dedicated profiles.

Run `build\Release\Sim2027.exe --glare-test` for the daytime, evening, sunset, colored emitter and blocked-source captures. The first four views alternate the compact renderer and the optical pass at 1440 by 900. Each reports both median GPU times and the median difference across 61 measured pairs after 13 warmup pairs. Run `--airport-test` to check guidance colors.

The viewed vehicle gets a dedicated 4096-square D16 sun map with 5% margin around its configured radius. The map follows the vehicle centre and uses four bilinear comparison samples and slope-dependent bias. An F-15D covers about 5.9 mm per texel. Both eyes share the same maps. The dedicated pass replaces the vehicle?s three cascade submissions. Shadows from both paths combine on the aircraft and surrounding terrain. When walking with no view target, all vehicles use the shared maps.

In cockpit view a 3072-square D16 inset covers 3.2 metres around the seat in the sun projection. This gives 1.04 mm per texel at the instruments. It keeps the full airframe depth range, blends into the vehicle map near its edges and is shared by both eyes. The extra depth texture takes 18 MiB. The pass runs only with a mounted camera and sun above the horizon. Compare the panel-airframe and panel dumps from `--vehicle-test` to inspect the same closed-canopy view without and with the inset.

Three shared 1536-square sun shadow maps cover camera-centred regions out to 12, 80 and 640 metres with filtered transitions. Opaque and cutout objects cast and receive shadows, including self-shadowing. Terrain receives shadows. Additional lamps do not cast shadows.

Earth terrain casts separate sun shadows on terrain, water and directly lit objects. The GPU scans elevation rows away from the sun, retaining the highest upstream light-ray intercept and its distance. Three 1024-square maps cover 8, 32 and 128 km across and use 24 MiB total. Both eyes share the cache. A 750 m camera move, a change of elevation tile or sufficient sun movement triggers a full refresh. Shadow softness depends on blocker distance. Grading and road cuts are omitted. The effect fades near the outer boundary, near the poles (86 to 88 degrees), near overhead sun and from 25 to 30 km altitude.

Run `build/Release/Sim2027.exe --cloud-test --ridge` to compare disabled, cached and forced rebuild modes at Salt Lake and Provo with clouds off. Each mode uses 12 warmup and 80 measured stereo pairs at 2160 square per eye. Files under build named ridgeXY.rgba encode site (0 Salt Lake, 1 Provo) and mode (0 disabled, 1 cached, 2 forced). The ridge-airXY.rgba series compares low and high aircraft with terrain shadows off and on.

## Light and exposure

Interactive Earth views use automatic exposure. Hold **Ctrl+Shift** and tap **Page Up** or **Page Down** to brighten or darken by one third of a stop, up to three stops either way. **Ctrl+Shift+End** toggles exposure lock. Compensation still works while locked. **Ctrl+Shift+Home** clears compensation, unlocks and meters again. Settings last for the session.

The scene, vehicle camera feeds, clouds and heat distortion use linear floating-point color. The main RGBA16F scene target is reused between eyes. The meter samples a center-weighted 64 by 64 grid from the first eye and discards the bottom 15 percent and top 10 percent of weighted luminance. Daylight metering applies a quarter of the measured deviation from a solar elevation reference, limited to -0.44 to +0.38 stops. Ordinary brightening of the view closes the iris with a 1.65 second time constant. Five samples of the rendered solar disc can add up to 2.15 stops of darkening with a 0.38 second time constant. The glare response fades between 5 and 20 degrees off axis. Recovery uses a 1.8 to 3.1 second time constant depending on the exposure gap. Night exposure is limited to retain dark skies. Both eyes use the same EV. A soft highlight shoulder precedes display encoding. Screen overlays are drawn afterward. Editors and most diagnostics have fixed exposure.

The Earth shader approximates solar attenuation from elevation and altitude independently of surface incidence. The sky and ground contribution uses the existing directional environment nearby. A 16 km cached grid estimates sky visibility from eight terrain horizons per cell. Its effect fades with height above the ground and distance from the grid center. It excludes buildings, vegetation and road cuts. Horizontal samples are 62.5 m apart. The grid refreshes after a 1.2 km move or elevation patch change.

Run `build/Release/Sim2027.exe --cloud-test --iris` for fixed Wasatch dawn and daytime views, exposure lock, dark and bright adaptation, compensation, cloudy cockpit, night runway and a dawn head turn from the panel to open sky, direct sun and back. The test reads EV back for diagnostics and writes 2160-square RGBA frames under `build/iris-*.rgba`. The interactive renderer keeps metering on the GPU.

## Checks

Run `--scene-render` for a 720p SaltLake comparison of shared-only and dedicated vehicle shadows (32 measured frames per path after warmup), daytime and night apron images and multi-vehicle checks. Run `--vehicle-test` for open and closed aircraft views and simulated headset poses. Dumps under build are 1280 by 720 RGBA8. GPU timestamps cover individual draws of the scene and exclude presentation and headset runtime costs.

## Planetary surface detail

The launcher saves Surface detail independently of density as `SURFACE1` after imagery settings. Older settings start at Standard. World Editor reads this setting at startup. Use `--surface-detail 0` for legacy detail, 1 for Light, 2 for Standard and 3 for High. Use Trees and forests for tree density, Brush and rocks for ground scatter and City buildings for urban scenery. Physical boulders and authored objects remain at every level.

Try these commands with the appropriate terrain packs installed.

```powershell
.\build\Release\Sim2027.exe --entry wasatch --density 2 --surface-detail 2
.\build\Release\Sim2027.exe --entry coprim --density 2 --surface-detail 2
.\build\Release\Sim2027.exe --entry jezbed --density 2 --surface-detail 2
.\build\Release\Sim2027.exe --entry jezbed --density 2 --surface-detail 2 --surface-profile scenarios/CrystalGrove.txt
.\build\Release\Sim2027.exe --entry jezbed --density 2 --surface-detail 2 --surface-profile scenarios/SaltFlats.txt
```

The last two examples are fictional treatments of Martian terrain. The Moon and Mars are barren by default. These examples leave gravity, atmosphere, geography, contact, saves and survey data unchanged.

### Population definitions

The renderer reads optional `scenarios/surface-populations.txt` during initialization. An explicit `--surface-profile FILE` selects a different file for one run. Restart to reload. The loader ignores blank lines and comments after `#`. Each remaining line has seven whitespace-separated numbers. Duplicate IDs, extra tokens, malformed values and unsupported combinations raise a line-numbered error. An absent default file and omitted bodies use built-in settings.

| Field in order | Meaning |
| --- | --- |
| Body | Stable numeric ID from `src/world/session.h`. Only existing solid bodies are supported. |
| Material | 0 unchanged, 1 regolith, 2 dusty rock, 3 basalt, 4 ice, 5 crystal, 6 sediment, 7 wood, 8 sulfur, 9 salt, 10 obsidian. Use 0 on Earth. |
| Flora | 0 none, 1 Earth imagery and climate rule, 2 tropical, 3 alien fan. Only Earth accepts 1. Only Earth, Moon and Mars accept 2 or 3. |
| Abundance | Candidate probability multiplier from 0 to 2, default 1. |
| Size | Height multiplier from 0.25 to 2, default 1. |
| East wind | Signed m/s from -100 to 100, default 0. |
| North wind | Signed m/s from -100 to 100, default 0. |

The last four values describe new scatter populations. Earth uses live weather for wind and retains dry scrub, street, water and paving filters. Outer sites use their native scree lattice and the material selector only. Titan liquid sites retain previous exclusions. These definitions cannot add astronomical bodies.

### Placement and interaction

Earth vegetation follows imagery and elevation. Global imagery only approximates cover. Existing latitude limits remain in effect. See [Close vegetation](CloseVegetation.md) for tree and understory distances, lighting and motion. Buildings retain their previous distribution and about 8 km of reach.

Moon and Mars share three visual size bands and up to two optional plant layers. Each uses an 80 x 80 candidate grid. Coordinates are east longitude and north latitude in sixteenths of a 1/16384 degree cell. Longitude stride increases by powers of two at high latitudes. Keys wrap while offsets stay local. A stride cap limits coverage very close to the poles. Elevation is in metres relative to the body sphere. Anchors follow the regional DEM, local survey, additive relief and blended delta where available. Missing optional layers fall back to underlying surveys or the global DEM. The objects are illustrative. The station exclusion extends 350 m east and west and 290 m north and south. [Boulder fields](Boulder-Fields.md) covers the separate physical distribution.

The existing lunar and Martian 5 cm wheel tread page also records alternating 64 cm walking strides and radial scouring from powered landing wash. Marks affect shading only. They share the bounded 16,384-mark session history and reset on a chart change. Particle detail must be enabled. There is no disk persistence or terrain deformation.

### GPU resources

The GPU has 15 lists of 320 x 320 entries at 24 bytes each, about 35.2 MiB total, up from 25.8 MiB. The existing atlases add about 5.3 MiB. All three density controls off at startup skip allocation. Eyes share placement and shadow work. Normal frames avoid CPU instance readback. The controller uses smoothed GPU load once per stereo pair or desktop frame. Above 83% it contracts near range by 32 percentage points per second to a minimum 58%. Below 65% it restores 10 points per second. In between it holds the current range. See [GPU budget measurements](Surface-GPU-Budget.md) for paired tests. After `--surface-budget --supersample`, run `python tools/diagnostics/surface_report.py` with Pillow installed to write an offline comparison slider to `build/surface-report.html`.

Run `--clutter-test` for offscreen comparisons with fixed cameras. The diagnostic cycles through Off, Light, Standard and Dense for 32 warmup frames and 64 measured frames per view. It reports median GPU milliseconds and CPU command recording microseconds by level. Counts exclude shadow copies and are taken before depth rejection. The last view includes the F-15D when its local assets are available. Timing excludes simulation, presentation and headset runtime costs. Dense images in build are 2560 x 1440 RGBA8.

### Forest transitions

The far grid selects a stable subset of the near trees. It uses the same positions, dimensions and species on either side of the 450 m handoff. The other trees fade into the underlying imagery. Tree positions use integer quarter-cell differences before applying fractional offsets and small-angle projection. Long-range foliage shading uses the sampled ground color and local DEM slope. A foliage depth pass selects the nearest covered texel in each band before color blending. This avoids dependence on the order of parallel GPU writes.

The six legacy F through K keyed evergreens are packed into scenarios/evergreens.rgba. The runtime uses this mipmapped atlas without accessing the legacy installation. To rebuild it from the original PNGs, build the optional CookEvergreens target and run its executable with the Evergreen source folder and scenarios/evergreens.rgba as arguments. Filtering uses alpha-weighted linear colors.

Run `--canopy-test` to record 48 frames of an eastbound pass starting at 40.82924, -111.75660, 2402 m above sea level. The test first checks eight identical fixed-camera renders and verifies tree displacement over twelve 12 cm eastward steps, then advances 2.8 m per frame for the flight. The files build/canopy-0.rgba through build/canopy-47.rgba contain 1280 by 720 RGBA8 pixels.

## Earth water

Start with **Great Salt Lake**, **Utah Lake** or **Pacific Ocean**. Entry IDs are `saltwater`, `utahlake` and `pacific`. Choose sea conditions in **Weather & Environment > Wind & Water**. Set water detail and whitecaps in **Graphics & Scenery**.

| Option | 0 | 1 (default) | 2 | 3 | 4 |
|---|---|---|---|---|---|
| `--sea-state` | Calm | Moderate | Choppy | Rough | Storm |
| `--water-detail` | Low | Balanced | High | | |
| `--whitecaps` | Off | On | | | |

Whitecaps appear from Choppy upward as the swell and smaller waves steepen. Disabling them preserves wave height, reflections and buoyancy. Rough and Storm increase the physical swell amplitudes to 3.6 and 5 times Moderate respectively. These are artistic presets without a calibrated wind speed. For aerial views, four broad wave fields vary the pattern of the smaller waves. Sun reflections and distant foam blend across these scales with distance.

Five Earth-anchored long waves displace the surface and drive buoyancy. The shorter waves use one to three scales of a time-varying, mip-filtered gravity-wave spectrum generated offline. Changing detail affects those shading layers only. The surface reflects the procedural sky and sun, with angle-dependent Fresnel response, shadowing and crest foam. Reflections exclude scenery and vehicles. There is no ship wake, surf simulation or moving flight deck yet. Underwater cockpit visibility uses a depth tint.

The reflected solar disc and wave glitter share a sunlight estimate from each point on the water. Low samples the middle of the main cloud deck. Balanced and High reuse the three projected terrain shadow samples. Near the reflection of a low sun, these modes take six additional samples in broken clouds to catch banks between the original samples. The extra work fades out by about 10° solar elevation. Distant reflections use a smoother estimate to reduce banding at the horizon. Clouds also dim the concentrated glow near the reflected sun while leaving the wider sunset colors intact. Secondary weather layers are omitted from the sunlight estimate.

[Lake coverage and live water controls](../user/Water.md) describes the HydroLAKES atlas, regional Utah shoreline detail, wind exposure, body IDs, scenario XML, rebuilding data and running water tests. Start on Deer Creek Reservoir with `Run-Sim2027.cmd --scenario DeerCreek.xml`. Ctrl+F7 cycles the water preset under the camera. Ctrl+F8 applies WaterLive.xml.

## Planetary imagery and city lights

The sky uses the same equirectangular imagery as the terrain. The smaller mip levels of Blue Marble, LROC and Viking remain resident for distant bodies. The renderer uses Astronomy Engine positions and rotating body axes. The observer position, Sun and visible globe coordinates share a J2000 frame. The distant approximation is spherical and uses a simplified atmosphere. Earth supports a [moving volumetric cloud layer](#clouds). Install the [orbital imagery pack](../user/PlanetarySites.md#orbital-imagery) for lunar and Martian detail.

Earth night emission uses [NASA Earth Observatory Black Marble 2016 grayscale](https://science.nasa.gov/earth/earth-observatory/earth-at-night/maps/), 3 km resolution. Credit goes to NASA Earth Observatory and the Black Marble team. Run `python tools/scenery/night_lights.py` with Pillow to regenerate data/night.r8. The image processing curve suppresses JPEG background artifacts. Mip levels filter the glow as the camera pulls away.

At lower altitudes light clusters follow [2024 US Census TIGER/Line road centerlines](https://www2.census.gov/geo/tiger/TIGER2024/ROADS/) in parts of the Wasatch Front and Hawaii. Coverage includes the Salt Lake, Davis, Utah and Weber County corridor and insets on Oahu, Maui, Kauai and Hawaii Island. Run `python tools/scenery/night_roads.py` with Pillow and pyshp 2.3.1 to rebuild data/night-roads.r8. Both scripts cache downloaded data in build/. Run `python tools/packaging/manifest.py --create` after regenerating the local texture pack.

The lighting is a visual estimate, including the spacing, intensity and color of streetlights. Outside these road insets, synthetic clusters follow the night map. Water and airport masks suppress lights. As the camera gets close, surface emission fades to leave local fixtures and modeled buildings visible. The city layer does not add dynamic light sources or navigable road geometry. Installations without the cooked maps can still run, with missing layers disabled.

## Stars

The simulator loads catalog/hyg.bin once. It contains 119,625 magnitude-sorted records derived from [David Nash's HYG v4.1](https://github.com/astronexus/HYG-Database/tree/main/hyg/CURRENT). The transformed catalog is [CC BY-SA 4.0](../../catalog/NOTICE.md). Rebuild with `python tools/scenery/stars.py` using the Python standard library. The script checks the source checksum and writes two float4 values per star. The Sun is rendered separately.

Stars use J2000 positions with linear proper motion and the same rotating observer frame as the planets. Color is an approximate display mapping of B-V. For the 1,891 entries without that measurement, the converter estimates color from spectral class when available and otherwise uses a neutral fallback. Brightness compresses the magnitude scale for SDR. The shader models twilight dimming, extra extinction toward the horizon and occultation by the Sun and textured worlds. It omits stellar variability, atmospheric refraction and parallax.

The renderer smooths measured GPU time over 0.6 seconds. Below 50 percent of the target frame interval the limit increases by 0.72 magnitudes per second. Above 68 percent it decreases by 2.2 magnitudes per second. The gap prevents oscillation. The desktop budget uses 120 FPS and OpenXR uses the runtime display period with both eyes measured together. The normal unzoomed range is magnitude 6.6 to 10.8, with the final 1.2 magnitudes faded smoothly. Optical zoom raises the cutoff. The catalog is drawn in one instanced batch per view. The day sky at low altitude skips that batch.

Run `build\Release\Sim2027.exe --star-test` for 1440 x 900 GPU timings and captures. The test centers Sirius, checks the colors of Rigel and Betelgeuse, measures Mintaka at five points along its fade and tests budget increases, decreases and stability.

## Particle effects

Select **Graphics & Scenery > Particles** or pass `--effects 0..3`. The setting applies to simulation scenes on desktop and in VR. The editor and auxiliary vehicle cameras omit the particle pass.

| Level | Live particle and draw limits | Rendering |
| --- | ---: | --- |
| 0 Off | 0 | No particle simulation or effect lights |
| 1 Low | 512 | Reduced emission, simplified plumes and one local effect light |
| 2 Balanced (default) | 1,536 | Layered exhaust and up to four local effect lights |
| 3 High | 4,096 | Full emission and desktop heat refraction near active nozzles |

Each eye uses one instanced quad draw for the visible effects batch. A CPU pool advances once per scene update, including when the camera switches vehicles. Effects share the scene light buffer and use directional ambient light, sun shadows, local lights, altitude and atmospheric extinction. A reverse-depth comparison softens intersections with opaque objects. The GPU pass precedes transparent glass. High detail copies the desktop scene color for refraction when a nearby heat emitter is ahead of the camera. OpenXR swapchains only request color attachment access, so VR omits the refraction copy. The ordinary glow and flames remain visible.

### Trying the effects

Launch `Run-Sim2027.cmd --scenario Effects.xml` to see a parked Bavaria with a simulated engine-bay hit. The impact burst is brief. Flames spread locally if there is fuel and die back after 40 seconds. Smoke dissipates after the fire goes out. Restart to repeat. Use an external view and full throttle with either the F-14B or F-15D to see the afterburner, or use Explorer for rocket exhaust. Braking or skidding on pavement emits smoke. Moving over dirt or grass raises dust. Water entry produces spray.

### Integration

The `damage` child of a scenario vehicle accepts forward, port and up coordinates in metres, positive severity and an optional `fire="true"`. This requests visual damage only. Wheels and body-floor contacts also report hard impacts to the scene. Ignition requires a suitable local atmosphere, and immersion suppresses fire. Effects do not change vehicle integrity, fuel consumption or handling.

Native jet visuals use the authored nozzle Position, Diameter in feet and thrust axis. Optional `VisualOffsetM` moves the visual origin downstream in metres without changing the point where thrust acts. The F-15D uses 1.31 m. The old mesh plume flags remain separate. Procedural jets and rockets use their Nozzle part.

For later integration call `scene.effects.damage(unitIndex, session, localPoint, severity, ignite)` for structural damage. For independent impacts and missile trails call `scene.effects.hit(at, velocity, strength, hot)` or `scene.effects.missile(at, velocity, exhaustDirection, diameter, power, dt)` after updating the scene and before drawing it. The Camera argument supplies geodetic position. Vectors use east, north and up, with metres, seconds and normalized power. Submit sustained exhaust once per update. Projectile motion and damage decisions belong to the calling system.

Run `build\Release\Sim2027.exe --effects-test` for the offscreen checks, including captures in `build/fx-*.rgba`. Timing pairs compare median GPU milliseconds without and with particles and their lights in the same view.

## Clouds

Open **Weather & Environment** in the launcher for [planetary weather and overrides](../user/Weather.md). Choose **Cloud quality** in **Graphics & Scenery**. Select cloud presets in **Weather & Environment**. Existing profiles start on Balanced and Partly cloudy. Off disables both the volume and its shadows. Cloud settings leave vehicle meshes, normal maps, texture resolution and vehicle shadow resolution alone.

| Quality | Command | Resolution per axis | Base plane spacing | Extras |
|---|---|---|---|---|
| Off | `--clouds 0` | — | 0 | Clear sky |
| Low | `--clouds 1` | 1/5 | 96 m | One sunlight probe |
| Balanced | `--clouds 2` | 1/3 | 56 m | Projected shadows, approximate reflections, up to two sunlight probes |
| High | `--clouds 3` | 1/2 | 36 m | Finer edge detail and up to three sunlight probes |

These fractions define the reference resolution for a per-view cloud sampling budget of 400,000 on Low, 850,000 on Balanced and 1,250,000 on High. The renderer uses that budget and the frustum solid angle to set angular spacing. It allocates a larger six-face texture and rejects directions outside the eye before marching. Actual visible sample count varies with camera orientation. Final depth composition and vehicle shading stay at the full target size.

Start with Balanced for VR. For high render scales, first try Low to keep vehicle detail. Choose Off for a clear reference. Dense overcast can render faster than a patchy sky because the ray stops once light transmission falls below 0.8%.

### Choosing weather

The Clouds tab offers Partly cloudy, Few clouds, Broken, Overcast, Low ceiling, Clear and Custom. A scenario may specify one `cloudLayer` directly under `scenario`. The World Editor preserves this XML when editing vehicles. Edit the weather attributes in XML and preview them in the simulator.

```xml
<cloudLayer base="3000" top="5000" coverage="0.45" density="1" east="8" north="2"/>
```

Base and top are metres above mean sea level. Base accepts 0–16000 m. Top must be at least 100 m above base and at most 20000 m. Coverage is a procedural control from 0 to 1, with 0 disabling clouds inside the selected scope. The actual fraction of visible sky covered varies with position. Density scales optical extinction from 0.05 to 5. East and north are signed drift speeds in m/s, each from −150 to 150. This is visual wind only. Terrain can rise through a low deck.

The command line accepts the same six numbers in the same order and overrides scenario weather. Quality always remains under the user's control. From the simulator directory in PowerShell, try the three-aircraft ramp at local midday or a lower deck over the runway.

```powershell
.\build\Release\Sim2027.exe --scenario CloudFlight.xml --time 12:00 --clouds 2
.\build\Release\Sim2027.exe --entry runway --clouds 1 --cloud-layer 1750 2600 0.95 1.3 6 2
```

### Rendering and limitations

The two eyes march independent rays through the same Earth-fixed noise field. The layer follows a spherical Earth. Reduced-resolution radiance and opacity are reconstructed at eye resolution using reverse depth before transparent glass. The depth correction estimates the fraction of the cloud segment in front of a surface. It can be inaccurate at mountain intersections and around distant transparent surfaces. Long grazing views may show sampling artifacts. There is no temporal history. Reflections sample a representative cloud height and auxiliary vehicle cameras omit the full cloud pass. Shadows use a projected density approximation. The regional-to-orbital transition is procedural and does not reproduce actual weather. Other worlds stay clear. The secondary layers use simplified shells. There is no precipitation or weather-driven turbulence.

### Headset-free checks

Run `--cloud-test` at 2160 × 2160 per eye or `--cloud-test --supersample` at 3200 × 3200. Both run the same seven views at all four settings. The first three update three nearby aircraft and render a walking view, an F-15D cockpit with a local deck and the same cockpit in Natural mode. The other views isolate cloud cost inside, above and below the layer. The eyes use asymmetric frusta, a 64 mm separation, simulated head rotation and shared stereo shadows. The standard run also checks zero coverage against Off and compares calm and moving clouds at identical simulation times. It saves raw RGBA8 captures in `build/cloud-*.rgba`.

The CSV files `build/cloud-times.csv` and `build/cloud-times-3200.csv` log 40 warm-up pairs with negative indices and 240 measured pairs per case. Add the left and right GPU timestamps for a pair. Wall time includes CPU recording, GPU waits and scene updates for the aircraft cases. It excludes headset tracking, runtime submission, compositor work, display pacing and ongoing terrain streaming. Compare the tails with the intended frame interval and leave room for those costs. The original `--stereo` remains a clear-sky reference.

### Slow camera pans

The cloud march uses an equiangular cube aligned with local east, up and north. Rotation changes the part of the grid that is visible, leaving its sample directions fixed. Adjacent faces include matching edge directions. Each eye reconstructs its own rays with bilinear filtering. There is no frame history or cross-eye reuse of cloud color. Changing the field of view can change the sample spacing. If a narrow zoom would require more than 1536 intervals per face, the renderer falls back to the bounded screen grid and some shimmer may return.

Run `Sim2027.exe --cloud-pan` from the simulator directory, followed by `python tools/diagnostics/cloud_pan.py` with NumPy installed. This freezes drift and time, varies yaw and pitch together over 17 frames, and pans through the 45-degree face boundary. The analyzer reprojects fixed sky directions into each frame and measures temporal variation in the red channel. It excludes terrain. Three raw captures in `build/pan1.rgba` through `build/pan3.rgba` use about 252 MiB total.

### Shallow-angle flight

Sample planes are anchored to the wind-advected Earth coordinates of the density field. The ray uses the axis with the largest absolute direction component. The listed spacing applies to a 2000 m deck and scales with thickness, bounded between 0.125 and 1.5 times the reference spacing. As distance increases, odd planes transfer their optical weight to even planes before the spacing doubles. The closest plane contributes only its visible fraction when crossing the eye. The march stops on exit, near opacity or after 864 iterations. At orbital altitude, the interval through vacuum is excluded when selecting spacing.

The density has no time-dependent shape evolution. Perspective, illumination, filtering, view-dependent probe spacing and the transition to global coverage at altitude can still affect the silhouette.

Run `Sim2027.exe --cloud-flight` then `python tools/diagnostics/cloud_flight.py` with NumPy. The test holds time and wind fixed, starts 1200 m above the cloud tops and flies north at 240 m/s. The second pass climbs at 30 m/s. Each quality saves 64 frames in `build/flight1.rgba` through `build/flight3.rgba` (675 MiB total). The analyzer measures a horizon strip. Genuine cloud parallax, underlying terrain and pixel quantization also contribute to changes in this strip. Compare identical flight paths and check the stationary pan separately.

### Banked approach and entry

Run `Sim2027.exe --cloud-shape` for a 16-second banked view advancing 60 m per sample. The output is `build/cloud-shape.rgba` with 65 frames. Use `--cloud-entry` for a separate eight-second descent through the top of a dense deck, recorded in `build/cloud-entry.rgba` with 241 frames. Both captures are 1050 × 780 RGBA8 on Balanced. They use fixed time and no cloud wind. Together they take about 956 MiB.

To distinguish parallax from sampling drift, compare approach frames with a dense reference render made along the identical path. Use red-channel differences on the strip −70 < y − 390 − (x − 525) tan(0.35) < 120 in pixels. Subtract the reference from each frame, then compute the standard deviation of changes in the residual 16 frames apart. The development reference used 20 m steps to 48 km and 120 m beyond. It is not needed for normal rendering.

## Daytime street coverage

The visual street layer uses the same cached OpenStreetMap ways as streetlights.py. Run `python tools/scenery/street_pages.py` from the project root after cooking the Utah and Hawaii road extracts. The optional destination argument stages all six regional folders under a different root. Refresh the data manifest after recooking. Each street-pages.bin is a separate visual asset. The renderer replaces it on region changes and rejects files above 16 MiB. Older packs without the file still use the detailed road renderer.

The street shader reads 64 m cells through a sparse directory of 512 m blocks. Nearby streets have asphalt texture and class-dependent lane paint, curb and sidewalk shading. Width and direction come from mapped segments, with inferred widths where lane counts are missing. At distance, pavement edges are filtered against the pixel footprint. Residential roads fade by 8.5 km, arterials by 10.5 km and trunk roads and motorways by 12.5 km. Visibility is reduced through twilight as the separate streetlight and regional emission passes take over.

The layer skips airport sites and raised or underground road layers. Existing graded roads and runway paint retain priority. Unpaved and service ways are excluded from the supplemental coverage. Generated building footprints and vegetation check the visual street pages for clearance. Surveyed building footprints are left intact. Curbs and sidewalks are material effects. The extra streets do not supply driving surfaces, lane navigation, barriers, collision or new traffic routes.
