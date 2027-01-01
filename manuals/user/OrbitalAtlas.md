# Orbital atlas

Run scripts/launch/Run-Solar-System.cmd or build\Release\Sim2027.exe --orbit Europa
from the simulator folder. Append --vr for OpenXR. Use Page Up / Page Down
to change targets, arrows to rotate, W/S for distance and Q/E for light angle.
Jupiter and Saturn each render as a connected system. Starting at Jupiter
and pressing Page Down visits Io, Europa, Ganymede and Callisto in turn.
From Saturn the route is Mimas, Enceladus, Tethys, Dione and Rhea.
Use Page Up to reverse the route. Transfers inside a system take ten seconds.
The guided camera follows a curved path. It is not a vehicle trajectory.
Cross-system selections switch scenes. There are no landings or flight dynamics.

Use A/D to pan the system view, +/- to scrub six hours per second and R to
restore the running clock, normal lighting and default pan. The window title
reports UTC and marks manual lighting overrides. --date YYYY-MM-DD and
--time HH:MM use normal simulator startup settings. For a direct start try
build\Release\Sim2027.exe --orbit Europa --vr
or scripts/launch/Run-Jupiter-System.cmd and Run-Saturn-System.cmd.

Planet orientation and the four Galilean moons use Astronomy Engine.
Saturnian positions use JPL Horizons SAT441L geometric ICRF states relative
to Saturn (699), 2025-01-01 through 2031-01-01 TDB, hourly km and km/s.
See https://ssd.jpl.nasa.gov/horizons/ and data/orbit/601.txt through 605.txt.
Four-node Hermite interpolation uses TT as an approximation of TDB.
Outside the table the camera uses estimated motion from the nearest endpoint
and JPL mean periods (https://ssd.jpl.nasa.gov/sats/elem/). Moon faces
use approximate synchronous rotation. Illumination uses simplified eclipses,
ring opacity and reflected sunlight. Maps may contain baked lighting.
A system texture supplies distant companions and the focus uses the original
atlas texture. Synchronous map uploads can briefly pause a destination switch.
Run tools/planetary/orbit_companions.py after orbit_maps.py. tools/planetary/orbit_ephemeris.py fetches
missing tables using requests and numpy. No network is required at runtime.

## Map credits

Mercury, Venus (clouds), Jupiter, Saturn and ring opacity, Uranus and Neptune
are adapted from Solar System Scope, https://www.solarsystemscope.com/textures/
under CC BY 4.0 https://creativecommons.org/licenses/by/4.0/ .
These are visual composites and include artistic interpretation.

Io uses the USGS Galileo SSI / Voyager merged color map. Europa, Ganymede
and Callisto use USGS Voyager / Galileo SSI grayscale mosaics.
Mimas, Enceladus, Tethys, Dione and Rhea use NASA/JPL-Caltech/Space Science
Institute/Lunar and Planetary Institute Cassini color mosaics (PIA18437,
PIA18435, PIA18439, PIA18434 and PIA18438 respectively).
Coverage, source lighting and effective resolution vary across each mosaic.

Exact source URLs are stored beside the originals in data/orbit.
Run python tools/planetary/orbit_maps.py with Pillow to rebuild GPU textures. Changes include
resampling to at most 8192 pixels across, mip filtering, radial ring sampling,
display exposure adjustments and simulated lighting. The offline renderer
test is build\Release\Sim2027.exe --orbit-test .

## Local ice exploration

scripts/launch/Run-Europa-Surface.cmd and scripts/launch/Run-Enceladus-Surface.cmd launch the two sites.
Append --vr for OpenXR. Alternatively run build\Release\Sim2027.exe --surface Europa
or --surface Enceladus. These are separate exploration cameras within the
Jupiter and Saturn systems. They do not add landings, vehicles or suits.

WASD moves across the surface. Shift accelerates. Arrows look around.
E raises the camera and Q descends to walking height. Home returns to the
entry point. The first view automatically finds daylight near the chosen
epoch. R restores the running simulator clock, L finds daylight again and
+/- scrubs the local time. UTC is displayed in the window title.

The local frame approximates 68 degrees south on Europa or 75 degrees south
on Enceladus along the parent-facing meridian. The eye follows the triangles
of the procedural one-metre terrain grid. Both sites now stream terrain beyond the original maps. E/Q now covers walking height through orbital viewing distance. These are
fictional local features, including illustrative jet locations and activity.
The parent and satellites use the orbital frame. Rebuild the local maps with
python tools/planetary/ice_fields.py (NumPy, Pillow). --ice-test captures ground and overhead
views plus an offscreen stereo benchmark.

## Titan

### Global relief and editor navigation

The three original WorldEditor sites are Titan - Huygens channel, Titan - Equatorial dunes and Titan - Northern shore. Use Layers > Entries + detail areas to see names and the bright outline of each 2.2 km full-detail core. The reconstruction feathers into the surrounding landscape between 1.1 and 1.8 km from the centre on each axis. The orbital view uses a reference sphere with shaded relief. It does not resolve individual metre-scale channels. For terrain inspection, use a surface entry with fog and cloud preview disabled.

The shared terrain grid uses the [Corlies et al. Cassini interpolated topography](https://data.astro.cornell.edu/titan_topo_corlies/) at four samples per degree, approximately 11.2 km spacing at the equator. The data include interpolation across gaps. The [Miller et al. channel network](https://data.astro.cornell.edu/titan_channels_miller/) constrains the drainage corridors. Channel depths and widths, smaller tributaries, ridge fields, dunes and material colours are simulated. The terrain reference adds 360 m to the input grid and applies smooth local adjustments near legacy entries. The original northern shore and the Vid reconstruction each use a local zero for liquid. Negative elevations elsewhere can be dry. The other two entries use dry terrain. The elevation grid and surface atlas use east-positive longitudes.

To regenerate after building Titan.orb, download [topography](https://data.astro.cornell.edu/titan_topo_corlies/titan_topo_corlies.zip) to build/titan-corlies.zip and [channels](https://data.astro.cornell.edu/titan_channels_miller/titan_channels_miller.zip) to build/titan-channels.zip. Run `python tools/planetary/titan_relief.py` with NumPy and Pillow from the project root. Package both data/orbit/Titan.global and data/orbit/TitanSurface.orb alongside Titan.orb. The generated atlas stores relief in alpha and keeps the original infrared source separate. Run `Sim2027.exe --titan-test` for clear-air views and stereo timings, `Sim2027.exe --outer-test` for contact and `WorldEditor.exe --smoke` for navigation.

### Simulation controls

scripts/launch/Run-Titan-Orbit.cmd opens Titan in the Saturn system. I switches between
haze and a balanced infrared map. scripts/launch/Run-Titan-Surface.cmd opens the Huygens
region. Append --vr for OpenXR. Both scripts accept the usual date options.
Use 1 (dry landing channel), 2 (linear dunes), 3 (northern shore), 4 (Vid Flumina rim), 5 (Ligeia Mare inlet), 6 (Vid tributary junction), 7 (Vid canyon mouth) or 8 (Ligeia headland).
Home returns to walking at the current site. Arrows look around. WASD walks.
L selects daylight, R restores the simulation clock, +/- changes time.

F selects assisted rotor flight. E/Q climb or descend, WASD commands horizontal
velocity. G starts a powered wing at a minimum of 55 m clearance. W/S changes
thrust, A/D turns, E/Q commands lift. The regional terrain streams as you move. Rotor and wing modes retain a 500 m clearance ceiling. Use foot survey mode for orbital altitude. These are
first-person flight cameras with simplified dynamics, no cockpit or damage.
P begins a 110-second compressed descent to the dry channel. Look up to see
the parachute after deployment. The path illustrates entry from 400 km,
main chute, stabilizer and touchdown. It is not a telemetry replay.

### Vid Flumina to Ligeia Mare

Start with 4 to hover 170 m above the rim (73.503 N, 117.204 E). Fly southwest toward the bend, then follow the dark channel northwest. The lower trunk bends through 73.92125 N, 116.20342 E and reaches the inlet at 74.26044 N, 114.41286 E. Use 5 to hover 95 m above an island at 74.750 N, 112.750 E. Home returns to walking at either site. The simulator and WorldEditor entries are `vidflumina` and `ligeia`. The geographic landmark labels mark IAU feature centres, separate from these viewpoints. The original northern shore is a separate illustrative site in the opposite hemisphere of longitude.

The following shortcuts start in a hover. Home sets you down on the bank. Launch and WorldEditor use the dry coordinates. All three views use the same optional hydrographic grid.

| Key | Entry | Coordinates | View |
|---|---|---|---|
| 6 | `vidfork` | 73.92125 N, 116.113 E | Look east across the tributary junction from 125 m above the rim. |
| 7 | `vidmouth` | 74.26044 N, 114.540 E | Look west-northwest from 235 m above the eastern bank toward the widening inlet. |
| 8 | `ligeiacape` | 75.120 N, 112.510 E | Look southeast from 315 m above a reconstructed headland across open liquid toward the inner island. |

Titan's normal surface view keeps the near mesh and expands the outer rings to about 28 km along the axes. A diffuse aerosol deck and a denser near-surface layer attenuate terrain and reflected light along each sightline. These are illustrative visibility settings. The clear-air editor keeps its full 32.8 km half-width. Use the `titan-horizon` captures from `--titan-test` to compare the same bearing at 80, 500, 1800 and 4500 m.

The [Miller network](https://data.astro.cornell.edu/titan_channels_miller/) supplies the channel traces up to the mouth. [Cassini altimetry](https://www.jpl.nasa.gov/news/cassini-finds-flooded-canyons-on-titan/) informs the scale of the walls. Widths, heights, sediment bands, islands and the southern arm of the sea beyond the mouth are illustrative. Coverage stops within southern Ligeia. The orbital atlas retains its coarser source. Walkers and automated parking retain their shoreline checks. Manually driven rovers follow the reconstructed bed, including in deep liquid. This is a terrain-contact approximation. It does not simulate hydrocarbon buoyancy, drag, flooding or equipment survival.

Run `python tools/planetary/titan_hydro.py` with the channels archive above to cook `data/orbit/TitanHydro.bin`. Restart after replacement. The optional north-up equidistant cylindrical grid uses 128 m pixels, true scale 74.9 N and pixel (1152,1152) at 116 E, 74.9 N. Signed metres measure horizontal distance from the reconstructed bank, negative inside. The terrain generator shapes the bed and banks before streaming, then blends back to global relief across a dry margin. There are no interior no-data cells. Outside coverage or without the file, the ordinary terrain remains. Invalid grid headers or lengths are rejected. The file is memory mapped and uses the existing terrain pages on the GPU.

After `--titan-test`, run `python tests/rendering/titan_sky.py` to check the three original daylight skies. The test also reports stereo GPU timings at 2160 square per eye, local graphics memory usage and budget. With the overlay installed it captures the bend, mouth and inlet and checks liquid contact across page changes.

### Titan image sources

Source: NASA/JPL-Caltech/Space Science Institute, PIA19658, June 2015
https://science.nasa.gov/photojournal/titan-global-map-june-2015/
tools/planetary/titan_fields.py removes the frame, balances overlapping strips and blends
the longitude join and poles. The result is an illustrative rendering map
with reduced local contrast near seams. The original is data/orbit/titan.jpg.
The local terrain, shore, dunes, cobbles and atmospheric appearance are
procedural reconstructions. Rebuild via python tools/planetary/titan_fields.py followed
by python orbit_companions.py. Titan states use Horizons 606 relative to
699, with the same dates and interpolation as the other Saturn satellites.
Run build\Release\Sim2027.exe --titan-test for rendering and flight checks.

## Native launch entries

The standard launcher and WorldEditor list all 16 orbital destinations.
Choose the free camera for Orbit. The command-line ID is orbit followed
by the lower-case name, for example --entry orbitjupiter. Page Up and
Page Down navigate the orbital catalogue. The camera transfer system does
not implement spacecraft landings or interplanetary vehicle transfers.

The sixteen atlas surface entries accept ordinary vehicle sessions. The shortcuts
below use fixed daylight epochs. Append --vr for OpenXR. Replace Rover
in the shortcut name with Kestrel for the six-wheel model. The normal
launcher uses its selected date and time, including night.

- scripts/launch/Run-Rover-Huygens.cmd uses huygens at 2027-01-12 18:44 UTC.
- scripts/launch/Run-Rover-Europa.cmd uses europaice at 2026-12-31 21:40 UTC.
- scripts/launch/Run-Rover-Enceladus.cmd uses enceladusjets at 2026-12-29 17:27 UTC.
- scripts/launch/Run-Rover-Titan-Dunes.cmd uses titandunes at 2027-01-04 11:25 UTC.
- scripts/launch/Run-Rover-Titan-Shore.cmd uses titanshore at 2027-01-09 03:02 UTC.

On Titan, terrain streams beyond the original sites. Rovers can drive through shallows. These are procedural
sites. The vehicle entry coordinates are slightly offset from the standalone
camera starts to keep all wheels on a level footprint. Run tools/planetary/vehicle_starts.py
once after regenerating the local maps with tools/planetary/ice_fields.py and titan_fields.py.
The pressure and density model for Titan is an approximate near-surface
exponential profile. Europa and Enceladus use vacuum. Use --outer-test
to exercise launcher imagery, vehicle sessions and stereo rendering.

## Mercury

Select Mercury and Surface in the launcher. Standard vehicle and on-foot
controls apply to caloris, prokofiev and discoveryrupes. A rolling terrain grid continues beyond each authored site. Earth-date presets for the two vehicle
types are scripts/launch/Run-Rover-Caloris.cmd, scripts/launch/Run-Rover-Prokofiev.cmd and
Run-Rover-Discovery-Rupes.cmd. Substitute Kestrel for Rover as desired.
Append --vr to any shortcut. The modeled Prokofiev hollow starts in shadow even at local noon.

scripts/launch/Run-Mercury-Surface.cmd uses the separate survey camera. Select 1 for
Caloris, 2 for Prokofiev and 3 for Discovery Rupes. WASD moves, arrows
look around and E/Q adjusts height. L finds daylight, R restores the clock.

Regions use USGS MESSENGER MDIS global DEM v2, 64 samples per degree,
https://astrogeology.usgs.gov/search/map/mercury_messenger_global_dem_665m
The central meridian is 180 E, with half-metre values referenced to
2439400 m. Heights are relative to the simulator radius of 2439700 m.
The optional [low-incidence MDIS mosaic](https://astrogeology.usgs.gov/search/map/mercury_messenger_mdis_basemap_loi_global_mosaic_166m)
provides brightness at 256 pixels per degree around Caloris and Discovery
Rupes. The 8192 by 4096 globe uses a reduced version with compressed
contrast and subdued color. The optical images retain some shadows.
The [Goddard Prokofiev survey](https://pgda.gsfc.nasa.gov/products/85)
provides 125 m polar elevations and modeled maximum sunlight. The surveyed
entry receives some light. The smaller landing hollow is a reconstruction.
The light mask cannot establish the presence of ice.

The regional relief includes modeled impact rims, ejecta, ridges and a
scarp. Each 1 m site grid samples the same 32 m regional reconstruction
before adding smaller features. These spacings describe the simulation
grids. Small rendered rock fragments have no separate collisions.
Mercury rotation and heliocentric distance come from Astronomy Engine.

In WorldEditor select a Mercury surface entry. Cycle **View > Mercury
terrain layer** through natural lighting, neutral material, MDIS reflectance,
elevation, normals, coverage, polar shadow and local relief difference.
Green coverage indicates regional imagery and blue indicates polar flux.
In the polar shadow view blue indicates zero modeled direct sunlight and
amber indicates positive flux. Orange in the difference view includes
both surveyed and generated differences from the reduced globe.

For an elevation comparison, set `SIM2027_MERCURY_SURVEY_ONLY=1` before
launch. This removes generated relief and the regional polar refinement
from graphics and contact, retaining the global DEM and surface materials.
`SIM2027_LEGACY_MERCURY=1` selects the earlier globe and sites instead.
See [Mercury terrain and residency](../developer/MercuryTerrain.md) for
rebuild steps, data conventions and travel checks.

## Shared surface and ascent path

scripts/launch/Run-Io-Surface.cmd and scripts/launch/Run-Venus-Surface.cmd start in daylight. E and Q
control height above ground. Shift accelerates, arrows look around and Home
returns to the start. For a vehicle use scripts/launch/Run-Kestrel-Io.cmd, scripts/launch/Run-Rover-Io.cmd,
scripts/launch/Run-Kestrel-Venus.cmd or Run-Rover-Venus.cmd. Append --vr for OpenXR.
These are exploration starts. Real vehicles would need thermal and pressure
protection on Venus. The simulation does not model their survival.

The Pele field is a procedural interpretation of a volcanic landscape on Io.
The Venera 13 plains use Magellan GTDR v02 at 4641 m per pixel. These are
approximate regions, not reconstructions of individual lander photographs.
The Venus source is referenced to 6051000 m. Subtract 800 m before combining
it with elevations above the 6051800 m simulator radius. Unresolved ridges,
slabs, surface materials and the vehicle pad are synthesized. Regenerate
with python tools/planetary/volcanic_fields.py after putting the source file at
data/orbit/Magellan.tif from
https://planetarymaps.usgs.gov/mosaic/Venus_Magellan_Topography_Global_4641m_v02.tif
Venus uses a layered CO2-rich atmosphere, warm diffuse illumination,
distance extinction and an advecting cloud deck. See [Venus](Venus.md)
for the additional survey packs, regional entries and inspection views.

The surfaceSites table in src/world/session.h supplies the projection anchor, signed
height scale, datum, file stem, material and gravity. OrbitAtlas, World,
the entry editor and launcher share that definition. CPU contact uses the
same diagonal as the GPU metre grid. Keep the terrain and controller datum
in agreement. Surface shaders use lighting[224].w for the material and
ridgeBase+2 for siteSphere only in local mode 44. The latter holds radius,
latitude and longitude in radians and local reference height in metres.
Gravity, atmospheric drag and sound propagation also need the matching
dynamics planet. Test both vehicle types when adding a new site.

The local mesh blends by range and altitude into a ray-sphere intersection
in the same tangent frame. Orbital imagery and synthetic intermediate
shading are visual only. The rolling pages below extend ground contact. Interplanetary flight
transfer remains separate.
Titan retains its dedicated descent and flight modes. Earth, the Moon and
Mars retain their streamed terrain and orbital paths. Changes to these
providers should be checked against their own contact and shadow tests.

Europa's derived orbital texture is rotated from the USGS 180 E centre
to a zero-centred longitude convention. Missing polar samples use synthetic
fill derived from a nearby ice band. The original file remains unchanged.
Run python tools/planetary/orbit_maps.py Europa followed by python orbit_companions.py.
Run --ice-test to capture seven altitudes on twelve worlds and verify stereo
ridge reuse. Run --outer-test for launcher, driving and crew transitions.


## Rolling terrain

All twelve solid atlas targets accept surface entries across the globe. Start with an existing vehicle command and continue into the surrounding
terrain, or save a surface location in WorldEditor. Titan still uses its
shoreline, local flight envelope and descent sequence. These changes do not
alter the terrain providers on Earth, Mars or the Moon.

Where supplied, each load retains the selected site's one-metre field. Between 1100 and
1800 m by maximum axis distance it feathers into body-fixed terrain. The
near page samples elevations every 8 m over 4096 m. A second page covers
65.5 km at 64 m spacing for regional relief. Neither spacing describes
the resolution of the source observations. CPU tire and walker queries
use the same one-metre triangle diagonal as the rendered near grid.
The sky and orbital shell do not participate in ground collision.

Moving approximately 490 m from the page centre starts a background build.
The render thread installs both maps together before the stereo pair and
invalidates cached ridge shadows. Camera jumps and moves over 850 m from
the page centre can wait for data. The existing GPU upload helper is
synchronous. Loading a site selects one authored overlay for the session.
Entering a different authored Mercury site requires choosing its entry
to see that site's handcrafted detail.

Data preparation
- Mercury reads data/orbit/MercuryDEM.tif, USGS MESSENGER v2. The inner
  0.125 degree polar caps converge smoothly to their terminal row mean.
- Venus reads data/orbit/Venus.global. Build with python tools/terrain/global_fields.py
  from Magellan.tif. A wrapped multiresolution interpolation fills missing
  values including the poles. All measured signed metres remain intact.
- Io, Europa and Enceladus use synthetic elevations in a body-fixed
  coordinate system. All five add deterministic detail at smaller scales.

Run build/Release/Sim2027.exe --outer-test from the simulator root. The
Kestrel crossing probes position the vehicle just inside the old boundary
and separately on a remote patch. The depth tests sample a sequence of
positions extending beyond 10 km, plus longitude wrap, high latitude and
return to the original site. They are not continuous endurance drives.


## Terrain stability and altitude coverage

Earth and atlas surface views use the same odd-cell ring collapse function
in world.hlsl. On Mercury, Europa, Enceladus and Io, eight 512-cell rings
step from 1 m to 128 m spacing. The outermost square spans 65.5 km.
Range blending into the orbital shell begins at 16.5 km horizontal range
and reaches the shell at 30.6 km. The altitude transition spans 6.8 to
26 km. Venus uses the same extended grid. Titan keeps a shorter grid under its haze.

The two rolling height pages are 512 squared at 8 m and 1024 squared at
64 m. Do not stretch blocks with the eye position. Use stable grid addresses
and the observer's actual longitude and latitude for orbital registration.
Mercury regional crater relief is included in the shared near float grid
for CPU and GPU contact. The outer rings use the regional map directly.
Europa uses synthetic paired ice ridges and Enceladus uses wider faults.
Those features are illustrative. Local stone meshes on Mercury, Titan and the six new moons
write depth and are visual details without separate vehicle collisions.

The --outer-test pan captures use 61.6333717780898 S, 11.760196124594 W
at 9806.5896768661 ft with heading -169.649292081045 degrees and pitch
-26.0695796784524 degrees on Europa and Enceladus. The five samples are
the start, east offsets of 2, 505 and 910 metres, and the return. Mercury
uses the Caloris entry with the same altitude and angles. The --titan-test
low-cobbles image uses 28 cm camera clearance. Terrain depth comparisons
exclude cosmetic stones. Check the low view separately for silhouettes.


## Landing and synthetic surface support

Use End in a free camera to start or stop a guided descent. Starting from
the orbital catalogue selects the body's default surface location and
daylight. Starting within surface exploration descends at the current
location. E and Q let you take over in the surface viewer. On Titan use
Home to return to foot survey mode. P still selects the separate Huygens
parachute sequence. Ctrl+Shift+End retains its exposure function.

Normal Earth, Moon and Mars free cameras use the same descent curve. The
camera stops at the configured eye clearance. Ordinary vehicle sessions
retain their own force and ground-contact integration. Guided camera
descent does not transfer a vehicle from orbit. The four giant planets
only have orbital views.

New entry IDs and surface shortcuts
- Ganymede grooves, scripts/launch/Run-Ganymede-Surface.cmd
- Callisto basins, scripts/launch/Run-Callisto-Surface.cmd
- Mimas mimasice, scripts/launch/Run-Mimas-Surface.cmd
- Tethys tethysice, scripts/launch/Run-Tethys-Surface.cmd
- Dione dioneice, scripts/launch/Run-Dione-Surface.cmd
- Rhea rheaice, scripts/launch/Run-Rhea-Surface.cmd

For a vehicle, choose Surface and the entry in the launcher or run
Run-Sim2027.cmd --entry grooves --vehicle Kestrel
The six new moons use the existing orbital mosaics for colour. Elevations
are synthetic and include a prepared starting area. Gravity derives from
JPL satellite GM values and the simulator radii. Reference
https://ssd.jpl.nasa.gov/sats/phys_par/sep.html

The loaded 8 m elevation page supplies both graphics and physics for a
site without a one-metre field. The mesh samples that page on the same
triangle diagonal used by walker, tire and hull queries. Material masks
and decorative stones do not supply elevations. Missing optional regional
crater files fall back to the global grid. Mercury and Venus still need
their base elevation datasets. An invalid or truncated file remains an
error to avoid silently substituting bad data.

Run --ice-test for descent and altitude renders. Run --outer-test for
vehicle, exit, suspension touchdown, streaming and rendered depth checks.
