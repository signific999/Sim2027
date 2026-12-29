"""Cook the Copernicus station in ENU metres. Vertex format matches vsMesh."""
from math import sin,cos,pi
from pathlib import Path
import struct
from station_light import bake, cushion
from collections import defaultdict
import numpy as np
from PIL import Image,ImageFont,ImageDraw
groups=defaultdict(bytearray)
group=0
bone=(.70,.73,.69)
ice=(.46,.53,.55)
seal=(.035,.052,.065)
steel=(.14,.19,.22)
ink=(.012,.022,.035)
orange=(.95,.205,.035)
brass=(.63,.34,.12)
cyan=(.075,.78,.92,-13)
glow=(1,.81,.54,-13)
lamp=(.79,.94,1,-13)
amber=(1,.31,.035,-13)
glass=(.12,.22,.30,-1.125)
def quad(a,b,c,d,col):
    u=[b[i]-a[i] for i in range(3)]
    v=[d[i]-a[i] for i in range(3)]
    n=[u[i-2]*v[i-1]-v[i-2]*u[i-1] for i in range(3)]
    l=sum(k*k for k in n)**.5
    if l<1e-7:return
    params=(*(k/l for k in n),0,0,*col[:3],col[3] if len(col)>3 else -12)
    for p in a,b,c,a,c,d:groups[group].extend(struct.pack('<12f',*p,*params))
def box(x,y,z,w,d,h,col,rot=0):
    c,s=cos(rot),sin(rot)
    a,b=w*.5,d*.5
    p=[(x+c*i-s*j,y+s*i+c*j,z+k) for k in [-h/2,h/2] for i,j in [(-a,-b),(a,-b),(a,b),(-a,b)]]
    for i in range(4):
        j=(i+1)%4
        quad(p[i],p[j],p[j+4],p[i+4],col)
    quad(*p[4:],col)
    quad(*p[3::-1],col)
def pipe(a,b,r,col,n=8):
    start,end=np.array(a),np.array(b)
    d=end-start
    d=d/np.linalg.norm(d)
    v=np.cross(d,[0,0,1] if abs(d[2])<.99 else [1,0,0])
    v=v/np.linalg.norm(v)*r
    w=np.cross(d,v)
    def q(i):return v*cos(i*2*pi/n)+w*sin(i*2*pi/n)
    for j in range(n):
        u,t=q(j),q(j+1)
        quad(start+u,start+t,end+t,end+u,col)
def drum(x,y,z,r,h,col,n=24):
    for j in range(n):
        a=2*pi*j/n;b=2*pi*(j+1)/n
        p=(x+r*cos(a),y+r*sin(a),z);q=(x+r*cos(b),y+r*sin(b),z)
        u=(*q[:2],z+h);v=(*p[:2],z+h)
        quad(p,q,u,v,col)
        quad(v,u,(x,y,z+h),(x,y,z+h),col)
def sign(text,x,y,z,h,col,back=False):
    font=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',36)
    b=font.getbbox(text)
    im=Image.new('L',(b[2]-b[0],b[3]-b[1]))
    ImageDraw.Draw(im).text((-b[0],-b[1]),text,font=font,fill=255)
    scale=h/im.height
    for i,row in enumerate(np.array(im)>100):
        edges=np.where(np.diff(np.r_[False,row,False]))[0]
        for a,e in zip(edges[::2],edges[1::2]):
            X=lambda k:x+(k-im.width*.5)*scale*(-1 if back else 1)
            t=z+h*.5-i*scale
            quad((X(a),y,t-scale),(X(e),y,t-scale),(X(e),y,t),(X(a),y,t),col)
