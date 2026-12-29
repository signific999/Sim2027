"""Mercury local terrain. Run from simulator root after downloading
https://planetarymaps.usgs.gov/mosaic/Mercury_Messenger_USGS_DEM_Global_665m_v2.tif
to data/orbit/MercuryDEM.tif. V2 is little-endian, north first, centred
on longitude 180 east, 64 pixels/degree, half metres above R=2439400m.
"""
from pathlib import Path
import numpy as np
from PIL import Image
from vehicle_starts import prepare
root=Path('data/orbit')
path=root/'MercuryDEM.tif'
Image.MAX_IMAGE_PIXELS=300000000
with Image.open(path) as src:
    tags=src.tag_v2
    assert src.size==(23040,11520) and tags[259]==1 and tags[34736][1]==180
    offsets=np.array(tags[273])
    assert np.all(np.diff(offsets)==46080) and path.stat().st_size==offsets[-1]+46080
dem=np.memmap(path,dtype='<i2',mode='r',offset=int(offsets[0]),shape=(11520,23040))
def survey(e,n):
    # Great circle offsets preserve the scale and longitude near the pole.
    arc=np.hypot(e,n)/2439700
    a=np.arctan2(e,n)
    b=np.radians(lat)
    y=np.arcsin(np.sin(b)*np.cos(arc)+np.cos(b)*np.sin(arc)*np.cos(a))
    x=np.arctan2(np.sin(a)*np.sin(arc)*np.cos(b),np.cos(arc)-np.sin(b)*np.sin(y))
    u=((lon+np.degrees(x))%360)*64-.5
    v=(90-np.degrees(y))*64-.5
    j=np.floor(v).astype(int);i=np.floor(u).astype(int)
    v-=j;u-=i
    def row(j):return dem[j,i]*(1-u)+dem[j,(i+1)%23040]*u
    return .5*(row(j)*(1-v)+row(j+1)*v)-300
def noise(step):
    return np.asarray(Image.fromarray(rng.standard_normal((4096//step,)*2,dtype='f')).resize((4096,4096),Image.Resampling.BICUBIC))
for site,(lat,lon) in enumerate([(32.57,162.7),(85.15,62.92),(-56.30,-38.02)]):
    rng=np.random.default_rng(990+site)
    name='Mercury'+str(site)
    datum=round(float(survey(0.,0.)))
    (root/(name+'.datum')).write_text(str(datum))
    def grid(n,spacing):
        t=(np.arange(n)-n//2)*spacing
        return np.vstack([survey(t[None,:],block[:,None])-datum for block in np.split(t,n//64)]).astype('f')
    far=grid(2048,32)
    # Bridge the local crater population to broad MESSENGER slopes.
    macro=np.random.default_rng(377+site)
    for size,amplitude in [(32,13),(128,5),(384,1.6)]:
        a=macro.standard_normal((size,size),dtype='f')
        far+=amplitude*np.asarray(Image.fromarray(a).resize((2048,2048),Image.Resampling.BICUBIC))
    for j in range(3400):
        cx,cy=macro.integers(60,1988,2)
        radius=3*12**macro.random()
        n=int(1.5*radius)+1
        dy,dx=np.ogrid[-n:n+1,-n:n+1]
        t=np.hypot(dx,dy)/radius
        far[cy-n:cy+n+1,cx-n:cx+n+1]+=radius*32*(.035*np.exp(-((t-1)/.17)**2)-.112*np.maximum(0,1-t*t)**1.65)
    assert abs(far).max()<8192
    np.rint(far*(32767/8192)).astype('<i2').tofile(root/(name+'.far'))
    z,x=np.ogrid[-2048:2048,-2048:2048]
    h=grid(4096,1)
    print(name,datum,h.min(),h.max(),flush=True)
    fine=noise(4);broad=noise(128);warp=noise(32)
    h+=(2.6,4.2,6.2)[site]*broad+1.1*warp+.2*noise(8)+.09*fine+.035*noise(1)
    stain=.42+.085*broad+.07*warp+.05*fine+.04*noise(1)
    if site==2:
        # Talus and fractured toe below the regional west-facing rise.
        q=x+245+z*.24+warp*5+broad*20
        h+=39*np.tanh(-q/48)+np.exp(-np.abs(q)/120)*(3*warp+fine)
        stain+=.16*np.exp(-np.abs(q)/110)
    if site==1:
        stain+=.43*np.clip(.5-.003*z+.3*broad+.18*warp,0,1)
    def crater(cx,cz,r):
        i,j=int(cx)+2048,int(cz)+2048
        n=int(1.8*r)+2
        if min(i,j,4095-i,4095-j)<n:return
        s=np.s_[j-n:j+n+1,i-n:i+n+1]
        b,a=np.ogrid[-n:n+1,-n:n+1]
        u=np.hypot(a,b)/r+.028*warp[s]+.32*fine[s]/max(12,r)
        rim=np.exp(-((u-1)/.17)**2)
        h[s]+=r*(.058*rim-.205*np.maximum(0,1-u*u)**1.45)
        stain[s]+=.18*rim-.09*np.maximum(0,1-u)
    for i in range(1500):
        r=3*48**rng.random()
        cx,cz=rng.uniform(-1500,1500,2)
        if np.hypot(cx,cz)>r*1.65+40:crater(cx,cz,r)
    # A small unresolved impact depression inside the south polar-facing wall.
    if site==1:
        a=np.hypot(x[0,1700:2396][None,:],z[1700:2396,:])+warp[1700:2396,1700:2396]*1.6
        h[1700:2396,1700:2396]+=4*np.exp(-((a-172)/20)**2)-29*np.maximum(0,1-(a/172)**2)**1.55
    if not site:crater(52,145,91);crater(-64,58,23)
    assert abs(h).max()<1024
    np.rint(h*(32767/1024)).astype('<i2').tofile(root/(name+'.height'))
    np.uint8(255*np.clip(stain,0,1)).tofile(root/(name+'.ice'))
    prepare(root,name,0,0)

