"""Jezero / Meridian. Generate the ten ENU draw batches and shared collision layout."""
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
    params=(*(k/l for k in n),0,0,*col[:3],col[3] if len(col)>3 else (-14 if group in (6,7) else -12))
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
import random
rng=random.Random(304)
earth=(.61,.247,.126)
clay=(.82,.44,.24)
chalk=(.86,.743,.54)
jade=(.028,.235,.212)
lake=(.018,.105,.127)
cork=(.41,.162,.07,-16)
oak=(.61,.327,.149,-16)
graphite=(.046,.036,.043)
bronze=(.51,.237,.078)
honey=(1,.61,.26,-13)
mint=(.36,1,.74,-13)
cream=(.96,.761,.445,-13)
red=(.66,.093,.044)
fabric=(.196,.408,.334)
F=.14
props=[];walls=[]
def obstacle(x,y,w,d,z=F):
    props.append((x,y,w/2,d/2,z))
def block(x,y,w,d,h):
    walls.append((x,y,w/2,d/2,h))
def ring(x,y,r,z,w,h,c,n=64,start=0,end=2*pi):
    def pt(a,d,t):return x+d*cos(a),y+d*sin(a),t
    for j in range(n):
        a=start+(end-start)*j/n;b=start+(end-start)*(j+1)/n
        q=[pt(t,d,k) for k in (z,z+h) for d,t in [(r,a),(r,b),(r-w,b),(r-w,a)]]
        for i in (0,2):quad(q[i],q[i+1],q[i+5],q[i+4],c)
        quad(*q[4:],c);quad(*q[3::-1],c)
def soffit(x,y,z,r):
    pipe((x,y,z),(x,y,z+.81),.019,bronze)
    drum(x,y,z,r,.105,cream)
    ring(x,y,r+.026,z+.06,.047,.113,bronze,24)
def tablet(x,y,z,w,h):
    box(x,y,z,w,.097,h,lake)
    for k in range(13):
        v=h*rng.uniform(.1,.61)
        box(x-w*.436+w*k*.061,y-.056,z-h*.34+v/2,w*.042,.022,v,mint if k<9 else honey)
    box(x,y-.065,z+h*.362,w*.9,.023,.021,cream)
def stencil(t,x,y,z,h,c,angle=0):
    k=len(groups[group]);sign(t,0,0,z,h,c)
    v=np.frombuffer(groups[group],dtype='<f4',offset=k).reshape(-1,12)
    v[:,1]=y+v[:,0]*sin(angle);v[:,0]=x+v[:,0]*cos(angle)
    v[:,3]=sin(angle);v[:,4]=-cos(angle)
def plant(x,y,z,H):
    # Branch skeleton and folded leaves of a small citrus tree.
    r=.22*H
    drum(x,y,z,r,H*.21,earth,18)
    ring(x,y,r*1.04,z+.18*H,.052,H*.046,chalk,24)
    drum(x,y,z+.211*H,r*.9,.02,graphite,16)
    pipe((x,y,z+.2*H),(x,y,z+.73*H),.029*H,cork,7)
    for j in range(11):
        a=2.4*j
        t=z+H*(.56+.037*j)
        u=x+cos(a)*H*.24;v=y+sin(a)*H*.24
        pipe((x,y,t-.24*H),(u,v,t),.011*H,cork,5)
        for k in range(11):
            b=k*2.4;D=H*rng.uniform(.08,.20)
            leaf=(.045+.15*rng.random(),.18+.23*rng.random(),.036+.052*rng.random())
            def tip(f,g,d):return (u+D*(cos(b)*f-sin(b)*g),v+D*(sin(b)*f+cos(b)*g),t+D*d)
            p=tip(0,0,0);end=tip(1,0,rng.uniform(-.49,.69))
            for side in [-1,1]:
                q=[p,tip(.39,side*.29,.37),end,tip(.44,0,.22)]
                quad(*q,leaf);quad(*q[::-1],leaf)
        if j%3==0:drum(u,v,t-.075,.052,.093,orange,7)
