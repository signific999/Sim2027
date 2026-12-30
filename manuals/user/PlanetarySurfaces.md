# Planetary surfaces

## Trying Venus

Open **Run-WorldEditor.cmd**, choose **Solar system → Venus → Venus - Orbital view** and zoom with the wheel. Home returns to the orbital view. Use **View → Atmosphere** to toggle **Clouds** and **Fog and haze** independently. Turn both off to inspect relief. Map view suppresses both.

**View → Venus terrain layer** advances by one layer per selection. The menu shows the selected layer. Return to Natural for regular lighting and the saved atmosphere settings. Inspection changes the preview only.

| Layer | Interpretation |
|---|---|
| Natural | Procedural volcanic rock, fine rubble and surface stones. Color is inferred. |
| Global elevation | Filled global topography in grayscale. Black corresponds to −3 km and white to +11 km. |
| Stereo correction | Red raises the global field, blue lowers it. Saturates at ±500 m. A dark pixel can mean no correction or no stereo coverage. |
| Normals | Surface direction in local east, up and north components. |
| Coordinate grid | One-degree cells to inspect alignment and wrapping. |
| Local height difference | Local mesh minus corrected survey, including the authored landing-site patch. Red and blue saturate at ±10 m. |
| GTDR coverage | Green indicates original global topography measurements. Orange indicates interpolated cells. Gray indicates an unavailable mask. This does not mark stereo coverage. |
| Terrain pages | Green marks the fine grid, blue the wide grid, amber the fine page boundary and gray the distant surface. |
| Radar | Backscatter contrast. The eastern Ovda crop fades into the global map at the edges and at long range. |
| Combined elevation | Height coloring, including the stereo correction where available. |
| Regional radar coverage | Amber marks the footprint of an unloaded crop. Green marks resident data and fades at edges. Gray indicates global coverage or a radar gap in a loaded crop. |
| Stereo support | Orange marks frequent repeated heights in the stereo source. Green marks fewer repeats. Gray means no score is available. Each score covers about 4.8 km. It is a rendering heuristic, not a measured uncertainty. |

The simulator uses **I** in the Venus atlas to cycle its existing inspection modes. **End** descends at the current Venus atlas coordinates with the survey available. In the desktop simulator a reproducible flight starts with `Run-Sim2027.cmd --entry ovda --venus-day --vehicle F15D --window 1920x1080`.

## Rebuilding and checking data

The simulator reads `data/orbit/Venus.global` and the optional `Venus.stereo`, `Venus.material` and `Venus.coverage` products. Leave existing local landing-site packs and the cloud map installed. Run `python tools/terrain/venus.py --coverage-only` from the repository root to regenerate the optional 4 MiB validity mask from the cached topography GeoTIFF. Full material cooking generates the mask too. The mask records original measurements before global interpolation. Absence of the mask does not affect height.

For comparisons set a variable in the launching process only. `SIM2027_LEGACY_VENUS=1` restores the former generated relief and 8-bit orbital height source. This is a comparison path and does not revert the entire renderer. `SIM2027_VENUS_BASE_ONLY=1` ignores the stereo and material packs for fallback testing without modifying installed files. Restart without these settings to return to normal.

## Reuse boundaries

- `PlanetSurface` provides renderer-independent C++20 chart projection, grid sampling, page planning and filling, and triangle evaluation. The public views borrow memory. The data owner must outlive each query and asynchronous job.
- `PlanetSurfaceVenus` validates and samples sparse 128 × 128 signed residual tiles. Each nonzero directory entry names one payload row in the GPU atlas. The first 2,048 rows hold global cells, followed by the directory and tiles. The height atlas is independent of material resolution.
- `PlanetSurfaceD3D12` binds the active survey and builds linear material mip levels. Slot 23 belongs to the active planet system and slot 25 to the secondary map. The system cache is invalidated before another family is selected. Existing page uploads and fences still handle local grids.
- The world adapter owns rolling page requests and the existing regional overlays. Mercury uses a different longitude origin and polar treatment. Titan applies its own vertical conversion and regional shoreline rules. Neither provider uses the Venus shader. Earth, the Moon and Mars retain their existing terrain paths.

