# Mercury terrain and residency

## Rebuilding the optional pack

Run from the simulator root with Python, NumPy, and Pillow. Retain the
stock Mercury maps and sites. Install the uncompressed little-endian
[USGS elevation v2](https://planetarymaps.usgs.gov/mosaic/Mercury_Messenger_USGS_DEM_Global_665m_v2.tif)
as `data/orbit/MercuryDEM.tif` first. Both the global cook and runtime
expect that file's exact contiguous row layout.

```powershell
python tools/planetary/mercury_fields.py --fetch
python tools/planetary/mercury_imagery.py --fetch
python tests/world/mercury_terrain.py
```

The first command obtains the [Goddard Prokofiev archive](https://pgda.gsfc.nasa.gov/products/85)
and generates three sets of MercurySurveyN.datum, .far, .height and .ice.
The second fetches the [USGS optical mosaic](https://astrogeology.usgs.gov/search/map/mercury_messenger_mdis_basemap_loi_global_mosaic_166m)
by ETag and byte range, then builds MercuryMDIS.orb and Mercury.regions.
Omit both fetch switches to rebuild from build/mercury-input. The roughly
4 GiB source cache stays out of the runtime installation. Distribute the
14 generated files together in data/orbit, about 347 MiB in addition to
the existing installation. Choose Mercury surveys in RC7 Setup to install these files with Surfaces and Orbital Atlas.

## What sets the height

1. The required equirectangular, north-first global DEM starts at 0 E.
   Convert signed half metres to metres above 2,439,700 m with 0.5 DN - 300.
   Wrap longitude. The terminal 0.125 degrees of latitude converge to a
   single value at each pole. Invalid base layouts are errors.
2. Prokofiev uses the north polar stereographic survey at 125 m spacing.
   Use a 2,440 km sphere, meridian 0 E, upper left corner (95000, -10000) m.
   Convert kilometres to metres and add 300 m. Feather over 45 pixels.
   Invalid or uncovered samples revert to the global base.
3. A signed site datum in metres anchors both grids. Great-circle east
   and north offsets index a 2048 square regional field at 32 m spacing
   and a 4096 square local field at 1 m. Decode signed samples with
   8192/32767 and 1024/32767 metres respectively. The inner grid adds
   deterministic detail and a prepared landing spot to the same features.
   Blend radially from 1100 to 1800 m, then fade the regional field into
   the rolling global grid between 24.5 and 31.5 km in maximum-axis distance.
   The mesh and contact use the same triangle split. Physical terrain
   remains independent of optical brightness, masks and decorative stones.
4. The optional globe replaces the previous t24 map. Its -180 E origin is
   half a turn from the elevation file. RGB is a compressed reconstruction
   from low-incidence intensity. Alpha stores approximate height in 64 m
   steps for distant shading only. REG1 optical layers cover Caloris and
   Discovery. Zero denotes missing data. The Prokofiev layer codes zero
   for missing, one for zero modeled solar flux, and larger values for
   positive flux. Small-scale impacts, scarp details and polar deposits
   are illustrative. The existing polar entry lies in a modeled depression.
5. Without MercuryMDIS.orb the earlier globe and sites remain available.
   Missing Mercury.regions leaves the reduced globe. An incomplete site
   set selects the previous local fields as a unit. Set
   SIM2027_MERCURY_SURVEY_ONLY=1 for global elevation only, or
   SIM2027_LEGACY_MERCURY=1 for the previous path. Restart after changing
   packs or environment variables.

## Caloris lighting check

Run `WorldEditor.exe --caloris-grid` from the repository root, then
`python tests/world/mercury_terrain.py --grid`. The fixed oblique camera
captures natural color, neutral material, elevation and normals. The test
counts sharp changes in the foreground slope away from the silhouette.
Lighting samples span the source grid even when a 32 m regional field
has been resampled onto the 8 m contact page. This does not move vertices.

The same run reproduces the Caloris horizon at 31.084498 N, 163.293039 E,
1238.95 ft above datum. It checks for sky below the sunlit horizon and
records 160 orbit-drag frames followed by 80 pan frames. See
`build/caloris-grid-motion.csv` for stream time, total offscreen time,
GPU time and page changes. These timings exclude desktop presentation.
Mercury reuses matching strips on the same terrain lattice and stages
the two textures together. WorldEditor may use the wider page while
moving above 150 m clearance. Simulator contact and explicit positioning
retain the stricter handoff limit.

## Travel verification

```powershell
ctest --test-dir build -C Release -R "PlanetSurfaceCore|ResidencyPolicy"
.\build\Release\Sim2027.exe --mercury-transfer-test
.\build\Release\Sim2027.exe --orbit-test
.\build\Release\Sim2027.exe --outer-test
.\build\Release\WorldEditor.exe --mercury-review
```

Mercury and Venus use the shared regional terrain library. Earth and
Titan retain their existing renderers and terrain data paths. Ownership
changes happen in SpaceFlight and the GPU atlas bindings, so the route
tests compatibility with both existing implementations. A successful
crossing does not imply that either body has migrated.

The transfer test uses SpaceFlight, renders each leg, checks the camera
and body on arrival and verifies that previous survey and region owners
expire. It rejects retained inner-world residents, changing Mercury
allocation size or a Mercury t23 through t27 total above 256 MiB.
The three regional GPU slots share a maximum of 24 MiB of pixels plus
the directory. The CPU retains the active region file and maps the base
DEM on demand. The rover test exercises contact, page crossings and
offscreen stereo. The editor review writes 1280 by 768 raw RGBA frames,
GPU timings and memory CSVs under build/mercury-review-*. Each timing
group follows eight warmup frames and contains 40 GPU samples.

On the development RTX 4090, prior Mercury visits allocated 258,670,592
or 327,221,248 bytes in t23 through t27 depending on the previous body.
With the pack installed every measured visit allocated 264,962,048 bytes.
This is a snapshot of those textures. DXGI local usage also includes
other textures, geometry, render targets and driver allocations. A world
change still performs synchronous I/O and uploads. Steady-state GPU times
do not include that pause.

### Local measurements

On the installed RTX 4090 build the timed SpaceFlight changes took 598 ms
to Mercury, 575 ms to Titan, 436 ms back to Mercury and 4347 ms to Earth.
These single-route elapsed times include loading and vary with cache state.
The same survey-only trip allocated 206,831,616 atlas bytes on both Mercury
visits. Earth and Titan used 244,776,960 and 185,073,664 atlas bytes
respectively, excluding their other renderer resources.

| Site | Editor at 3.8 km, median GPU ms | Offscreen stereo median / p95 GPU ms per pair |
| --- | --- | --- |
| Caloris Basin | 0.68 to 0.73 | 6.88 / 7.16 |
| Prokofiev | 0.69 | 5.33 / 5.34 |
| Discovery Rupes | 0.68 | 7.91 / 7.93 |

Stereo used 2160 by 2160 per eye, 20 warmup pairs and 40 measured pairs.
These samples exclude headset presentation and tracking. Results vary
with view and clock state. At 185 m the Caloris editor medians ranged
from 0.66 to 2.90 ms across the three visits. The contact checks found
zero page step at Caloris and Prokofiev with maximum streaming errors
of 0.162 and 1.618 mm respectively. Run the route separately from GPU
benchmarks when profiling.