def cafe(x,y,z):
    obstacle(x,y,3.15,3.15,z)
    drum(x,y,z,.35,.072,bronze)
    drum(x,y,z,.115,.77,lake)
    drum(x,y,z+.766,.89,.093,oak,36)
    for k in range(4):
        a=k*pi/2
        u=x+1.27*cos(a);v=y+1.27*sin(a)
        for side in [-1,1]:box(u-side*sin(a)*.21,v+side*cos(a)*.21,z+.23,.39,.055,.46,cork,a)
        cushion(quad,u,v,z+.48,.5,.57,.111,fabric,a)
        box(u+.24*cos(a),v+.24*sin(a),z+.72,.081,.564,.48,jade,a)
        # Ceramic place settings, coffee and folded linen.
        cx=x+.61*cos(a);cy=y+.61*sin(a)
        drum(cx,cy,z+.86,.078,.112,chalk,16)
        drum(cx,cy,z+.972,.066,.002,(.115,.059,.028),16)
        box(cx-.082*sin(a),cy+.082*cos(a),z+.918,.043,.061,.056,bronze,a)
        if k%2==0:
            box(cx+.23*sin(a),cy-.23*cos(a),z+.864,.25,.158,.009,fabric,a)
            box(cx+.23*sin(a),cy-.23*cos(a),z+.875,.18,.019,.013,bronze,a)
    drum(x,y,z+.86,.129,.197,earth)
    for k in range(4):pipe((x,y,z+1),(x+.16*cos(k*1.6),y+.16*sin(k*1.6),z+1.24),.027,fabric)
def bench(x,y,z,w):
    obstacle(x,y,w,.94,z)
    box(x,y,z+.18,w,.77,.36,cork)
    box(x,y+.385,z+.58,w,.17,.69,jade)
    for j in range(int(w)):
        u=x-w/2+(j+.5)*w/int(w)
        cushion(quad,u,y,z+.429,w/int(w)-.017,.713,.141,fabric)
        cushion(quad,u,y+.271,z+.72,w/int(w)-.02,.17,.454,fabric)
# Meridian House, south-facing glass fan and swept terracotta sunshades.
for z in (F,5+F,10.54):
    c=oak if z<10 else clay
    for j in range(80):
        a=pi+j*pi/80;b=a+pi/80
        def P(t,h):return 15*cos(t),15*sin(t),h
        quad((0,0,z),P(a,z),P(b,z),P(b,z),c)
        quad(P(a,z-.34),P(b,z-.34),P(b,z),P(a,z),earth)
        quad((0,0,z-.34),P(b,z-.34),P(a,z-.34),P(a,z-.34),chalk)
    ring(0,0,15.69,z-.33,.74,.39,earth,80,pi,2*pi)
    ring(0,0,15.71,z-.222,.063,.067,honey,80,pi,2*pi)
    if z<10:
        ring(0,0,15.07,z,.42,.58,lake,80,pi,2*pi)
        ring(0,0,15.23,z+.51,.64,.13,bronze,80,pi,2*pi)
        ring(0,0,14.54,z+.028,.065,.012,honey,80,pi,2*pi)
for j in range(81):
    a=pi+j*pi/80
    if j%5==0:
        pipe((15*cos(a),15*sin(a),0),(15*cos(a),15*sin(a),10.65),.13,bronze,10)
        pipe((15.94*cos(a),15.94*sin(a),-.15),(16.04*cos(a),16.04*sin(a),5.04),.095,earth)
        pipe((16.04*cos(a),16.04*sin(a),5.04),(15.21*cos(a),15.21*sin(a),10.53),.091,earth)
    if j==80:break
    group=1
    for z in (F,5+F):
        top=5.08 if z>5 else 4.99
        quad(P(a,z+.55),P(a+pi/80,z+.55),P(a+pi/80,z+top),P(a,z+top),glass)
    group=0
for j in range(4):ring(0,0,16.9-.23*j,10.52+.21*j,1.96,.18,clay if j%2 else earth,80,pi,2*pi)
box(0,7.5,F-.18,30,15,.36,oak)
box(0,7.5,10.48,31.45,15.82,.68,earth)
# Clerestory masonry with deep reveals; side openings to the dust lock and rock cut.
for s in [-1,1]:
    box(s*8.61,15,5.22,12.82,.66,10.48,clay)
    for k in range(6):box(s*(3.21+k*2.16),14.58,5.11,.31,.28,10.11,cork)
    for j in range(3):
        box(s*15,2.4+j*5,7.66,.83,4.92,5.17,clay)
        box(s*15.51,2.4+j*5,7.66,.35,.27,5.63,bronze)
box(0,15,6.92,4.44,.66,7.12,clay)
box(-15,2.5,2.54,.78,5,5.12,clay)
box(-15,12,2.54,.78,6,5.12,clay)
box(-15,7,4.12,.78,4,2,clay)
box(15,7.5,2.54,.78,15,5.12,clay)
for j in range(10):
    box(15.47,.82+1.51*j,5.26,.44,.51,10.69,earth)
    box(0,1.1+j*1.4,10.91,30,.36,.25,bronze)
