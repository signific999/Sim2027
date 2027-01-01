"""Cook Shared ET01 layers from the official SWISSIMAGE offline PMTiles archive.

From the simulator root, install pmtiles==3.8.2, requests, numpy and Pillow.
python tools/terrain/swiss_imagery.py [--layers lszh zurich] [--offline]
The source cache holds requested archive ranges and nine Sentinel bands.
For the frontier layers install rasterio and scipy as well.
"""
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
from pathlib import Path
import argparse
import hashlib
import io
import json
import math
import sys
import threading
import time

import numpy as np
from PIL import Image
import requests

sys.path[:0] = ['build/swiss-image-tools', str(Path(__file__).resolve().parents[1] / 'planetary')]
sys.path.extend(['build/taxi-tools','deps/python'])
from pmtiles.tile import deserialize_header, deserialize_directory, find_tile, zxy_to_tileid, TileType
from earth_package import HEADER, SIDE, BORDER, LEVELS

URL = 'https://data.geo.admin.ch/ch.swisstopo.swissimage/swissimage/ch.swisstopo.swissimage_3857_0.5.pmtiles'
CACHE = Path('build/swiss-optical')
DEST = Path('PlanetaryContent/Earth/Regions/Switzerland')
# Bounds are west, north, east, south in WGS84. The scale is the source
# Web Mercator zoom. The reprojected page grid retains this sample density.
LAYERS = {
    'lszh': (17, (8.511, 47.502, 8.592, 47.433)),
    'zurich': (15, (8.415, 47.54, 8.77, 47.18)),
    'switzerland': (12, (5.75, 47.95, 10.75, 45.7)),
    'bernese-alps': (13, (7.45, 47.60, 8.96, 45.89)),
    'jungfrau': (15, (7.78, 46.74, 8.20, 46.37)),
    'zermatt': (15, (7.54, 46.10, 7.92, 45.91)),
    'gotthard': (15, (8.23, 46.72, 8.85, 46.44)),
    'lucerne': (15, (8.11, 47.13, 8.75, 46.84)),
}
THREAD = threading.local()


def project(lon,lat,z):
    size = 256 << z
    return (lon+180)/360*size, (1-math.asinh(math.tan(math.radians(lat)))/math.pi)*.5*size


def fetch(offset, length, offline):
    path = CACHE / f'{offset}-{length}.bin'
    if path.exists() and path.stat().st_size == length:
        return path.read_bytes()
    if offline:
        raise ValueError(f'Missing cached range {path}')
    if not hasattr(THREAD, 'session'):
        THREAD.session = requests.Session()
    end = offset + length - 1
    for attempt in range(4):
        try:
            with THREAD.session.get(URL,headers={'Range':f'bytes={offset}-{end}'},stream=True,timeout=(10,45)) as r:
                r.raise_for_status()
                if r.status_code != 206 or not r.headers['Content-Range'].startswith(f'bytes {offset}-{end}/'):
                    raise ValueError('PMTiles server did not return requested range')
                # The published archive is replaced annually. Never mix generations.
                if r.headers.get('X-Amz-Meta-Sha256') != 'e9e537ca3e6b364b259f3706ca679f8b8af7f3dd3946dee9f0afd56112a5cb37':
                    raise ValueError('SWISSIMAGE archive changed. Check new attribution and use a fresh cache.')
                data = r.content
                if len(data) != length:
                    raise IOError('Short PMTiles response')
                tmp = path.with_suffix('.part')
                tmp.write_bytes(data)
                tmp.replace(path)
                return data
        except (requests.RequestException, IOError):
            if attempt==3: raise
            time.sleep(2**attempt)


