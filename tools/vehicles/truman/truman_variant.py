"""Build the Truman configuration and original bridge artwork."""
from pathlib import Path
from copy import deepcopy
import xml.etree.ElementTree as ET
from PIL import Image, ImageFont, ImageDraw
import numpy as np
import shutil
import math

base=Path('art/truman/source')
out=Path('vehicles/Truman')
out.mkdir(exist_ok=True)
for file in base.glob('*.png'):
    shutil.copyfile(file,out/file.name)
shutil.copyfile(Path('art/truman/flight-of-75.png'),out/'logo-hangar-truman.png')

def sign(name, lines, bg, fg, size=(1024,256)):
    im=Image.new('RGBA',size,bg)
    d=ImageDraw.Draw(im)
    w,h=size
    d.rounded_rectangle((6,6,w-7,h-7),16,outline=fg,width=4)
    for i,label in enumerate(lines):
        f=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',int(min(.69*h/len(lines),1.35*w/len(label))))
        d.text((w/2,h*(i+.5)/len(lines)),label,fill=fg,font=f,anchor='mm')
    im.save(out/(name+'.png'))

ivory='#e6eee8'
sign('station',['CVN 75    /    SHIP CONTROL'],'#20363c',ivory)
sign('stairs',['07    NAVIGATION BRIDGE','FLIGHT DECK     /     DOWN'],'#18484d',ivory,(1024,384))
sign('entry',['CVN 75    /    BRIDGE','UP     >'],'#243c49',ivory,(1024,384))
for i in range(1,5):
    sign('bay'+str(i),['0%d    /    ELEVATOR'%i],'#142331','#ffcf59')
for i in range(1,4):
    sign('zone'+str(i),['HANGAR     0%d'%i],'#132b35',ivory)