for j in range(4):drum(-6,7,11+j*.66,5.25-j*1.23,.69,clay if j%2==0 else earth,40)
drum(-6,7,13.78,.94,.22,cream)
# Two independent sliding pairs with inset portholes.
box(-18,7,-.044,6,4.53,.368,lake)
box(-18,7,3.49,6.52,5.62,.64,earth)
for s in (-1,1):
    box(-18,7+s*2.11,1.62,6.27,.35,3.36,lake)
    box(-18,7+s*1.915,2.72,5.8,.041,.116,cream)
for k,X in enumerate([-21,-15]):
    for s in (-1,1):
        box(X,7+s*1.95,1.57,.66,1.26,3.22,bronze)
        box(X,7+s*1.42,1.54,.71,.091,2.93,honey)
        group=2+2*k+(s>0)
        box(X,7+s*.66,1.62,.225,1.32,3,jade)
        for f in [-1,1]:
            box(X+f*.13,7+s*.66,1.59,.036,1.15,2.69,lake)
            box(X+f*.16,7+s*.66,1.72,.042,.71,.46,ink)
            box(X+f*.19,7+s*.66,1.72,.035,.59,.085,mint)
            box(X+f*.153,7+s*.058,1.49,.048,.053,2.43,bronze)
        group=0
    box(X,7,3.23,.76,5.22,.31,lake)
box(-21.59,7,4.01,.42,7.12,1.36,lake)
stencil('MERIDIAN',-21.817,7,4.02,.82,cream,-pi/2)
for j in range(4):box(-21.26-j*.49,7,.112-j*.034,.49,3.69,.056,bronze)
group=6
# Upper walk and return staircase. A real inclined support surface follows the nosings.
box(0,1.5,4.97,30,3,.34,oak)
for j in range(32):
    y=13-(j+.5)*10/32
    z=F+5*(j+1)/32
    box(12,y,z-.096,3.11,10/32,.192,cork)
    box(12,y+.125,z+.008,3.07,.051,.016,cream)
for X in [10.49,13.51]:
    for j in range(9):
        y=13-j*1.25;z=F+.5*(13-y)
        pipe((X,y,z),(X,y,z+1.03),.036,bronze)
    for h in (.55,1.03):pipe((X,13,F+h),(X,3,F+5+h),.049,bronze)
for j in range(25):
    X=-14.35+j*1.025
    pipe((X,2.94,5.15),(X,2.94,6.24),.03,bronze)
for H in (5.68,6.24):pipe((-14.66,2.94,H),(10.49,2.94,H),.055,oak)
for j in range(5):
    box(-7.38+j*2.49,7.1,9.92,.15,14,.18,cork)
    soffit(-7.38+j*2.49,7,9.06,.48)
stencil('THE COMMONS',0,14.642,5.31,.79,lake)
stencil('GALLERIES',0,14.63,3.94,.41,honey)
stencil('SKY LOUNGE',14.54,9,3.81,.54,lake,-pi/2)
for z in (F,5+F):
    for x in (-7.7,0,7.7):
        bench(x,-3.33,z,4)
        if x:plant(x*.67,-3.52,z,2.56);obstacle(x*.67,-3.52,1.33,1.33,z)
    for x in (-4,4):cafe(x,-8.65,z)
    for j in range(17):
        a=pi+(j+.5)*pi/17
        pipe((1.5*cos(a),1.5*sin(a),z+4.51),(14.72*cos(a),14.72*sin(a),z+4.51),.112,cork)
        pipe((2*cos(a),2*sin(a),z+4.38),(13.9*cos(a),13.9*sin(a),z+4.38),.034,cream)
    for j in range(3):ring(0,0,1.93+j*.65,z+4.17-j*.155,.087,.093,honey,40)
for X,Y in [(-7,3),(-7,11),(6.48,7)]:
    obstacle(X,Y,4.1,4.1)
    drum(X,Y,F,2,.39,lake,40)
    ring(X,Y,2.08,F+.36,.51,.123,oak,40)
    plant(X,Y,F+.38,5.87)
    for j in range(5):
        a=j*pi*.4
        plant(X+1.54*cos(a),Y+1.54*sin(a),F+.42,.85)
