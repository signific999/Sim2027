"""Bake 16 padded tiles for the original Tomcat seat reconstruction."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np

root=Path('vehicles/F14B')
rng=np.random.default_rng(7714)
sheet=Image.new('RGB',(2048,2048))
normals=Image.new('RGB',sheet.size,(128,128,255))
y,x=np.indices((512,512))
colors=[(41,47,49),(63,70,70),(106,112,108),(167,165,150),
        (96,98,62),(64,70,44),(52,47,41),(25,26,25),
        (145,146,113),(83,97,87),(160,46,28),(215,160,46),
        (26,33,33),(23,27,27),(46,63,46),(35,37,34)]

def clouds(n):
    return np.asarray(Image.fromarray(rng.normal(size=(n,n)).astype('f')).resize((512,512),Image.Resampling.BICUBIC))

for i,color in enumerate(colors):
    fine=clouds(512)
    broad=clouds(9)
    wear=clouds(44)
    height=fine*.018
    shade=1+.036*broad+.024*wear+.035*fine
    if i in (4,5,8,9,14):
        warp=np.sin(x*1.62+np.sin(y*.45)*.28)
        weft=np.cos(y*1.55+np.sin(x*.65)*.21)
        weave=.06*warp+.064*weft+.081*warp*weft
        shade+=weave+.032*broad
        height+=weave*1.55
    if i in (8,9):
        shade+=.075*np.cos(x*.28)+.048*np.sin(x*.079)
        edge=np.minimum(x,511-x)
        shade[edge<44]*=.68
        shade[(edge>45)&(edge<49)]*=1.42
        for pos in (58,75):
            stitch=(abs(edge-pos)<2)&(y%16<10)
            shade[stitch]*=1.5
            height[stitch]+=.32
    if i==6:
        height+=.074*clouds(180)
        shade+=.08*clouds(130)
    if i in (0,1,2,3):
        shade+=.04*clouds(30)
        for _ in range(65):
            u,v=rng.integers(512,size=2)
            mask=(abs(y-v-.26*(x-u))<.65)&(abs(x-u)<rng.integers(3,26))
            shade[mask]+=rng.uniform(.06,.4)
    rgb=shade[:,:,None]*color
    if i==11:
        # Exactly one diagonal revolution in U and eight repeats along V.
        band=(((x-16)+8*(495-y))%480)<230
        rgb[band]=np.array([27,26,22])*shade[band,None]
    tile=Image.fromarray(np.clip(rgb,0,255).astype('uint8'))
    if i in (12,13):
        draw=ImageDraw.Draw(tile)
        draw.rounded_rectangle((25,25,486,486),18,outline='#c0baa2',width=5)
        if i==12:
            draw.rectangle((42,44,470,169),fill='#973522')
            rows=[('WARNING',108,77),('EJECTION',243,75),('SEAT',350,104)]
        else:
            rows=[('GRU-7A',112,94),('SEAT ASSEMBLY',218,48),('TOMCAT',320,63)]
            draw.line((55,164,455,164),fill='#cccaba',width=4)
        for label,v,size in rows:
            draw.text((256,v),label,font=ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf',size),
                      anchor='mm',fill='#e1ddc9')
        for u in (50,462):
            draw.ellipse((u-9,426,u+9,444),fill='#928c74')
    dy,dx=np.gradient(height)
    normal=np.stack((-dx,dy,np.ones_like(dx)),axis=-1)
    normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
    offset=(512*(i%4),512*(i//4))
    sheet.paste(tile,offset)
    normals.paste(Image.fromarray((127.5+127.5*normal).round().astype('uint8')),offset)
sheet.save(root/'GRU7A.png')
normals.save(root/'GRU7A_normal.png')
