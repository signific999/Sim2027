"""Convert PCFS BE240 grids and authored bases into portable Sim2027 data.
Run from repository root. See manuals/user/PlanetarySites.md for the regional source files.
"""
import argparse
from pathlib import Path
import shutil
import xml.etree.ElementTree as ET
import numpy as np
from PIL import Image

def corner(x, y):
    return f"{'W' if x < 0 else 'E'}{abs(x)}{'S' if y < 0 else 'N'}{abs(y)}"

def globe(src, dest):
    # Combine 3x3 legacy tiles into one block in the Earth streamer's layout.
    for j in range(12):
        for i in range(24):
            block = np.empty((3600,3600), '<i2')
            for y in range(3):
                for x in range(3):
                    lon, lat = -180+15*i+5*x, 90-15*j-5*y
                    file = src / 'World/BE240' / f'{corner(lon,lat)}_{corner(lon+5,lat-5)}.be'
                    tile = np.fromfile(file, '<i2').reshape(1200,1200)
                    if tile.min() < -15000 or tile.max() > 26000:
                        raise ValueError(file)
                    block[y*1200:(y+1)*1200,x*1200:(x+1)*1200] = tile
            block.tofile(dest/f'{24*j+i}.bin')
    print(src.name, '288 blocks complete', flush=True)

def overview(dest):
    # 40 pixels per degree, pixel-centered, for distant terrain and orbital views.
    far = np.empty((7200,14400),'<i2')
    for k in range(288):
        y,x = divmod(k,24)
        src = np.fromfile(dest/f'{k}.bin','<i2').reshape(3600,3600)
        far[y*600:(y+1)*600,x*600:(x+1)*600] = np.rint(src.reshape(600,6,600,6).mean(axis=(1,3)))
    far.tofile(dest/'overview.bin')

def buildings(src, dest):
    for p in src.iterdir():
        if p.suffix.lower() in ('.xml','.fbx','.png'):
            shutil.copy2(p, dest/p.name)
        if p.suffix.lower()=='.fbm':
            shutil.copytree(p,dest/p.name,dirs_exist_ok=True)

def regional(dest, site):
    root = ET.parse(dest/f'Area_{site}.xml').find('TopLevel/ObjectNode')
    pos = root.find('startPosition')
    lon,lat = (float(pos.get(k)) for k in ['Longitude','Latitude'])
    level = round(float(root.findtext('startElevation'))*.3027275)
    moon = site == 'Copernicus'
    step = 512 if moon else 1200
    offset = (np.arange(1536) - 767.5)/step
    # Source pixels are area-centered. Sample in each survey's projection.
    if moon:
        image = np.memmap('build/moon_strip.img',dtype='<f4',mode='r',shape=(1638,23040))
        x = (lon + 45 + offset)*512 - .5
        y = (30 - lat + offset)*512 - 9540 - .5
    else:
        Image.MAX_IMAGE_PIXELS = 250000000
        image = Image.open('build/HMC_13E20_da5.tif')
        origin = image.tag_v2[33922]
        x = (np.radians(lon+offset)*3396000-origin[3])/50 - .5
        y = (origin[4]-np.radians(lat-offset)*3396000)/50 - .5
        left,top = int(x.min()),int(y.min())
        assert image.tag_v2[258] == (16,) and image.tag_v2[259] == 1 and image.tag_v2[278] == 1
        # Uncompressed signed 16-bit strips. The file also contains overviews.
        source = np.memmap(image.filename,mode='r',dtype='<i2',shape=Path(image.filename).stat().st_size//2)
        rows = np.array(image.tag_v2[273][top:int(y.max())+2])//2
        image = source[rows[:,None] + np.arange(left,int(x.max())+2)]
        x -= left
        y -= top
    assert x.min()>=0 and y.min()>=0 and x.max()<image.shape[1]-1 and y.max()<image.shape[0]-1
    i,j = x.astype(int),y.astype(int)[:,None]
    fx,fy = x-i,y[:,None]-j
    h = (image[j,i]*(1-fx)+image[j,i+1]*fx)*(1-fy)+(image[j+1,i]*(1-fx)+image[j+1,i+1]*fx)*fy
    if moon:
        h *= 1000
    print(site, 'survey', h.min(),h.max(),'center',h[768,768], 'pad',level)
    assert h.min()>-15000 and h.max()<20000 and abs(h[768,768]-level)<150
    # Keep connected aprons, tunnels and buildings on their common design plane.
    west,south,east,north = (-360,-300,320,280) if moon else (-280,-200,220,200)
    m = np.radians(offset)*(1737400 if moon else 3396190)
    e,n = m*np.cos(np.radians(lat)), -m[:,None]
    distance = np.hypot(np.maximum(0,np.maximum(west-e,e-east)),np.maximum(0,np.maximum(south-n,n-north)))
    t = np.clip((distance-95)/400,0,1)
    graded = level + (h-level)*t*t*(3-2*t)
    np.rint(graded).astype('<i2').tofile(dest/'site.bin')

if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--regional-only',action='store_true')
    args=parser.parse_args()
    for body,site in [('Moon','Copernicus'),('Mars','Jezero')]:
        src=args.root/body
        dest=Path('data')/body.lower()
        dest.mkdir(exist_ok=True,parents=True)
        if not args.regional_only:
            buildings(src/site,dest)
            globe(src,dest)
            overview(dest)
        regional(dest,site)