# Pressurized core. Align the floor openings with the two stair flights.
for level in range(-2,4):
    z=.16+level*4
    for side in (-1,1):
        box(side*7.1,0,z-.13,9.8,24,.26,steel)
        for j in range(-5,6):
            box(side*6.85,j*2,z+.004,9.18,1.97,.008,ice if level==3 else (.21,.255,.27))
        box(side*2.46,1,z+.014,.056,8,.012,orange)
    box(0,-7.5,z-.13,4.4,9,.26,steel)
    box(0,8.5,z-.13,4.4,7,.26,steel)
    if level==-2:box(0,1,z-.14,4.4,8,.25,steel)
    # Modular pressure wall with inset portal belts.
    for side in range(4):
        a=side*pi/2
        def wall(x,y,Z,w,d,h,col):
            box(cos(a)*x-sin(a)*y,sin(a)*x+cos(a)*y,Z,w,d,h,col,a)
        for j in range(-4,4):
            X=3*j+1.5
            opening=abs(X)<2 and ((level==0 and side==0) or (level==-1 and side in (1,3)))
            window=level>=1 and (level==3 or j in [-3,-2,1,2])
            if opening:
                wall(X,-12,z+3.53,3,.65,.95,bone)
                if level==-1:
                    s=1 if X>0 else -1
                    wall(2.47*s,-12,z+1.527,1.06,.65,3.055,steel)
                    wall(2.37*s,-11.62,z+1.56,.72,.15,2.96,ice)
                    wall(2.07*s,-11.52,z+1.56,.079,.08,2.77,glow)
                continue
            if window:
                wall(X,-12,z+.4,3,.72,.8,steel)
                wall(X,-12,z+3.64,3,.72,.72,bone)
                wall(X-1.45,-12,z+2,.14,.51,2.6,steel)
                group=1
                wall(X,-12,z+2.04,2.99,.035,2.5,glass)
                group=0
                wall(X,-11.55,z+.84,3,.36,.085,ice)
                wall(X,-12.39,z+3.2,3,.09,.12,orange)
            else:
                wall(X,-12,z+2,3,.62,4,steel)
                wall(X,-11.66,z+2,2.94,.1,3.51,bone)
                wall(X,-11.58,z+.49,2.93,.06,.14,orange if level>=0 else brass)
                if level>=0:
                    wall(X,-12.35,z+2,2.94,.2,3.75,bone)
                    wall(X,-12.48,z+1.45,2.76,.085,2.35,ice)
                    for t in (-1,1):wall(X+t*1.24,-12.54,z+2,.06,.04,3.42,steel)
            wall(X,-11.42,z+3.61,2.35,.085,.075,lamp)
        if level>=0:
            wall(0,-12.1,z+3.95,25,1.24,.29,seal)
            wall(0,-12.74,z+3.83,24.8,.06,.1,orange)
            for j in [-12,-6,6,12]:
                wall(j,-12.48,z+2,.41,.59,3.65,steel)
                wall(j,-12.8,z+2,.23,.1,3.38,bone)
        for j in (-7,7):
            wall(j,-6,z+3.58,6,.29,.1,lamp)
            wall(j,-6,z+3.71,6.2,.49,.14,seal)
    for x in [-2.2,2.2]:
        for h in (.5,1.04):box(x,1,z+h,.07,8,.07,orange if h>1 else ice)
        for y in range(-3,6,2):box(x,y,z+.51,.06,.06,1.02,steel)
    for h in (.5,1.04):box(0,5,z+h,4.4,.06,.06,orange)
    for x in (-1.1,1.1):
        if (x<0 and level==3) or (x>0 and level==-2):
            box(x,-3,z+.97,2.2,.1,.14,orange)
    if level<3:
        box(0,4,z+1.9,4.4,2,.2,steel)
        for i in range(12):
            for side in (-1,1):
                h=(i+1)/6 if side<0 else 4-i/6
                box(side*1.1,-2.75+.5*i,z+h-.095,2.18,.51,.19,steel)
                box(side*1.1,-2.75+.5*i+.205*side,z+h+.005,2.16,.074,.01,glow)


        for side in (-1,1):
            for X in (side*.12,side*2.09):
                h0=z+1.02+(4 if side>0 else 0)
                h1=z+3.02
                pipe((X,-3.04,h0),(X,3.03,h1),.039,orange)
                for j in range(6):
                    y=-2.75+j
                    H=h0+(h1-h0)*(y+3)/6
                    pipe((X,y,H-1.04),(X,y,H),.022,ice)
        pipe((-.12,3,z+3.02),(.12,3,z+3.02),.039,orange)
        for x in (-1.7,1.7):box(x,4.77,z+2.32,.76,.08,.066,glow)
    # Central wayfinding pylons, storage, consoles, habitat bunks and hydroponics.
    title=['B2 UTILITIES','B1 HABITAT','00 ARRIVALS','01 SCIENCE','02 CONTROL','03 LOOKOUT'][level+2]
    box(0,5.15,z+2,4.5,.19,3.93,seal)
    sign(title,0,5.26,z+1.88,.31,lamp,True)
    for side in [-1,1]:
        box(side*3.23,-3.2,z+1.68,1.74,.19,3.36,seal)
        sign(['B2','B1','00','01','02','03'][level+2],side*3.23,-3.31,z+2.2,.68,glow)
        sign('UP' if side<0 and level<3 else 'DN' if side>0 and level>-2 else 'HUB',side*3.23,-3.31,z+1.39,.28,cyan)
        if level==3:continue
        for k in range(-2,3):
            if level==-1 and abs(k)<=1:continue
            y=k*3.3
            X=side*10.31
            box(X,y,z+.18,2.42,3.18,.36,seal)
            if level==-1:
                for j in range(2):
                    H=z+.45+j*1.47
                    box(X,y,H,2.41,3.14,.13,ice)
                    cushion(quad,X,y,H+.15,1.94,2.6,.24,(.18,.38,.39))
                    cushion(quad,X,y+.95,H+.32,1.7,.55,.16,bone)
                    box(X,y+1.52,H+.66,2.45,.1,1.32,steel)
                    box(X,y+1.45,H+1.14,1.44,.06,.06,glow)
            elif level==-2:
                drum(X,y,z+.34,.95,2.89,ice)
                for H in [.5,1,2.7,3.15]:drum(X,y,z+H,1,.11,brass)
            elif level==0:
                for j in [-1,0,1]:
                    box(X,y+j,z+1.61,2.3,.98,2.83,steel)
                    box(X-side*1.16,y+j,z+1.71,.04,.89,2.48,ice)
                    box(X-side*1.21,y+j,z+1.39,.066,.3,.17,seal)
                    box(X-side*1.25,y+j,z+1.44,.025,.11,.04,cyan)
            else:
                box(X,y,z+.97,2.5,3.12,.15,bone)
                box(X,y,z+1.64,.19,2.85,1.22,ink)
                for j in range(9):
                    box(X-side*.107,y-.4+.32*sin(j),z+1.19+.107*j,.03,1.3+.54*sin(j),.033,cyan if j%4 else amber)
    # Recessed ceiling utilities, ducts, pressure collars and tread guides.
    for s in (-1,1):
        for j in range(3):
            X=s*(4.35+.26*j)
            pipe((X,-11.55,z+3.48),(X,11.55,z+3.48),.082,brass if j==1 else steel)
        for j in range(-10,11,2):
            box(s*4.6,j,z+3.51,1.07,.078,.31,ice)
            box(s*6.86,j,z+3.655,9.25,.045,.12,steel)
        for j in range(4):
            box(s*1.98,-4.2-j*2,z+.012,.053,1.93,.015,orange)
        for j in [-1,1]:
            box(s*3.23+j*.807,-3.33,z+1.66,.038,.051,3.33,ice)
        box(s*3.23,-3.33,z+.87,1.46,.1,.049,orange)
        sign('COP / 01',s*3.23,-3.327,z+.62,.139,ice)
        box(s*3.23,-3.33,z+3.02,1.51,.08,.19,steel)
        box(s*3.23,-3.38,z+3.01,1.32,.05,.047,glow)
        # Pressure frame over each lower-level equipment bay.
        if level<3:
            for k in range(-2,3):
                if level==-1 and abs(k)<=1:continue
                y=k*3.3
                X=s*9.04
                box(X,y+1.54,z+1.85,.21,.17,3.69,ice)
                box(X,y,z+3.34,.29,3.21,.32,steel)
                box(X-s*.16,y,z+3.34,.05,1.34,.057,glow)
                if level==-1:
                    for H in [.45,1.92]:
                        box(X,y,z+H,.17,3.12,.19,ice)
                        box(X-s*.09,y-.93,z+H,.027,.46,.074,orange)
                        box(X,y-.8,z+H+.29,.13,1.39,.065,steel)
                        for a in range(7):box(X+.27*s,y+.64+a*.096,z+H+.7,.12,.073,1.31,(.17,.245,.275))
                        box(X,y-1.38,z+H+.67,.11,.17,.48,ink)
                        box(X-s*.068,y-1.38,z+H+.77,.036,.093,.081,cyan)
                if level==-2:
                    for j in (-1,1):
                        pipe((X,y+j*.78,z+.16),(X,y+j*.78,z+3.61),.087,orange if j<0 else ice)
                        for H in [.37,1.74,3.02]:drum(X,y+j*.78,z+H,.128,.097,steel,10)
                    box(X,y,z+1.42,.24,.93,.68,ink)
                    box(X-s*.131,y,z+1.56,.04,.69,.12,cyan)
    # Overhead trusses and central route lights.
    for y in (-10,-7,-4):
        box(0,y,z+3.53,5.6,.24,.25,seal)
        box(0,y,z+3.38,4.18,.15,.065,lamp)
    if level<3:
        for k in range(-3,4):
            box(2.42*k,10.4,z+.62,2.32,1.81,1.24,ice)
            box(2.42*k,9.47,z+.78,2.05,.05,.48,seal)
            box(2.42*k,9.43,z+.79,1.34,.02,.06,cyan)
