"""P-38 cockpit material masters. Run with Python, Pillow and NumPy on Windows."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import numpy as np
from math import sin, cos, radians
from functools import lru_cache
import json
home=Path(__file__).resolve().parents[3]/'vehicles/P38/textures'
home.mkdir(exist_ok=True)
rng=np.random.default_rng(38)
N=512
Y,X=np.mgrid[:N,:N]
def noise(n):
    return np.array(Image.fromarray(rng.standard_normal((n,n)).astype('f')).resize((N,N),Image.Resampling.BICUBIC))
def write(a,name):
    Image.fromarray(np.clip(a,0,255).astype('uint8')).save(home/(name+'.png'))
def normal(h):
    dy,dx=np.gradient(h)
    v=np.dstack((-dx,dy,np.ones_like(h)))
    return 127.5+127.5*v/np.linalg.norm(v,axis=2,keepdims=True)

# 4x4 swatches, each a distinct substrate. Components in display RGB, roughness, metalness.
samples=[
((107,119,75),.59,0),((44,49,49),.52,0),((151,155,150),.36,.88),((26,28,27),.78,0),
((185,52,33),.34,0),((46,105,151),.36,0),((226,204,151),.34,0),((32,34,35),.28,0),
((159,140,91),.86,0),((122,81,49),.61,0),((81,91,58),.72,0),((93,97,93),.44,.76),
((224,163,46),.48,0),((64,80,63),.61,0),((13,16,15),.83,0),((180,137,69),.36,.75)]
maps=[np.zeros((2048,2048,3),dtype='uint8') for _ in range(3)]
for i,(color,rough,metal) in enumerate(samples):
    grain=noise(N)
    blot=noise(8)*.65+noise(32)*.35
    grain2=noise(220)
    wear=np.maximum(0,noise(32)+.7*grain2+.22*grain-2.35)
    tooth=.055
    if i in (0,1,10,13):tooth=.066
    if i in (4,5,6,7,14):tooth=.026
    height=tooth*(grain*.45+grain2)
    if i==8:
        weave=np.cos(X*1.8)*np.cos(Y*1.8)+np.sin((X+Y)*.56)
        height+=.19*weave
        grain+=weave*1.7
    if i==9:height+=noise(75)*.26
    if metal:height+=.06*rng.normal(size=(N,1))
    paint=np.array(color)+(grain*3+blot*5+grain2*2)[:,:,None]
    if i in (0,1,10,13):
        paint+=wear[:,:,None]*50
        height-=wear*.24
    orm=np.stack((246+blot*4,255*rough+blot*12+grain*6-wear*20,255*metal+wear*18),axis=2)
    y,x=divmod(i,4)
    for dst,src in zip(maps,(paint,normal(height),orm)):
        dst[y*N:(y+1)*N,x*N:(x+1)*N]=np.clip(src,0,255)
for name,a in zip(('','_normal','_orm'),maps):write(a,'Lightning'+name)

# All tick geometry is generated from the same angular equations as the rig.
cream=(243,238,207,140)
amber=(255,178,67,175)
red=(246,72,40,160)
ink=(27,31,32,0)
atlas=Image.new('RGBA',(2048,2048),ink)
areas={}
@lru_cache(None)
def font(n):return ImageFont.truetype('arialbd.ttf',n)
def text(d,x,y,s,n,c=cream):
    d.text((x,y),s,fill=c,font=font(n),anchor='mm')
def point(a,r):
    a=radians(a)
    return 512+sin(a)*r,512-cos(a)*r
def mark(d,a,r1,r2,w,c):
    d.line((point(a,r1),point(a,r2)),fill=c,width=w)
def place(k,img,x,y,w,h):
    assert k not in areas, k
    atlas.paste(img.resize((w,h),Image.Resampling.LANCZOS) if img.mode=='RGB' else
                Image.merge('RGBA',[ch.resize((w,h),Image.Resampling.LANCZOS) for ch in img.split()]),(x,y))
    areas[k]=[x+3,y+3,w-6,h-6]
def dial(k,j,lo,hi,step,major,angle,label,title,unit):
    img=Image.new('RGBA',(1024,1024),ink)
    d=ImageDraw.Draw(img)
    d.ellipse((33,33,991,991),outline=(111,116,105,28),width=4)
    for i,v in enumerate(range(lo,hi+1,step)):
        a=angle(v)
        big=i%major==0
        mark(d,a,385 if big else 421,460,13 if big else 7,cream)
        if big and not (k=='ALT' and v==10):
            text(d,*point(a,316),str(label(v)),78 if k=='ASI' else 87)
    if k=='VSI':
        text(d,373,428,'UP',42)
        text(d,373,596,'DN',42)
        text(d,582,400,title,42)
        text(d,562,626,unit,40)
    else:
        text(d,512,365,title,50)
        text(d,512,650,unit,40)
        if k in ('MP','RPM'):
            text(d,445,790,'L',51)
            text(d,579,790,'R',51,amber)
            mark(d,180,244,305,4,cream)
        if k=='ALT':text(d,512,434,'FEET',34,amber)
    if k=='RPM':mark(d,angle(3000),374,473,15,red)
    if k=='MP':mark(d,angle(60),374,473,15,red)
    place(k,img,(j%4)*512,(j//4)*512,512,512)
dial('ASI',0,0,500,10,5,lambda x:x*.58-145,int,'AIR SPEED','KNOTS')
dial('ALT',1,0,49,1,5,lambda x:x*7.2,lambda x:x//5,'ALTITUDE','1000 FT / REV')
dial('RPM',2,0,40,1,5,lambda x:x*7.5-150,int,'R.P.M.','HUNDREDS')
dial('MP',3,10,75,1,5,lambda x:x*4.5-190,int,'MANIFOLD','IN. HG')
dial('VSI',4,-6000,6000,200,5,lambda x:-90+x/40,lambda x:abs(x)//1000,'CLIMB','1000 FT/MIN')
dial('PITCH',5,0,60,2,5,lambda x:x*4-120,int,'PROP. L','DEGREES')
# Alternate pointer tints keep both engines identifiable at small power splits.
for j,c in enumerate((cream,amber,red,ink)):
    place('hand'+str(j),Image.new('RGBA',(64,64),c),1024+j*96,550,64,64)

labels=['THROTTLE','PROPELLER','MIXTURE','GEAR','FLAPS','NOSE   UP','TRIM','DOWN','UP','L     START     R',
        'IGNITION','LIGHTS','RADIO','A     B     C     D','VOLUME','OFF      ON','INSTRUMENTS','GEN   L       GEN   R',
        'BATTERY','LANDING','FUEL PUMPS','FEATHER','L        R','PUSH TO RESET','LOCK','VENT','CABIN','OXYGEN',
        'PULL','AUTO RICH','CUT OFF','R.P.M.','1     2     3     4','AUXILIARY','FLIGHT','L   ENGINE   R','FUEL','MAIN',
        'WARNING','PARK BRAKE','LOAD','TANK','INTERPHONE','PILOT','RELEASE','FLOOD','PANEL','DIM']
for j,s in enumerate(labels):
    w=512
    h=128
    im=Image.new('RGBA',(w,h),(24,27,27,0))
    d=ImageDraw.Draw(im)
    d.rounded_rectangle((10,10,w-10,h-10),radius=13,outline=(190,186,155,55),width=4)
    size=73
    while d.textlength(s,font=font(size))>449:size-=1
    text(d,w//2,h//2,s,size,amber if s in ('WARNING','FEATHER','RELEASE','CUT OFF') else cream)
    place(s,im,(j%6)*336,1032+(j//6)*125,320,84)
# Degree scales along the arc of each lever guide.
for j,k in enumerate(('power','speed','mix')):
    im=Image.new('RGBA',(1000,128),ink)
    d=ImageDraw.Draw(im)
    for t in range(21):
        x=50+t*45
        d.line((x,0,x,60 if t%5 else 110),fill=cream if t!=20 else red,width=10)
    place(k,im,1030,650+100*j,960,82)
atlas.save(home/'FlightDeck.png')
atlas=Image.new('RGBA',(2048,2048),ink)
dial('QTY',0,0,100,5,5,lambda x:x*2.4-120,int,'FUEL','% TOTAL')
for j,key in enumerate(['HEADING','TIME','TURN','GYRO','HORIZON'],1):
    img=Image.new('RGBA',(1024,1024),ink)
    d=ImageDraw.Draw(img)
    if key in ['TIME','HEADING']:
        for i in range(60 if key=='TIME' else 72):
            a=i*(6 if key=='TIME' else 5)
            major=i%(5 if key=='TIME' else 6)==0
            mark(d,a,385 if major else 420,460,13 if major else 7,cream)
            if major:
                s=str(int(a/30) or 12) if key=='TIME' else {0:'N',90:'E',180:'S',270:'W'}.get(a,str(int(a/10)))
                text(d,*point(a,300),s,93,amber if s=='N' else cream)
        if key=='TIME':text(d,512,385,'8 DAYS',45)
        else:d.ellipse((477,477,547,547),fill=(126,126,123,28))
    if key=='TURN':
        for a in [-24,0,24]:mark(d,a,358,446,25,cream)
        for x,s in [(230,'L'),(794,'R')]:text(d,x,261,s,89)
        text(d,512,827,'2 MIN',62)
        d.rounded_rectangle((145,595,879,747),72,fill=(204,201,176,80))
        for x in [422,602]:d.line((x,592,x,748),fill=ink,width=9)
    if key=='GYRO':
        for a in [-90,-60,-30,-20,-10,0,10,20,30,60,90]:
            mark(d,a,380 if a%30==0 else 405,457,16,cream)
    if key=='HORIZON':
        d.rectangle((0,0,1024,512),fill=(97,129,145,63))
        d.rectangle((0,512,1024,1024),fill=(108,78,59,55))
        d.line((0,512,1024,512),fill=cream,width=10)
        for t in [-3,-2,-1,1,2,3]:
            w=85 if t%2==0 else 47
            d.line((512-w,512+t*60,512+w,512+t*60),fill=cream,width=7)
    place(key,img,(j%4)*512,(j//4)*512,512,512)
# The upper half of the secondary sheet contains all five instruments.
atlas.crop((0,0,2048,1024)).save(home/'Secondary.png')
(home/'FlightDeck.json').write_text(json.dumps(areas,indent=1))
