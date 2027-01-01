"""Render the real startup globe. Run from the root after a Release build.

Use --installed for the local Swiss, Utah and Hawaii imagery checks.
"""
import argparse
import csv
import math
from pathlib import Path
import struct
import subprocess
import tempfile

import numpy as np
from PIL import Image

ROOT=Path('build/launcher-map')
FIELDS='kogd ksvr kbtf klgu khcr kbmc kspk 42u ktvy kenv'.split()
APPROACH='kogd klgu kbmc 42u kenv'.split()


def fixture(folder):
    # The left edge is just across the date line from the camera.
    span=math.degrees(512/(640*.45*16000))
    for priority in (7,9):
        with (folder/f'test-{priority}.etile').open('wb') as out:
            out.write(struct.pack('<4siii4di',b'ET01',1,1,priority,-180.,span/2,span,span,2))
            for k,size in enumerate((520,260,130)):
                a=np.zeros((size,size,4),np.uint8)
                a[:,:,3]=255
                if priority==7:
                    a[:,:,:3]=[10,16,200]
                else:
                    a[:,:,k]=220
                    a[:size//3,:,3]=0
                    a[size*2//3:,:,3]=128
                a.tofile(out)
    (folder/'broken.etile').write_bytes(b'ET01')


def render():
    directory=ROOT/'fixture'
    directory.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=directory) as folder:
        fixture(Path(folder))
        subprocess.run(['build/Release/Sim2027.exe','--launcher-map-test'],check=True)
    with (ROOT/'views.csv').open() as source:
        views={r['view']:r for r in csv.DictReader(source)}
    for name,v in views.items():
        side=int(v['side'])
        for suffix in ([''] if name.startswith('fixture') else ['', '-pins']):
            p=ROOT/(name+suffix+'.bgra')
            image=Image.frombytes('RGB',(side,side),p.read_bytes(),'raw','BGRX')
            image.save(p.with_suffix('.png'))
    return views


def rgb(name):
    return np.asarray(Image.open(ROOT/(name+'.png'))).astype(float)


def check_fixture():
    for k,name in enumerate(['fixture','fixture-mid','fixture-low']):
        a=rgb(name)
        width=512>>k
        left=320+round(math.radians(.001)*640*.45*(16000>>k))
        x=left+width//4
        # All three mips have different primaries. The parent is blue.
        assert a[320,x,k]>140 and np.delete(a[320,x],k).max()<4, name
        parent=a[320-width//4,x]
        assert parent[2]>140 and parent[0]<20, name
        half=a[320+width//4,x]
        np.testing.assert_allclose(half,(parent+a[320,x])/2,atol=3)
        edge=a[320,left:left+(32>>k),k]
        # Both layers feather at the date line, even over the global fallback.
        assert edge[-1]>150 and np.max(abs(np.diff(edge)))<55, name


def check_source(view,meta,layer):
    # Independently project the central runway area onto the source ET01
    # pages, without using the launcher's layer selection or cached addresses.
    path=next(Path('PlanetaryContent/Earth/Regions').rglob(layer+'.etile'))
    with path.open('rb') as f:
        _,cols,rows,_,west,north,dx,dy,_=struct.unpack('<4siii4di',f.read(52))
    scale=float(meta['side'])*.45*float(meta['zoom'])
    lat=math.radians(float(meta['lat']))
    j,i=np.mgrid[220:420:5,220:420:5]
    x,y=(i+.5-320)/scale,(320-j-.5)/scale
    z=np.sqrt(1-x*x-y*y)
    u=float(meta['lon'])+np.degrees(np.arctan2(x,z*math.cos(lat)-y*math.sin(lat)))
    v=np.degrees(np.arcsin(y*math.cos(lat)+z*math.sin(lat)))
    x,y=(u-west)*cols*512/dx,(north-v)*rows*512/dy
    assert np.minimum.reduce([x,y,cols*512-x,rows*512-y]).min()>32,view
    mip=np.clip(math.log2(max(rows*512/dy,cols*512/dx/math.cos(lat))*180/math.pi/scale),0,2)
    raw=np.memmap(path,'u1','r',offset=52)
    pages=(y.astype(int)//512*cols+x.astype(int)//512)*4*(520**2+260**2+130**2)
    def read(k):
        size=520>>k
        start=pages+4*sum((520>>n)**2 for n in range(k))
        a,b=(x%512+4)/2**k-.5,(y%512+4)/2**k-.5
        offset=start+4*(b.astype(int)*size+a.astype(int))
        weights=[(1-a%1)*(1-b%1),(a%1)*(1-b%1),(1-a%1)*(b%1),(a%1)*(b%1)]
        return sum(w[:,:,None]*raw[(offset+d)[:,:,None]+np.arange(3)]
                   for w,d in zip(weights,[0,4,4*size,4*size+4]))
    expected=read(int(mip))*(1-mip%1)+read(math.ceil(mip))*(mip%1)
    actual=rgb(view)[j,i]
    # The daylight multiplier is effectively constant across this small area.
    gain=np.median((actual+.5)/np.maximum(1.,expected))
    error=np.abs(np.minimum(expected*gain,255)-actual)
    assert .27<gain<1.2 and np.percentile(error,95)<2, (view,gain,np.percentile(error,95))


def check_installed(views):
    for name in FIELDS+['lszh','lszh14','lszh28','zurich','lucerne','eiger','tremola','matterhorn']:
        layer={'lszh14':'lszh','lszh28':'lszh','eiger':'jungfrau','tremola':'gotthard','matterhorn':'zermatt'}
        check_source(name,views[name],layer.get(name,name))
    for name in FIELDS+[s+'-route' for s in FIELDS+['lszh']]+[s+'-approach' for s in APPROACH]+[
            'lszh','lszh14','lszh28','zurich','lucerne','eiger','matterhorn','tremola',
            'swiss-100','swiss-250','swiss-750','swiss-2000','swiss-4500','swiss-7000','swiss-30000']:
        v=views[name]
        assert int(v['changed_pixels'])>.2*int(v['side'])**2,name
    for name in ['swiss-1','kpvu','oahu','phnl']:
        assert int(views[name]['changed_pixels'])==0,name
    for name in FIELDS+['kslc16l','kpvu','phnl','lszh','lszh14','lszh28']:
        a=rgb(name)
        pins=rgb(name+'-pins')
        assert (pins[320,320]==[222,75,22]).all(),name
        assert ((pins==[246,230,158]).all(axis=2)).sum()>100,name
        assert len(np.unique(a[::4,::4].reshape(-1,3),axis=0))>500,name


def gallery(views):
    """Local review of the actual dialog renders. Link each map to its unmarked image."""
    with (ROOT/'index.html').open('w',encoding='utf8') as out:
        out.write('''<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sim2027 startup globe</title>
<style>body{margin:3% auto;padding:0 3%;max-width:1440px;background:#101c28;color:#eef5ff;font:16px system-ui}
section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,290px),1fr));gap:20px}
img{width:100%;display:block;margin-bottom:8px}a{color:#62e6dd;text-decoration:none}
small{display:block;color:#cfdae5}h2{margin-top:2em}</style>
<h1>Startup globe</h1><p>Choose a capture to inspect the photography without pins or runway lines.</p>''')
        for heading,names in [
                ('Zürich Airport',['lszh-route','lszh','lszh14','lszh28']),
                ('Northern Utah · airport selection',[s+'-route' for s in FIELDS]),
                ('Northern Utah · close-ups',FIELDS),
                ('Approach coverage',[s+'-approach' for s in APPROACH]),
                ('Switzerland · zoom sequence',[s for s in views if s.startswith('swiss-')]),
                ('Cities and Alps',['zurich','lucerne','eiger','matterhorn','tremola']),
                ('Utah and Hawaii',['kslc16l','kpvu','oahu','phnl'])]:
            out.write(f'<h2>{heading}</h2><section>')
            for n in names:
                if n not in views:
                    continue
                label=n.removesuffix('-route').removesuffix('-approach').upper()
                out.write(f'<a href="{n}.png"><img loading="lazy" src="{n}-pins.png" alt="{label}">'
                          f'{label}<small>Zoom {float(views[n]["zoom"]):,.0f}×</small></a>')
            out.write('</section>')
        out.write('</html>')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--installed',action='store_true')
    args=parser.parse_args()
    views=render()
    check_fixture()
    if args.installed:
        check_installed(views)
    gallery(views)
    print(len(views),'startup globe views checked in',ROOT)
