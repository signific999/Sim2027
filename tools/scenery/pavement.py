"""Build a small linear RGBA mip chain. No third-party image assets."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
rng=np.random.default_rng(243)
n=512
def field(k):
    # Periodic, band-limited stone and binder noise.
    a=rng.normal(size=(n,n))
    f=np.fft.fftfreq(n)
    b=np.fft.ifft2(np.fft.fft2(a)*np.exp(-k*(f[:,None]**2+f**2))).real
    return b/b.std()
stone=field(3)*.7+field(14)*.44+field(60)*.21
binder=field(85)*.48+field(560)*.37+field(3500)*.35
cracks=Image.new('L',(n,n))
pen=ImageDraw.Draw(cracks)
def crack(x,y,angle,count,branch):
    for i in range(count):
        angle+=rng.normal()*.22
        dx,dy=np.array([np.cos(angle),np.sin(angle)])*rng.uniform(2,6)
        pen.line((x,y,x+dx,y+dy),fill=int(rng.uniform(110,255)),width=1 if branch else 2)
        x+=dx
        y+=dy
        if not branch and rng.random()<.08:crack(x,y,angle+rng.normal(),12,True)
        if min(x,y,n-x,n-y)<10:break
for _ in range(5):crack(*rng.uniform(70,442,2),rng.random()*6,75,False)

# Custom elongated stencil outlines in a 10 by 20 design grid.
glyphs=[
['2,0 8,0 10,2 10,18 8,20 2,20 0,18 0,2','3,3 7,3 7,17 3,17'],
['0,4 5,0 8,0 8,20 4,20 4,5 0,8'],
['0,6 0,2 2,0 8,0 10,2 10,9 3,16 3,17 10,17 10,20 0,20 0,15 7,8 7,3 3,3 3,6'],
['0,0 10,0 10,8 8,10 10,12 10,18 8,20 0,20 0,17 7,17 7,12 3,12 3,8 7,8 7,3 0,3'],
['5,0 10,0 10,20 7,20 7,15 0,15 0,11','7,4 3,12 7,12'],
['0,0 10,0 10,3 3,3 3,8 8,8 10,10 10,18 8,20 0,20 0,17 7,17 7,11 0,11'],
['2,0 10,0 10,3 3,3 3,8 8,8 10,10 10,18 8,20 2,20 0,18 0,2','3,11 7,11 7,17 3,17'],
['0,0 10,0 10,4 4,20 0,20 7,3 0,3'],
['2,0 8,0 10,2 10,8 8,10 10,12 10,18 8,20 2,20 0,18 0,12 2,10 0,8 0,2','3,3 7,3 7,8 3,8','3,12 7,12 7,17 3,17'],
['0,2 2,0 8,0 10,2 10,18 8,20 0,20 0,17 7,17 7,12 2,12 0,10','3,3 7,3 7,9 3,9'],
['0,0 3,0 3,17 10,17 10,20 0,20'],
['0,0 8,0 10,2 10,10 7,12 10,20 7,20 4,12 3,12 3,20 0,20','3,3 7,3 7,9 3,9'],
['2,0 8,0 10,2 10,6 7,6 7,3 3,3 3,17 7,17 7,14 10,14 10,18 8,20 2,20 0,18 0,2']]
atlas=Image.new('L',(n*4,n*4))
pen=ImageDraw.Draw(atlas)
for j,paths in enumerate(glyphs):
    for hole,path in enumerate(paths):
        pen.polygon([(512*(j%4)+32+x*44.8,512*(j//4)+32+y*22.4)
                     for x,y in (map(float,p.split(',')) for p in path.split())],fill=0 if hole else 255)
def encode(a):return np.clip(128+55*a,0,255).astype('uint8')
im=Image.merge('RGBA',(Image.fromarray(encode(stone)),Image.fromarray(encode(binder)),cracks,
                      atlas.resize((n,n),Image.Resampling.BOX)))
with Path('airports/pavement.rgba').open('wb') as out:
    while True:
        out.write(im.tobytes())
        if n==1:break
        n//=2
        # Filter channels independently (alpha is unrelated to RGB).
        im=Image.merge('RGBA',[a.resize((n,n),Image.Resampling.BOX) for a in im.split()])