# Roof, antennae, parapet.
box(0,0,16.38,25.4,25.4,.5,ice)
for i in [-1,1]:
    for k in range(4):
        box(i*7,k*4-6,16.97,6,3.5,.69,steel)
        for l in range(9):box(i*7,k*4-7.45+l*.36,17.34,5.79,.14,.09,ice)
drum(0,0,16.62,3.8,.79,bone)
for i in [-1,0,1]:
    drum(1.5*i,0,17.2,.09,6-abs(i)*2,steel)
    drum(1.5*i,0,23.2-abs(i)*2,.14,.23,amber)
# South lock. Four sliding leaves and a live three-digit pressure readout.
box(0,-15,.07,5,6.1,.18,steel)
box(0,-15,3.55,5.6,6.86,.51,bone)
for side in (-1,1):
    box(side*2.4,-15,1.79,.48,6,3.44,bone)
    for i in range(6):
        box(side*2.67,-12.5-i,1.76,.18,.81,3.45,ice)
        box(side*2.12,-12.5-i,2.76,.05,.81,.085,glow)
for k,y in enumerate([-18,-12]):
    for side in [-1,1]:
        box(side*2.02,y,1.75,1.42,.52,3.5,steel)
        box(side*1.41,y,1.6,.13,.64,3.2,orange)
        group=2+2*k+(side>0)
        box(side*.667,y,1.58,1.334,.24,2.91,seal)
        for s in [-1,1]:
            box(side*.667,y+.13*s,1.57,1.24,.047,2.7,ice)
            box(side*.667,y+.16*s,1.7,1.15,.035,.69,ink)
            box(side*.667,y+.18*s,1.7,.91,.025,.47,(.065,.19,.24))
            box(side*.667,y+.16*s,.58,1.22,.03,.24,orange)
            box(side*.12,y+.17*s,1.48,.045,.05,2.5,steel)
            for X in [.19,1.15]:
                for Z in [.37,1.08,2.27,2.79]:box(side*X,y+.174*s,Z,.058,.049,.058,seal)
            for Z in [.95,2.52]:
                box(side*.67,y+.171*s,Z,.76,.04,.105,steel)
                box(side*.67,y+.196*s,Z,.28,.022,.03,ice)
            box(side*.672,y+.177*s,2.32,.83,.044,.069,glow)
        group=0
    box(0,y,3.19,5.4,.63,.37,seal)
    for s in [-1,1]:
        back=s>0
        sign('OUTER  01' if not k else 'INNER  02',0,y+.331*s,3.19,.205,glow,back)
        x=-s*1.77
        box(x,y+.29*s,1.63,.74,.14,1.22,ink)
        sign('LOCK KPA',x,y+.37*s,2.04,.093,cyan,back)
        group=6+2*k
        sign('OPEN',x,y+.37*s,1.29,.121,lamp,back)
        group=7+2*k
        sign('SEAL',x,y+.37*s,1.29,.121,amber,back)
        group=0
        for i in range(3):
            for j in range(10):
                group=10+i*10+j
                sign(str(j),x-s*(i-1)*.216,y+.38*s,1.71,.288,cyan,back)
        group=40
        box(x,y+.374*s,1.12,.65,.02,.045,amber)
        group=41
        box(x,y+.374*s,1.12,.65,.02,.045,cyan)
        group=0
for x in [-2.67,2.67]:
    pipe((x,-18.38,.05),(x,-18.38,3.51),.103,orange)
    for z in [.35,1.22,2.65,3.45]:drum(x,-18.38,z,.14,.12,steel,12)
for j in range(8):
    box(0,-18.4-j*.162,.15-.018*j,3.7,.168,.028,steel)
    box(0,-18.46-j*.162,.169-.018*j,3.68,.031,.013,orange)
for x in [-1.6,0,1.6]:box(x,-15,3.25,.12,5.5,.07,lamp)
for side in (-1,1):
    for i in range(5):
        x=side*(4.2+i*1.54)
        box(x,-12.79,2.08,1.49,.39,3.81,ice)
        box(x,-13.02,2.12,1.34,.08,2.74,steel)
        for j in range(10):
            box(x,-13.09,1.02+j*.238,1.26,.16,.069,bone)
        box(x,-13.01,3.74,1.27,.14,.095,orange)
    pipe((side*3.17,-13.21,.14),(side*3.17,-13.21,6.81),.14,steel)
    for j in range(6):
        drum(side*3.17,-13.21,.24+j,.176,.17,brass,12)
    box(side*3.13,-16,3.94,.18,6.9,.21,steel)
    pipe((side*3.13,-19.34,3.96),(side*3.13,-13.09,6.12),.06,steel)
    box(side*2.97,-16,3.75,.19,6.8,.078,glow)
