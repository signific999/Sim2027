"""Rebuild the offline weather pack from cached or public historical data."""
import sys
sys.path.insert(0, "deps/python")
from pathlib import Path
import concurrent.futures,subprocess,hashlib
root=Path('build/weather');root.mkdir(exist_ok=True)
def fetch(t):
 file,url=t
 path=root/file
 if not path.exists():
  tmp=path.with_suffix(path.suffix+'.part')
  subprocess.run(['curl.exe','-fsSL','--max-time','80','--retry','2',url,'-o',str(tmp)],check=True)
  tmp.replace(path)
 if file=='blue.tif':
  assert hashlib.sha256(path.read_bytes()).hexdigest()=='d137775d8966ab8d443fd5126dc6e7ad72072bc1ed50555c5818d221735daf0f'
  print('Blue Marble verified',flush=True)
jobs=[('blue.tif','https://raw.githubusercontent.com/voltura/voltura-worlds/main/assets/orbit/earth-clouds-8192.tif'),('colors.xml','https://gibs.earthdata.nasa.gov/colormaps/v1.3/MODIS_Cloud_Fraction.xml')]
for m in range(1,13):
 for y in (2023,2024):
  for day in (3,10,17,24):
   date=f'{y}-{m:02}-{day:02}'
   jobs.append((date+'.png','https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi?SERVICE=WMS&REQUEST=GetMap&VERSION=1.1.1&LAYERS=MODIS_Terra_Cloud_Fraction_Day&STYLES=&FORMAT=image/png&TRANSPARENT=TRUE&HEIGHT=360&WIDTH=720&SRS=EPSG:4326&BBOX=-180,-90,180,90&TIME='+date))
with concurrent.futures.ThreadPoolExecutor(4) as pool:
 for job in [pool.submit(fetch,j) for j in jobs]:
  job.result()


import xml.etree.ElementTree as ET
import numpy as np
from PIL import Image, ImageFilter

cache = Path("build/weather")
blue = cache / "blue.tif"
if hashlib.sha256(blue.read_bytes()).hexdigest() != 'd137775d8966ab8d443fd5126dc6e7ad72072bc1ed50555c5818d221735daf0f':
    raise ValueError("Unexpected Blue Marble mosaic")
im = Image.open(blue).convert('L').resize((4096,2048),Image.Resampling.LANCZOS)
with open("data/clouds.r8","wb") as out:
    for level in range(12):
        out.write(im.tobytes())
        if level != 11:
            im=im.resize((im.width//2,im.height//2),Image.Resampling.BOX)

lookup = np.full(1<<24,-1,dtype=np.int16)
for node in ET.parse(cache/'colors.xml').iter('ColorMapEntry'):
    if node.get('transparent')=='false':
        r,g,b = map(int,node.get('rgb').split(','))
        lookup[r*65536+256*g+b]=int(node.get('value'))

def smooth(a):
    # Longitude wraps. Clamp latitude. Box filter both totals and valid counts.
    for width in (4,5,6):
        for axis,mode in [(0,'edge'),(1,'wrap')]:
            pad=[(0,0),(0,0)]
            pad[axis]=(width+1,width)
            v=np.pad(a,pad,mode=mode).cumsum(axis=axis)
            a=(np.take(v,range(2*width+1,v.shape[axis]),axis)-np.take(v,range(a.shape[axis]),axis))/(2*width+1)
    return a

months=[]
for month in range(1,13):
    n=np.zeros((360,720))
    total=n.copy()
    for year in (2023,2024):
        for day in (3,10,17,24):
            rgb=np.asarray(Image.open(cache/f'{year}-{month:02}-{day:02}.png').convert('RGBA'),dtype=np.int32)
            r,g,b,a=rgb.transpose(2,0,1)
            values=lookup[r*65536+g*256+b]
            valid=(a>0)&(values>=0)
            if valid.mean()<.4: raise ValueError((month,year,day,valid.mean()))
            n+=valid
            total+=np.where(valid,values,0)
    months.append((smooth(total),smooth(n)))
annual=sum(t for t,n in months)/np.maximum(.001,sum(n for t,n in months))
with open("data/climate.r8","wb") as out:
    for t,n in months:
        mean=(t+annual*.7)/(n+.7)
        print('Sahara / Pacific',round(mean[130,380],1),round(mean[104,40],1))
        out.write(np.clip(mean*2.55,0,255).round().astype('u1').tobytes())

