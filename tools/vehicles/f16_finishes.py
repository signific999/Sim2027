"""Author the original F-16 tactile key and strap atlas. Run with Python + Pillow."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np

labels = ['T-ILS','ALOW','F-ACK','STPT','CRUS','TIME','MARK','FIX','A-CAL','M-SEL',
          'ENTR','RCL','COM 1','COM 2','IFF','LIST','A-A','A-G','PLRT',
          'GAIN','SYM','BRT','CON']
atlas = Image.new('RGB',(2048,1024),(40,45,48))
rng = np.random.default_rng(16)
y,x = np.indices((256,256))
for i in range(32):
    light = 1.0 + .035*rng.normal(size=x.shape)
    if i < 24:
        color = [(103,112,119),(88,98,106),(82,89,93)][int(i>=12)+int(i>=19)]
        d = np.hypot(x-128,y-128) if 12<=i<=18 else np.maximum(abs(x-128),abs(y-128))
        light += .1*(128-y)/128 + .18*np.exp(-((d-109)/4)**2) - .15*np.exp(-((d-104)/4)**2)
    elif i == 24:
        color = (122,124,94)
        light += .09*np.sin(y*np.pi/2)+.055*np.sin(x*np.pi/2)+.065*np.sin((x+y)*np.pi/4)
        light[:,::16] -= .09
    elif i == 25:
        color = (85,91,65)
        light += .09*np.sin(y*np.pi/2)+.05*np.cos((x+y)*np.pi/3)
    elif i==26:
        color=(39,44,48)
        light+=.06*np.sin(x*np.pi/6)
    else:
        color=(75,81,82)
        light+=.10*np.cos(y*np.pi/6)
    tile = Image.fromarray(np.clip(light[:,:,None]*color,0,255).astype('uint8'))
    draw = ImageDraw.Draw(tile)
    def stamp(s,cy,size,limit=183):
        font=ImageFont.truetype('arialbd.ttf',size)
        while font.getlength(s)>limit:
            size-=1
            font=ImageFont.truetype('arialbd.ttf',size)
        draw.text((128,cy+2),s,font=font,anchor='mm',fill=(42,47,51))
        draw.text((128,cy),s,font=font,anchor='mm',fill=(240,240,218))
    if i<10:
        stamp(labels[i],63,61,198)
        stamp(str((i+1)%10),153,117)
        direction={2:'N',4:'W',6:'E',8:'S'}.get(i+1)
        if direction:
            draw.text((195,174),direction,font=ImageFont.truetype('arialbd.ttf',38),anchor='mm',fill=(240,240,218))
    elif i<19:
        if i in (12,13):
            stamp('COM',89,62,158)
            stamp(str(i-11),161,83)
        else:
            stamp(labels[i],126,74,176 if i>=12 else 191)
    elif i<23:
        stamp(labels[i],127,55)
        for a in [-1,1]:
            draw.polygon([(106,128+a*52),(150,128+a*52),(128,128+a*86)],fill=(223,221,207))
    elif i==23:
        for a in [-1,1]:
            draw.polygon([(88,128+a*48),(168,128+a*48),(128,128+a*91)],fill=(224,224,215))
            draw.rectangle([116,min(128+a*15,128+a*55),140,max(128+a*15,128+a*55)],fill=(224,224,215))
    atlas.paste(tile,(256*(i%8),256*(i//8)))
atlas.save(Path('vehicles/F16/F16-InteriorFinishes.png'))
