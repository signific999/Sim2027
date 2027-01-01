# Swiss orthophoto streaming

Source: Federal Office of Topography swisstopo, [SWISSIMAGE](https://www.swisstopo.admin.ch/en/orthoimage-swissimage-10). The cook uses the [official offline PMTiles archive](https://docs.geo.admin.ch/download-data/stac-api/pmtiles.html) for the country and its surroundings. Retain this credit in the accompanying documentation and the imagery metadata when distributing the derived layers. See [swisstopo's open geodata FAQ](https://www.swisstopo.admin.ch/en/faq-free-geodata).

## Coverage

The 10 December 2026 archive supplies the following geographic layers. The archive date identifies the snapshot. The individual photographs span different acquisition dates. Approximate spacing refers to the resampled output near the centre of each image.

| Layer | West | North | East | South | Metres per pixel | Pages |
|---|---:|---:|---:|---:|---:|---:|
| switzerland | 5.75 | 47.95 | 10.75 | 45.70 | 26 | 28 × 19 |
| bernese-alps | 7.45 | 47.60 | 8.96 | 45.89 | 13 | 17 × 28 |
| zurich | 8.415 | 47.54 | 8.77 | 47.18 | 3.3 | 16 × 24 |
| lszh | 8.511 | 47.502 | 8.592 | 47.433 | 0.8 | 15 × 19 |
| jungfrau | 7.78 | 46.74 | 8.20 | 46.37 | 3.3 | 19 × 24 |
| zermatt | 7.54 | 46.10 | 7.92 | 45.91 | 3.3 | 17 × 12 |
| gotthard | 8.23 | 46.72 | 8.85 | 46.44 | 3.3 | 28 × 19 |
| lucerne | 8.11 | 47.13 | 8.75 | 46.84 | 3.3 | 29 × 19 |

Photographic shadows can differ from the simulated time of day. Imagery is optical only. It has no vertical datum and does not change elevation, aircraft contact, water masks or airport pavement.

### Matterhorn frontier

Contains modified Copernicus Sentinel data (2023). Retain this credit with the swisstopo attribution. The Zermatt, Bernese Alps and Switzerland layers use the 26 September 2023 Sentinel-2A pass across the abrupt change in snow cover south of the Matterhorn. The [Earth Search Level-2A collection](https://earth-search.aws.element84.com/v1/collections/sentinel-2-l2a) supplies tiles 32TLR, 32TMR and 32TMS. The cook downloads nine SHA-256 checked bands (B04, B03, B02) on the first run. Keep them in build/swiss-optical for offline cooks.

The cook projects UTM zone 32N reflectance onto a 10 m LV95 grid (EPSG:2056). It fills isolated zero samples from nearby valid pixels and rejects incomplete scenes. Fixed colour curves preserve snow texture. A feather follows the source joins on the Swiss kilometre grid and tapers to the original imagery over roughly 1.6 km on the Swiss side and 8.5 km on the Italian side. The blend preserves the original alpha before page and mip creation. The central strip has 10 m source detail even on the finer Zermatt grid.

## Offline cook

From the repository root use Python 3.11 or later with Pillow, NumPy and requests. Install the PMTiles reader into the local build directory if needed. Close applications that map the output files before replacing the layers.

```powershell
python -m pip install --target build/swiss-image-tools pmtiles==3.8.2
python -m pip install rasterio scipy
python tools/terrain/swiss_imagery.py --layers zermatt bernese-alps switzerland
python tools/terrain/swiss_imagery.py
python tools/terrain/swiss_imagery.py --offline
python tools/terrain/swiss_imagery.py --layers lszh zurich --offline
```

The first cook fetches selected directory and JPEG byte ranges from the official offline archive in six parallel workers. The other commands show how to rebuild the complete scene or just the two Zürich layers from build/swiss-optical. Offline mode reports any missing range. The source SHA-256 value reported by the server identifies the archive generation. When swisstopo replaces this yearly snapshot, review the provider metadata, update the expected identifier and the archive date in the script, and start with a new cache directory. Retain the old cache for reproducibility. Never reuse offsets from a different archive.

The script resamples EPSG:3857 imagery onto a WGS84 longitude/latitude grid in degrees east and north. Pixels are referenced by centre with northern rows first. Bicubic reprojection uses 32-row strips aligned to the page overlap. Lanczos filtering uses extra support beyond the final gutters. Missing source tiles remain transparent and the coverage boundary feathers over 192 pixels. Each layer contains 512-pixel pages with a four-pixel gutter and three mip levels. The eight ET01 files occupy 4,855,032,416 bytes plus JSON sidecars.

## Shared renderer

The final 32-bit field at byte 48 in the ET01 header selects one of three modes. Zero retains ordinary priority ordering, one identifies the existing Salt Lake airport refinement, and two enables overlapping resolution levels. Mode two uses the same 52-byte header, north-up projection and page format. Each mode-two sidecar declares `"pyramid": true`. The source zoom is the signed layer priority. Higher values appear over coarser images. Equal-priority overlaps are invalid.

Nearby mode-two images share the remaining page budget. A layer is considered within 1.5 pages of its bounds and below a planning height of 2,000 times its nominal north-south pixel spacing in metres. Images that cannot fit a two-by-two window yield to the coarser levels. The total optical budget stays at 16, 36, 64 or 144 pages, including parent layers. A 4 GiB budget at LSZH can display four two-by-two windows. The former 10 km cutoff now applies only to legacy layers. Mode-two layers use the spacing limit above, capped at 65 km. The shader fades each layer over the final quarter of its altitude range using current altitude above sea level divided by optical zoom. The streamer can prefetch on descent without showing a layer early. Disabling imagery unloads the pages. Missing or rejected layers reveal the lower-priority imagery and ultimately the global surface. Restart after changing the installed set.

## Checks

Run the two Python suites for synthetic projection, no-data, seams, missing cache, metadata and corruption checks. The native PlanetSurfaceTests target checks nesting, order, longitude wrapping, altitude demotion and budget limits. The optional private installer check below verifies all eight files and their sidecar hashes.

```powershell
python tests/world/swiss_imagery_test.py
python installer/test_local_imagery.py
$check = @("installer/pack.py", "--check", "--rigs", "build/expedition-rigs")
foreach ($layer in "switzerland","bernese-alps","zurich","lszh","jungfrau","zermatt","gotthard","lucerne") {
    $check += "--local-layer"
    $check += "Switzerland/$layer.etile"
}
python @check
```

Place each .etile and its matching .json under PlanetaryContent/Earth/Regions/Switzerland. Selecting layers for a private pack is explicit. The default pack does not include this local imagery.