box(0,-16,3.99,6.6,7.12,.17,ice)
box(0,-19.57,3.96,6.69,.19,.31,orange)
box(0,-12.84,7.8,19,.22,2.25,ink)
sign('COPERNICUS',0,-12.97,7.83,1.48,bone)
box(0,-12.97,6.78,19,.06,.09,amber)
for side in [-1,1]:
    for k in range(9):
        box(side*2.56,-19-k*2,.13,.19,.48,.26,steel)
        box(side*2.56,-19-k*2,.28,.16,.42,.05,cyan)
# Station II: bake navigation bounds from the same dimensions as the geometry.
group=42
solids=[(0,0,12.6,12.6,16.7),(0,-15,2.8,3.35,3.9)]
rooms=[]

routes=[]
cuts=[]
def solid(x,y,w,d,h):
    solids.append((x,y,w/2,d/2,h))
def cabinet(x,y,w,d,h):
    solid(x,y,w,d,h)
def bay(x,y,w,d,h,label,ports,kind):
    a,b=w/2,d/2
    global group
    hangar=kind=='hangar'
    rooms.append((x,y,a,b,h))
    box(x,y,-.08 if hangar else .045,w,d,.19 if hangar else .23,steel)
    box(x,y,h,w+.6,d+.6,.42,ice)
    for j in range(int(w/3)):
        X=x-a+(j+.5)*w/int(w/3)
        box(X,y,h+.28,w/int(w/3)-.09,d-.2,.21,bone)
        box(X,y,h-.45,.28,d,.49,seal)
        box(X,y,h-.73,.16,d*.74,.09,lamp)
    for side in 'NSEW':
        ns=side in 'NS'
        signum=1 if side in 'NE' else -1
        span=a if ns else b
        def panel(u,z,length,t,height,c,off=0):
            v=signum*((b if ns else a)+off)
            box(x+(u if ns else v),y+(v if ns else u),z,length if ns else t,t if ns else length,height,c)
        def wall(lo,hi):
            if hi-lo<.01:return
            u=(hi+lo)/2
            panel(u,h/2,hi-lo,.42,h,steel)
            v=signum*(b if ns else a)
            solid(x+(u if ns else v),y+(v if ns else u),hi-lo if ns else .46,.46 if ns else hi-lo,h)
            count=max(1,round((hi-lo)/3))
            L=(hi-lo)/count
            for j in range(count):
                t=lo+L*(j+.5)
                panel(t,h*.49,L-.08,.17,h*.89,bone,.287)
                panel(t,h*.72,L-.095,.08,.38,orange,.4)
                panel(t,h*.39,L-.21,.07,h*.38,ice,.39)
                panel(t,h*.47,L-.09,.09,h*.88,ice,-.247)
                panel(t,.55,L-.13,.08,.13,orange,-.32)
                panel(t,h*.83,L-.35,.11,.09,lamp,-.34)
                panel(t-L/2+.09,h*.46,.12,.22,h*.91,seal,-.33)
        if side in ports:
            u=ports[side]
            r=10 if hangar and side=='W' else 2
            top=10 if r==10 else 3.19
            wall(-span,u-r);wall(u+r,span)
            panel(u,(h+top)/2,2*r,.43,h-top,steel)
            for s in [-1,1]:
                panel(u+s*(r+.18),top/2,.35,.98,top,seal)
                panel(u+s*(r+.18),top/2,.097,.08,top*.91,cyan,.54)
            panel(u,top+.19,2*r,.54,.24,orange)
        else:wall(-span,span)
    box(x,y-b-.55,h-.99,min(w-.7,18),.26,1.34,ink)
    sign(label,x,y-b-.697,h-.97,.76,lamp)
    # Twin service aisles leave the main cross clear.
    if hangar:return
    group=46
    for s in [-1,1]:
        box(x+s*2,y,.174,.068,d-.9,.018,orange)
        box(x,y+s*2,.175,w-.91,.07,.02,orange)
    # Quarter-height partitions and workstation islands along the lateral aisles.
    for t in (-1,1):
        for s in (-1,1):
            X=x+s*4.6;Y=y+t*6.15
            cabinet(X,Y,3.16,3,1.36)
            box(X,Y, .31,2.88,1.34,.29,seal)
            for u in (-1,1):
                box(X+u*1.17,Y,.65,.19,1.21,.91,steel)
                box(X+u*1.17,Y,.83,.21,1.23,.11,orange)
            box(X,Y,1.044,3.12,1.48,.128,bone)
            box(X,Y,1.125,2.97,1.37,.042,seal)
            if kind=='crew':
                for u in (-1,1):
                    for v in (-1,1):
                        drum(X+u*.85,Y+v*1.21,.16,.13,.49,steel)
                        drum(X+u*.85,Y+v*1.21,.65,.305,.14,(.12,.31,.36))
                        drum(X+u*.85,Y+v*.32,1.15,.105,.21,bone)
                        drum(X+u*.85,Y+v*.32,1.36,.111,.036,orange)
                box(X,Y,1.17,.47,.61,.044,steel,.19)
                box(X,Y,1.199,.414,.536,.018,ink,.19)
                for j in range(5):
                    box(X+.051-.019*j,Y-.19+.09*j,1.213,.234,.024,.01,cyan if j==1 else bone,.19)
            elif kind=='farm':
                for k in range(5):
                    drum(X-1.1+.55*k,Y,1.15,.22,.34,brass)
                    for l in (-1,1):
                        pipe((X-1.1+.55*k,Y,1.48),(X-1.1+.55*k+.13*l,Y+l*.19,1.83),.102,(.17,.41,.16))
            elif kind=='lab':
                # Sample cassette with core fragments and a portable analyzer.
                box(X,Y+.31*t,1.164,.43,.47,.035,steel)
                for j in range(3):
                    C=X-.131+j*.131
                    pipe((C,Y+.16*t,1.224),(C,Y+.45*t,1.224),.043,[bone,brass,ice][j],10)
                box(X,Y-.32*t,1.17,.39,.43,.048,orange)
                box(X,Y-.32*t,1.198,.347,.38,.015,ink)
                for j in range(5):
                    box(X-.055,Y+t*(-.22-.046*j),1.21,.154+.016*j,.013,.01,cyan if j==0 else ice)
                # Removable instrument trays, vented side covers and sample readers.
                for side in (-1,1):
                    box(X+side*1.26,Y,.707,.056,1.14,.476,steel)
                    for row in range(6):
                        box(X+side*1.292,Y,.565+.052*row,.016,.81,.023,ink)
                    for col in (-1,0,1):
                        px=X+col*.72
                        box(px,Y+side*.58,.71,.698,.094,.483,ice)
                        box(px,Y+side*.637,.848,.4,.042,.052,seal)
                        box(px,Y+side*.666,.841,.315,.038,.027,bone)
                        box(px-.235,Y+side*.637,.566,.12,.025,.036,orange)
                for col in (-1,1):
                    for j in range(12):
                        v=.05+.18*abs(sin(j*.51+col))
                        box(X+col*.74-.282+j*.05,Y-t*.29,1.355+v*.5,.032,.019,v,cyan if j<9 else amber)
                for k in (-1,1):
                    box(X+k*.74,Y+t*.17,1.54,.94,.77,.78,ice)
                    box(X+k*.74,Y-t*.24,1.55,.76,.084,.51,ink)
                    for j in range(4):
                        drum(X+k*.74-.24+j*.16,Y-t*.52,1.15,.046,.34,cyan if j==0 else brass)
                    box(X+k*.74,Y-t*.294,1.73,.44,.036,.044,glow)
            else:
                box(X,Y+t*.35,1.58,2.81,.21,.89,ink)
                for j in range(25):
                    h=.12+.44*abs(sin(j*.37+x))
                    box(X-1.2+j*.1,Y+t*.227,1.29+h/2,.065,.04,h,cyan if j<19 else amber)
                box(X,Y-t*.39,1.18,1.47,.39,.051,steel)
                for j in range(4):box(X,Y-t*(.26+j*.083),1.215,1.28,.055,.029,ice)
            # Rail-mounted terminal labels face the centre aisle.
            box(X,y+t*(b-.61),2.27,4.62,.23,1.02,seal)
            sign(label,X,y+t*(b-.74),2.27,.324,lamp,t<0)
    for j in range(-2,3):
        box(x+j*1.4,y, h-.82,1.18,d-1,.064,steel)
    for s in (-1,1):
        for j in (-1,1):
            X=x+s*(a-2.22);Y=y+j*(b/2+.77)
            for u in (-1,1):
                for v in (-1,1):
                    box(X+u*1.39,Y+v*2.47,1.84,.122,.128,3.38,seal)
            box(X,Y,3.56,3.08,5.06,.16,steel)
            box(X,Y,3.45,1.92,4.62,.073,lamp)
            if kind=='crew':
                box(X+s*1.455,Y,2,.12,4.94,2.87,ice)
                for H in (1.05,2.22):
                    box(X,Y,H,2.84,.11,1.35,steel)
                    box(X-s*1.44,Y,H,.1,4.94,.075,orange)
            if kind=='farm':
                for H in (1.52,2.57,3.62):
                    box(X,Y,H,2.89,.122,.145,steel)

    for s in [-1,1]:
        for t in [-1,1]:
            X=x+s*(a-2.22)
            Y=y+t*(b/2+.77)
            cabinet(X,Y,3.12,5.23,2.6)
            box(X,Y,.41,3.12,5.23,.49,seal)
            if kind=='crew':
                for z in [.68,1.85]:
                    box(X,Y,z,3.06,5,.16,bone)
                    for j in [-1,1]:
                        box(X,Y+j*1.25,z+.18,2.63,1.92,.23,(.13,.34,.39))
                        box(X+s*.92,Y+j*1.25,z+.34,.59,1.76,.13,ice)
                    box(X+s*1.33,Y,z+.87,.1,4.9,.06,glow)
            elif kind=='farm':
                for z in [.69,1.74,2.79]:
                    box(X,Y,z,3,5.14,.16,steel)
                    for j in range(7):
                        for k in [-1,1]:
                            box(X+k*.67,Y-2.11+j*.701,z+.27,1.18,.51,.41,(.14,.36+.032*j,.14),.09*k)
                    box(X,Y,z+.82,.53,5,.08,lamp)
            else:
                box(X,Y,1.02,3.12,5.22,.76,ice)
                box(X+s*.91,Y,2.08,.65,5,1.47,ink)
                for j in range(6):
                    box(X+s*.57,Y-2+j*.8,2.07,.056,.72,1.15,seal)
                    for k in range(5):
                        box(X+s*.53,Y-2+j*.8,1.79+k*.14,.037,.25+.31*abs(sin(k+j)),.041,cyan if k else amber)
                    box(X-s*.38,Y-2+j*.8,1.46,.94,.66,.12,bone)
    group=42
    for s in [-1,1]:
        for i in range(4):
            box(x+s*(a-1.3),y-3+i*2,h+.81,1.73,1.75,.81,steel)
            for j in range(5):box(x+s*(a-1.3),y-3.64+i*2+j*.32,h+1.25,1.55,.13,.09,bone)
