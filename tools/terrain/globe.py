import sys
sys.path.insert(0,"deps/python")
import requests, rasterio, numpy as np, time
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
base="https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/data/15s/15s_surface_elev_gtif/"
out=Path("data/earth")
out.mkdir(exist_ok=True)
def build(i):
    y,x=90-i//24*15,i%24*15-180
    tag=f"{'N' if y>=0 else 'S'}{abs(y):02}{'E' if x>=0 else 'W'}{abs(x):03}"
    dest=out/f"{i}.bin"
    if dest.exists() and dest.stat().st_size==25920000: return
    url=base+"ETOPO_2022_v1_15s_"+tag+"_surface.tif"
    for n in range(4):
        try:
            r=requests.get(url,timeout=100)
            r.raise_for_status()
            with rasterio.MemoryFile(r.content) as m, m.open() as d:
                a=d.read(1)
                assert a.shape==(3600,3600) and a.min()>-12000 and a.max()<9000
                assert abs(d.bounds.left-x)<.001 and abs(d.bounds.top-y)<.001
                np.rint(a).astype('<i2').tofile(dest)
            return
        except Exception as e:
            print(tag,e,flush=True)
            time.sleep(3)
    raise RuntimeError(tag)
build(0)
with ThreadPoolExecutor(5) as pool:
    list(pool.map(build, range(288)))
