"""Close-detail fittings, in metres. Loaded by truman_bridge.py."""
# Reuse the six live UV tapes so both rows always agree.
n='BridgeRepeaters'
box(n,'trim',(0,1.31,2.135),(1.27,.23,.237))
box(n,'frame',(0,1.186,2.135),(1.245,.022,.215))
for s in (-1,1):
    box(n,'steel',(s*.49,1.31,2.307),(.08,.14,.113))
    for z in [2.055,2.215]:
        rod(n,'steel',(s*.593,1.165,z),(s*.593,1.18,z),.007,8)
for group,x in enumerate([-.39,.39]):
    panel(n,'hdg' if group==0 else 'sog',x,1.17,2.201,.225,.0375)
    box(n,'black',(x,1.164,2.109),(.296,.024,.128))
    for j in range(3):
        u=x+(j-1)*.076+(.012 if group and j==2 else 0)
        face('BridgeDigit'+str(3*group+j),'digits',[(u+dx,1.15,2.109+dz) for dx,dz in
            [(-.033,-.053),(.033,-.053),(.033,.053),(-.033,.053)]],[(.001,0),(.099,0),(.099,1),(.001,1)])
    if group:box(n,'edge',(x+.045,1.146,2.071),(.012,.01,.014))
box(n,'black',(0,1.164,2.126),(.36,.024,.147))
panel(n,'helm',0,1.15,2.135,.298,.076)
pivots['RudderRepeater']=(0,1.143,2.086)
box('RudderRepeater','edge',(0,1.143,2.086),(.009,.008,.041))
# Chart repeater on a cantilever arm to port, clear of the wheel.
n='TrafficConsole'
x=-.593
box(n,'frame',(-.446,.55,1.094),(.45,.11,.103))
rod(n,'steel',(x,.55,1.09),(x,.55,1.34),.04)
soft(n,'trim',(x,.483,1.313),(.416,.13,.475),.018,True)
box(n,'rubber',(x,.41,1.313),(.398,.024,.451))
panel(n,'ShipTrafficPlot',x,.396,1.334,.352,.352)
panel(n,'plotlabel',x,.395,1.133,.335,.033)
box(n,'black',(x,.416,1.542),(.429,.245,.019))
for s in [-1,1]:
    box(n,'trim',(x+s*.205,.413,1.409),(.014,.196,.259))
    for z in [1.12,1.51]:
        rod(n,'steel',(x+s*.19,.388,z),(x+s*.19,.405,z),.004,8)
# Starboard multifunction display. Keep the touch plane aligned with deck.inl.
n='NavigationConsole'
x=.989
rod(n,'steel',(x,.55,1.054),(x,.55,1.337),.032)
soft(n,'trim',(x,.485,1.312),(.618,.136,.413),.021,True)
box(n,'rubber',(x,.409,1.312),(.594,.021,.388))
panel(n,'ShipNavDisplay',x,.396,1.312,.552,.345)
box(n,'black',(x,.434,1.518),(.627,.21,.016))
for s in [-1,1]:
    for v in [-1,1]:
        rod(n,'steel',(x+s*.286,.393,1.312+v*.181),(x+s*.286,.41,1.312+v*.181),.005,8)
rod(n,'steel',(x,.55,1.29),(x,.592,1.29),.075,16)
rod(n,'trim',(x,.592,1.29),(x,.612,1.29),.046,16)
for i in range(5):
    box(n,'rubber',(x+.169,.555,1.31+.014*i),(.126,.008,.006))
for _,points,_ in sets[n]:
    for p in points:
        p[:]=Matrix.Rotation(-.66,3,'Z')@(p-V((x,.396,1.312)))+V((1.064,.14,1.312))
# Swivel arm from the side plate to the monitor's actual rotated stem.
mount=V((1.064+.154*sin(.66),.14+.154*cos(.66),1.054))
rootPlate=V((.772,.416,1.054))
soft(n,'trim',(.758,.416,1.006),(.105,.172,.146),.024)
rod(n,'frame',rootPlate,mount,.038,10)
rod(n,'rubber',rootPlate-V((0,0,.042)),mount-V((0,0,.042)),.012,8)
for p in [rootPlate,mount]:
    rod(n,'trim',p-V((0,0,.057)),p+V((0,0,.057)),.054,16)
    rod(n,'steel',p+V((0,0,.057)),p+V((0,0,.065)),.041,16)
    rod(n,'frame',p+V((0,0,.065)),p+V((0,0,.072)),.02,6)