bay(85,45,32,20,6,'01   CREW',{'S':0},'crew')
bay(85,0,32,20,6,'02   SCIENCE',{'W':0,'N':0,'S':0},'lab')
bay(85,-45,32,20,6,'03   GROWTH',{'N':0},'farm')
bay(-110,95,60,48,14,'04   FLIGHT DECK',{'W':0,'S':14},'hangar')
bay(40,90,24,20,6,'05   COMMS',{'S':0},'ops')
bay(0,-150,24,20,6,'06   PROCESS',{'W':0},'ops')
bay(-90,-150,24,20,6,'07   STORAGE',{'E':0},'ops')
bay(230,-190,24,20,6,'08   POWER',{'W':0},'ops')
# Service gantry, tie-downs and flight line. Door panels slide into outside pockets.
for s in [-1,1]:
    box(-110,95+s*19,9.8,59,.52,.64,orange)
    box(-110,95+s*8,.033,58,.13,.024,glow)
    for j in range(8):
        X=-134+j*6
        box(X,95+s*10,.032,3,.16,.025,orange)
        for k in [-1,1]:drum(X,95+s*7+k*.34,.019,.11,.026,ice,12)
    for j in range(5):
        X=-133+7*j;Y=95+s*20
        cabinet(X,Y,5,4,3.7)
        box(X,Y,1.8,5,4,3.6,steel)
        for k in range(6):box(X-2+k*.8,Y-s*2.04,1.85,.66,.1,3.16,ice)
        box(X,Y-s*2.13,2.8,4.78,.09,.24,orange)
    group=43+(s>0)
    box(-140.61,95+s*5,5,1,10,10,seal)
    for j in range(8):
        for face in [-1,1]:
            box(-140.61+face*.56,95+s*5,.63+1.25*j,.15,9.91,1.18,ice if j!=2 else orange)
            box(-140.61+face*.66,95+s*.32,.63+1.25*j,.065,.14,.86,amber)
    group=42
    for face in [-1,1]:
        box(-140+face*.63,95+s*10.98,1.52,.39,1.18,1.01,ink)
        box(-140+face*.84,95+s*10.98,1.51,.051,.85,.59,cyan)
