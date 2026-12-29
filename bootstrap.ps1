# Rebuild dependencies and GIS data from public sources. Run from the project root.
param([switch]$BuildOnly)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force deps | Out-Null
function Get-SimAsset([string]$Url,[string]$Path) {
    if (Test-Path -LiteralPath $Path) { return }
    curl.exe -fsSL --retry 3 $Url -o "$Path.part"
    if ($LASTEXITCODE) { throw "Download failed $Url" }
    Move-Item -LiteralPath "$Path.part" -Destination $Path
}
Get-SimAsset 'https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/download/release-1.1.65/OpenXR.Loader.1.1.65.nupkg' 'deps/xr.zip'
tar.exe -xf deps/xr.zip -C deps
if ($LASTEXITCODE) { throw 'OpenXR extraction failed' }
foreach ($ext in 'c','h') {
    Get-SimAsset "https://raw.githubusercontent.com/cosinekitty/astronomy/v2.1.19/source/c/astronomy.$ext" "deps/astronomy.$ext"
}
if ($BuildOnly) { return }
New-Item -ItemType Directory -Force data | Out-Null
if (!(Test-Path deps/python/rasterio)) {
    python -m pip install --target deps/python rasterio==1.5.2 requests==2.34.2 pillow==13.0.0
    if ($LASTEXITCODE) { throw 'Dependency installation failed' }
}
Get-SimAsset 'https://pds-geosciences.wustl.edu/lro/lro-l-lola-3-rdr-v1/lrolol_1xxx/data/lola_gdr/cylindrical/img/ldem_16.img' 'data/moon.img'
Get-SimAsset 'https://pds-geosciences.wustl.edu/mgs/mgs-m-mola-5-megdr-l3-v1/mgsl_300x/meg016/megt90n000eb.img' 'data/mars.img'
python imagery.py
if ($LASTEXITCODE) { throw 'Satellite or aerial download failed' }
Get-SimAsset 'https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/data/60s/60s_surface_elev_gtif/ETOPO_2022_v1_60s_N90W180_surface.tif' 'data/global.tif'
foreach ($tile in 'n41w112','n41w113') {
    Get-SimAsset "https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/13/TIFF/current/$tile/USGS_13_$tile.tif" "data/$tile.tif"
}
foreach ($tile in 'UK','UL','VK','VL') {
    $base="https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/12/T/$tile/2024/8"
    $file=if ($tile -eq 'VL') {'slc'} else {$tile}
    Get-SimAsset "$base/S2B_12T${tile}_20240827_0_L2A/TCI.tif" "data/$file.tif"
    Get-SimAsset "$base/S2A_12T${tile}_20240829_0_L2A/TCI.tif" "data/a$tile.tif"
    Get-SimAsset "$base/S2B_12T${tile}_20240824_0_L2A/TCI.tif" "data/b$tile.tif"
}
python globe.py
if ($LASTEXITCODE) { throw 'ETOPO build failed' }
python cook.py
if ($LASTEXITCODE) { throw 'Raster build failed' }
python weather_data.py
if ($LASTEXITCODE) { throw 'Cloud data build failed' }
python manifest.py --create
