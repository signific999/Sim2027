"""Build the Swiss survey from Copernicus GLO-30, EPSG:4326 / EGM2008."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import json
import sys
import time
import struct
sys.path.insert(0,'deps/python')
import requests

ROOT=Path('build/swiss-dem')
DEST=Path('data/surveys/switzerland.dem')
WEST,NORTH=5.75,47.95
W,H=18000,8100
PPD=3600

def tile(x,y):
    return ROOT/f'N{y:02d}E{x:03d}.tif'

def fetch(cell):
    x,y=cell
    tag=f'Copernicus_DSM_COG_10_N{y:02d}_00_E{x:03d}_00_DEM'
    target=tile(x,y)
    if target.is_file():return
    url=f'https://copernicus-dem-30m.s3.amazonaws.com/{tag}/{tag}.tif'
    temp=target.with_suffix('.part')
    for attempt in range(3):
        try:
            with requests.get(url,stream=True,timeout=90) as response:
                response.raise_for_status()
                with temp.open('wb') as out:
                    for block in response.iter_content(1024*1024):out.write(block)
                size=temp.stat().st_size
                if size!=int(response.headers.get('Content-Length',size)):raise IOError('Incomplete DEM')
            temp.replace(target)
            print(target,size,flush=True)
            return
        except (requests.RequestException,IOError):
            if attempt==2:raise
            time.sleep(2+attempt)

def shoreline(grid,flat,path):
    import numpy as np
    from rasterio.features import rasterize
    from rasterio.transform import Affine
    doc=json.loads(path.read_text(encoding='utf8'))
    if doc.get('type')!='FeatureCollection' or not doc['features']:
        raise ValueError('Missing Swiss water polygons')
    transform=Affine(1/PPD,0,WEST-.5/PPD,0,-1/PPD,NORTH+.5/PPD)
    areas=rasterize(((f['geometry'],i+1) for i,f in enumerate(doc['features'])),
                    out_shape=grid.shape,dtype='uint16' if len(doc['features'])<65535 else 'uint32',
                    transform=transform)
    del doc
    # Border lakes extend beyond the OSM extract. Restrict the existing
    # HydroLAKES runs to actual flat water posts, never the whole 15" cell.
    x0,y0=round((180+WEST)*240),round((90-NORTH)*240)
    coarse=np.zeros((H//15+1,W//15+1),bool)
    runs=np.memmap('data/hydrolakes.bin','<i4','r').reshape(-1,5)
    a,b=np.searchsorted(runs[:,0],[y0,y0+coarse.shape[0]])
    for y,x,end,_,_ in runs[a:b]:
        if x<x0+coarse.shape[1] and end>x0:
            coarse[y-y0,max(0,x-x0):end-x0]=True
    coarse=np.lib.stride_tricks.sliding_window_view(np.pad(coarse,1),(3,3)).any(axis=(-2,-1))
    # Exact half-metre GLO-30 water tables are common. Isolated posts are
    # insufficient evidence of water, require matching adjacent heights.
    for y in range(0,H,150):
        p=grid[y:y+150]
        same=(p[:,1:]==p[:,:-1])
        flat[y:y+150,1:-1]&=same[:,1:]&same[:,:-1]
        flat[y:y+150]&=np.repeat(np.repeat(coarse[y//15:y//15+10,:-1],15,0),15,1)
    flat[:,[0,-1]]=False
    # A large mapped lake uses one surveyed level, including its shore.
    # Flowing water and steep alpine streams keep their local heights.
    where=np.flatnonzero(areas)
    ids=areas.ravel()[where]
    del areas
    where=where[np.argsort(ids)]
    bounds=np.cumsum(np.bincount(ids))
    z=grid.reshape(-1)
    for lo,hi in zip(bounds[:-1],bounds[1:]):
        if hi-lo<8:continue
        idx=where[lo:hi]
        elev,n=np.unique(z[idx],return_counts=True)
        mode=n.argmax()
        if n[mode]>=.4*len(idx):
            level=elev[mode]
            z[idx[abs(z[idx]-level)<60]]=level
    flat.ravel()[where]=True
    print(len(where),'mapped water posts,',flat.sum()-len(where),'border/fill posts')

def cook():
    import rasterio
    import numpy as np
    DEST.parent.mkdir(exist_ok=True,parents=True)
    staging=DEST.with_suffix('.tmp')
    with staging.open('wb') as f:
        f.write(struct.pack('<4siiidd',b'DEM1',W,H,PPD,WEST,NORTH))
    grid=np.memmap(staging,'<i2','r+',offset=32,shape=(H,W))
    wet=np.zeros((H,W),bool)
    covered=0
    for y in range(47,44,-1):
        for x in range(5,11):
            dx,dy=round(PPD*(x-WEST)),round(PPD*(NORTH-y-1))
            i,j=max(dx,0),max(dy,0)
            w,h=min(dx+PPD,W)-i,min(dy+PPD,H)-j
            with rasterio.open(tile(x,y)) as dem:
                if (dem.crs.to_epsg()!=4326 or dem.shape!=(PPD,PPD) or
                        not np.allclose(dem.xy(0,0),(x,y+1),atol=1e-9,rtol=0) or
                        not np.allclose(dem.xy(PPD,PPD),(x+1,y),atol=1e-9,rtol=0)):
                    raise ValueError(f'Unexpected georeferencing for {dem.name}')
                a=dem.read(1,window=rasterio.windows.Window(i-dx,j-dy,w,h),masked=True)
                if np.ma.is_masked(a) or not np.isfinite(a).all() or a.min()<=0 or a.max()>5400:
                    raise ValueError(f'Missing or invalid Swiss elevation in {dem.name}')
                grid[j:j+h,i:i+w]=np.rint(a.data*6).astype('<i2')
                wet[j:j+h,i:i+w]=a.data*2==np.rint(a.data*2)
                covered+=w*h
    if covered!=H*W:raise ValueError('Incomplete mosaic')
    shoreline(grid,wet,ROOT/'water.geojson')
    # Reserve bit zero for water. Choose the nearest height of that
    # parity, allowing a maximum extra displacement of one sixth metre.
    for j in range(0,H,100):
        z=grid[j:j+100]
        z[:]=(z&~1)|wet[j:j+100]
    grid.flush()
    # Average 5x5 boxes, so far posts are centred on near posts 2,7,... .
    with staging.open('ab') as f:
        for j in range(0,H,100):
            a=grid[j:j+100].reshape(-1,5,W//5,5)
            overview=np.rint(a.mean(axis=(1,3))).astype('<i2')&~1
            mask=a&1
            count=mask.sum(axis=(1,3))
            lake=count>=13
            mean=(a*mask).sum(axis=(1,3))/np.maximum(1,count)
            overview[lake]=np.rint(mean[lake]).astype('<i2')|1
            overview.tofile(f)
    print(W,H,'posts. Elevation range',grid.min()/6,grid.max()/6)
    del z,a,grid
    staging.replace(DEST)
    print(DEST,DEST.stat().st_size)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fetch',action='store_true')
    parser.add_argument('--cook',action='store_true')
    args=parser.parse_args()
    if args.fetch:
        ROOT.mkdir(parents=True,exist_ok=True)
        with ThreadPoolExecutor(5) as pool:
            list(pool.map(fetch,[(x,y) for y in (47,46,45) for x in (8,7,9,6,10,5)]))
    if args.cook:cook()