# A basalt adit, 7 m below grade, with timber service deck and warm floor grazers.
# Keep the irregular shell outside the accessible clearance envelope.
group=7
def adit(x,y,u,v,length,z0,z1):
    global group
    def p(t,s,z):return x+t*u-v*s,y+t*v+u*s,z0+(z1-z0)*t/length+z
    def bar(t,s,z,w,d,h,c):
        box(*p(t,s,z),w if u else d,d if u else w,h,c)
    # Irregular shared cross sections. The rock crown has a shallow pointed profile.
    shape=[(-2.9,-.46),(-2.91,.32),(-2.76,.88),(-2.83,1.45),(-2.75,2.12),(-2.67,2.68),(-2.41,3.12),(-2,3.51),(-1.44,3.9),(-.76,4.12),(0,4.21)]
    shape+= [(-s,h) for s,h in reversed(shape[:-1])]
    count=length*2
    prev=None
    for i in range(count+1):
        t=i*.5
        row=[]
        for j,(s,h) in enumerate(shape):
            f=0 if i in (0,count) else 1
            row.append(p(t+f*rng.uniform(-.15,.15),s+f*rng.uniform(-.31,.31),h+f*rng.uniform(-.16,.16)))
        if prev:
            for j in range(len(row)-1):
                a,b,c,d=prev[j],row[j],row[j+1],prev[j+1]
                for tri in [(a,b,c),(a,c,d)]:
                    k=rng.uniform(.83,1.17)
                    quad(*tri,tri[-1],(.45*k,.209*k,.126*k,-15))
        prev=row
    quad(p(0,-3.31,0),p(length,-3.31,0),p(length,3.31,0),p(0,3.31,0),oak)
    for side in [-1,1]:
        pipe(p(0,side*1.91,.085),p(length,side*1.91,.085),.058,honey)
        pipe(p(0,side*2.08,.98),p(length,side*2.08,.98),.052,bronze)
        pipe(p(0,side*2.2,.31),p(length,side*2.2,.31),.093,lake)
    for i in range(length):
        bar(i+.5,0,.012,.029,3.78,.018,graphite)
        if i%2:continue
        for s in [-1,1]:
            bar(i,s*2.08,.51,.078,.081,1.04,bronze)
            if i%6==0:
                bar(i,s*2.26,1.57,.24,.25,3.31,lake)
                bar(i,s*2.097,1.88,.084,.062,.97,cream)
                pipe(p(i,s*2.26,2.84),p(i,s*1.06,3.61),.12,lake)
        if i%6==0:
            bar(i,0,3.61,.24,2.22,.22,lake)
            bar(i,0,3.47,.136,1.04,.043,honey)
    # Weather shell over exposed portions of the descending gallery.
    if z0!=z1:
        t=0 if z0>z1 else length
        for j in range(20):
            k=t+(j+.5)*(1 if t==0 else -1)
            h=max(.22,p(k,0,4.78)[2])
            a,b,_=p(k,0,0)
            group=0
            box(a,b,h,7.43,1,.35,clay if j%3 else earth)
            for s in [-1,1]:box(a+s*3.44,b,h/2-.16,.54,1,h+.32,earth)
            group=7
        # The covering above is a shell, never a solid across the walkable opening.
for X in [0,-72,72]:
    start=15 if X==0 else -10
    adit(X,start,0,1,28,F,F-7)
    if X:adit(X,18,0,1,25,F-7,F-7)
for X in [-72,0]:adit(X+2,45,1,0,68,F-7,F-7)
for X in [-72,0,72]:
    box(X,45,F-7.13,4.02,4.02,.26,oak)
    box(X,45,F-2.77,6.7,6.7,.49,earth)
    box(X,47.47,F-5,6.51,.66,4.46,(.43,.18,.09,-15))
    if X:box(X+2.49*(1 if X>0 else -1),45,F-5,.67,6,4.46,(.46,.23,.12,-15))
    box(X,47.07,F-4.84,3.97,.19,1.58,lake)
    stencil('01  COMMONS' if not X else '02  COURT' if X>0 else '03  GARDEN',X,46.946,F-4.63,.367,cream)
    stencil('GARDEN  <   >  HOMES' if not X else 'UP   /   7 M',X,46.946,F-5.21,.218,mint)