box(-114,95,10.43,1.35,40,.79,orange)
box(-114,96,9.72,2.4,3.41,.76,steel)
for j in [-1,1]:pipe((-114+j*.27,96,9.4),(-114+j*.27,96,7.2),.044,ink)
box(-114,96,7.1,1.2,.61,.49,orange)
# Centre lines, linked junctions and covered ramp exits. ENU metres.
def passage(x,y,X,Y,mode=0):
    L=abs(X-x)+abs(Y-y)
    dx,dy=(X-x)/L,(Y-y)/L
    routes.append((x,y,dx,dy,L,mode))
    def panel(t,u,z,w,d,h,c):
        box(x+dx*t-dy*u,y+dy*t+dx*u,z,w if dx else d,d if dx else w,h,c)
    def point(t,u,z):return (x+dx*t-dy*u,y+dy*t+dx*u,z)
    def rise(t):return .16 if mode==2 else -3.84+(max(0,t-L+16)*.25 if mode else 0)
    flat=L-16 if mode==1 else L
    z=rise(0)
    panel(flat*.5,0,z-.12,flat,4.14,.24,steel)
    panel(flat*.5,0,z+3.32,flat,4.5,.26,bone)
    for s in [-1,1]:
        panel(flat*.5,s*2.08,z+1.6,flat,.24,3.2,ice)
        panel(flat*.5,s*1.88,z+.39,flat,.13,.095,orange)
        panel(flat*.5,s*1.41,z+.014,flat,.085,.018,cyan)
        panel(flat*.5,s*1.56,z+2.91,flat,.25,.31,seal)
        panel(flat*.5,s*1.56,z+2.74,flat,.16,.046,lamp)
    if mode:
        run=16 if mode==1 else L
        cx,cy,_=point(L-run/2,0,0)
        w,d=(run,4.57) if dx else (4.57,run)
        solid(cx,cy,w,d,3.74)
        if mode==1:
            cuts.append((cx,cy,w/2 if dx else 2.12,d/2 if dy else 2.12))
            panel(L-8,0,3.53,16,4.64,.42,bone)
            panel(L-16,0,1.53,.22,4.4,3.62,ice)
            for s in [-1,1]:
                panel(L-8,s*2.08,-.2,16,.26,7.3,bone)
                pipe(point(L-16,s*1.79,-2.79),point(L,s*1.79,1.21),.057,orange)
            for j in range(32):
                t=L-16+.5*j
                panel(t+.25,0,rise(t+.5)-.11,.5,4,.22,steel)
                panel(t+.043,0,rise(t+.5)+.007,.08,3.77,.012,glow)
            panel(L-8,0,3.23,15.8,.38,.11,lamp)
        for t in range(2,run,3):
            panel(L-t,0,3.79,.24,4.79,.21,steel)
            for s in [-1,1]:panel(L-t,s*2.29,1.84,.24,.24,3.75,steel)
    for t in range(2,flat,5):
        panel(t,0,z+3.04,.24,3.88,.24,steel)
        for s in [-1,1]:
            panel(t,1.86*s,z+1.58,.19,.18,3.1,seal)
            panel(t,1.75*s,z+2,.11,.056,1.28,glow)
def junction(x,y,closed,label):
    routes.append((x-2,y,1,0,4,0))
    box(x,y,-3.96,4,4,.24,steel)
    box(x,y,-.51,4,4,.28,bone)
    for side in closed:
        dx,dy={'N':(0,1),'S':(0,-1),'E':(1,0),'W':(-1,0)}[side]
        box(x+dx*2,y+dy*2,-2.24,4 if dy else .21,4 if dx else .21,3.2,steel)
    box(x,y,-.99,3.77,.23,.55,ink)
    sign(label,x,y-.133,-.99,.23,lamp)
    sign(label,x,y+.133,-.99,.23,lamp,True)