The nominal 8 m and 64 m grids describe sampling density. Original GTDR cells are about 4.64 km apart at the equator. Stereo corrections use 1.2 km spacing. Fine visual features are interpretive. The Venera 13 field is a local reconstruction. It blends out between 1.1 and 1.8 km from its center using the maximum east or north offset.

## Reproducing the eastern Ovda review

Run `build/Release/WorldEditor.exe --venus-review` from the repository root. It saves 1280 × 768 RGBA8 frames under `build/venus-review-*.rgba`. The reported camera is at 15.205917° S, 102.799396° E, 21,072.68 ft, heading 94.436° and pitch −30.412°. Both atmosphere controls are off.

Set `$env:SIM2027_VENUS_RAW='1'` in PowerShell before launching either application to compare the original stereo elevations with the same material. Remove the override with `Remove-Item Env:SIM2027_VENUS_RAW` and restart to use the reconstruction. This affects ground contact too.

* Run `python tools/terrain/venus_reconstruct.py` with NumPy, the original global and stereo products and the cached [Magellan stereo raster](https://pds.nasa.gov/ds-view/pds/viewCollection.jsp?identifier=urn%3Anasa%3Apds%3Amagellan_stereo_topography%3Adata) in `build/venus-input/mosaic_allstereo.img`. The optional `Venus.reconstruction` contains a VSRF0001 header, a replacement stereo tile set and one 32 × 32 byte support map per tile. Repeated samples increase smoothing, which tapers near gaps. Adjustments are capped at 350 m. Rebuild whenever the source products change. Without this file the original stereo grid remains active.
* Run `python tools/terrain/venus_radar.py --fetch` once to cache a 1024 × 768 portion of the [USGS Magellan 75 m left-look mosaic](https://astrogeology.usgs.gov/search/map/venus_magellan_sar_fmap_left_look_global_mosaic_75m). Omit `--fetch` to regenerate `Venus.ovda` offline. This optional regional layer affects brightness only. The smaller rock patterns and colors are inferred. Elevation resolution remains unchanged.
* GPU directory words 16382 and 16383 point to the optional support and regional index rows. Zero means absent.

## Exploring Venus regions

Use Solar system → Venus. New surface visits seek daylight. For a clear inspection, disable clouds and haze and cycle View → Venus terrain layer. Compare Regional radar coverage, Stereo support, Radar and Combined elevation. Coverage and elevation quality are independent. The altitude of the terrain and ground contact come from the active elevation survey, never the strength of the radar return.

| Destination | Entry ID | Survey area | Material interpretation |
|---|---|---|---|
| Maxwell Summit | maxwellsummit | 64.497614° N, 3.409473° E | Reconstructed high point, 11,061 m |
| Maxwell Western Peak | maxwellwest | 64.973145° N, 0.461426° E | Maximum in the global grid, 8,449 m after stereo correction |
| Maxwell Northern Peak | maxwellnorth | 65.9° N, 2.3° E | Historical survey location, 9,929 m in the current reconstruction |
| Maxwell survey ridge | maxwellridge | 65° N, 6° E | Highland fold belts |
| Maxwell trough | maxwelltrough | 64.96° N, 5.66° E | West-facing low pass within the Maxwell crop |
| Cleopatra crater | cleopatra | 65.9° N, 7° E | Impact floor and exposed slopes |
| Cleopatra inner wall | cleopatrawall | 66.09° N, 7° E | East-facing low pass within the Cleopatra crop |
| Mead crater | mead | 12.5° N, 57.4° E | Impact terrain |
| Maat Mons | maat | 0.5° N, 165.4° W | Lava flows |
| Ovda Regio | ovda | 6.1° S, 93.4° E | Fold belts |
| Artemis Chasma survey | artemischasma | 40° S, 135° E | Rift bands |
| Alpha Regio survey | alpharegio | 30° S, 11.8° E | Lava flows |
| Venera 13 plains | venera13 | 7.5° S, 56.5° W | Lava flows |
| Eastern Ovda survey | eastovda | 15.206° S, 102.799° E | Fold belts |

In World Editor, enable **Layers → Entry locations + headings**. The three summit labels are gold, and the other Venus surface labels are pink. Click a label to travel there. The marker points to the ground under the saved camera. When you arrive and that ground point is below the frame, the label reads “Below camera”. Use the Summit, West and North buttons in Layers to reach peaks outside the view. The Explorer lists these locations in **Venus / Surface**.

In World Editor, choose **Entries → Venus - Maxwell peaks** for direct access from any world. The destinations remain available under **Solar system → Venus**. In the simulator launcher select **Venus → Maxwell peaks → Surface** and choose a peak. For direct startup use `Run-Sim2027.cmd --entry maxwellsummit`, substituting `maxwellwest` or `maxwellnorth` as desired.

The three summit entries start 1,200 m above the active surface. The names identify distinct survey candidates. In particular, the global-only Western Peak measures 10,887 m before applying the stereo correction. The original Maxwell Montes bookmark now lies inside the expanded coverage. Use Artemis Chasma survey for the Artemis crop.

Maxwell spans about 359 × 250 km at 65.15° N, from 0.6453° W to 7.4448° E and 63.9681° N to 66.3316° N. The package uses two overlapping strips. Missing left-look radar pixels are filled from the [USGS StereoLook mosaic](https://astrogeology.usgs.gov/search/map/Venus/Magellan/Venus_Magellan_StereoLook_mosaic_global_75m) when available. These are different viewing angles, so brightness changes across acquisition boundaries are possible. Both products affect appearance only. The Mead entry is slightly west of the crop center. The crops cover selected portions of each feature. Radar pixels are spaced at 75 m in the source projection. Physical east-west distances shrink toward the poles.

### Package generation

Run `python tools/terrain/venus_radar.py --fetch` for Eastern Ovda and `python tools/terrain/regions.py --fetch` for the remaining surveys. Both can run offline without `--fetch` once cached. The USGS source is pinned by ETag. The combined file is `data/orbit/Venus.regions`. Without this file, the previous Eastern Ovda package remains usable. Restart after replacing a package.

The shared REG1 reader accepts north-first byte rasters with west and north boundaries and positive spans in degrees. The little-endian file starts with REG1 and a 32-bit record count. Each record contains a 16-byte name, four doubles (west, north, longitude span, latitude span), three unsigned 32-bit values (width, height, material class) and width × height bytes. Zero marks gaps. To add another area using an existing material class, extend the sites list in `tools/terrain/regions.py` and recook. A named entry in the location menu is optional and currently declared separately.

The GPU retains up to three regional rasters. The streaming path requests nearby crops within 150 km and updates the directory after upload. Raster transfers are synchronous. The renderer fades the local layer between 26 and 95 km of viewing distance and near crop edges. The coverage display can show unloaded footprints from orbit. The atlas has a 16,384-word regional directory and a 256-record reader limit. The current package uses ten records for nine regions, including two Maxwell strips. The generic local elevation sampler is also used by Mercury's tangent-plane regional DEMs.

### Maxwell and Cleopatra surface study

Visit **Maxwell trough** and **Cleopatra inner wall** in World Editor. Both start 650 m above local terrain. Disable clouds and fog to compare the rock patterns, then restore the atmosphere to assess their visibility. Select **Radar** for the source signal and **Combined elevation** to isolate topography.

The package assigns class 5 to Maxwell and class 6 to Cleopatra. Recook existing regional installations with `python tools/terrain/regions.py` to enable these two recipes. The radar bytes and geographic bounds are unchanged. The slab patterns, exposed rock, fine debris and color differences are artistic interpretations. They affect shading only. Surface elevation, vehicle contact and silhouettes still come from the same terrain as before.

The editor's `--venus-review` run also captures the two low passes and three fixed views above each original site at 12,000 m, 1,800 m and 120 m. Each fixed view warms up for eight frames, then records 40 GPU samples in `build/venus-review-gpu.csv`. These offscreen timings use 1280 × 768 with no display pacing. Compare live flight with a separate desktop profile.
