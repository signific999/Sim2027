"""Build offline surface masks. Requires numpy, Pillow and pyshp (build only)."""
from pathlib import Path
import sys
import urllib.request
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, 'build/water-tools')
import shapefile

def source(name):
    path = Path('data', name+'.zip')
    if not path.exists():
        urllib.request.urlretrieve('https://naturalearth.s3.amazonaws.com/10m_physical/ne_10m_'+name+'.zip', path)
    return shapefile.Reader(str(path))

def raster(shape, scale, x, y, w, h):
    mask = Image.new('L', (w,h))
    draw = ImageDraw.Draw(mask)
    for part in range(len(shape.parts)):
        ring = shape.points[shape.parts[part]:shape.parts[part+1] if part+1<len(shape.parts) else len(shape.points)]
        draw.polygon([((lon+180)*scale-x, (90-lat)*scale-y) for lon,lat in ring],
                     fill=int(shapefile.signed_area(ring)<0))
    return mask

# Coarse margin only classifies negative DEM samples as potential seawater.
ocean = raster(source('ocean').shape(0),15,0,0,5400,2700)
coarse = -np.asarray(ocean.filter(ImageFilter.MaxFilter(9)), dtype=np.int16)
base = np.memmap('data/base.bin','<i2','r',shape=(5400,10800))
# Approximate fixed datums in metres for lakes whose DEM contains deep bathymetry.
levels = {'Lake Erie':174,'Lake Huron':176,'Lake Michigan':176,'Lake Ontario':75,
          'Lake Superior':183,'Lake Baikal':456,'Lake Tanganyika':773,'Lake Victoria':1135,
          'Dead Sea':-430,'Great Salt Lake':1278.625,'Utah Lake':1367}
rows=[]
for obj in source('lakes').iterShapeRecords():
    shape = obj.shape
    west,south,east,north = shape.bbox
    x,y = int((west+180)*240),int((90-north)*240)
    w,h = int((east+180)*240)-x+1,int((90-south)*240)-y+1
    wet = np.asarray(raster(shape,240,x,y,w,h))
    yy,xx = np.nonzero(wet[::8,::8])
    if not len(xx):
        yy,xx = np.nonzero(wet)
        yy,xx = yy/8,xx/8
    bed = base[np.minimum(5399,(yy+y/8).astype(int)),np.minimum(10799,(xx+x/8).astype(int))]
    if not len(bed): continue
    level=levels.get(obj.record.name,float(np.median(bed)))
    code=4000+round(4*max(-500,min(6500,level)))
    iy,ix=np.nonzero(np.diff(wet,axis=1,prepend=0,append=0))
    runs=np.column_stack([iy[::2]+y,ix[::2]+x,np.minimum(86400,ix[1::2]+x),np.full(len(ix)//2,code)])
    rows.append(runs[runs[:,0]<43200])
runs=np.concatenate(rows)
runs=runs[np.argsort(runs[:,0],kind='stable')]
for y,x,end,code in runs[runs[:,0]%16==8]:
    coarse[y//16,(x+7)//16:(end+7)//16]=code
coarse.astype('<i2').tofile('data/water.bin')
runs.astype('<i4').tofile('data/lakes.bin')
print(len(runs),'shoreline runs')

# Loop a directionally spread gravity-wave spectrum. Store signed surface slopes,
# not lighting, so the same field works for every solar angle and lake colour.
n=256
ky,kx=np.meshgrid(np.fft.fftfreq(n)*n,np.fft.fftfreq(n)*n,indexing='ij')
k=np.maximum(.001,np.hypot(kx,ky))
rng=np.random.default_rng(2027)
spectrum=(rng.normal(size=k.shape)+1j*rng.normal(size=k.shape))
spectrum*=np.exp(-.5*((4/k)**2+(k/75)**2))/k**2 * (.34+.66*((kx*.84+ky*.54)/k)**2)
frequency=np.rint(np.sqrt(9.81*k*2*np.pi/48)*8/(2*np.pi))
with open('data/ripples.rg','wb') as out:
    for frame in range(64):
        field=spectrum*np.exp(-2j*np.pi*frequency*frame/64)
        slopes=np.stack([np.fft.ifft2(1j*axis*field).real for axis in [kx,ky]],axis=2)
        if frame==0: scale=31/slopes.std()
        while True:
            np.clip(np.rint(127.5+scale*slopes),0,255).astype(np.uint8).tofile(out)
            if len(slopes)==1: break
            slopes=slopes.reshape(len(slopes)//2,2,-1,2,2).mean(axis=(1,3))

# Estimate a gradual submerged bank from the 3DEP water flats. This is not
# surveyed bathymetry. Downsample to ~20 m cells before eroding the wet mask.
elev=np.memmap('data/slc.bin','<i2','r',shape=(10240,12288))[1::2,1::2]
wet=(elev<=1278.72*8)
wet[3234:,2700:4350]=elev[3234:,2700:4350]<=1367.09*8
depth=np.zeros_like(wet,dtype=np.uint8)
for _ in range(6):
    depth+=wet
    wet=(np.roll(wet,1,axis=0) & np.roll(wet,-1,axis=0) &
         np.roll(wet,1,axis=1) & np.roll(wet,-1,axis=1) & wet)
depth.tofile('data/banks.bin')
