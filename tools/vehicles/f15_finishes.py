"""F-15 finish atlas. Invoked with system Python and Pillow by f15_interior.py."""
import sys
import json
from PIL import Image, ImageDraw, ImageFont
import numpy as np

def render(slots, path):
    atlas=Image.new('RGB',(2048,2048),(35,37,40))
    normals=Image.new('RGB',atlas.size,(128,128,255))
    y,x=np.indices((256,256))
    rng=np.random.default_rng(1542)
    for slot,(name,base) in enumerate(slots.items()):
        label=name.startswith('legend ')
        fabric=name in ('web','canvas','seat')
        wear=rng.normal(1,.044 if fabric else .022,x.shape)
        if fabric:
            wear+=.09*np.cos(x*np.pi/2)+.07*np.cos(y*np.pi/2)+.069*np.sin((x+y)*np.pi/4)
            wear+=.033*np.sin(x/9+y/13)
            if name=='seat':
                wear*=1-.4*np.exp(-((x-128)/69)**4)*np.exp(-((y-128)/88)**4)
        elif name=='nickel':
            wear+=.10*np.sin(x*.08)+.12*np.sin(y*.024)+rng.normal(0,.04,(256,1))
        else:
            wear*=1-.25*np.maximum(abs(x-128),abs(y-128))**4/128**4
        tile=Image.fromarray(np.clip(np.power(wear[:,:,None]*np.array(base),1/2.2)*255,0,255).astype('uint8'))
        d=ImageDraw.Draw(tile)
        if fabric:
            for col in [28,227]:
                d.line((col,0,col,255),fill='#342f21',width=4)
                for k in range(0,256,13):
                    d.line((col,k,col,k+8),fill='#b0a987',width=2)
        if label:
            lines=name[7:].split('|')
            font=ImageFont.truetype('arialbd.ttf',128)
            for i,line in enumerate(lines):
                # Shape to the physical face ratio. The UV tile is always square.
                mask=Image.new('L',(1300,256))
                ImageDraw.Draw(mask).text((8,100),line,font=font,anchor='lm',fill=255)
                mask=mask.crop(mask.getbbox())
                width=min(177,len(line)*(50 if len(lines)==2 else 55))
                height=65 if len(lines)==2 else (133 if len(line)>=5 else 105)
                mask=mask.resize((width,height),Image.Resampling.LANCZOS)
                tile.paste((225,223,206),(128-width//2,128-height//2+int((i-(len(lines)-1)/2)*83)),mask)
        # Thread-scale relief and restrained enamel grain, tangent Y points up.
        dy,dx=np.gradient(wear*(.74 if fabric else .22))
        normal=np.dstack([-dx,dy,np.ones_like(dx)])
        normal/=np.linalg.norm(normal,axis=2,keepdims=True)
        position=(slot%8*256,(7-slot//8)*256)
        normals.paste(Image.fromarray(np.rint((normal+1)*127.5).astype('uint8')),position)
        atlas.paste(tile,position)
    normals.save(path.replace('.png','_normal.png'))
    atlas.save(path)

if __name__=='__main__':
    render(json.load(sys.stdin),sys.argv[1])
