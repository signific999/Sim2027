"""Mercury local terrain. Run from simulator root after downloading
https://planetarymaps.usgs.gov/mosaic/Mercury_Messenger_USGS_DEM_Global_665m_v2.tif
to data/orbit/MercuryDEM.tif. V2 is little-endian, north first, centred
on longitude 180 east, 64 pixels/degree, half metres above R=2439400m.
"""
from pathlib import Path
import zipfile,io,urllib.request,argparse

import numpy as np
from PIL import Image
from vehicle_starts import prepare
parser=argparse.ArgumentParser()
parser.add_argument("--fetch",action="store_true")
args=parser.parse_args()
archive=Path('build/mercury-input/polar.zip')
if args.fetch:
    archive.parent.mkdir(parents=True,exist_ok=True)
    urllib.request.urlretrieve('https://pgda.gsfc.nasa.gov/data/Barker_Prokofiev/Barker_Prokofiev_raw.zip',archive)
with zipfile.ZipFile(archive) as source:
    def polar(name):
        im=Image.open(io.BytesIO(source.read(name)))
        if im.size!=(1080,1080) or im.tag_v2[33550][:2]!=(125.,125.) or im.tag_v2[33922][3:5]!=(95000.,-10000.):
            raise ValueError("Unexpected Prokofiev stereo projection")
        return np.asarray(im)
    polar_dem=polar('run-DEM-final-Prokofiev.tif')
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
    h=.5*(row(j)*(1-v)+row(j+1)*v)-300
    if site!=1:return h
    # Polar stereographic north, central meridian 0 E. PGDA heights
    # are km relative to 2440 km. Taper to MDIS along coverage limits.
    rho=4880000*np.tan((np.pi/2-y)/2)
    angle=x+np.radians(lon)
    u=(rho*np.sin(angle)-95000)/125-.5
    v=(rho*np.cos(angle)-10000)/125-.5
    edge=np.minimum.reduce([u,v,1079-u,1079-v])
    i=np.clip(np.floor(u).astype(int),0,1078)
    j=np.clip(np.floor(v).astype(int),0,1078)
    u=np.clip(u-i,0,1);v=np.clip(v-j,0,1)
    def sample(data):
        def line(k):return data[k,i]*(1-u)+data[k,i+1]*u
        return line(j)*(1-v)+line(j+1)*v
    z=sample(polar_dem)*1000+300
    w=np.clip(edge/45,0,1)
    return np.where(abs(z)<9000,h+(z-h)*w*w*(3-2*w),h)
def noise(step):
    return np.asarray(Image.fromarray(rng.standard_normal((4096//step,)*2,dtype='f')).resize((4096,4096),Image.Resampling.BICUBIC))
for site,(lat,lon) in enumerate([(32.57,162.7),(85.15,62.92),(-56.30,-38.02)]):
    rng=np.random.default_rng(990+site)
    name='MercurySurvey'+str(site)
    datum=round(float(survey(0.,0.)))
    (root/(name+'.datum')).write_text(str(datum))
    def grid(n,spacing):
        t=(np.arange(n)-n//2)*spacing
        return np.vstack([survey(t[None,:],block[:,None])-datum for block in np.split(t,n//64)]).astype('f')
    far=grid(2048,32)
    # Generate each regional feature once, then resample that same relief
    # into the local grid. Seed and density are fixed per surveyed province.
    macro=np.random.default_rng(377+site)
    def field(size):
        a=macro.standard_normal((size,size),dtype='f')
        return np.asarray(Image.fromarray(a).resize((2048,2048),Image.Resampling.BICUBIC))
    province=field(24)
    warp_far=field(119)
    far+=5*province+1.8*warp_far+.76*field(390)
    b,a=np.ogrid[-1024:1024,-1024:1024]
    if site==0:
        # Discontinuous compressional ridges and narrow graben on volcanic plains.
        phase=(.54*a+.84*b)/76+.12*province+.026*warp_far
        far+=np.maximum(0,1-abs(np.sin(phase))/.28)**2*(12+6*np.tanh(province))
        far-=7*np.maximum(0,1-abs(np.sin(.009*a-.004*b+.1*province))/.045)
    if site==2:
        # Scarp tied to the same toe as the original Discovery landing site.
        q=a*32+245+b*7.68+warp_far*25+province*75
        far+=39*np.tanh(-q/64)*np.exp(-np.abs(q)/4500)
    for j in range((650,380,1150)[site]):
        cx,cy=macro.integers(66,1982,2)
        radius=3.5*6**macro.random()
        if np.hypot(cx-1024,cy-1024)<radius*1.9+4:continue
        n=int(2.3*radius)+1
        dy,dx=np.ogrid[-n:n+1,-n:n+1]
        age=macro.uniform(.18,1)
        theta=np.arctan2(dy,dx)
        phase=macro.uniform(0,6.28)
        r=np.hypot(dx,dy)/radius
        t=r*(1+.058*np.sin(3*theta+phase)+.035*np.sin(7*theta-phase))
        rim=np.exp(-((t-1)/(.14+.19*age))**2)
        floor=np.minimum(.87, np.maximum(0,1-t*t))**(1.1+age)
        ejecta=np.maximum(0,1-abs(t-1.35)/.78)**2*(1+.6*np.cos(11*theta+phase))
        far[cy-n:cy+n+1,cx-n:cx+n+1]+=radius*32*(1-.76*age)*(.042*rim-.15*floor+.012*ejecta)
    assert abs(far).max()<8192
    np.rint(far*(32767/8192)).astype('<i2').tofile(root/(name+'.far'))
    z,x=np.ogrid[-2048:2048,-2048:2048]
    # Align sample centres exactly with the 32 m grid.
    u=np.arange(-2048,2048,dtype='f')/32+1024
    i=u.astype(int);f=u-i
    h=np.empty((4096,4096),'f')
    for j in range(4096):
        row=far[i[j]]*(1-f[j])+far[i[j]+1]*f[j]
        h[j]=row[i]*(1-f)+row[i+1]*f
    print(name,datum,h.min(),h.max(),flush=True)
    fine=noise(4);broad=noise(128);warp=noise(32)
    h+=(.62,.52,1.2)[site]*broad+.27*warp+.09*noise(8)+.045*fine+.018*noise(1)
    stain=.42+.085*broad+.07*warp+.05*fine+.04*noise(1)
    if site==2:
        # Talus and fractured toe below the regional west-facing rise.
        q=x+245+z*.24+warp*5+broad*20
        h+=np.exp(-np.abs(q)/120)*(3*warp+fine)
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
        h[s]+=rng.uniform(.25,.9)*r*(.049*rim-.16*np.maximum(0,1-u*u)**1.45)
        stain[s]+=.18*rim-.09*np.maximum(0,1-u)
    for i in range((560,420,790)[site]):
        r=3*22**rng.random()
        cx,cz=rng.uniform(-2000,2000,2)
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

