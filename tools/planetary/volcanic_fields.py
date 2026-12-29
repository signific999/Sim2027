# USGS Magellan GTDR v02 Simple Cylindrical, signed metres above 6051 km
# https://planetarymaps.usgs.gov/mosaic/Venus_Magellan_Topography_Global_4641m_v02.tif
from pathlib import Path
import numpy as np
from PIL import Image
from vehicle_starts import prepare
root=Path('data/orbit')
x=np.arange(-2048,2048,dtype='f')[None,:]
z=x.T
def field(step):
    return np.asarray(Image.fromarray(rng.standard_normal((4096//step,)*2,dtype='f')).resize((4096,4096),Image.Resampling.BICUBIC))
for name in ['Venus','Io']:
    rng=np.random.default_rng(763 if name=='Venus' else 764)
    broad=field(512)
    warp=field(128)
    grain=field(16)
    h=.025*field(2)+.125*grain+.4*field(64)+1.6*warp
    if name=='Venus':
        path=root/'Magellan.tif'
        with Image.open(path) as img:
            offsets=img.tag_v2[273]
            assert img.size==(8192,4096) and np.all(np.diff(offsets)==16384) and img.tag_v2[339]==(2,)
        dem=np.memmap(path,dtype='<i2',mode='r',offset=offsets[0],shape=(4096,8192))
        u=(-56.5+180)*8192/360-.5+x/(4641.0589*np.cos(np.radians(7.5)))
        v=(90+7.5)*4096/180-.5-z/4641.0589
        i=np.floor(u).astype(int);j=np.floor(v).astype(int)
        u-=i;v-=j
        def row(j):
            assert dem[j,i].min()>-30000 and dem[j,i+1].min()>-30000
            return dem[j,i]*(1-u)+dem[j,i+1]*u
        survey=row(j)*(1-v)+row(j+1)*v-800
        datum=round(survey[2048,2048])
        (root/'Venus.datum').write_text(str(datum))
        h+=survey-datum+3*broad+1.2*np.tanh(3*np.sin(x*.017+z*.01+warp*.38))
        mask=.5+.12*grain+.12*warp+.08*field(4)
    else:
        # Plausible volcanic relief and sulfur deposits, not a measured DEM.
        r=np.hypot(x-250,z-460)+warp*36+grain*1.7
        h+=17*broad+5*warp+63*np.exp(-((r-352)/94)**2)-34*np.tanh((304-r)/35)
        mask=.53+.15*broad+.17*warp+.08*grain-.6*np.exp(-((r-260)/100)**2)
    assert abs(h).max()<250
    np.rint(h*(32767/250)).astype('<i2').tofile(root/(name+'.height'))
    np.uint8(255*np.clip(mask,0,1)).tofile(root/(name+'.ice'))
    prepare(root,name,0,0)
    print(name,h.min(),h.max())
