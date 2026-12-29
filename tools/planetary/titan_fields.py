"""Titan local reconstructions. One metre spacing, no surveyed relief."""
from pathlib import Path
import numpy as np
from PIL import Image
import struct
root=Path('data/orbit')
# Remove the coordinate frame from Cassini ISS PIA19658, west longitudes
# 360..0. Shift so the texture centre matches the prime meridian.
im=Image.open(root/'titan.jpg').crop((196,218,4241,2240)).convert('L').resize((4096,2048))
# Balance the different Cassini passes in linear map coordinates.
# Pad around longitude before filtering and roll back to the prime meridian.
from PIL import ImageFilter
src=np.roll(np.asarray(im),2048,axis=1).astype('f')
def blur(a,r):
    pad=int(3*r+2)
    tiled=np.pad(a,((0,0),(pad,pad)),mode='wrap')
    return np.asarray(Image.fromarray(np.clip(tiled,0,255).astype('uint8')).filter(ImageFilter.GaussianBlur(r)),dtype='f')[:,pad:-pad]
# Use lower frequencies for albedo, compress abrupt local excursions
# and restore the small-scale texture only away from strong boundaries.
near=blur(src,3)
mid=blur(src,19)
far=blur(src,94)
base=blur(src,230)
blend=base*.42+far*.58+22*np.tanh((mid-far)/37)+7*np.tanh((near-mid)/20)+3*np.tanh((src-near)/9)
# Digitized boundaries of the source swaths on a normalized 850x425 grid.
# Suppress cross-strip gradients locally and solve for a continuous albedo
# field. A weak screen term retains continent-scale brightness.
paths=[
[(780,123),(817,137),(852,140),(890,144),(950,140),(998,163)],
[(17,199),(51,159),(69,181),(125,160),(137,203),(138,230)],
[(0,212),(19,198),(52,161)],[(92,286),(129,267),(138,229)],
[(151,162),(189,135),(253,119),(287,116),(311,90),(330,77),(380,99)],
[(276,72),(277,171)],[(285,119),(317,125),(347,142),(360,123),(384,124),(410,151)],
[(330,77),(370,56),(420,49),(490,55),(442,92),(380,99)],
[(413,48),(508,54),(539,64),(579,86),(601,66)],
[(385,124),(546,96),(568,109),(535,155)],[(486,91),(549,97),(595,85),(699,85),(760,118),(771,116),(819,138)],
[(668,113),(709,96)],[(641,269),(680,318),(730,319)],[(275,282),(336,312),(429,314),(472,274)],
[(104,315),(141,285),(174,305)],[(65,68),(148,61),(222,58),(277,75),(332,64)]]
mask=np.zeros_like(src)
for path in paths:
    for (x0,y0),(x1,y1) in zip(path,path[1:]):
        for offset in [-850,0]:
            a,b=x0+offset,x1+offset
            if max(a,b)<-30 or min(a,b)>880:continue
            lo=max(0,int((min(a,b)-31)*4096/850));hi=min(4096,int((max(a,b)+31)*4096/850))
            z0=max(0,int((min(y0,y1)-31)*4096/850));z1=min(2048,int((max(y0,y1)+31)*4096/850))
            y,x=np.ogrid[z0:z1,lo:hi]
            x=x*850/4096-a;y=y*850/4096-y0
            dx=b-a;dy=y1-y0
            t=np.clip((x*dx+y*dy)/(dx*dx+dy*dy),0,1)
            dist=(x-t*dx)**2+(y-t*dy)**2
            m=mask[z0:z1,lo:hi]
            np.maximum(m,np.exp(-dist/145),out=m)
# Periodic horizontal boundary. The two poles have separate means.
diff=np.zeros_like(src)
for dim in [0,1]:
    delta=(np.roll(blend,-1,axis=dim)-blend)*mask
    if dim==0:delta[-1]=0
    diff+=np.roll(delta,1,axis=dim)-delta
den=(.006**2+4*np.sin(np.pi*np.fft.fftfreq(2048)[:,None])**2+4*np.sin(np.pi*np.fft.rfftfreq(4096)[None,:])**2)
blend-=np.fft.irfft2(np.fft.rfft2(diff)/den).astype('f')
blend=blend*(1-.87*mask)+.87*mask*blur(blend,34)
# Feather the 0/360 join and make the polar samples longitude invariant.
for center in [0,2048]:
    blend=np.roll(blend,center,axis=1)
    for j in range(48):
        w=.5*(1-j/48)**2
        d=(blend[:,j]-blend[:,-1-j])*w
        blend[:,j]-=d
        blend[:,-1-j]+=d
    blend=np.roll(blend,-center,axis=1)
for j in range(52):
    for row in [j,-j-1]:
        blend[row]+=(blend[row].mean()-blend[row])*(1-j/52)**2
print("mean longitude seam step, original / balanced",np.mean(abs(src[:,2047]-src[:,2048])),np.mean(abs(blend[:,2047]-blend[:,2048])))
im=Image.fromarray(np.uint8(np.clip(blend,0,255))).convert('RGBA')
with (root/'Titan.orb').open('wb') as out:
    out.write(struct.pack('<III',4096,2048,12))
    for i in range(12):
        out.write(im.tobytes())
        im=im.resize((im.width//2,max(1,im.height//2)),Image.Resampling.BOX)
N=4096
z,x=np.ogrid[-2048:2048,-2048:2048]
z=z.astype('f');x=x.astype('f')
def noise(s):
    return np.asarray(Image.fromarray(rng.standard_normal((N//s,N//s),dtype='f')).resize((N,N),Image.Resampling.BICUBIC))
for i in range(3):
    rng=np.random.default_rng(6010+i)
    hills=noise(256)
    rough=noise(64)
    fine=noise(8)
    detail=noise(2)
    if i==0:
        valley=x+.25*z+55*np.sin(.009*z)+12*rough
        d=np.abs(valley)
        margin=np.clip((d-65)/320,0,1)
        h=margin**1.5*(67+27*hills+10*rough+2*fine)
        h+=np.clip((z-270)/360,0,1)*(60+35*hills+10*rough)
        h+=np.minimum(1,d/80)*3+.35*fine+.085*detail
        stain=.3+margin*.4+.1*hills-.12*np.exp(-(d/26)**2)
    elif i==1:
        # Asymmetric linear dune crests with occasional branching.
        a=(z+.18*x+33*hills+6*rough+160)*.017
        wave=np.arccos(np.clip(np.cos(a+.46*np.sin(a)),-1,1))/np.pi
        h=48*wave**1.7+7*hills+rough+.15*fine+.035*detail
        stain=.18+.45*(1-wave)**3+.07*rough
    else:
        margin=55+.25*x-z+43*np.sin(.013*x)+36*hills+12*rough+1.6*fine
        h=margin*.074+np.clip(margin/240,0,1)*(27*hills+12*rough+1.7*fine)+.12*detail
        h+=np.maximum(0,1-((x-270)/200)**2-((z-505)/90)**2)*(65+6*rough)
        h=np.clip(h,-90,175)
        stain=.48+.16*hills+.085*rough
    name=root/('Titan'+str(i))
    (np.clip(h,-249,249)*(32767/250)).astype('<i2').tofile(name.with_suffix('.height'))
    np.uint8(255*np.clip(stain+.05*fine+.04*detail,0,1)).tofile(name.with_suffix('.ice'))
    print(i,h[2048,2048],h.min(),h.max(),flush=True)