# World heights must agree with the procedural payout mesh and the hook sweep.
n='WireFittings'
deckHeight=max((deckobj.matrix_world@v.co).z*K for v in deckobj.data.vertices)
assert abs(deckHeight-25.323)<.01
wireHeight=deckHeight+.10
for wireID,wire in enumerate(config.findall('Extras/ArresterWires/XMLArresterWire')):
    index=wire.findtext('Name')[-1]
    support=O['wire_support_'+index]
    for ob in [support]+[o for o in O if o.name.startswith('wire-'+index) and o.type=='MESH' and len(o.data.vertices)==2]:
        inv=ob.matrix_world.inverted()
        for vert in ob.data.vertices:
            p=ob.matrix_world@vert.co
            p.z=(deckHeight+(p.z*K-deckHeight)*.50 if ob==support else wireHeight)/K
            vert.co=inv@p
    ends=[]
    for anchor in [wire.find('Anchor1'),wire.find('Anchor2')]:
        anchor.find('Y').text=str(wireHeight/.3048)
        ends.append(V((float(anchor.findtext('X'))*.3048,float(anchor.findtext('Z'))*.3048,deckHeight)))
    a,b=ends
    along=(b-a).normalized()
    # A faceted round pendant, with a shallow parabolic dip between the leaf springs.
    points=[0,.13,.38,.62,.87,1]
    last=None
    for lo,hi in zip(points,points[1:]):
        for j in range(9):
            if j==0 and last:continue
            t=j/8
            sag=.064*min(1,((hi-lo)/.24)**2)*4*t*(1-t)
            mid=bay(*a.lerp(b,lo+(hi-lo)*t))+V((0,0,.10-sag))
            ring=[mid+.026*(along.cross(V((0,0,1)))*cos(k*pi/5)+V((0,0,1))*sin(k*pi/5)) for k in range(10)]
            if last:
                for k in range(10):
                    face('Pendant'+str(wireID),'rubber',[last[k-1],ring[k-1],ring[k],last[k]])
            last=ring
    for p in ends:
        c=bay(*p)
        rod(n,'trim',c,c+V((0,0,.031)),.32,16)
        rod(n,'steel',c+V((0,0,.031)),c+V((0,0,.055)),.26,16)
        rod(n,'rubber',c+V((0,0,.055)),c+V((0,0,.104)),.18,12)
        for j in range(6):
            v=c+V((.218*cos(j*pi/3),.218*sin(j*pi/3),.055))
            rod(n,'brass',v,v+V((0,0,.012)),.022,6)
    for t in [.13,.38,.62,.87]:
        p=bay(*a.lerp(b,t))
        box(n,'trim',p+V((0,0,.013)),(.22,.74,.026))
        box(n,'steel',p+V((0,0,.043)),(.16,.24,.059))
# Paired wear strips and inspection plates on top of the existing catapult artwork.
n='CatTracks'
for i in range(1,5):
    ob=O['cat-deck-'+str(i)]
    vv=[ob.matrix_world@v.co*K for v in ob.data.vertices]
    def end(y):
        pts=[p for p in vv if abs(p.y-y)<.5]
        return (min(pts,key=lambda p:p.x)+max(pts,key=lambda p:p.x))*.5
    a=end(min(p.y for p in vv));b=end(max(p.y for p in vv))
    u=(b-a).normalized();r=V((u.y,-u.x,0))
    def strip(m,c,w,l,h):
        face(n,m,[bay(*(c+r*s*w/2+u*t*l/2+V((0,0,h)))) for s,t in [(-1,-1),(1,-1),(1,1),(-1,1)]])
    # Section the broad steel covers so the original low-res track never
    # shows through the new running surfaces at walking distance.
    span=(b-a).length
    strip('trim',(a+b)/2,2.59,span,.002)
    count=round(span/3)
    for j in range(count):
        mid=a+u*((j+.5)*span/count)
        for s in [-1,1]:
            strip('galvanized' if (j+(s>0))%7 else 'steel',mid+r*.75*s,1.045,span/count-.019,.004)
            strip('frame',mid+r*1.188*s,.035,span/count-.022,.006)
    strip('black',(a+b)/2,.194,span,.006)
    for s in [-1,1]:
        strip('steel',(a+b)/2+r*.157*s,.12,(b-a).length,.007)
        for j in range(1,int((b-a).length/4)):
            p=a+u*(4*j)+r*.36*s
            strip('trim',p,.217,.368,.007)
            strip('galvanized',p,.179,.322,.01)
            for k in [-1,1]:strip('black',p+u*(k*.107),.039,.021,.013)
# Mobile workshop stations along the clear bulkhead sections.
n='HangarShops'
for side,stations in [(1,[-69,-39,23.5]),(-1,[-76,-44,14])]:
    for y in stations:
        def part(key,x,d,z,w,l,h):
            box(n,key,bay(side*x,y+d,9.817+z),(w,l,h))
        part('service',15.45,0,1.09,.16,4.5,2.18)
        part('frame',14.88,0,.985,1.18,4.56,.105)
        part('steel',14.88,0,1.047,1.21,4.58,.03)
        part('trim',15.02,0,2.18,1.01,4.61,.12)
        part('worklight',14.71,0,2.108,.22,3.9,.024)
        side_label(n,'shoplabel',side*15.346,y,11.68,1.71,.30,side)
        for k in [-1,0,1]:
            d=1.48*k
            part('firepaint' if k==0 else 'teal',14.91,d,.54,1.04,1.37,.79)
            for j in range(4):
                part('trim',14.38,d,.269+j*.18,.025,1.29,.025)
                part('steel',14.32,d,.33+j*.18,.086,.87,.038)
            for off in [-.51,.51]:
                rod(n,'rubber',bay(side*14.46,y+d+off,9.93),bay(side*14.68,y+d+off,9.93),.113,10)
        for k in [-1,1]:
            for j in range(4):
                d=k*(1.12+j*.26)
                part('blue' if j%2 else 'frame',15.04,d,1.292,.58,.236,.45)
                part('linen',14.742,d,1.296,.024,.154,.073)
            for j in range(3):
                part('steel',15.29,k*1.46,1.67+.115*j,.09,1.52,.043)
        part('black',14.81,0,1.126,.53,1.27,.12)
        for j in [-1,1]:
            part('edge',14.8,j*.491,1.197,.42,.054,.025)