# Bio-vaults. Insulated spine, five bands of skylights, ceramic arch feet.
group=0
for S in [-1,1]:
    X=72*S
    box(X,-26,F-.19,28,32,.38,oak)
    for side in [-1,1]:
        box(X+side*14,-26,2.09,.88,32,4.32,earth)
        box(X+side*8.1,-10,2.48,11.8,.61,5.07,clay)
        for j in range(12):
            y=-41+j*2.7
            box(X+side*14.56,y,2.014,.44,.51,4.25,bronze)
    box(X,-10,4.09,4.4,.72,1.61,lake)
    box(X,-42,.44,28,.52,1.04,earth)
    for j in range(28):
        a=pi*j/28;b=pi*(j+1)/28
        def roof(t,y,r=14.46):return X+r*cos(t),y,4.14+.49*r*sin(t)
        glassy=j in (6,7,12,13,14,15,20,21)
        group=1 if glassy else 0
        quad(roof(a,-42),roof(b,-42),roof(b,-10),roof(a,-10),glass if glassy else clay)
        group=0
        if not glassy:quad(roof(a,-10,14),roof(b,-10,14),roof(b,-42,14),roof(a,-42,14),chalk)
        for y in [-42,-10]:
            group=1 if y==-42 else 0
            q=roof(a,y);r=roof(b,y)
            quad((q[0],y,.89 if y==-42 else 4.85),(r[0],y,.89 if y==-42 else 4.85),r,q,glass if y==-42 else earth)
        group=0
        for y in range(-42,-9,4):
            pipe(roof(a,y,14.51),roof(b,y,14.51),.16,bronze,7)
            pipe(roof(a,y,13.86),roof(b,y,13.86),.117,cork,7)
            if j%4==0 and y==-42:
                q=roof(a,y)
                pipe((q[0],y,.8),q,.097,bronze)
        if glassy:
            pipe(roof(a,-42),roof(a,-10),.079,lake)
    group=6
    for s in [-1,1]:
        pipe((X+s*3,-10,F+.014),(X+s*3,-42,F+.014),.03,cream)
        for j in range(7):
            y=-13-j*4
            soffit(X+s*2.78,y,8.57,.42)
            pipe((X+s*2.78,y,9.33),(X+s*2.78,y,11.03),.028,cork)
    stencil('ORCHARD  /  03' if S<0 else 'CANAL COURT  /  02',X,-10.424,4.09,.386,cream)
    for s in [-1,1]:
        for k in range(3):
            y=-14.57-8*k
            if S>0:
                # Six private studios with open doorways onto the promenade.
                x=X+s*9.18
                box(x,y,3.44,9.13,7.94,.31,chalk)
                box(x,y+3.93,1.82,9.08,.14,3.42,chalk)
                obstacle(x,y+3.93,9.08,.14)
                if k==2:
                    box(x,y-3.96,1.82,9.08,.17,3.42,chalk)
                    obstacle(x,y-3.96,9.08,.17)
                for t in (-1,1):
                    box(X+s*4.73,y+t*2.39,1.74,.18,3.15,3.2,jade)
                    obstacle(X+s*4.73,y+t*2.39,.18,3.15)
                    for j in range(12):box(X+s*4.59,y+t*2.39-1.35+.245*j,1.77,.124,.098,3.08,oak)
                box(X+s*4.7,y,2.995,.36,1.78,.69,lake)
                stencil('H '+str(k+1+(s>0)*3),X+s*4.484,y,2.98,.27,honey,-s*pi/2)
                box(x,y,3.22,2.14,1.62,.15,cream)
                # Personal objects in each flat. A woven runner and a slatted bunk partition.
                hue=[jade,red,bronze,fabric,lake,earth][k+3*(s>0)]
                box(x,y,F+.013,4.53,2.16,.022,hue)
                for j in (-1,1):
                    for d in (.88,.95):box(x,y+d*j,F+.029,4.46,.036,.007,chalk)
                    for m in range(7):box(x+j*1.97,y+.224*(m-3),F+.029,.145,.142,.008,chalk,pi/4)
                box(X+s*13.28,y-2.33,1.27,.15,2.73,2.27,cork)
                for m in range(14):box(X+s*13.16,y-3.56+.19*m,1.33,.101,.109,2.21,oak)
                box(X+s*13.06,y-2.31,2.11,.116,2.6,.057,cream)
                box(xx-s*.78,y-2.33,1.084,.32,2.225,.069,hue)
                box(xx-s*.59,y-2.33,1.09,.046,2.217,.038,chalk)
                # Circular wall print of a blue planet above a library ledge.
                box(X+s*13.47,y+.05,1.92,.16,2.27,1.93,bronze)
                box(X+s*13.369,y+.05,1.92,.051,2.17,1.83,lake)
                for j in range(24):
                    a=j*pi/12
                    def orbit(r):return X+s*13.326,y+.13+.61*cos(r),1.96+.61*sin(r)
                    A=(X+s*13.326,y+.13,1.96)
                    quad(A,orbit(a),orbit(a+pi/12),orbit(a+pi/12),[fabric,earth,ice][k])
                for j in range(7):
                    box(X+s*13.299,y+.53*sin(1.7*j),1.64+.095*j,.019,.32+.31*cos(j),.026,chalk)
                box(X+s*13.08,y+.05,.85,.85,2.39,.135,oak)
                for j in range(8):box(X+s*13.07,y-.85+.132*j,1.13,.37,.116,.423,[red,chalk,bronze][j%3])
                for j in (-1,1):
                    box(X+s*7.48+j*.83,y-2.29,.981,.48,.25,.411,hue,.16*j)
                for j in range(3):
                    drum(x-1+j*.24,y+3.09,1.156,.086,.19,chalk,12)
                box(x+1.17,y+3.164,1.161,.91,.64,.021,ink)
                pipe((x+1.17,y+3.54,1.14),(x+1.17,y+3.54,1.51),.036,bronze)
                pipe((x+1.17,y+3.54,1.51),(x+1.17,y+3.24,1.51),.036,bronze)
                # Bed, headboard, personal shelving, kitchenette and reading nook.
                xx=X+s*11.84
                obstacle(xx,y-2.33,2.48,2.36)
                box(xx,y-2.33,.43,2.48,2.36,.57,cork)
                cushion(quad,xx,y-2.33,.836,2.36,2.27,.29,chalk)
                cushion(quad,xx-s*.35,y-2.33,1.021,1.49,2.19,.106,fabric if k!=1 else earth)
                cushion(quad,xx+s*.824,y-2.33,1.064,.47,1.87,.21,bone)
                # Family breakfast counter, storage jars and a cutting board.
                box(x-1.67,y+3,1.172,.61,.38,.041,cork,.12)
                for j in range(3):
                    drum(x-1.81+.15*j,y+3,1.193,.059,.079,[earth,bronze,jade][j],12)
                for j in range(4):
                    H=.174+.042*((j+k)%3)
                    drum(x-2.78+.226*j,y+3.48,1.152,.092,H,chalk,16)
                    drum(x-2.78+.226*j,y+3.48,1.152+H,.097,.038,cork,16)
                obstacle(x,y+3.2,6.53,1.12)
                box(x,y+3.2,.599,6.52,1.11,.92,oak)
                box(x,y+3.2,1.096,6.61,1.17,.11,chalk)
                for j in range(8):
                    box(x-2.82+j*.8,y+2.607,.621,.747,.064,.753,jade if j%3 else lake)
                    box(x-2.82+j*.8,y+2.551,.882,.25,.04,.038,bronze)
                tablet(x,y+3.767,2.144,1.75,.917)
                for t in [-1,1]:
                    box(x+t*2,y+3.45,1.83,1.67,.64,.08,cork)
                    for j in range(9):box(x+t*2-.61+.15*j,y+3.44,2.06,.121,.41,.38,[jade,red,earth,oak][j%4])
                bench(X+s*7.48,y-2.47,F,2.66)
                plant(X+s*12.71,y+1.36,F,2.1);obstacle(X+s*12.71,y+1.36,1,1)
                plant(X+s*3.87,y+2.37,F,1.96);obstacle(X+s*3.87,y+2.37,.94,.94)
            else:
                for d in (5.44,10.68):
                    x=X+s*d
                    obstacle(x,y,3.41,6.48)
                    box(x,y,.47,3.4,6.48,.66,jade)
                    box(x,y,.812,3.28,6.31,.056,graphite)
                    for t in [-1,1]:
                        plant(x,y+1.64*t,.86,4.3 if d<7 else 3.55)
                        box(x+t*1.65,y,.907,.11,6.41,.156,bronze)
                        for j in range(8):
                            drum(x+t*1.277,y-2.67+.74*j,.845,.264,.37,(.17,.36,.077),7)
                    box(x,y,6.09,2.81,.26,.139,cream)
                    for t in [-1,1]:pipe((x+t*1.21,y,6.12),(x+t*1.21,y,8.38 if d>7 else 10.19),.038,bronze)
        if S>0:
            cafe(X+s*5,-38,F)
            bench(X+s*9,-35.66,F,5.6)
        else:
            x=X+s*7.2
            obstacle(x,-37.34,7.2,2.28)
            box(x,-37.34,.705,7.2,2.28,1.124,lake)
            box(x,-37.34,1.29,7.26,2.36,.12,chalk)
            for j in range(4):
                xx=x-2.7+j*1.8
                box(xx,-37.16,1.92,1.53,1.5,1.15,ice)
                tablet(xx,-37.978,2.06,1.21,.66)
                for u in [-1,1]:
                    box(xx+u*.68,-37.21,1.94,.082,1.53,1.22,jade)
                    for j in range(5):box(xx+u*.736,-37.18,1.63+.124*j,.038,1.08,.054,lake)
                drum(xx,-37.21,2.511,.44,.19,lake)
                ring(xx,-37.21,.39,2.703,.084,.047,mint,24)
                for k in range(6):drum(xx-.45+.18*k,-38.239,1.352,.069,.344,mint if k%3 else brass,10)
    group=0