passage(12,0,38,0);junction(40,0,'S','HABS  /  COMMS')
passage(42,0,69,0,1);passage(40,2,40,80,1)
passage(85,10,85,35,2);passage(85,-10,85,-35,2)
passage(-12,0,-44,0);junction(-46,0,'N','HANGAR  /  PLANT')
passage(-48,0,-94,0);junction(-96,0,'WS','04   HANGAR')
passage(-96,2,-96,71,1)
passage(-46,-2,-46,-148);junction(-46,-150,'','07   /   06')
passage(-48,-150,-78,-150,1);passage(-44,-150,-12,-150,1)
passage(-46,-152,-46,-188);junction(-46,-190,'WS','08   REACTOR')
passage(-44,-190,218,-190,1)
# Isolation shutter between the pressure corridor and vehicle bay.
group=45
box(-96,71,.16+1.53,4.04,.28,3.06,steel)
for s in [-1,1]:
    for j in range(6):box(-96,71+s*.161,.43+j*.506,3.91,.055,.44,ice if j!=3 else orange)
    sign('SEALED',-96,71+s*.205,1.94,.34,ink,s>0)
group=42
for s in (-1,1):
    box(-96+s*2.33,71.62,1.55,.54,.41,1.12,steel)
    box(-96+s*2.33,71.85,1.55,.39,.08,.57,cyan)
    # Freestanding service carts along the back bulkhead.
    for k in range(3):
        X=-84;Y=95+s*(4+4*k)
        cabinet(X,Y,3,2.84,2.2)
        box(X,Y,1.2,2.97,2.8,2.11,seal)
        for j in range(5):
            box(X-1.51,Y,.46+.368*j,.12,2.64,.33,orange if j==4 else steel)
            box(X-1.59,Y,.5+.368*j,.072,1.52,.064,ice)
    for j in range(6):
        X=-134+j*8
        box(X,95+s*22.9,6,.46,.81,12,steel)
        box(X,95+s*22.43,6,.28,.17,4.2,glow)
        pipe((X,95+s*22.9,10.3),(X,95+s*19.4,13.32),.14,ice)
    for j in range(3):
        pipe((-139,95+s*22.71,4.65+j*.37),(-81,95+s*22.71,4.65+j*.37),.122,orange if j==2 else bone)
    for j in range(8):
        X=-136+j*7
        box(X,95+s*14,.037,5.7,.13,.021,orange)
box(-110,118.39,6.88,18,.19,3.7,seal)
sign('BAY 04',-110,118.27,6.87,2.61,lamp)
# Repeated visual references at walking height along long underground runs.
for x,y,dx,dy,L,mode in routes:
    if mode==2:continue
    for t in range(7,L-(17 if mode else 2),12):
        for s in (-1,1):
            def wallbox(v,z,w,h,c):
                box(x+dx*t-dy*s*v,y+dy*t+dx*s*v,z,w if dx else .046,.046 if dx else w,h,c)
            wallbox(1.91,-2.21,2.33,1.79,steel)
            wallbox(1.874,-2.19,2.11,1.58,bone)
            wallbox(1.838,-2.66,2.01,.125,orange)
            wallbox(1.837,-1.68,1.79,.174,ink)
            wallbox(1.794,-1.68,1.43,.05,cyan)
            pipe((x+dx*(t-2)-dy*s*1.83,y+dy*(t-2)+dx*s*1.83,-2.9),
                 (x+dx*(t+2)-dy*s*1.83,y+dy*(t+2)+dx*s*1.83,-2.9),.037,brass)
# Floating labels fixed to the B1 portal lintels, facing arriving walkers.
for s,label in [(-1,'04  HANGAR  /  PLANT'),(1,'01-03  HAB  /  COMMS')]:
    box(s*8.6,0,-1.02,.22,4.32,.54,seal)
    start=len(groups[group])
    sign(label,0,0,-1.01,.219,lamp)
    data=np.frombuffer(groups[group],dtype='<f4',offset=start).reshape(-1,12)
    data[:,1]=-s*data[:,0];data[:,0]=s*8.47
    data[:,3]=-s;data[:,4]=0
    del data
# Thermal storage, processing equipment and remote radiator banks.
for x,y in [(-90,-150),(0,-150),(230,-190)]:
    for j in range(4):
        X=x-9+j*6;Y=y+16
        solid(X,Y,5,5,9)
        drum(X,Y,-.13,2.47,8.7,bone)
        for z in [.48,3,6,8.55]:drum(X,Y,z,2.57,.23,orange if z==6 else steel)
        drum(X,Y,8.77,.8,.42,ice)
        pipe((X,Y,9.18),(X,y+4,9.18),.17,steel)
        pipe((X,y+4,9.18),(X,y+4,6),.17,steel)
for j in range(7):
    X=250+j*4
    solid(X,-190,.59,26,8)
    box(X,-190,4,.41,26,8,steel)
    for t in range(12):box(X,-201+t*2,4,.46,1.89,7.62,ink)
# Photovoltaic strings. Each row has walkable aisles.
for j in range(6):
    Y=95+j*14
    for i in range(10):
        X=119+i*12
        solid(X,Y,11.5,8,3)
        for s in [-1,1]:box(X+s*4,Y,1.15,.32,.38,2.42,ice)
        box(X,Y,2.42,11.5,8,.23,steel)
        for k in range(6):
            for t in [-1,1]:box(X-4.75+k*1.9,Y+t*2,2.57,1.81,3.89,.091,(.038,.075,.153))
