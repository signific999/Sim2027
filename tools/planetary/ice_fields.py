"""Synthetic metre-scale ice fields, not surveyed DEMs."""
from pathlib import Path
import numpy as np
from PIL import Image
root=Path('data/orbit')
N=4096
z,x=np.ogrid[-2048:2048,-2048:2048]
z=z.astype('f');x=x.astype('f')
def noise(scale):
    n=N//scale
    return np.asarray(Image.fromarray(rng.standard_normal((n,n),dtype='f')).resize((N,N),Image.Resampling.BICUBIC))
for name in ['Europa','Enceladus']:
    enc=name=='Enceladus'
    rng=np.random.default_rng(850 if enc else 392)
    broad=noise(256)
    hills=noise(64)
    grit=noise(4)
    warp=noise(32)*2+noise(8)*.45+grit*.18
    dist=np.hypot(x,z)
    h=(broad*28+hills*5)*np.clip((dist-100)/380,0,1)**2
    h+=.85*noise(16)+.24*grit+.07*noise(1)
    stain=np.zeros_like(h)
    def fault(q,width,rise):
        a=np.abs(q)/width
        h[:]+=rise*(np.exp(-((a-1)*1.55)**2)-.72*np.exp(-(a*3)**2))*(1+.12*hills+.095*grit)
        stain[:]=np.maximum(stain,np.exp(-.65*a)*.5+.42*np.exp(-(a*5)**2))
    if enc:
        for shift in [-980,-560,-260,0,570,1100]:
            fault(x+72-.34*z+shift+warp,19,8)
        for shift in [-640,370,780]:
            fault(z+.53*x+shift+warp,36,18)
        # Main warm fissure, with vents along its axis.
        fault(x+72-.34*z,4,1.1)
    else:
        for shift in [-1110,-420,-140,0,580,1060]:
            fault(x-45+.28*z+shift+8*np.sin(z*.014)+warp,10,4)
        for shift in [-680,-270,230,620,950]:
            fault(z-.67*x+shift+warp*2,26,14)
        for shift in [-185,-62,21,119,318]:
            fault(x+.8*z+shift+warp*.35,2.5,.9)
    h+=np.clip((dist-640)/510,0,1)*(58+28*abs(broad)+10*abs(hills))
    (np.clip(h,-249,249)*(32767/250)).astype('<i2').tofile(root/(name+'.height'))
    np.uint8(255*np.clip(.14+.58*stain+.055*hills+.05*grit+.025*noise(1),0,1)).tofile(root/(name+'.ice'))
    print(name,h[2048,2048],h.min(),h.max())