# Rock-to-vessel collars, also covering the irregular springline at each turn.
group=7
for X in (0,72,-72):
    Y=15 if X==0 else -10
    for y in (Y,43):
        H=F if y==Y else F-7
        for s in (-1,1):box(X+s*2.88,y,H+1.71,1.93,.18,4.28,lake)
        box(X,y,H+3.92,6.96,.22,1.88,lake)
        box(X,y-.136,H+3.12,3.94,.117,.087,honey)
    for s in (-1,1):
        if X*s>0:continue
        box(X+s*2,45,F-3.19,.25,7,1.31,lake)
        for j in (-1,1):box(X+s*2,45+j*2.82,F-5,.24,1.93,4.1,lake)
group=0
# Uncrewed utilities and remote field equipment.
block(-18,7,6,5.1,4.7)
block(0,7.5,30,15,13.7)
for j in range(10):
    x=-13.5+3*j;d=(15**2-x*x)**.5
    block(x,-d*.5,3,d,11)
for x in [-72,72]:
    block(x,-26,28.8,32.1,11.3)
for x in [0,-72,72]:block(x,25 if x==0 else 0,7.2,20,5)
for X,Y,N in [(-20,-130,5),(150,-100,4),(30,100,2)]:
    for j in range(N):
        x=X+(j-N/2)*10
        block(x,Y,8,8,12)
        drum(x,Y,-.22,4,1.04,lake)
        for k in range(6):drum(x,Y,.82+k*1.62,3.62-.09*k,1.57,clay if k%2 else earth,32)
        for k in range(4):drum(x,Y,10.53+.51*k,3.41-.75*k,.5,bronze,32)
        drum(x,Y,12.57,.51,.23,honey)
        for k in range(8):
            a=k*pi/4
            pipe((x+3.88*cos(a),Y+3.88*sin(a),.48),(x+3.21*cos(a),Y+3.21*sin(a),10.39),.123,steel)
        if j:pipe((x-7,Y,4.2),(x-3,Y,4.2),.42,bronze)