sign('firemain',['FIRE   STATION'],'#a93228',ivory)
sign('clear',['KEEP   CLEAR'],'#c99326','#171f23')
sign('danger',['CAUTION    /    HIGH VOLTAGE'],'#171f23','#ffdb77')
sign('plotlabel',['RANGE NM      /      HEAD UP      /      RING NM'],'#0a1d20','#9ae9cf',(1024,100))
sign('shoplabel',['AIRFRAMES     /     75'],'#233940',ivory,(768,132))
for name,title,marks in [('helm','RUDDER',[60,40,20,0,20,40,60]),('order','SHAFT ORDER',[0,25,50,75,100])]:
    im=Image.new('RGBA',(1024,256),'#061923')
    d=ImageDraw.Draw(im)
    def label(x,y,t,size):
        d.text((x,y),str(t),anchor='mm',font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',size),fill='#94ffda')
    label(512,61,title,85)
    for i,v in enumerate(marks):
        x=80+864*i/(len(marks)-1)
        label(x,157,v,76)
        d.line((x,212,x,255),fill=ivory,width=8)
    im.save(out/(name+'.png'))
for name in ['gyro','shaft']:
    im=Image.new('RGBA',(768,768),'#081a21')
    d=ImageDraw.Draw(im)
    def polar(a,r):
        return 384+r*math.sin(math.radians(a)),384-r*math.cos(math.radians(a))
    gyro=name=='gyro'
    for i in range(72 if gyro else 51):
        a=i*5 if gyro else i*5.4-135
        major=i%(6 if gyro else 10)==0
        d.line([polar(a,347),polar(a,298 if major else 322)],width=8 if major else 4,fill=ivory)
        if major:
            if gyro:
                # The label beneath the fixed lubber line must read upright.
                stamp=Image.new('RGBA',(150,80))
                ImageDraw.Draw(stamp).text((75,40),{0:'N',90:'E',180:'S',270:'W'}.get(a,str(int(a))),
                    font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',55),fill='#94ffda',anchor='mm')
                stamp=stamp.rotate(-a,expand=True,resample=Image.Resampling.BICUBIC)
                u,v=polar(a,247)
                im.alpha_composite(stamp,(round(u-stamp.width/2),round(v-stamp.height/2)))
            else:label(*polar(a,247),i*2,55)
    if not gyro:label(384,549,'RPM %',60)
    im.save(out/(name+'.png'))
sign('warn',['CAUTION     /     MOVING PLATFORM'],'#efba45','#191f21')
sign('watch',['CVN 75    /    NAVIGATION'],'#1a3947',ivory)
sign('locker',['DAMAGE CONTROL'],'#932f25',ivory)
# Flight-deck orientation board for the aft watch station.
im=Image.new('RGB',(1536,576),'#123542')
d=ImageDraw.Draw(im)
for x in range(40,1500,40):d.line((x,80,x,529),fill='#1b495b')
for y in range(80,530,40):d.line((40,y,1496,y),fill='#1b495b')
font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',31)
d.text((45,26),'CVN 75      /      FLIGHT DECK',font=font,fill=ivory)
d.text((1260,26),'BOW     >>>',font=font,fill='#e4b541')
edge=[(94,212),(303,185),(425,114),(754,114),(1090,208),(1422,208),(1462,242),(1462,382),(1064,382),(930,458),(385,458),(299,390),(94,390)]
d.polygon(edge,fill='#29525e',outline=ivory,width=4)
for y in [253,345]:
    d.line((978,y,1410,y),fill=ivory,width=4)
for y in [255,328]:
    d.line((98,y,898,y-115),fill=ivory,width=4)
for i in range(27):
    d.line((101+i*29,292-i*4.15,116+i*29,290-i*4.15),fill='#e4b541',width=3)
for x,y,number in [(913,402,1),(709,402,2),(365,402,3),(357,132,4)]:
    d.rectangle((x-48,y-30,x+48,y+30),fill='#16323e',outline='#7fe7dc',width=3)
    d.text((x,y),'0'+str(number),anchor='mm',font=font,fill=ivory)
d.rectangle((510,362,644,415),fill='#edbb43')
d.text((577,389),'ISLAND',anchor='mm',font=font,fill='#162c37')
d.text((48,495),'AIRCRAFT ELEVATORS     /     01   02   03   04',font=font,fill=ivory)
im.save(out/'diagram.png')
Image.new('RGBA',(16,16),'#fff4da').save(out/'worklight.png')
# Rubber panels, seams and a restrained directional grain.
y,x=np.mgrid[:512,:512]
noise=np.random.default_rng(75).normal(0,1,x.shape)
h=.05*noise-.9*(np.minimum(x%256,y%256)<3)+.075*np.cos(x*np.pi/4)
def save(name,channels):
    Image.fromarray(np.clip(np.stack(channels,axis=-1),0,255).astype('uint8')).save(out/(name+'.png'))
save('deckmat',[v+noise*3+h*24 for v in (56,70,76)])
dy,dx=np.gradient(h)
save('deckmat_normal',[128-105*dx,128-105*dy,255/np.sqrt(1+dx*dx+dy*dy)])

# Compact backlit instrument legends and a ten-cell UV tape.
amber='#ffb65c'
for key,title in [('hdg','HEADING   °T'),('sog','SOG    KNOTS'),('turn','TURN   °/MIN'),('gyrotag','GYRO'),('rpmtag','SHAFT RPM %'),('control','STEERING     /     HAND'),('power','PROPULSION     /     ORDER')]:
    sign(key,[title],'#112126',amber,(768,128))
im=Image.new('RGBA',(1600,240),'#080f0f')
d=ImageDraw.Draw(im)
for digit in range(10):
    d.text((80+digit*160,120),str(digit),font=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',218),anchor='mm',fill=amber)
im.save(out/'digits.png')
im=Image.new('RGBA',(768,256),'#101b20')
d=ImageDraw.Draw(im)
for j in range(25):
    xx=36+29*j
    d.line((xx,200,xx,136 if j%6==0 else 171),width=5,fill=amber)
    if j%6==0:
        d.text((xx,74),str(abs(j-12)*5),font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',52),anchor='mm',fill=ivory)
im.save(out/'turnscale.png')

# Reusable painted-steel, vinyl and brushed-metal tiles. Generate tangent
# detail independently of the legacy diffuse artwork and its painted shadows.
rng=np.random.default_rng(75)
def tile(key,basecolor,rough,metal,bump,mode='paint',size=512):
    y,x=np.mgrid[:size,:size]
    grain=rng.normal(0,1,x.shape).astype('f')
    pits=grain*.23
    if mode=='steel':pits+=rng.normal(0,.3,(size,1))
    if mode=='weave':pits+=.35*np.cos(x*np.pi/3.2)*np.cos(y*np.pi/3.2)
    if mode=='plate':
        seam=np.minimum(x%256,y%256)
        pits-=.8*(seam<2)
        pits+=.5*((x%256-10)**2+(y%256-10)**2<20)
    if mode=='grit':pits+=rng.normal(0,.5,(size//2,size//2)).repeat(2,0).repeat(2,1)
    dx=(np.roll(pits,1,1)-np.roll(pits,-1,1))*bump
    dy=(np.roll(pits,-1,0)-np.roll(pits,1,0))*bump
    inv=127/np.sqrt(1+dx**2+dy**2)
    save(key+'_normal',[128+dx*inv,128+dy*inv,128+inv])
    if basecolor:
        patina=3*np.sin(x*2*np.pi/size)*np.cos(y*4*np.pi/size)
        save(key,[v+patina+grain*2+pits*8 for v in bytes.fromhex(basecolor)])
        save(key+'_orm',[248+np.minimum(0,pits)*16,rough*255+grain*4,metal*255+grain*0])
    else:
        # Meter-scale mottling breaks up the sheen without baking lighting
        # into photographed deck markings or brightening the waterline.
        wear=np.sin(9*x/size+np.sin(17*y/size))*np.cos(23*y/size)
        save(key+'_orm',[252+np.minimum(pits,0)*12,(214 if mode=='grit' else 158)+18*wear+grain*6,grain*0])
for key,color,r,m,b,style in [
    ('enamel','a9bab9',.49,0,.105,'plate'),('frame','687c80',.45,0,.13,'paint'),
    ('trim','30464b',.39,0,.12,'paint'),('teal','386364',.44,0,.12,'paint'),
    ('steel','889ca2',.31,.72,.13,'steel'),('brass','c49c5e',.32,.75,.1,'steel'),
    ('leather','283c46',.65,0,.26,'weave'),('rubber','20292b',.79,0,.23,'grit'),
    ('linen','c8cec5',.57,0,.11,'plate'),('firepaint','ad3526',.36,.04,.13,'paint'),
    ('galvanized','8c9b9d',.52,.55,.18,'steel'),('service','506465',.64,.12,.22,'plate'),
    ('baffle','152125',.8,.03,.08,'paint')]:
    tile(key,color,r,m,b,style)
for key in ['deck_all_75','h_deck','hull_1_2048','hull_2_2048','hull_3_2048','island_75_2048','hangar','hullright','deck_n_2048','deck_c_2048','deck_t_2048']:
    grit=key in ('deck_all_75','h_deck')
    tile(key,None,0,0,.38 if grit else .12,'grit' if grit else 'paint',2048 if key=='deck_all_75' else 1024)

# Eight-metre hangar tile. The tie-down ring, recessed socket and crossbar
# share one height field and a corresponding metal/roughness mask.
def hangar_deck():
    size=1024
    y,x=np.mgrid[:size,:size].astype('f')
    a=x%256-128;b=y%256-128
    radius=np.hypot(a,b)
    ring=(radius<16)&(radius>12)
    socket=radius<=12
    bar=socket & ((abs(a-b)<2.7)|(abs(a+b)<2.7))
    seam=(x%512<2)|(y%512<2)
    noise=rng.normal(0,1,x.shape).astype('f')
    rub=np.sin(6*np.pi*y/size)*np.cos(4*np.pi*x/size)
    track=np.exp(-((abs(x-494+24*rub)-96)/16)**2)
    tone=79+noise*4+rub*5-20*track-10*seam
    tone=np.where(socket,23,tone)
    tone=np.where(ring|bar,127+noise*7,tone)
    save('HangarNonSkid',[tone*.91,tone*.98,tone*1.024])
    save('HangarNonSkid_orm',[246-152*(socket & ~bar)-42*seam,
                              196+noise*6-76*(ring|bar)-34*track,184*(ring|bar)])
    h=.044*noise-.33*seam-1.4*socket+.25*ring+1.34*bar
    dy,dx=np.gradient(h)
    length=127/np.sqrt(1+dx**2+dy**2)
    save('HangarNonSkid_normal',[128-dx*length,128+dy*length,128+length])
hangar_deck()

# Eight metres of periodic rolled non-skid, sampled independently of the atlas.
def recovery_deck():
    shutil.copyfile(out/'deck_all_75.png',out/'RecoveryDeck.png')
    size=2048
    rs=np.random.default_rng(7508)
    y,x=np.mgrid[:size,:size].astype('f')+.5
    a=x%512-256
    b=(y+256*(x//512))%512-256
    r=np.hypot(a,b)
    rim=(r<23)&(r>=17)
    cross=(r<17)&(np.minimum(abs(a+b),abs(a-b))<3.5)
    well=(r<17)&~cross
    metal=rim|cross
    def field(sx,sy):
        q=rs.standard_normal(x.shape,dtype='f')
        for axis,count in enumerate((sy,sx)):
            for _ in range(count):
                q=(2*q+np.roll(q,1,axis)+np.roll(q,-1,axis))*.25
        return q/q.std()
    grit=field(0,0)
    chip=field(1,1)
    roller=field(1,12)
    seam=np.minimum(x%512,512-x%512)<2
    h=(.105*grit+.21*chip+.12*roller-.32*seam)
    h=np.where(r<23,.02*grit+.23*rim-2.4*well,h)
    dx,dy=[.5*(np.roll(h,-1,i)-np.roll(h,1,i)) for i in (1,0)]
    length=127/np.sqrt(1+dx*dx+dy*dy)
    save('RecoveryDeck_normal',[128-dx*length,128+dy*length,128+length])
    save('RecoveryDeck_orm',[246-190*well-40*seam+chip*6,
         211+grit*9+roller*7-112*metal,metal*216])
recovery_deck()
exec(compile(Path('tools/vehicles/truman/truman_finishes.py').read_text(encoding='utf-8-sig'),'tools/vehicles/truman/truman_finishes.py','exec'))

tree=ET.parse(base/'carrier-template.xml')
root=tree.getroot()
root.set('Name','Truman')
root.set('Category','Marine')
# BridgeGlass is a single two-sided sheet, not a paired canopy.
root.set('GlassReflection','0.36')
root.set('CompanionORM','true')
root.find('MeshList')[0].set('Filename','Bridge.fbx')
meshes=root.find('MeshList')
meshes[0].attrib.update(Role='Combined',DetailMask='3')
for filename,mask in [('Approach',2),('Distant',4),('Horizon',8)]:
    ET.SubElement(meshes,'XMLMeshLOD',Filename=filename+'.fbx',MeshScale='12.7',ViewRange='25000',
                  DetailMask=str(mask),CastShadow='true',MakeMipMaps='true')
lod=ET.SubElement(root,'ShipDetail')
transitions=ET.SubElement(lod,'Transitions')
for d in (320,1150,3200):ET.SubElement(transitions,'Transition',Metres=str(d))
nodes=ET.SubElement(lod,'Nodes')
for name in ['crew','ShipClose','IslandHatch','RudderRepeater','HelmWheel','OrderLever','TurnIndex','HelmIndex','OrderIndex',
             'ShaftNeedle','CompassCard','panel_buttons_on']+['BridgeDigit'+str(i) for i in range(6)]:
    ET.SubElement(nodes,'Node',Name=name,Mask='1')
for name in ['Elevator','Elevator.02','Elevator-3','Elevator-4']:
    ET.SubElement(nodes,'Node',Name=name,Mask='15')
for i in range(4):
    ET.SubElement(nodes,'Node',Name='Pendant'+str(i),Mask='3')
for name in ['GalleryPort','GalleryStarboard']:
    ET.SubElement(nodes,'Node',Name=name,Mask='3')
for name in ['HangarHidden','BridgeHidden']+['Wiper'+str(i) for i in range(11)]:
    ET.SubElement(nodes,'Node',Name=name,Mask='1')
lights=root.find('Lights')
arrays=lights.find('LightArrays')
for array in list(arrays):
    if array.get('Name','').startswith('FLOLS_'):arrays.remove(array)
ET.SubElement(lights,'FLOLS',Forward='-4.84',Port='53.45',Up='26.58',AimForward='-89.59',
              AimPort='8.32',DeckHeight='25.323',AngleDeg='8.6',SlopeDeg='3.5',
              CellDeg='0.25',EyeHeight='4.0',HalfSectorDeg='14',Range='2200',Stabilized='true')
seats=root.find('Interior/OperatorPositions')
helm=deepcopy(seats.find("*[@Name='Captin']"))
helm.set('Name','Helm')
seats.insert(0,helm)
for seat in [helm,seats.find("*[@Name='Captin']")]:
    for field in ['Location','VRLocation']:
        for axis,v in zip('XYZ',(9.14*12.7,10.4604*12.7+1.59/.3048,-9*12.7-.73/.3048)):
            seat.find(field+'/'+axis).text=str(v)
handler=root.find('SurfaceHandler')
for face in list(handler.find('Surfaces')):
    if face.get('SubmeshNodeName')=='bridge':
        handler.find('Surfaces').remove(face)
for name in ['BridgeFloor','StairLandings','StairRamps']:
    group=ET.SubElement(handler.find('Groups'),'XMLSurfaceGroup',Thickness='1',ActorPos='Standing',ControllerID='-1')
    ET.SubElement(group,'SubmeshNodeName').text=name
for name in ['worklight','helm','order','gyro','shaft','digits','turnscale','hdg','sog','turn','rpmtag','gyrotag','power','control','plotlabel']:
    ET.SubElement(root.find('MaterialsAlphaEmissive'),'string').text=name
controls=root.find('Controls')
def animate(source,node,axis,gain,offset=0,behavior='Rotate'):
    group=controls.find("Groups/*[@Name='%s']/Sections"%source)
    if group is None:
        g=ET.SubElement(controls.find('Groups'),'XMLAxisGroup',Name=source,Source=source,SourceIndex='0',ControllerID='-1',Exponent='1')
        group=ET.SubElement(g,'Sections')
    ET.SubElement(group,'XMLAxisGroupSections',SectionName=node,Scaler='1',Relative='false')
    sec=deepcopy(controls.find("Sections/*[@Name='Rudder']"))
    sec.set('Name',node)
    for key,value in dict(Gain=gain,Offset=offset,Max=360,Min=-360,Behavior=behavior,RotationType=axis+'Axis').items():
        sec.find(key).text=str(value)
    sec.find('Affects/Target').text='None'
    sec.find('Affects/Disabled').text='true'
    ET.SubElement(sec.find('NodeNames'),'XMLSectionNodeName',Name=node)
    controls.find('Sections').append(sec)
animate('Rudder','HelmWheel','Y',-135)
animate('Rudder','RudderRepeater','X',.126/.3048,behavior='Translate')
animate('Throttle','OrderLever','X',56,-28)
animate('Rudder','HelmIndex','X',.04125/.3048,behavior='Translate')
animate('Throttle','OrderIndex','X',.0675/.3048,behavior='Translate')
animate('DirectionGyroController','CompassCard','Y',1)
animate('EngineSpeed','ShaftNeedle','Y',-270,135)
for i in range(6):
    name='BridgeDigit'+str(i)
    animate(name,name,'X',.1,behavior='UVOffsets')
    g=controls.find("Groups/*[@Name='%s']"%name)
    g.set('Source','ShipDisplayDigit')
    g.set('SourceIndex',str(i))
animate('ShipTurnRate','TurnIndex','X',.049/60/.3048,behavior='Translate')
section=controls.find("Sections/*[@Name='TurnIndex']")
for tag,value in [('Min',-.049),('Max',.049)]:section.find(tag).text=str(value/.3048)
def xyz(x,y,z):
    return (y-9*3.87096,-x-9.14*3.87096,z+10.4604*3.87096)
def spot(at,r,power,**options):
    x,y,z=at
    ET.SubElement(root.find('Lights'),'Spot',Source='Always',X=str(x),Y=str(y),Z=str(z),
                  Yaw='0',Pitch='-90',Cone='74',Range=str(r),SoftRadius='1',
                  R=str(power),G=str(.932*power),B=str(.81*power),**options)
from truman_layout import doors,sill,rails,gates,rows
for y,xs in rows:
    for x in xs:
        spot(xyz(x,y,2.245),3.75,2.15,Bake='Island')
spot(xyz(-.9,-6.16,-13.09),3,2.1,Bake='Island')
for y,x in [(55,-16),(-6.55,-16),(-108.7,-16),(-117,19)]:
    for dy in [-10,0,10]:spot((y+dy,x,20.15),16,155,Bake='Hangar')
# Hooded work lights on the island and across the lower hangar.
for x in range(-140,106,15):
    for y in [-10,0,10]:
        spot((x,y,20.4),19,152,Bake='Hangar')
for forward in [-49,-62,-75]:
    ET.SubElement(root.find('Lights'),'Spot',Source='Always',X=str(forward),Y='-32.6',Z='30.7',
        Yaw='90',Pitch='-52',Cone='38',Range='15',SoftRadius='1',DayScale='0',
        R='39',G='31',B='21')
walls=ET.SubElement(handler,'WalkBarriers')
def wall(x,y,z,w,d,h):
    a,b,c=xyz(x,y,z)
    ET.SubElement(walls,'Box',Forward=str(a),Port=str(b),Up=str(c),
                  Length=str(d),Width=str(w),Height=str(h))
def segment(a,b):
    dx,dy=b[0]-a[0],b[1]-a[1]
    wall((a[0]+b[0])/2,(a[1]+b[1])/2,1.2,.042,math.hypot(dx,dy),2.4)
    walls[-1].set('Yaw',str(math.degrees(math.atan2(-dx,dy))))
for i,(a,b) in enumerate(zip(sill,sill[1:])):
    if i in doors:
        y=doors[i][1]
        h=math.copysign(.462,b[1]-a[1])
        segment(a,(a[0],y-h))
        segment((b[0],y+h),b)
    else:segment(a,b)
for a,b in list(zip(rails,rails[1:]))+gates:segment(a,b)
for lo,hi in [(-1.74,1.02),(2.5,10.89)]:
    wall((lo+hi)/2,-5.27,1.2,hi-lo,.135,2.4)
    wall((lo+hi)/2,-4.76,.5,hi-lo,.88,1)
wall(-1.82,-4.14,1.2,.22,4.08,2.4)
wall(10.89,-4.05,1.2,.11,3.48,2.4)
wall(9.92,-2.36,1.2,2.06,.12,2.4)
wall(9.61,-5.78,1.2,2.65,.06,2.4)
wall(.21,.33,.62,1.2,.77,1.24)

for x in (3.5,7.3):wall(x,.36,.77,.69,.68,1.54)
for x,y,w,d in [(-.84,-6.93,2.4,.10),(-.84,-4.88,2.4,.10),(.30,-5.14,.13,.52),(-1.93,-6.52,.14,.81),(-2.2,-7.935,.57,1.39)]:
    wall(x,y,-14.05,w,d,2.24)
for i,label in enumerate(['HANGAR CONTROL','HANGAR PASSAGE','FLIGHT DECK CONTROL','COMMUNICATIONS','AIR OPERATIONS','WEATHER OFFICE','FLAG BRIDGE','NAVIGATION BRIDGE','PRIMARY FLIGHT CONTROL','SIGNAL WATCH']):
    sign('level'+str(i),[('%02d   /   '%i if i>=3 else 'CVN 75   /   ')+label,'USS HARRY S. TRUMAN'],['#17404a','#944129','#875119'][i%3],ivory,(1024,320))
from truman_directory import pack_directory
pack_directory(out)
for edge,stations in [(17.65,[-137,-80,-49,-30,18,29,83]),(-20.68,[-90,-60,-28,0,32,57,86])]:
    for station in stations:
        ET.SubElement(walls,'Box',Forward=str(station),Port=str(-edge+math.copysign(.6,edge)),Up='11.4',
                      Length='4.25',Width='1.84',Height='3.18')
for side,stations in [(1,[-69,-39,23.5]),(-1,[-76,-44,14])]:
    for y in stations:
        ET.SubElement(walls,'Box',Forward=str(y),Port=str(-side*14.8),Up='10.95',
                      Length='4.65',Width='1.85',Height='2.35')
# Placement is authored in VehicleEditor. Preserve edits across artwork rebuilds.
def placement_defaults():
    placement=ET.Element('Placement',Version='1',Units='Meters')
    def level(key,name,*nodes,**attrs):
        row=ET.SubElement(placement,'Level',Id=key,Name=name,**attrs)
        for node in nodes:
            ET.SubElement(row,'SurfaceRef',Node=node)
        return row
    flight=level('FlightDeck','Flight deck','Flightdeck',
                 *['JBD-'+str(n)+suffix for n in range(1,5) for suffix in ('','-Well-wstripes')])
    for i in range(1,5):
        ET.SubElement(flight,'Station',Id=f'Cat{i}',Name=f'Catapult {i}',Catapult=f'Cat{i}')
    ET.SubElement(flight,'Station',Id='Stern01',Name='Stern parking',Forward='-100',Port='0',Heading='0')
    hangar=level('Hangar','Hangar deck','Hangar-Deck-Floor')
    for i,x in enumerate([-60,0,55],1):
        ET.SubElement(hangar,'Station',Id=f'Hangar0{i}',Name=f'Hangar parking {i}',Forward=str(x),Port='0',Heading='0')
    for i,node in enumerate(['Elevator','Elevator.02','Elevator-3','Elevator-4'],1):
        level(f'Elevator{i}',f'Aircraft elevator {i}',node,Actuator=f'Elevator-{i}')
    return placement
previous=out/'Truman.veh'
saved=ET.parse(previous).getroot().find('Placement') if previous.exists() else None
if root.find('Placement') is not None:
    root.remove(root.find('Placement'))
root.append(saved if saved is not None else placement_defaults())
ET.indent(tree)
tree.write(out/'Truman.veh',encoding='utf-8',xml_declaration=True)
