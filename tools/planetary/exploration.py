"""Build optional terrain layers from local surveys. See PlanetarySites.md."""
from pathlib import Path
import numpy as np
from PIL import Image

N = 2048
axis = np.arange(N) - (N-1)/2
x, y = axis*3, -axis[:,None]*3

def fade(t):
    t = np.clip(t,0,1)
    return t*t*(3-2*t)

def resample(a, col, row):
    # Separable cubic B-spline on pixel centres, same kernel as World.
    def along(image, p):
        i = np.floor(p).astype(int)
        assert i.min()>=1 and i.max()+2<image.shape[1]
        f = p-i
        g = 1-f
        return (image[:,i-1]*g**3 + image[:,i]*(4-6*f*f+3*f**3)
                + image[:,i+1]*(4-6*g*g+3*g**3) + image[:,i+2]*f**3)/6
    j = int(np.floor(row.min()))-1
    band = along(a[j:int(row.max())+3],col)
    return along(band.T,row-j).T

def save(path,h,scale):
    q = np.rint(h*scale)
    print(path, h.min(),h.max(), 'peak grade',max(np.abs(d).max() for d in np.gradient(h,8 if scale==8 else 3)))
    assert np.isfinite(q).all() and np.abs(q).max()<32768
    q.astype('<i2').tofile(path)

def impacts():
    rng = np.random.default_rng(2027)
    h = np.zeros((N,N))
    for k in range(1450):
        cx,cy = rng.uniform(-3100,3100,2)
        r = min(86,12*rng.pareto(1.7)+12)
        if k==0:
            cx,cy,r = -2140,1520,70
        ix,iy = abs(x-cx)<2*r, abs(y[:,0]-cy)<2*r
        d = np.hypot(x[ix]-cx,y[iy]-cy)/r
        rim = np.exp(-((d-1)/.26)**2)*.023
        bowl = np.maximum(0,1-d*d)**2*.094
        h[np.ix_(iy,ix)] += r*(rim-bowl)*rng.uniform(.45,1.)
    return h

def dunes(e,n):
    # Broken, wind-aligned crests with a shorter lee slope.
    phase = (e*.78+n*.63+12*np.sin(n/72)+7*np.sin(e/51))/8
    sand = fade(.38+.44*np.sin(e/188+n/105)+.31*np.cos(n/81-e/127))
    return sand*(.43*np.sin(phase)+.105*np.sin(2*phase+.4)+.04*np.cos(e/4-n/6))

def geology(e,n,moon):
    # Metre coordinates. Use a warped fracture field to break up the edges.
    u=e+8*np.sin(n/54)+3*np.cos(e/24+n/18)
    v=n+11*np.sin(e/68)+2*np.cos(n/12-e/35)
    if moon:
        # Discontinuous raised blocks along a shallow sinuous rille.
        d=abs(v-890-175*np.sin(u/420)-65*np.cos(u/187))
        blocks=fade(.58+.38*np.sin(u/37)+.23*np.cos(v/22))
        h=-(1-fade((d-15)/52))*6 + 2.8*blocks*np.exp(-((d-82)/26)**2)
        # A thin asymmetric ejecta apron around the authored impact.
        # Separate discontinuous hummocks replace a periodic radial wave
        # whose steep flanks produced dark spokes under grazing sunlight.
        # Keep the original rim and bowl and taper back to survey relief.
        dx,dy=e+2140,n-1520
        r=np.hypot(dx,dy)
        zone=(r>75)&(r<500)
        x,z=np.broadcast_arrays(dx,dy)
        x,z,d=x[zone],z[zone],r[zone]
        apron=.52+.19*x/d-.08*z/d
        rng=np.random.default_rng(202712)
        for _ in range(140):
            az,dist=rng.uniform(-np.pi,np.pi),rng.uniform(94,465)
            along=rng.uniform(12,39)
            across=rng.uniform(8,18)
            # Each deposit has its own radial throw and cross-range skew.
            ca,sa=np.cos(az),np.sin(az)
            u=(x*ca+z*sa-dist)/along
            v=(z*ca-x*sa)/across+u*rng.uniform(-.6,.6)
            apron+=rng.uniform(.07,.37)*np.maximum(0,1-(u*u+v*v)*.32)**3
        h[zone]+=apron*fade((d-75)/55)*(1-fade((d-130)/370))
        return h
    # Scalloped mesa benches and a branching dry channel.
    edge=abs(u-1210+170*np.cos(v/355)+66*np.sin(v/125))
    h=sum(4*fade((w-edge)/34) for w in (340,270,203,161))
    channel=u+1180+175*np.sin(v/336)+68*np.sin(v/123)
    branch=channel-.36*np.maximum(0,v+380)
    bed=np.minimum(abs(channel),abs(branch)*1.6)
    return h-6*(1-fade((bed-22)/60))-2*(1-fade((bed-7)/21))

def base(moon):
    if moon:
        a = np.fromfile('build/cop339N09E340.img','>i2').reshape(4096,4096)
        # Suppress metre quantization terraces before adding synthetic relief.
        # Two separable binomial passes, sigma ~10.5 m. The crop has >20
        # pixels of margin so no padded values reach the driving area.
        a = a[500:1650,3050:].astype(float)
        for dim in (0,1,0,1):
            a = np.apply_along_axis(lambda v: np.convolve(v,[1/16,4/16,6/16,4/16,1/16],'same'),dim,a)
        dx = x/(np.pi/180*1737400*np.cos(np.radians(9.739097222222224)))
        dy = -y[:,0]/(np.pi/180*1737400)
        fine = resample(a,(.88855+dx)*4096-3050.5,(10-9.739097222222224+dy)*4096-500.5)
        old = np.fromfile('data/moon/site.bin','<i2').reshape(1536,1536)
        parent = resample(old,767.5+dx*512,767.5+dy*512)
        h = fine-parent+impacts()
        west,south,east,north = -360,-300,320,280
    else:
        h = dunes(x,y)
        west,south,east,north = -280,-200,220,200
    d = np.hypot(np.maximum(0,np.maximum(west-x,x-east)),np.maximum(0,np.maximum(south-y,y-north)))
    h += geology(x,y,moon)
    h *= fade((d-180)/480)*fade((3060-np.maximum(abs(x),abs(y)))/550)
    save(Path('data')/('moon' if moon else 'mars')/'relief.bin',h,128)

def delta():
    a = np.asarray(Image.open('build/jezero.tif'))
    # USGS CTX equirectangular projection, standard parallel 18.4663.
    col = (np.radians(77.45)*3396190*np.cos(np.radians(18.4663))-4329000+axis*8)/20-.5
    row = (1143420-np.radians(18.44)*3396190+axis*8)/20-.5
    h = resample(a,col,row)
    save('data/mars/delta.bin',h+dunes(axis*8,-axis[:,None]*8)+geology(-axis[:,None]*6+440,axis*5-510,False),8)

if __name__=='__main__':
    base(True)
    base(False)
    delta()