for X,Y in [(30,100),(-180,140)]:
    block(X,Y,5,5,24)
    for i in range(3):
        a=i*pi*2/3
        pipe((X+2.43*cos(a),Y+2.43*sin(a),0),(X,Y,23),.196,lake)
    for j in range(6):ring(X,Y,3.56-j*.505,15+j*1.53,.41,.19,bronze)
    drum(X,Y,22.4,.215,1.11,honey)
for j in range(5):
    for i in range(7):
        x=106+14*i;y=69+j*12
        block(x,y,12,8,3)
        drum(x,y,-.1,.48,2.65,steel)
        box(x,y,2.56,12,8,.32,bronze)
        for k in range(6):
            for t in [-1,1]:box(x-4.91+k*1.96,y+t*1.98,2.751,1.878,3.82,.088,(.026,.059,.116))
drum(-160,50,-.22,33,.26,lake,12)
for k in range(12):
    a=k*pi/6
    for j in range(5):
        box(-160+(6+5*j)*cos(a),50+(6+5*j)*sin(a),.053,4.76,.171,.017,bronze,a)
    x=-160+34*cos(a);y=50+34*sin(a)
    drum(x,y,-.1,.37,1.27,earth)
    drum(x,y,1.17,.29,.16,mint)
for r in [9,26,30]:ring(-160,50,r,.057,.36,.013,cream,48)
for j in range(11):
    for s in [-1,1]:
        x=-25-j*5
        y=7+s*4.1
        drum(x,y,-.19,.14,.92,lake,8)
        drum(x,y,.73,.16,.12,honey,8)
# West forecourt: wind shields, regolith retaining rings, bronze pavement studs.
for i in range(6):
    for j in range(6):
        X=-22.99-i*1.54;Y=3.5+1.4*j
        box(X,Y,.009,1.51,1.364,.033,earth if (i+j)%3 else clay)