def mosaic(z, bounds, offline):
    west,north,east,south = bounds
    x0,y0 = project(west,north,z)
    x1,y1 = project(east,south,z)
    x,y = math.floor((x0-6)/256),math.floor((y0-6)/256)
    w,h = math.ceil((x1+6)/256)-x, math.ceil((y1+6)/256)-y
    header = fetch(0,16384,offline)
    meta = deserialize_header(header)
    if meta['tile_type'] != TileType.JPEG or not meta['min_zoom']<=z<=meta['max_zoom']:
        raise ValueError('Unsupported PMTiles archive')
    directory = deserialize_directory(header[meta['root_offset']:meta['root_offset']+meta['root_length']])
    @lru_cache(maxsize=12)
    def leaf(offset,length):
        return deserialize_directory(fetch(meta['leaf_directory_offset']+offset,length,offline))

    tiles = {}
    # Sort by Hilbert index so each leaf is decoded only once.
    for index,i,j in sorted((zxy_to_tileid(z,x+i,y+j),i,j) for j in range(h) for i in range(w)):
        entry = find_tile(directory,index)
        if entry and not entry.run_length:
            entry = find_tile(leaf(entry.offset,entry.length),index)
        if entry and entry.run_length:
            tiles.setdefault((meta['tile_data_offset']+entry.offset,entry.length),[]).append((i,j))
    if not tiles: raise ValueError('No Swiss imagery in this region')
    # Merge nearby tiles into bounded range reads, retaining exact source offsets.
    groups = []
    for start,n in sorted(tiles):
        if not groups or start-groups[-1][1]>65536 or start+n-groups[-1][0]>4*1024**2:
            groups.append([start,start+n,[]])
        groups[-1][1] = start+n
        groups[-1][2].append((start,n))
    print(len(tiles),'JPEGs in',len(groups),'requests,',sum(b-a for a,b,_ in groups)//1024**2,'MiB',flush=True)
    image = Image.new('RGBA',(w*256,h*256))
    def group(job):
        start,end,parts = job
        data = fetch(start,end-start,offline)
        for offset,n in parts:
            with Image.open(io.BytesIO(data[offset-start:offset-start+n])) as src:
                if src.size != (256,256): raise ValueError('Unexpected tile size')
                rgb = src.convert('RGBA')
                for i,j in tiles[(offset,n)]:
                    image.paste(rgb,(i*256,j*256))
    with ThreadPoolExecutor(max_workers=6) as pool:
        list(pool.map(group,groups))
    return image, x*256, y*256, round((x1-x0)/SIDE), round((y1-y0)/SIDE)



# Same-pass surface reflectance. Unlike TCI previews, these bands retain
# radiometry above the snow saturation threshold. Each row is R, G, B.
FRONTIER_SCENES = {
    'LR': (
        '48a337a028fd648a70f43cd018880afa326e69ffd18a79b3d98421867259d7ed',
        'a42f0c4971ec21c2daa551d331dbee7621862ca043acb037e739bcc49a36fb72',
        '8ba0f484d978221e8c518aa7daf538815e4a908b8f6d5eb839dd4f66f4dc886d',
    ),
    'MR': (
        '6837def20c2b7f5ab50a0cdf5476676f85a6fa98808a260ebb82ffed7486d720',
        '45b4ced83a441ebd5d7fc35238ce78565a5029ea2f6c1d225f22dba03bdb86c3',
        'c07b0a2687012633618adb5445c29a7ba731e0d2f9a01740de377912f04a950b',
    ),
    'MS': (
        '11e87ad23cf7921d41b7df027d444ec4f6f1d9a52e4643702093fd41cf11c77d',
        '0ac75b7feaa97b1ad872898dc5fd5d9015bbf615e35bae13c66ef5a33840f5a5',
        '64f6bffb4e07b5cb4ce606ce9ee65b5472c12a12347d096846b1de63d3f74124',
    ),
}

# SWISSIMAGE's source mosaic changes season on the 1 km Swiss national
# grid. These are the surveyed image joins (LV95 km), not a country mask.
FRONTIER = [(2590,1083),(2595,1083),(2595,1082),(2597,1082),(2597,1084),
            (2599,1084),(2599,1085),(2601,1085),(2601,1086),(2603,1086),
            (2603,1088),(2604,1088),(2604,1089),(2609,1089),(2609,1092),
            (2611,1092),(2611,1090),(2618,1090),(2618,1089),(2620,1089),
            (2620,1086),(2621,1086),(2621,1085),(2624,1085),(2624,1086),
            (2627,1086),(2627,1085),(2634,1085),(2634,1086),(2635,1086),
            (2635,1091),(2636,1091),(2636,1093),(2639,1093),(2639,1094),
            (2643,1094),(2643,1095),(2645,1095),(2645,1099),(2646,1099),
            (2646,1104),(2647,1104),(2647,1107)]
FRONTIER_LAYERS = ('zermatt','bernese-alps','switzerland')
FRONTIER_CREDIT = 'Contains modified Copernicus Sentinel data (2023)'


def band_file(tile, band, expected, offline):
    path = CACHE / f'{tile}-{band}.tif'
    if not path.is_file():
        if offline:
            raise ValueError(f'Missing cached band {path}')
        url = ('https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/'
               f'32/T/{tile}/2023/9/S2A_32T{tile}_20230926_0_L2A/{band}.tif')
        temporary = path.with_suffix('.part')
        with requests.get(url,stream=True,timeout=(10,90)) as response, temporary.open('wb') as out:
            response.raise_for_status()
            for chunk in response.iter_content(1024**2):
                out.write(chunk)
        path_to_check = temporary
    else:
        path_to_check = path
    with path_to_check.open('rb') as stream:
        if hashlib.file_digest(stream,'sha256').hexdigest()!=expected:
            raise ValueError(f'Invalid Sentinel band {path_to_check}')
    if path_to_check!=path:
        path_to_check.replace(path)
    return path


def smooth(t):
    t = np.clip(t,0,1)
    return t*t*(3-2*t)


def border_mask():
    from rasterio.features import rasterize
    from rasterio.transform import from_origin
    from scipy.ndimage import distance_transform_edt, gaussian_filter
    # Fade with real ground distance on both sides. The coarser Italian
    # source has additional snow, so retain more of the clear Sentinel
    # pass there. Fade out around both ends of the surveyed join.
    transform = from_origin(2585000,1112000,50,50)
    poly = FRONTIER + [(2670,1107),(2670,1060),(2590,1060),FRONTIER[0]]
    geometry = dict(type='Polygon', coordinates=[(np.array(poly)*1000).tolist()])
    inside = rasterize([geometry],out_shape=(820,1440),transform=transform).astype(bool)
    d = (distance_transform_edt(inside)-distance_transform_edt(~inside))*50
    y,x = np.ogrid[:820,:1440]
    # Keep full replacement across the step, then blend without sharp
    # edges at the outside of the correction or along the national grid.
    weight = smooth((d+1600)/1400)*smooth((8500-d)/4500)
    weight *= smooth((x-110)/65)*smooth((y-35)/100)*smooth((1439-x)/80)
    weight *= smooth((819-y)/50)
    return gaussian_filter(weight,6).astype('float32'),transform


@lru_cache(maxsize=1)
def border_source(offline):
    import rasterio
    from rasterio.warp import reproject, Resampling
    from rasterio.transform import from_origin
    mask,mask_transform = border_mask()
    transform = from_origin(2585000,1112000,10,10)
    shape = (4100,7200)
    rgb = np.zeros((3,*shape),np.uint8)
    alpha = np.zeros(shape,np.float32)
    reproject(mask,alpha,src_transform=mask_transform,src_crs='EPSG:2056',dst_transform=transform,
              dst_crs='EPSG:2056',resampling=Resampling.bilinear)
    # Fixed per-channel transfer curves from matching SWISSIMAGE summer
    # rock, snow and vegetation quantiles. Never normalize by tile.
    # These pinned Earth Search COGs have earthsearch:boa_offset_applied
    # set, so their DN already includes the -1000 correction.
    points = [0,60,150,400,800,1400,2200,3200,5200,8500,13000]
    levels = [(0,19,39,71,107,141,168,184,202,221,238),
              (0,17,31,62,112,145,170,186,204,223,239),
              (0,25,53,82,114,147,166,186,207,225,242)]
    for k,band in enumerate(['B04','B03','B02']):
        raw = np.zeros(shape,np.uint16)
        for tile,hashes in FRONTIER_SCENES.items():
            with rasterio.open(band_file(tile,band,hashes[k],offline)) as data:
                if data.crs.to_epsg()!=32632 or data.shape!=(10980,10980):
                    raise ValueError(f'Unexpected UTM grid for {data.name}')
                reproject(rasterio.band(data,1),raw,dst_transform=transform,dst_crs='EPSG:2056',
                          src_nodata=0,init_dest_nodata=False,resampling=Resampling.bilinear,num_threads=4)
        missing = (raw==0)&(alpha>.001)
        if missing.sum()>100:
            raise ValueError('Incomplete coverage of the correction')
        if missing.any():
            # Fill isolated sensor voids only, before cubic resampling.
            from rasterio.fill import fillnodata
            raw = fillnodata(raw,mask=(raw!=0).astype('uint8'),max_search_distance=3)
            if np.any((raw==0)&missing):
                raise ValueError('Unfilled sensor void')
        table = np.interp(np.arange(65536),points,levels[k]).round().astype('uint8')
        rgb[k] = table[raw]
    return rgb,alpha,transform


def correct_border(src,x,y,z,offline):
    rgb,alpha,transform = border_source(offline)
    from rasterio.warp import reproject, Resampling, transform_bounds
    from rasterio.transform import from_origin
    d = 40075016.68557849/(256<<z)
    half = 128<<z
    left,bottom,right,top = transform_bounds('EPSG:2056','EPSG:3857',2585000,1071000,2657000,1112000)
    i,j = max(0,math.floor(half+left/d)-x),max(0,math.floor(half-top/d)-y)
    width = min(src.width,math.ceil(half+right/d)-x)-i
    height = min(src.height,math.ceil(half-bottom/d)-y)-j
    if width<=0 or height<=0:
        return
    kwargs = dict(src_transform=transform,src_crs='EPSG:2056',dst_crs='EPSG:3857',
                  dst_transform=from_origin((x+i-half)*d,(half-y-j)*d,d,d),num_threads=4)
    blend = np.empty((height,width),np.float32)
    reproject(alpha,blend,resampling=Resampling.bilinear,**kwargs)
    # Blend once before any page crops. All page gutters and mips sample
    # the same corrected mosaic and retain SWISSIMAGE's original alpha.
    rect = (i,j,i+width,j+height)
    page = np.array(src.crop(rect))
    plane = np.empty((height,width),np.uint8)
    for k in range(3):
        reproject(rgb[k],plane,resampling=Resampling.cubic,**kwargs)
        for row in range(0,height,512):
            rows = slice(row,row+512)
            old = page[rows,:,k]
            old[:] = np.rint(old+(plane[rows].astype('float32')-old)*blend[rows])
    src.paste(Image.fromarray(page),(i,j))


def build(name, offline):
    z,bounds = LAYERS[name]
    print(name,flush=True)
    src,x0,y0,cols,rows = mosaic(z,bounds,offline)
    if name in FRONTIER_LAYERS:
        correct_border(src,x0,y0,z,offline)
    # Pre-multiply once. Pillow would otherwise duplicate the entire source
    # for every bicubic transform, rather than just the requested fragment.
    src = src.convert('RGBa')
    west,north,east,south = bounds
    if not 1<=cols*rows<=1500: raise ValueError('Invalid imagery size')
    width,height = cols*SIDE,rows*SIDE
    # Align the horizontal projection strips with both the 32-row support
    # overlap and the interior. Neighboring pages then use identical
    # interpolants in the rows shared by their Lanczos filter kernels.
    def coord(x,y):
        u,v = project(west+x*(east-west)/width,north-y*(north-south)/height,z)
        return u-x0,v-y0
    dest = DEST / (name+'.etile')
    temp = dest.with_suffix('.building')
    digest = hashlib.sha256()
    with temp.open('wb') as f:
        def emit(data):
            f.write(data)
            digest.update(data)
        emit(HEADER.pack(b'ET01',cols,rows,z,west,north,east-west,north-south,2))
        # Extra 12 px support outside the mip gutter avoids introducing a
        # filter boundary into the lower-resolution overlap.
        margin = 16
        size = SIDE+margin*2
        def render(index):
            j,i = divmod(index,cols)
            levels = []
            x,y = i*SIDE-margin,j*SIDE-margin
            mesh = []
            for t in range(0,size,32):
                b = t+32
                u,v = coord(x,y+t)
                s,r = coord(x+size,y+b)
                mesh.append(((0,t,size,b),(u,v,u,r,s,r,s,v)))
            page = src.transform((size,size),Image.Transform.MESH,mesh,Image.Resampling.BICUBIC).convert('RGBA')
            # The 64 px moving-window fade lives in the shader. Feather
            # the fixed coverage boundary over a wider 192 px distance.
            yy,xx = np.ogrid[y:y+size,x:x+size]
            d = np.minimum(np.minimum(xx,width-1-xx),np.minimum(yy,height-1-yy))
            if d.min()<192:
                alpha = np.minimum(np.asarray(page.getchannel('A')),np.clip(d*255//192,0,255))
                page.putalpha(Image.fromarray(alpha.astype('uint8')))
            for level in range(LEVELS):
                mip = page if not level else page.resize((size>>level,size>>level),Image.Resampling.LANCZOS)
                a,b = (margin-BORDER)>>level, (size-margin+BORDER)>>level
                levels.append(mip.crop((a,a,b,b)).tobytes())
            return levels
        # Bound both concurrency and out-of-order page memory on large mosaics.
        with ThreadPoolExecutor(max_workers=6) as pool:
            for first in range(0,cols*rows,24):
                for levels in pool.map(render,range(first,min(first+24,cols*rows))):
                    for level in levels:
                        emit(level)
    temp.replace(dest)
    info = dict(source=URL.split('/')[-1],request=URL,sha256=digest.hexdigest(),bounds=bounds,
                projection='longitude/latitude east, north first, pixel centers',priority=z,
                nodata='alpha zero',levels=LEVELS,tile=SIDE,border=BORDER,pyramid=True,
                attribution='Source: Federal Office of Topography swisstopo, SWISSIMAGE',
                archive='2026-12-10',source_zoom=z,source_projection='EPSG:3857')
    if name in FRONTIER_LAYERS:
        info['attribution'] += '. '+FRONTIER_CREDIT
        info['supplement'] = [f'S2A_32T{tile}_20230926_0_L2A' for tile in FRONTIER_SCENES]
    dest.with_suffix('.json').write_text(json.dumps(info,indent=2))
    print(dest,cols,rows,dest.stat().st_size,info['sha256'],flush=True)


if __name__=='__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--layers',nargs='+',choices=LAYERS,default=list(LAYERS))
    ap.add_argument('--offline',action='store_true')
    args = ap.parse_args()
    CACHE.mkdir(parents=True,exist_ok=True)
    DEST.mkdir(parents=True,exist_ok=True)
    for name in args.layers:
        build(name,args.offline)