# Tracking dishes and perimeter beacon towers.
for x,y,z in [(40,90,6),(-300,215,0),(270,-40,0)]:
    if not z:solid(x,y,7,7,16)
    drum(x,y,z,3.41,1.11,steel)
    drum(x,y,z+1,1.06,5.68,bone)
    drum(x,y,z+6.5,1.51,.32,orange)
    drum(x,y,z+6.8,.53,.09,steel)
    # Separate skins and close the aperture edge. The hub ends below
    # the collecting surface so its flat cap cannot pierce the parabola.
    def dish(a,r,back=False):
        return (x+r*cos(a),y+r*sin(a),z+7+.11*r*r-(.145 if back else 0))
    for j in range(48):
        a=j*pi/24;b=(j+1)%48*pi/24
        face=bone if (j//3)%2 else ice
        for back in (False,True):
            for k in range(10):
                r=k*.5
                A,B=(b,a) if back else (a,b)
                quad(dish(A,r,back),dish(A,r+.5,back),dish(B,r+.5,back),
                     dish(B,r,back) if k else dish(B,.5,back),steel if back else face)
        quad(dish(a,5,True),dish(b,5,True),dish(b,5),dish(a,5),seal)
        if j%12==0:pipe(dish(a,5),(x,y,z+12),.056,steel)
    drum(x,y,z+12,.27,.63,amber)
# Refractory hexagonal tile beds and flush painted landing targets.
for i,Y in enumerate([135,35,-65]):
    X=-240
    drum(X,Y,-.21,32,.269,seal,96)
    for j in range(-14,15):
        for k in range(-12,13):
            u=j*2.25;v=(k+.5*(j%2))*2.598
            if u*u+v*v<30.8**2:
                t=.234+.017*((j*17+k*7)%4)
                drum(X+u,Y+v,.058,1.478,.029,(t,t+.017,t+.024),6)
    for k in range(96):
        a=k*pi/48
        for r,w,c in [(22,.61,bone),(29,.38,orange)]:
            box(X+r*cos(a),Y+r*sin(a),.103,r*.064,w,.021,c,a+pi/2)
        if k%4==0:
            box(X+32*cos(a),Y+32*sin(a),.15,5.8,.42,.28,steel,a+pi/2)
            box(X+32*cos(a),Y+32*sin(a),.34,4.1,.22,.12,cyan if k%12 else amber,a+pi/2)
    for s in [-1,1]:box(X+s*5,Y,.118,1.59,16,.04,bone)
    box(X,Y,.118,8.41,1.55,.04,bone)
    for k in range(i+1):box(X-1.7*i+k*3.4,Y-15,.123,1.43,5.6,.05,orange)
    solid(-204,Y,3,8,3)
    box(-204,Y,1.46,3,8,3.07,steel)
    box(-204,Y,3.07,3.3,8.3,.24,orange)
    sign('PAD 0'+str(i+1),-204,Y-4.03,1.63,.46,lamp)
    for s in [-1,1]:
        for j in range(4):
            box(-204+s*1.56,Y-3+j*2,1.4,.16,1.83,2.35,ice)
        drum(-204,Y+s*3,3.19,.13,1.2,amber)
for i in range(16):
    for y in (-32,-45):
        box(-180+i*11,y,.51,.35,.35,1.1,steel)
        box(-180+i*11,y,1.05,.42,.42,.18,glow)
def arr(t,n,data):
    return 'inline constexpr '+t+' '+n+'[]={\n'+''.join('    {'+','.join(f'{v:.7g}' for v in row)+'},\n' for row in data)+'};\n'
header='// Generated by copernicus.py. Dimensions in metres.\n'
Path('src/world/planetary/station_layout.inl').write_text(header+arr('Module','modules',solids)+arr('Module','rooms',rooms)+arr('Route','routes',routes))
Path('shaders/terrain/station_cuts.hlsli').write_text(header+'bool stationCut(float2 p){\n p*=.997988;\n return '+' ||\n '.join(f'all(abs(p-float2({x},{y}))<float2({w+.18},{d+.18}))' for x,y,w,d in cuts)+';\n}\n')
# Clip coplanar rectangular panels at cook time. Later panels take precedence.
# Remove both faces at shared internal boundaries. Never merge moving groups.
def trim_panels(data):
    mesh=np.frombuffer(data,dtype='<f4').reshape(-1,6,12)
    planes=defaultdict(list)
    out=bytearray()
    for q in mesh:
        axis=int(np.argmax(abs(q[0,3:6])))
        p=q[:,:3].astype(float)
        b,c=(axis+1)%3,(axis+2)%3
        if (np.ptp(p[:,axis])>1e-5 or len(np.unique(p[:,b]))!=2 or len(np.unique(p[:,c]))!=2
            or len(np.unique(p,axis=0))!=4):
            out.extend(q.tobytes())
            continue
        planes[axis,round(p[0,axis],5)].append((p[:,b].min(),p[:,b].max(),p[:,c].min(),p[:,c].max(),q))
    def cut(r,t):
        x,X,y,Y,q=r
        l,h,s,u=max(x,t[0]),min(X,t[1]),max(y,t[2]),min(Y,t[3])
        if h-l<.00001 or u-s<.00001:return [r]
        return [(a,b,c,d,q) for a,b,c,d in [(x,l,y,Y),(h,X,y,Y),(l,h,y,s),(l,h,u,Y)]
                if b-a>.00001 and d-c>.00001]
    for (axis,z),items in planes.items():
        b,c=(axis+1)%3,(axis+2)%3
        for i,r in enumerate(items):
            pieces=[r]
            for j,t in enumerate(items):
                if j==i or (j<i and r[4][0,axis+3]*t[4][0,axis+3]>0):continue
                if t[1]<=r[0] or t[0]>=r[1] or t[3]<=r[2] or t[2]>=r[3]:continue
                pieces=[p for part in pieces for p in cut(part,t)]
                if not pieces:break
            for x,X,y,Y,q in pieces:
                if (x,X,y,Y)!=r[:4]:
                    q=q.copy()
                    q[:,b]=np.where(q[:,b]==r[0],x,X)
                    q[:,c]=np.where(q[:,c]==r[2],y,Y)
                out.extend(q.tobytes())
    return out
for part in (0,2,3,4,5,42,46):
    groups[part]=trim_panels(groups[part])
# Deep tunnel triangles are occluded in exterior views.
tri=np.frombuffer(groups[42],dtype='<f4').reshape(-1,3,12)
buried=tri[:,:,2].max(axis=1)<-.28
groups[47]=tri[buried].tobytes()
groups[42]=tri[~buried].tobytes()
out=Path('data/moon/copernicus.mesh')
with out.open('wb') as f:
    for i in range(48):
        f.write(struct.pack('<I',len(groups[i])//48))
    for i in range(48):f.write(groups[i])
print(out,out.stat().st_size)
bake(False)

