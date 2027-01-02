"""Record or validate checksums for the offline runtime pack."""
from pathlib import Path
from hashlib import file_digest
import sys
import json

root = Path('data')
manifest = root/'manifest.json'
files = [root/name for name in ('clouds.r8','climate.r8','temperature.bin','water.bin','hydrolakes.bin','reservoirs.bin','lake-names.tsv','lakes.bin','ripples.rg','banks.bin','base.bin', 'earth.rgba', 'slc.bin', 'slc.rgba','aerial.rgba','provo.bc7','roadside.bin','roads.bin','provo-route.bin','parleys-route.bin','bigwood-route.bin','littlewood-route.bin','utah-buildings.bin','basin.rgba','west.rgba','moon.img','mars.img')]
files.extend(root/(name+'-route.bin') for name in
             ('northbound','southbound','i15north','i15south','belt','beltreturn','alpine'))
files.extend(root/'earth'/f'{i}.bin' for i in range(288))

files.extend(sorted(root.rglob('streetlights.bin')))
files.extend(sorted(root.rglob('street-pages.bin')))
if (root/'night-roads.r8').exists(): files.append(root/'night-roads.r8')
if (root/'night.r8').exists(): files.append(root/'night.r8')
if (root/'hawaii/index.bin').exists():
    files.extend(root/'hawaii'/f for f in ('index.bin','terrain.bin','satellite.bc7','airports.bc7'))
if (root/'hawaii/roads.bin').exists():
    files.extend(root/'hawaii'/f for f in ('roads.bin','roadside.bin','hana-route.bin','summit-route.bin','kihei-route.bin','buildings.bin','building-mask.bin'))
if (root/'hawaii/oahu/roads.bin').exists():
    files.extend(root/'hawaii/oahu'/f for f in ('roads.bin','roadside.bin','pali-route.bin','waikiki-route.bin','honolulu-route.bin','buildings.bin','building-mask.bin'))
if (root/'hawaii/big/roads.bin').exists():
    files.extend(root/'hawaii/big'/f for f in ('roads.bin','roadside.bin','saddle-route.bin','maunakea-route.bin','buildings.bin','building-mask.bin'))
if (root/'hawaii/kauai/roads.bin').exists():
    files.extend(root/'hawaii/kauai'/f for f in ('roads.bin','roadside.bin','hanalei-route.bin','poipu-route.bin','waimea-route.bin','buildings.bin','building-mask.bin'))
if (root/'hawaii/molokai-lanai/roads.bin').exists():
    files.extend(root/'hawaii/molokai-lanai'/f for f in ('roads.bin','roadside.bin','eastmolokai-route.bin','maunaloa-route.bin','lanaicity-route.bin','manele-route.bin','buildings.bin','building-mask.bin'))
for body in ['moon','mars']:
    if (root/body/'overview.bin').exists():
        files.extend(sorted(p for p in (root/body).rglob('*') if p.is_file()))

def digest(path):
    with path.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()

hashes = {p.relative_to(root).as_posix(): digest(p) for p in files}
if '--create' in sys.argv:
    data = {
        'version': 22,
        'weather': 'NASA Blue Marble cloud mosaic and sampled Terra MODIS daytime cloud fraction, 2023-24. See Weather.md. NCEP/NCAR 1991-2020 air temperature normals and model heights from NOAA PSL. See Temperature-Atlas.md.',
        'nightLights': 'NASA Earth Observatory Black Marble 2016 grayscale 3 km, processed by night_lights.py. US Census TIGER/Line 2024 road centerlines processed by night_roads.py',
        'hawaii': 'USGS 3DEP, ESA WorldCover Sentinel-2 composites 2021, Copernicus DEM GLO-30, Sentinel-2 2024-2025, USDA NAIP Hawaii via NOAA. See Hawaii.md.',
        'water': 'HydroLAKES v1.0, 3DEP reservoir flats and Natural Earth overview. See hydrology.py and NOTICE.txt. Estimated lake levels and depths. See water.py.',
        'localBoundsWestSouthEastNorth': [-112.5, 40.05, -111.25, 41],
        'regionalPixels': [12288,10240],
        'regionalElevation': 'USGS 3DEP 1/3 arc second n41w112 and n41w113, signed int16 eighth meters',
        'regionalImagery': 'Contains modified Copernicus Sentinel data (2024), L2A 12T UK/UL/VK/VL 24, 27, 29 August',
        'globalElevation': 'NOAA ETOPO 2022 surface 15 arc seconds in 24x12 north-first row-major tiles, signed int16 meters',
        'globalFallback': 'NOAA ETOPO 2022 surface 60 arc seconds reduced to 120 arc seconds',
        'globalImagery': 'NASA Blue Marble Next Generation August 2004, locally matched to Sentinel-2',
        'aerial': 'USDA NAIP July 7 2024 4011109 SW/SE, 60 cm',
        'provoBounds': [-111.746,40.196,-111.630,40.256],
        'provo': 'USDA NAIP 2024 4011151 NW/NE and 4011143 SW/SE, 60 cm',
        'roads': 'OpenStreetMap contributors via Geofabrik Utah and Hawaii, ODbL. See airports/NOTICE.md',
        'buildings': 'Microsoft US Building Footprints (Hawaii), County of Maui Enterprise GIS 2024 roof extents and OpenStreetMap contributors via Geofabrik. For mapping, not navigation or floor area. See airports/NOTICE.md',
        'aerialBounds': [-111.999,40.751,-111.883,40.811],
        'basinBounds': [-113.25,39.75,-111,41.5],
        'westBounds': [-122,30,-102,50],
        'moon': 'NASA LRO LOLA LDEM_16, signed LSB int16, 0.5 m, 0 to 360 E',
        'mars': 'NASA MGS MOLA MEGT90N000EB, signed MSB int16, meters, 0 to 360 E',
        'planetaryImagery': 'Optional global LROC and Viking color, Kaguya TCO and Murray Lab CTX V01 E076_N16 regional imagery. See PlanetarySites.md.',
        'planetarySites': 'Optional BE240 data and 40 ppd overview. Copernicus SLDEM2015, Jezero HMC_13E20 DA5. See PlanetarySites.md.',
        'sha256': hashes
    }
    manifest.write_text(json.dumps(data,indent=2))
else:
    recorded = json.loads(manifest.read_text())['sha256']
    failed = [name for name in hashes.keys() | recorded.keys() if hashes.get(name)!=recorded.get(name)]
    if failed:
        raise SystemExit(f'Damaged files: {failed}')
print(len(files), 'files,', sum(p.stat().st_size for p in files), 'bytes')
