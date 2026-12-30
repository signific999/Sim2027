"""Convert --p38-view readbacks to viewable PNGs and a compact proof sheet."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np
import sys
out=Path('build/p38')/sys.argv[1]
out.mkdir(parents=True,exist_ok=True)
for f in Path('build').glob('P38-*.rgba'):
    img=Image.frombytes('RGBA',(1280,720),f.read_bytes()).convert('RGB')
    img.save(out/(f.stem[4:]+'.png'))
sheet=Image.new('RGB',(1440,1215))
for i,k in enumerate(('forward','panel','left','right','aft','night')):
    sheet.paste(Image.open(out/(k+'-1.png')).resize((720,405)),(i%2*720,i//2*405))
sheet.save(out/'sheet.jpg',quality=95)
if sys.argv[1]=='baseline':sys.exit()
def pixels(name):
    return np.asarray(Image.open(out/(name+'.png')),dtype=np.int16)
def sight_center(side):
    r,g,b=pixels('sight-'+side)[200:520,480:800].transpose(2,0,1)
    y,x=np.where((r>200)&(g>125)&(r-b>75)&(g-b>30))
    assert len(x)>3000
    return np.array([np.median(x)+480,np.median(y)+200])
centers=[sight_center(side) for side in ('-1','1')]
print('Reticle centres',centers)
assert np.linalg.norm(centers[0]-centers[1])<=2
for a,b in [('panel-1-mapped','panel-1-flat'),('night-1','dark-1')]:
    count=np.count_nonzero(np.abs(pixels(a)-pixels(b)).max(axis=2)>4)
    print(a,'changed pixels',count)
    assert count>5000
if (out.parent/'baseline').is_dir():
    proof=Image.new('RGB',(2080,1850),'#14191c')
    draw=ImageDraw.Draw(proof)
    for i,folder in enumerate((out.parent/'baseline',out)):
        x=24+i*1024
        draw.text((x,22),['Original cockpit','Upgraded cockpit'][i],fill='#f0e9d6',font=ImageFont.truetype('arialbd.ttf',33))
        for j,k in enumerate(('panel','left','night')):
            im=Image.open(folder/(k+'-1.png'))
            proof.paste(im.resize((1008,567),Image.Resampling.LANCZOS),(x,82+j*586))
    proof.save(out/'comparison.jpg',quality=96,subsampling=0)
