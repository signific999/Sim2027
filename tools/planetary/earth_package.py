"""Cook georeferenced optical pages, preserving installed source files."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
import numpy as np
from PIL import Image

HEADER = struct.Struct('<4sIIi4dI')
SIDE = 512
BORDER = 4
LEVELS = 3


def cook(source, dest, bounds, priority, stock=False):
    west, north, east, south = bounds
    if not (-180 <= west < east <= 180 and -90 <= south < north <= 90):
        raise ValueError('Use unwrapped west, north, east, south in degrees')
    if stock:
        w, h = 16384, 11264
        if source.stat().st_size != sum((w >> k)*(h >> k)*4 for k in range(10)):
            raise ValueError('Expected complete airport mip chain')
        images = []
        offset = 0
        for k in range(LEVELS):
            layer = np.memmap(source, 'u1', 'r', offset=offset, shape=(h>>k, w>>k, 4))
            images.append(layer)
            offset += layer.nbytes
    else:
        original = Image.open(source).convert('RGBA')
        w,h = original.size
        if w%SIDE or h%SIDE or w*h>512*512*4096:
            raise ValueError('Use multiples of 512 pixels, up to 4096 pages')
        images = [np.asarray(original.resize((w>>k,h>>k),Image.Resampling.LANCZOS)) for k in range(LEVELS)]
    dest.parent.mkdir(exist_ok=True,parents=True)
    temp = dest.with_suffix('.building')
    digest = hashlib.sha256()
    with temp.open('wb') as out:
        def emit(data):
            digest.update(data)
            out.write(data)
        emit(HEADER.pack(b'ET01',w//SIDE,h//SIDE,priority,west,north,east-west,north-south,int(stock)))
        for y in range(0,h,SIDE):
            for x in range(0,w,SIDE):
                for k,image in enumerate(images):
                    a = np.arange(-(BORDER>>k),(SIDE+BORDER)>>k)
                    ix = np.clip((x>>k)+a,0,(w>>k)-1)
                    iy = np.clip((y>>k)+a,0,(h>>k)-1)
                    emit(image[iy[:,None],ix].tobytes())
    temp.replace(dest)
    dest.with_suffix('.json').write_text(json.dumps(dict(source=source.name,sha256=digest.hexdigest(),
        bounds=bounds,priority=priority,projection='longitude/latitude east, north first, pixel centers',
        nodata='alpha zero',levels=LEVELS,tile=SIDE,border=BORDER),indent=2))
    print(dest,dest.stat().st_size,digest.hexdigest())


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--image',type=Path)
    parser.add_argument('--bounds',nargs=4,type=float)
    parser.add_argument('--priority',type=int,default=0)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    if args.image and (not args.output or not args.bounds):
        parser.error('Additional imagery requires --output and --bounds')
    cook(args.image or Path('data/aerial.rgba'),args.output or Path('PlanetaryContent/Earth/Regions/Utah/airport.etile'),
         args.bounds or [-111.999,40.811,-111.883,40.751],args.priority,not args.image)