for s in (-1,1):
    for i in range(10):
        Y=7+s*(4.33+i*.274)
        h=2.71-.153*i
        box(-18.38,Y,h*.5,5,.225,h,earth if i%3 else clay)
        box(-20.94,Y,h*.74,.16,.166,.29,honey)
    block(-18.4,7+s*5.56,5.4,2.89,2.71)
    for i in range(6):
        y=7+s*(1.67+i*.87)
        box(-15.52,y,6.68,.47,.39,5.31,earth)
        box(-15.776,y,5.3,.076,.127,2.3,bronze)
    for j in range(4):
        box(-21.48,7+s*1.88,.58+.54*j,.09,.66,.437,graphite)
        box(-21.542,7+s*1.88,.58+.54*j,.058,.502,.036,mint)
for i in range(5):
    box(-18.4,7,3.71+.091*i,5.6-i*.4,5.9,.082,bronze)
stencil('JEZERO    /    01',-21.816,7,3.51,.159,honey,-pi/2)
for j in range(4):
    ring(0,0,16.42+.66*j,-.07,.71,.54-.125*j,earth if j%2 else clay,80,pi,2*pi)
for j in range(16):
    a=pi+(j+.5)*pi/16
    pipe((16.61*cos(a),16.61*sin(a),.31),(16.61*cos(a),16.61*sin(a),.59),.072,honey)
# Recessed photovoltaic fan leaves the two storeys below it unobstructed.
for j in range(24):
    a=pi+j*pi/24;b=a+pi/24
    for k in range(4):
        def cell(t,r):return r*cos(t),r*sin(t),10.581
        r=2+k*3.06
        quad(cell(a+.004,r),cell(a+.004,r+2.98),cell(b-.004,r+2.98),cell(b-.004,r),lake)
# Visible pressure hoops and low south-facing radial fins.
for j in range(16):
    a=pi+(j+.5)*pi/16
    box(15.54*cos(a),15.54*sin(a),5.36,.12,.14,.47,bronze,a)
    box(15.64*cos(a),15.64*sin(a),5.36,.083,.092,.28,cream,a)
# Overhead garden ring and a wayfinding frieze above each exit.
group=6
for i in (-1,1):
    box(i*7.61,14.32,2.2,7.63,.32,3.81,lake)
    for j in range(25):
        x=i*7.61+(j-12)*.279
        h=1.15+.55*cos(j*.64)+.39*sin(.21*j)
        box(x,14.116,.69+h*.5,.21,.078,h,clay if j%4 else bronze)
    stencil('03   ORCHARD' if i<0 else '02   CANAL COURT',i*7.61,14.09,3.32,.394,cream)
for x in (-7,0,7):
    for j in range(3):
        r=.63+.34*j
        h=6.69+.47*j+.176*sin(x)
        ring(x,6,r,h,.046,.077,honey,24)
        for a in [0,2*pi/3,4*pi/3]:
            pipe((x+r*cos(a),6+r*sin(a),h),(x+r*cos(a),6+r*sin(a),10.11),.012,bronze,6)
for z in [F,F+5]:
    for s in [-1,1]:
        for j in range(5):
            a=pi*1.5+s*(.11+.06*j)
            box(13.41*cos(a),13.41*sin(a),z+.018,.055,.57 if j else .87,.016,bronze,a+pi/2)
        # Brass map rail below the glass.
        for j in range(6):
            a=pi*1.5+s*(.47+.16*j)
            pipe((14.58*cos(a),14.58*sin(a),z+.56),(14.58*cos(a),14.58*sin(a),z+.96),.034,bronze)
        ring(0,0,14.62,z+.925,.088,.062,bronze,32,pi*1.5+min(s*.47,s*1.27),pi*1.5+max(s*.47,s*1.27))
group=0
def rows(name,A):
    return 'inline constexpr lunar::Module '+name+'[]={\n'+''.join('    {'+','.join(f'{v:.7g}' for v in row)+'},\n' for row in A)+'};\n'
Path('src/world/planetary/meridian_layout.inl').write_text('// Generated by tools/planetary/meridian.py in site metres.\n'+rows('structures',walls)+rows('furniture',props))
# Sort furnishings by pressure vessel to avoid drawing unseen interiors in VR.
tri=np.frombuffer(groups[6],dtype='<f4').reshape(-1,3,12)
x=tri[:,:,0].mean(axis=1)
groups[6]=tri[abs(x)<36].tobytes()
groups[8]=tri[x>36].tobytes()
groups[9]=tri[x< -36].tobytes()
out=Path('data/mars/meridian.mesh')
with out.open('wb') as f:
    for i in range(10):f.write(struct.pack('<I',len(groups[i])//48))
    for i in range(10):f.write(groups[i])
print(out,out.stat().st_size)
bake(True)

