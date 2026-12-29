"""Build the Hawaiian Islands offline scenery from USGS 3DEP and ESA WorldCover."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import sys,time
sys.path.insert(0,"deps/python")
import requests
raw=Path("data/hi-source")
raw.mkdir(parents=True,exist_ok=True)
# Southwest corners of degree cells, west longitude positive.
cells=[(20,157),(21,158),(21,159),(22,160),(21,160),(19,156),(19,155),(20,156),
       (20,158),(21,157),(18,156),(19,157),(21,161),(22,161),(23,162),(23,165),(23,167),
       (23,168),(25,169),(25,171),(25,172),(25,174),(26,174),(27,176),(28,178),(28,179)]
def sources(y,x):
    name=f"n{y+1}w{x}"
    yield raw/(name+".tif"),f"https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/13/TIFF/current/{name}/USGS_13_{name}.tif"
    yield raw/(f"s{y}w{x}.tif"),f"https://esa-worldcover-s2.s3.eu-central-1.amazonaws.com/rgbnir/2021/N{y}/ESA_WorldCover_10m_2021_v200_N{y}W{x}_S2RGBNIR.tif"
def fetch(item):
    dest,url=item
    if dest.exists():return
    for i in range(4):
        try:
            with requests.get(url,stream=True,timeout=100) as r:
                if r.status_code in (403,404):
                    print(dest,r.status_code,flush=True)
                    return
                r.raise_for_status()
                tmp=dest.with_suffix(".tmp")
                with tmp.open("wb") as f:
                    for block in r.iter_content(1024*1024):f.write(block)
                if tmp.stat().st_size!=int(r.headers.get("content-length",tmp.stat().st_size)):raise IOError("Incomplete")
                tmp.replace(dest)
                print(dest,dest.stat().st_size,flush=True)
                return
        except Exception as e:
            print(dest,str(e),flush=True)
            time.sleep(i+1)
    raise IOError(dest)
# Offshore islets and reefs. Restrict optical reads to the local footprint.
outliers=[
 ("Nihoa",-161.92,23.06,.025),("Necker",-164.70,23.577,.025),
 ("FrenchFrigate",-166.29,23.79,.16),("Gardner",-167.997,24.999,.012),
 ("Maro",-170.59,25.42,.15),("Laysan",-171.733,25.77,.045),
 ("Lisianski",-173.974,26.064,.04),("PearlHermes",-175.8,27.85,.15),
 ("Midway",-177.37,28.21,.09),("Kure",-178.30,28.41,.07)]
def copdem(y,x):
    tag=f"Copernicus_DSM_COG_10_N{y}_00_W{x}_00_DEM"
    return raw/f"c{y}w{x}.tif",f"https://copernicus-dem-30m.s3.amazonaws.com/{tag}/{tag}.tif"
if __name__=="__main__" and "--outer" in sys.argv:
    with ThreadPoolExecutor(6) as pool:
        list(pool.map(fetch,[copdem(y,x) for y,x in cells if y>=23]+[copdem(24,168),copdem(25,168)]))

if __name__=="__main__" and "--fetch" in sys.argv:
    with ThreadPoolExecutor(8) as pool:list(pool.map(fetch,[it for cell in cells if cell[0]<23 for it in sources(*cell)]))

def optical(site):
    import numpy as np, rasterio as rio
    from rasterio.warp import reproject, Resampling, transform_bounds
    name,x,y,r=site
    dest=raw/(name+".tif")
    if dest.exists():return
    bounds=x-r,y-r,x+r,y+r
    size=round(24000*r)
    transform=rio.transform.from_bounds(*bounds,size,size)
    images=[]
    # Pin the scenes selected via Earth Search to keep cloud coverage reproducible.
    urls=[line.split()[2] for line in Path("hawaii_scenes.txt").read_text().splitlines() if line.startswith(name+" ")]
    for url in urls:
        try:
            with rio.Env(GDAL_DISABLE_READDIR_ON_OPEN='EMPTY_DIR',GDAL_HTTP_TIMEOUT=30),rio.open(url) as src:
                win=src.window(*transform_bounds('EPSG:4326',src.crs,*bounds))
                win=rio.windows.Window(round(win.col_off)-3,round(win.row_off)-3,round(win.width)+6,round(win.height)+6)
                data=src.read((1,2,3),window=win,boundless=True)
                destRGB=np.zeros((3,size,size),np.uint8)
                reproject(data,destRGB,src_transform=src.window_transform(win),src_crs=src.crs,
                          dst_transform=transform,dst_crs='EPSG:4326',resampling=Resampling.bilinear)
                if (destRGB[2]>0).mean()<.8:continue
                images.append(destRGB)
                print(name,len(images),url,flush=True)
                if len(images)==3:break
        except Exception as e:print(name,str(e)[:120],flush=True)
    if not images or len(images)!=len(urls):raise IOError("Missing optical coverage for "+name)
    if images:
        rgb=np.median(np.stack(images),axis=0).astype('uint8')
        with rio.open(dest,'w',driver='GTiff',width=size,height=size,count=3,dtype='uint8',
                      transform=transform,crs='EPSG:4326',compress='deflate',tiled=True) as dst:
            dst.write(rgb)
if __name__=="__main__" and "--optical" in sys.argv:
    with ThreadPoolExecutor(5) as pool:list(pool.map(optical,outliers))

airports=[
 ("Kahului",-156.4305,20.8986),("Honolulu",-157.922,21.316),
 ("Lihue",-159.339,21.976),("Kona",-156.046,19.739),
 ("Hilo",-155.049,19.721),("Molokai",-157.096,21.153),("Lanai",-156.951,20.785)]
naip="https://coast.noaa.gov/htdata/raster7/imagery/HI_NAIP_2021_9668/"
def airfiles():
    import re
    index=raw/"naip.html"
    if not index.exists():index.write_bytes(requests.get(naip,timeout=40).content)
    for f,y,w,num,ns,ew in re.findall(r'href="(m_(..)(...)(..)_([ns])([ew])_.*?tif)"',index.read_text(encoding="utf8")):
        j,i=divmod(int(num)-1,8)
        x0=-int(w)-1+i/8+(ew=="e")/16
        y0=int(y)+1-j/8-(ns=="s")/16
        for name,x,lat in airports:
            if abs(x0+.03125-x)<.054 and abs(y0-.03125-lat)<.053:
                yield name,f
if __name__=="__main__" and "--air" in sys.argv:
    with ThreadPoolExecutor(6) as pool:list(pool.map(fetch,[(raw/f,naip+f) for name,f in airfiles()]))

def compress(rgb,out,levels):
    from PIL import Image
    import ispc_texcomp as bc
    im=Image.fromarray(rgb)
    options=bc.BC7EncSettings.from_profile("ultrafast")
    for j in range(levels):
        if j:im=im.resize((im.width//2,im.height//2),Image.Resampling.BOX)
        a=bc.RGBASurface(im.convert("RGBA").tobytes(),im.width,im.height)
        out.write(bc.compress_blocks_bc7(a,options))

def build():
    import numpy as np,rasterio as rio
    from rasterio.warp import reproject,Resampling
    from contextlib import ExitStack
    root=Path("data/hawaii")
    root.mkdir(exist_ok=True)
    sys.path.insert(0,'build/hi-tools')
    index=np.zeros((144,312),dtype='<i2')
    with ExitStack() as stack:
        def open_source(path):
            return stack.enter_context(rio.open(path))
        dem,photos,outer=[],[],[]
        pages=set()
        for y,x in cells+[(24,168),(25,168)]:
            if y>=23:
                p=copdem(y,x)[0]
                if not p.exists():continue
            else:
                (p,_),(photo,_)=sources(y,x)
                photos.append(open_source(photo))
            d=open_source(p)
            dem.append(d)
            n=d.width//12
            block=d.read(1,window=rio.windows.Window(6,6,10800,10800) if n==901 else None)
            n=block.shape[0]//12
            land=block.reshape(12,n,12,n).max(axis=(1,3))>.1
            for i,j in zip(*np.nonzero(land)):
                pages.add(((29-y)*12+i,(180-x)*12+j))
        for name,x,y,r in outliers:
            d=open_source(raw/(name+".tif"))
            outer.append(d)
            # Include shallow reef colour even where no island breaks the surface.
            for i in range(int((30-y-r)*12),int((30-y+r)*12)+1):
                for j in range(int((180+x-r)*12),int((180+x+r)*12)+1):
                    pages.add((i,j))
        out=stack.enter_context((root/"terrain.bin").open('wb'))
        tex=stack.enter_context((root/"satellite.bc7").open('wb'))
        print(len(pages),"pages",flush=True)
        def get(data,n,border,channels,dtype):
            size=n+2*border
            step=1/(n*12)
            bounds=left-border*step,top-(n+border)*step,left+(n+border)*step,top+border*step
            dst=np.zeros((channels,size,size),dtype)
            for d in data:
                l,b,r,t=d.bounds
                if bounds[0]>=r or bounds[2]<=l or bounds[1]>=t or bounds[3]<=b:continue
                reproject(rio.band(d,list(range(1,channels+1))),dst,dst_crs='EPSG:4326',
                          dst_transform=rio.transform.from_bounds(*bounds,size,size),
                          init_dest_nodata=False,resampling=Resampling.bilinear,src_nodata=d.nodata)
            return dst
        for page,(i,j) in enumerate(sorted(pages),1):
            index[i,j]=page
            left,top=-180+j/12,30-i/12
            demTile=get(dem,900,2,1,'float32')[0]
            # One-sixth metre precision at 4km+ with headroom for Mauna Kea.
            height=np.where(demTile>.08,np.maximum(1,np.rint(demTile*6)),-6)
            height.astype('<i2').tofile(out)
            if top>23:
                rgb=get(outer,1000,12,3,'uint8')
            else:
                rgb=get(photos,1000,12,3,'uint16')
                rgb=np.clip((rgb.astype('float32')-np.array([65,130,220],'f')[:,None,None])*.095,0,255)
                rgb=(rgb*(1.22-.001*rgb)).clip(0,255).astype('uint8')
            compress(rgb.transpose(1,2,0),tex,8)
            if page%20==0:print(page,flush=True)
        index.tofile(root/"index.bin")
if __name__=="__main__" and "--build" in sys.argv:build()

def aerial():
    import numpy as np,rasterio as rio
    from rasterio.warp import reproject,Resampling
    sys.path.insert(0,"build/hi-tools")
    root=Path("data/hawaii")
    root.mkdir(exist_ok=True)
    pairs=list(airfiles())
    for name,x,y in airports:
        cached=raw/(name+".bc7")
        if cached.exists():continue
        paths=[raw/f for title,f in pairs if title==name]
        if not paths or not all(p.exists() for p in paths):
            raise IOError("Incomplete NAIP coverage for "+name)
        width=.0625 if name=="Honolulu" else .044
        t=rio.transform.from_bounds(x-width/2,y-.022,x+width/2,y+.022,8192,8192)
        rgb=np.zeros((3,8192,8192),'uint8')
        for path in paths:
            with rio.open(path) as d:
                reproject(rio.band(d,[1,2,3]),rgb,dst_transform=t,dst_crs='EPSG:4326',
                          resampling=Resampling.bilinear,init_dest_nodata=False,src_nodata=0,num_threads=6)
        filled=np.mean(np.any(rgb>0,axis=0))
        print(name,filled,flush=True)
        if filled<.90:raise ValueError(name)
        with cached.with_suffix(".cooking").open("wb") as out:compress(rgb.transpose(1,2,0),out,10)
        cached.with_suffix(".cooking").replace(cached)
    if all((raw/(name+".bc7")).exists() for name,x,y in airports):
        with (root/"airports.bc7").open("wb") as out:
            for name,x,y in airports:out.write((raw/(name+".bc7")).read_bytes())
if __name__=="__main__" and "--aerial" in sys.argv:aerial()
