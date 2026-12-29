"""Cook offline orbital map textures. See manuals/user/PlanetarySites.md for source products."""
from pathlib import Path
import sys
import zipfile
sys.path.insert(0, 'deps/python')
import numpy as np
from PIL import Image
import rasterio
from rasterio.enums import Resampling
from rasterio.windows import Window

Image.MAX_IMAGE_PIXELS = 250000000
build = Path('build')


def texture(body, name, im):
    dest = Path('data') / body / name
    tmp = dest.with_suffix('.tmp')
    with tmp.open('wb') as f:
        for _ in range(10):
            f.write(im.tobytes())
            im = im.resize((im.width//2, im.height//2), Image.Resampling.BOX)
    tmp.replace(dest)
    print(dest, dest.stat().st_size, flush=True)


def globe(body, file):
    with Image.open(build / file) as im:
        if im.size != (16384, 8192):
            im = im.resize((16384, 8192), Image.Resampling.LANCZOS)
        texture(body, 'globe.rgba', im.convert('RGBA'))


def detail(body, field):
    # A single transfer curve per survey keeps the two overlapping scales consistent.
    center, gain = (1030, .19) if body=='moon' else (175, 1.12)
    v = field.astype('f4')
    v = np.where((v<=1)|(v>=32767),center,v)
    return Image.fromarray(np.clip((v-center)*gain+128,0,255).astype('u1'))


def copernicus():
    # The first sample is a post at 339 E, 12 N. Shift by half a pixel for area sampling.
    a = np.memmap(build/'TCO.img', '>u2', 'r', shape=(10800,10800))
    x,y = (21-20.11145)*3600+.5, (12-9.739097222222224)*3600+.5
    center = Image.fromarray(a[int(y)-2049:int(y)+2050,int(x)-2049:int(x)+2050].astype('f4'))
    left,top = 1+x%1,1+y%1
    high = center.resize((4096,4096),Image.Resampling.BILINEAR,box=(left,top,left+4096,top+4096))
    texture('moon','base.r8',detail('moon',np.asarray(high)))
    overview = Image.fromarray(a.astype('f4')).resize((4096,4096),Image.Resampling.BOX)
    texture('moon','region.r8',detail('moon',np.asarray(overview)))


def jezero():
    import shutil
    path = build/'ctx.tif'
    if not path.exists():
        with zipfile.ZipFile(build/'CTX076.zip') as z:
            tile = next(n for n in z.namelist() if n.endswith('_Mosaic.tif'))
            with z.open(tile) as src, path.open('wb') as out:
                shutil.copyfileobj(src,out,1024*1024)
    with rasterio.open(path) as im:
        assert im.shape==(47420,47420)
        x,y=(~im.transform)*tuple(np.radians([79.56052222222222,19.061961111111113])*3396190)
        high = im.read(1,window=Window(x-2048,y-2048,4096,4096),resampling=Resampling.bilinear)
        texture('mars','base.r8',detail('mars',high))
        region = im.read(1,out_shape=(4096,4096),resampling=Resampling.average)
        texture('mars','region.r8',detail('mars',region))


if __name__ == '__main__':
    globe('moon', 'lroc.tif')
    globe('mars', 'viking.jpg')
    copernicus()
    jezero()
