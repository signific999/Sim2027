"""Build Kestrel Scout from the project root with Blender 5.2 in background mode.

The Kestrel vehicle is the electrical/road chassis template. Coordinates use
metres and forward, left, up. No source FBX or material is edited in place.
"""
from pathlib import Path
from math import sin, cos, pi, radians
import xml.etree.ElementTree as ET
import copy
import bpy, bmesh
from mathutils import Vector, Matrix, Euler
assert bpy.app.background
out=Path.cwd()/'vehicles'/'Scout'
out.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
materials=[]
def mat(name,rgb,rough=.43):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*rgb,1)
    m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value=(*rgb,1)
    shader.inputs['Roughness'].default_value=rough
    materials.append(m)
    return len(materials)-1
ivory=mat('Clearcoat_Ceramic',(.78,.795,.73))
dark=mat('Basalt',(.037,.048,.061))
metal=mat('Titanium',(.19,.24,.26))
red=mat('Clearcoat_Rescue',(.98,.166,.018))
cyan=mat('Teal',(.025,.29,.315))
black=mat('Carbon',(.012,.017,.02))
silver=mat('Satin',(.56,.62,.65))
gold=mat('Brass',(.68,.42,.11))
canvas=mat('Seat inserts',(.085,.105,.13))
lens=mat('Clearcoat_Optic',(.007,.047,.061),.09)
head=mat('Scout beams',(.81,.92,1))
tail=mat('Scout tail',(.36,.003,.002))
back=mat('Scout reverse',(.81,.9,.92))
left=mat('Scout left',(.86,.19,.006))
right=mat('Scout right',(.86,.19,.006))
ready=mat('Scout ready',(.01,.65,.56))
brake=mat('Scout stop',(.67,.015,.005))
bm=bmesh.new()
def part(pos,size,color,b=.006,angle=(0,0,0),sides=0):
    unit=bmesh.new()
    if sides:bmesh.ops.create_cone(unit,cap_ends=True,cap_tris=False,segments=sides,radius1=.5,radius2=.5,depth=1)
    else:bmesh.ops.create_cube(unit,size=1)
    unit.transform(Matrix.Diagonal((*size,1)))
    unit.normal_update()
    if b:
        bmesh.ops.bevel(unit,geom=list(unit.edges),offset=min(b,min(size)*.28),
                        segments=4 if b>=.019 and .00<=pos[0]<=.72 and pos[2]>.19 else 2,affect='EDGES')
    rotation=angle if isinstance(angle,Matrix) else Euler(angle).to_matrix()
    unit.transform(Matrix.Translation(pos)@rotation.to_4x4())
    append(unit,color)
def append(unit,color):
    verts={v:bm.verts.new(v.co) for v in unit.verts}
    for f in unit.faces:
        face=bm.faces.new([verts[v] for v in f.verts])
        face.material_index=color
    unit.free()
def rod(a,b,r,c,n=10):
    a,b=Vector(a),Vector(b)
    part((a+b)*.5,(r*2,r*2,(b-a).length),c,0,(b-a).to_track_quat('Z','X').to_matrix(),n)
def disc(x,y,z,r,h,c,n=24):
    part((x,y,z),(2*r,2*r,h),c,0,(0,pi/2,0),n)
def label(txt,p,h,c,normal=(-1,0,0)):
    # Local type baseline and up axis tangent to each sign.
    curve=bpy.data.curves.new('Sign','FONT')
    curve.body=txt
    curve.align_x='CENTER';curve.align_y='CENTER';curve.size=h
    curve.resolution_u=2
    obj=bpy.data.objects.new('Sign',curve)
    bpy.context.collection.objects.link(obj)
    deps=bpy.context.evaluated_depsgraph_get()
    evaluated=obj.evaluated_get(deps)
    mesh=evaluated.to_mesh()
    buf=bmesh.new();buf.from_mesh(mesh)
    n=Vector(normal).normalized()
    u=n.cross(Vector((0,0,1)).cross(n)).normalized()
    buf.transform(Matrix.Translation(p)@Matrix((u.cross(n),u,n)).transposed().to_4x4())
    append(buf,c)
    evaluated.to_mesh_clear()
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.curves.remove(curve)
def finish(name,pivot=(0,0,0),tilt=0):
    bm.transform(Matrix.Rotation(-tilt,4,'Y')@Matrix.Translation(-Vector(pivot)))
    mesh=bpy.data.meshes.new(name)
    for m in materials:mesh.materials.append(m)
    # Angle split every component, including FBX tire instances and moving parts.
    # Preserve machined corners while smoothing rods, bezels and fillets.
    bm.normal_update()
    for f in bm.faces:f.smooth=True
    for e in bm.edges:e.smooth=e.is_manifold and e.calc_face_angle(0)<radians(52)
    bm.to_mesh(mesh);bm.clear()
    obj=bpy.data.objects.new(name,mesh)
    obj.location=pivot
    obj.rotation_euler.y=tilt
    bpy.context.collection.objects.link(obj)
    return obj
def export(name,obs):
    bpy.ops.object.select_all(action='DESELECT')
    for o in obs:o.select_set(True)
    bpy.context.view_layer.objects.active=obs[0]
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,
        apply_unit_scale=False,apply_scale_options='FBX_SCALE_ALL',mesh_smooth_type='EDGE',
        bake_anim=False,object_types={'MESH'})
    print(name,'triangles',sum(len(o.data.loop_triangles) for o in obs))
signs=[-1,1]
axles=[-1.55,1.55,0]
# Recess the boot wells between the seat pan and front axle.
eyeX,seatY,eyeZ=.335,.350,1.070
part((0,0,-.20),(4.16,1.14,.380),dark,.092)
part((0,0,-.371),(3.55,1.05,.086),metal,.038)
for a,b in [(-2.14,.672),(1.275,2.14)]:
    part(((a+b)/2,0,.041),(b-a,1.31,.154),ivory,.05)
    part(((a+b)/2,0,.13),(b-a,1.28,.055),black,.018)
part((.978,0,-.004),(.658,1.27,.044),black,.008)
for y in (-.589,0,.589):
    part((.972,y,.068),(.646,.092,.144),ivory,.018)
for x in (-2.06,2.06):
    part((x,0,.02),(.255,1.46,.43),ivory,.066)
    part((x,0,.053),(.304,1.52,.104),red,.035)
for s in signs:
    for x in axles:
        # Independent suspension towers with nested piston ferrules.
        for a in signs:
            rod((x+a*.30,.39*s,-.205),(x,.70*s,-.237),.033,metal)
            rod((x+a*.31,.50*s,.08),(x,.70*s,-.20),.024,silver)
        rod((x,.655*s,-.28),(x,.655*s,.15),.039,silver)
        rod((x,.655*s,-.12),(x,.655*s,.20),.065,red)
        for j in range(5):
            rod((x,.655*s,.041*j-.086),(x,.655*s,.041*j-.074),.073,dark)
        part((x,.65*s,.162),(.22,.235,.12),metal,.025)
        # Individual mudguards raised for maximum suspension compression.
        part((x,.93*s,.428),(1.02,.50,.068),dark,.025)
        part((x,.933*s,.469),(.894,.455,.027),ivory,.012)
        part((x,1.181*s,.425),(.83,.021,.031),red,.005)
        for t in signs:
            rod((x+.19*t,.52*s,.12),(x+.35*t,.78*s,.415),.026,metal)
            part((x+.541*t,.93*s,.365),(.172,.48,.062),dark,.01,(0,t*.56,0))
            part((x+.537*t,.931*s,.398),(.16,.433,.023),ivory,.006,(0,t*.56,0))
    for x in (-.775,.775):
        part((x,.744*s,-.225),(.60,.451,.068),metal,.014)
        rod((x-.22,.97*s,-.18),(x+.22,.97*s,-.18),.02,red)
        for j in range(7):part((x-.21+j*.07,.756*s,-.185),(.034,.35,.02),dark,0)
        part((x,.665*s,.053),(.62,.118,.16),dark,.023)
    # Front optical bank and two-piece tubular impact guard.
    part((2.122,s*.64,.267),(.193,.44,.236),dark,.04)
    for dy in (-.085,.085):
        y=s*(.64+dy)
        disc(2.22,y,.275,.077,.046,metal)
        disc(2.246,y,.275,.062,.025,black)
        disc(2.26,y,.275,.051,.009,head)
    part((2.16,s*.874,.259),(.085,.034,.118),left if s>0 else right,.008)
    rod((2.094,.78*s,-.078),(2.262,.57*s,-.096),.031,silver)
    rod((2.164,.5*s,-.11),(2.268,.46*s,-.11),.031,red)
    rod((-2.125,.72*s,-.073),(-2.26,.52*s,-.073),.031,silver)
    part((-2.19,s*.558,.249),(.094,.406,.171),dark,.028)
    part((-2.242,s*.555,.28),(.018,.264,.058),tail,.009)
    part((-2.243,s*.555,.209),(.019,.26,.034),back,.006)
    part((-2.237,s*.73,.251),(.018,.042,.105),left if s>0 else right,.005)
    rod((-.224,.645*s,.22),(-.224,.645*s,1.15),.037,metal)
    rod((-.224,.645*s,1.145),(-.97,.645*s,.54),.032,metal)
    rod((-.224,.645*s,.4),(-.224,.645*s,.77),.043,red)
    rod((-.22,.645*s,1.15),(-.184,.535*s,1.18),.036,metal)
    part((-.25,s*.60,.307),(.153,.187,.37),dark,.03)
    # Weatherproof suit-compatible bucket seats with adjustable heel plates.
    y=seatY*s
    part((.395,y,.182),(.488,.525,.072),metal,.015)
    part((.409,y,.26),(.51,.514,.107),canvas,.032,(0,-.045,0))
    part((.088,y,.603),(.11,.53,.715),dark,.028,(0,-.172,0))
    part((.142,y,.61),(.088,.466,.629),canvas,.024,(0,-.172,0))
    for z in [.447,.536,.625,.714,.803]:
        part((.193-(z-.61)*.174,y,z),(.022,.25,.077),canvas,.008,(0,-.172,0))
    for t in signs:
        part((.398,y+t*.25,.304),(.483,.052,.119),dark,.020,(0,-.045,0))
        part((.164,y+t*.223,.612),(.149,.075,.603),dark,.022,(0,-.172,0))
        part((.196,y+t*.154,.634),(.022,.046,.568),red,.005,(0,-.172,0))
        part((.188,y+t*.154,.718),(.038,.069,.062),silver,.006,(0,-.172,0))
        part((.451,y+t*.237,.357),(.096,.06,.042),red,.005)
        part((.943,y+t*.100,.026),(.352,.175,.021),metal,.004)
        for j in range(6):part((.813+.034*j,y+t*.100,.039),(.013,.156,.005),dark,0)
    part((.027,y,1.01),(.138,.334,.212),canvas,.037,(0,-.172,0))
    # Anchor grab rails on the outside of each boot well.
    for x in (.975,1.26):
        part((x,.623*s,.145),(.078,.086,.078),dark,.012)
        rod((x,.633*s,.157),(x,.633*s,.642),.024,silver,20)
        rod((x,.633*s,.174),(x,.633*s,.205),.029,metal,20)
    rod((.974,.633*s,.64),(1.261,.633*s,.64),.025,red,20)
    # Two interlocked sample cases aft of crew, hold-down webbing and latches.
    for x in [-1.714,-.938]:
        part((x,.354*s,.396),(.732,.56,.485),metal,.036)
        part((x,.354*s,.431),(.687,.542,.395),ivory,.045)
        part((x,.354*s,.659),(.737,.566,.094),ivory,.019)
        for t in signs:
            part((x+.202*t,.354*s,.668),(.064,.587,.099),red,.011)
            part((x+.202*t,.646*s,.576),(.111,.038,.112),dark,.011)
            part((x+.202*t,.667*s,.576),(.064,.024,.069),silver,.005)
        part((x,.644*s,.47),(.282,.024,.079),black,.005)
        label('SAMPLES' if x< -1 else 'FIELD KIT',(x,.658*s,.47),.046,ivory,(0,s,0))
    part((-1.58,s*.883,.546),(.765,.342,.118),metal,.022)
    for j in range(5):part((-1.87+.146*j,s*.883,.617),(.057,.289,.035),black,.006)
    part((-1.55,s*1.058,.57),(.623,.018,.11),dark,.005)
    label('SCOUT  /  06',(-1.55,1.07*s,.568),.078,ivory,(0,s,0))
rod((-.184,-.535,1.18),(-.184,.535,1.18),.036,metal,16)
rod((2.262,-.57,-.096),(2.262,.57,-.096),.031,silver)
rod((-2.26,-.52,-.073),(-2.26,.52,-.073),.031,silver)
part((2.16,0,.272),(.186,.773,.226),dark,.03)
for j in range(6):
    part((2.256,0,.206+j*.026),(.011,.61,.013),metal,0)
part((-2.192,0,.281),(.098,.737,.24),black,.02)
part((-2.245,0,.327),(.019,.572,.045),brake,.006)
label('KESTREL',(-2.244,0,.236),.083,ivory)
# Inset charge socket. Flush outer lip at (0.70,-1.20,0.25).
part((.70,-.865,.224),(.274,.47,.228),dark,.035)
part((.7,-1.064,.25),(.251,.076,.245),red,.019)
for y,dia,depth,c in [(-1.123,.215,.054,metal),(-1.164,.176,.032,black)]:
    part((.7,y,.25),(dia,dia,depth),c,0,(pi/2,0,0),24)
for j in range(20):
    t=2*pi*j/20
    part((.7+.09*sin(t),-1.175,.25+.09*cos(t)),(.030,.048,.018),silver,0,(0,t,0))
for x,z in [(0,.033),(-.03,-.02),(.03,-.02)]:
    rod((.7+x,-1.178,.25+z),(.7+x,-1.187,.25+z),.013,gold)
# Protected low-profile camera mast. Both camera origins are just beyond the lens faces.
part((-1.655,0,.783),(.394,.233,.172),dark,.02)
rod((-1.655,0,.84),(-1.655,0,1.076),.062,silver,18)
rod((-1.655,0,.85),(-1.655,0,.962),.079,red,18)
part((-1.655,0,1.115),(.29,.336,.191),ivory,.03)
for s in signs:
    disc(-1.655+s*.154,0,1.115,.091,.043,dark)
    disc(-1.655+s*.177,0,1.115,.079,.029,silver)
    disc(-1.655+s*.194,0,1.115,.067,.018,lens)

# A single plane across the cabin. The central survey surface remains at
# (1.17, 0, .615) with its authored 388 x 242.5 mm active area.
tilt=.23
basis=Matrix.Rotation(tilt,3,'Y')
normal=basis@Vector((-1,0,0))
def D(x,y,h):return Vector((1.176,0,.614))+basis@Vector((x,y,h))
def panel(x,y,h,sz,c,b=.003,a=0):
    part(D(x,y,h),sz,c,b,basis@Matrix.Rotation(a,3,'X'))
def cap(x,y,h,r,d,c,n=28):
    part(D(x,y,h),(r*2,r*2,d),c,0,basis@Matrix.Rotation(pi/2,3,'Y'),n)
def text(txt,x,y,h,size,c):
    label(txt,D(x,y,h),size,c,normal)
panel(.084,0,0,(.152,1.263,.304),dark,.024)
panel(.008,0,0,(.013,1.219,.267),metal,.005)
panel(.001,0,0,(.006,.414,.251),lens,.002)
for s in signs:
    # Side supports leave knee and boot travel open over both pedal sets.
    part((1.278,s*.577,.305),(.116,.073,.48),metal,.018,(0,-.09,0))
    panel(-.002,s*.409,0,(.009,.385,.247),dark,.004)
    for t in signs:
        for yy in [.231,.585]:
            cap(-.007,s*yy,t*.103,.006,.003,silver,10)
            panel(-.009,s*yy,t*.103,(.001,.008,.0014),black,0,.45)
    panel(-.003,s*.21,0,(.011,.006,.25),black,.001)
# Metallic chamfer and a dark inward bevel sharing an unbroken circular profile.
gauges=[('ScoutSpeed',.311,60,'KM/H'),('ScoutCharge',.482,100,'SOC  %')]
dialH=.034
def bezel(y):
    rings=[]
    for x,r in [(-.005,.066),(-.012,.066),(-.015,.063),(-.015,.060),(-.014,.058),(-.010,.055)]:
        rings.append([bm.verts.new(D(x,y-r*sin(j*pi/32),dialH+r*cos(j*pi/32))) for j in range(64)])
    for i,(a,b) in enumerate(zip(rings,rings[1:])):
        for j in range(64):
            f=bm.faces.new([a[j-1],b[j-1],b[j],a[j]])
            f.material_index=[black,metal,silver,metal,dark][i]
for name,y,v,title in gauges:
    bezel(y)
    cap(-.008,y,dialH,.057,.004,black,64)
    marks=30 if v==60 else 25
    for j in range(marks+1):
        a=radians(-130+j*260/marks)
        major=j%5==0
        c=red if (v==100 and j<5) or (v==60 and j>=28) else ivory
        radius=.049 if major else .051
        panel(-.0105,y-radius*sin(a),dialH+radius*cos(a),
              (.0007,.00225 if major else .001,.008 if major else .004),c,0,a)
        if major:
            text(str(round(v*j/marks)),-.0107,y-.036*sin(a),dialH+.036*cos(a),.0128,ivory)
    text(title,-.0107,y,dialH-.021,.0097,silver)
    text('SPEED' if v==60 else 'CELL',-.0107,y,dialH+.018,.007,silver)
# Lower telltale, data plate and passenger-side breaker covers.
cap(-.008,.548,-.073,.012,.007,metal)
cap(-.013,.548,-.073,.009,.004,ready)
text('DRIVE',-.007,.505,-.073,.015,ivory)
text('06    /    EV',-.007,.260,-.073,.011,silver)
panel(-.009,-.412,.039,(.011,.315,.111),black,.004)
text('K E S T R E L',-.015,-.412,.054,.036,ivory)
text('SCOUT    /    6 X 6',-.015,-.412,.016,.023,red)
for j,c in enumerate([ivory,metal,metal,red]):
    y=-.305-j*.07
    cap(-.011,y,-.065,.021,.013,black)
    cap(-.023,y,-.065,.015,.017,c)
# Column with nested sleeves, switches on the grips and a recessed emblem.
hub=Vector((.746,seatY,.59))
rake=.323
wheelR=Matrix.Rotation(rake,3,'Y')
def W(x,y=0,h=0):return hub+wheelR@Vector((x,y,h))
for x1,x2,r,c in [(.016,.436,.022,metal),(.086,.224,.033,dark),(.182,.257,.037,metal),
                   (.2,.218,.038,red),(.252,.439,.046,black),(.34,.409,.056,metal)]:
    rod(W(x1),W(x2),r,c,28)
pedals=[('Brakes',seatY+.10,.131),('Gas',seatY-.10,.093)]
for name,y,w in pedals:
    part((1.069,y,.055),(.075,w+.026,.046),dark,.009)
    rod((1.069,y-w*.60,.076),(1.069,y+w*.60,.076),.015,silver,16)
objects=[finish('Scout')]
for name,y,_,_ in gauges:
    p=D(-.013,y,dialH)
    # Tapered pointer with short counterweight, exactly on the zero index.
    a=radians(-130)
    for d,length,width in [(.012,.038,.003),(.038,.016,.00175)]:
        panel(-.013,y-d*sin(a),dialH+d*cos(a),(.0016,width,length),red,0,a)
    cap(-.014,y,dialH,.007,.006,metal)
    cap(-.0175,y,dialH,.0043,.0018,black)
    objects.append(finish(name,p,tilt))
for name,y,w in pedals:
    p=Vector((1.069,y,.076))
    r=Matrix.Rotation(.408,3,'Y')
    def P(x,z):return p+r@Vector((x,0,z))
    part(P(0,.076),(.023,.048,.154),metal,.005,r)
    part(P(-.013,.103),(.019,w,.12),dark,.006,r)
    for j in range(6):
        part(P(-.024,.056+.018*j),(.004,w-.012,.008),silver,.001,r)
    objects.append(finish('Scout'+name,p))
part(hub,(.069,.127,.081),metal,.016,wheelR)
for x,r,h,c in [(-.033,.03,.012,dark),(-.041,.017,.006,red),(-.045,.012,.003,black)]:
    rod(W(x-h/2),W(x+h/2),r,c,32)
for s in signs:
    y=.151*s
    rod(W(0,.05*s),W(0,y,-.024),.018,silver,20)
    rod(W(0,y,-.078),W(0,y,.073),.022,dark,28)
    for z in [-.077,.072]:
        rod(W(0,y,z-.004),W(0,y,z+.004),.0228,metal,28)
    rod(W(0,y,.052),W(0,y,.064),.0228,red,28)
    part(W(-.005,s*.123,.036),(.028,.046,.05),black,.009,wheelR)
    for z in [.026,.045]:
        rod(W(-.019,s*.12,z),W(-.024,s*.12,z),.0075,silver if z<.04 else cyan,16)
objects.append(finish('ScoutSteer',hub,rake))
centers=[(x,y,-.29) for x in axles for y in (.96,-.96)]
for i,(x,y,z) in enumerate(centers):
    s=1 if y>0 else -1
    rod((x,s*.63,z),(x,s*.907,z),.071,dark,16)
    rod((x,s*.655,z),(x,s*.655,z+.116),.053,metal,16)
    objects.append(finish('ScoutHub'+str(i),(x,y,z)))
export('Scout',objects)
# Rounded shoulders with opposed traction blocks and recessed hub motors.
def ring(y,r,w,c):
    part((0,y,0),(2*r,2*r,w),c,0,(pi/2,0,0),36)
ring(0,.405,.257,black)
for s in signs:
    for y,r,w,c in [(.134,.387,.038,black),(.149,.315,.012,dark),(.152,.254,.011,metal),
                    (.157,.229,.006,red),(.159,.209,.006,dark),(.164,.106,.01,silver)]:
        ring(y*s,r,w,c)
    for j in range(36):
        a=2*pi*j/36
        part((.415*sin(a),s*.074,.415*cos(a)),(.047,.144,.028),dark,0,
             Matrix.Rotation(a,3,'Y')@Matrix.Rotation(s*.166,3,'Z'))
        if j%3==0:
            part((.151*sin(a),s*.166,.151*cos(a)),(.036,.008,.086),metal,0,(0,a,0))
            rod((.078*sin(a),s*.168,.078*cos(a)),(.078*sin(a),s*.172,.078*cos(a)),.01,black,6)
wheel=finish('ScoutWheel')
export('ScoutWheel',[wheel])
for p in centers:
    o=wheel.copy()
    bpy.context.collection.objects.link(o)
    o.location=p
bpy.data.objects.remove(wheel,do_unlink=True)
bpy.context.view_layer.update()
verts=[o.matrix_world@v.co for o in bpy.context.scene.objects for v in o.data.vertices]
for i,(lo,hi) in enumerate([(-2.30,2.30),(-1.20,1.20),(-.72,1.22)]):
    extent=min(v[i] for v in verts),max(v[i] for v in verts)
    print('axis',i,extent)
    assert extent[0]>=lo-.001 and extent[1]<=hi+.001
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Scout.blend'))

# Reuse the Kestrel electrical drivetrain and control schema, including native
# rear countersteer and the fixed centre axle. XML positions are right/up/forward ft.
root=ET.parse('vehicles/Kestrel/Kestrel.veh').getroot()
def fields(node,**values):
    for key,v in values.items():
        e=node.find(key)
        if e is None:e=ET.SubElement(node,key)
        e.text=str(v)
def loc(node,x,y,z):
    fields(node,X=-y/.3048,Y=z/.3048,Z=x/.3048)
root.attrib.update(Name='Kestrel Scout 6x6',SoundProfile='Standard',
                   SuspensionScale='.20',TitanPowerScale='1.08',TitanSlipAllowance='.18')
ET.SubElement(root,'ExpeditionMount',Forward='-1.44 0 1.115',Aft='-1.87 0 1.115',
              Screen='1.17 0 .615',Width='.388',Tilt='13.178029')
fields(root,StartHeightOffset=3.4)
root.find('MeshList')[0].set('Filename','Scout.fbx')
props=root.find('Properties')
lbs=str(2200/.45359237)
props.set('Mass_Empty',lbs)
props.find('BodyParts')[0].attrib.update(Mass=lbs,W='7.85',D='15.04',H='6.35')
fields(props.find('Inertia'),X=3850/1.35581795,Y=4510/1.35581795,Z=1300/1.35581795)
ground=root.find('GroundPoints')
ground.attrib.update(Reaction='230000',Damping='9000')
points=ground.find('Points')
points.clear()
for s in signs:
    for x,y,z in [(-2.16,.65,-.18),(2.16,.65,-.18),(-1.76,.51,-.41),(1.76,.51,-.41),
                  (0,.52,-.41),(-.224,.57,1.2),(-1.655,.14,1.21),(1.18,.6,.68),
                  (-1.55,1.16,.46),(1.55,1.16,.46),(0,1.16,.46)]:
        loc(ET.SubElement(ET.SubElement(points,'XMLGroundContactPointVertex'),'Point'),x,s*y,z)
for i,w in enumerate(root.iter('XMLWheel')):
    w.attrib.update(MeshFile='ScoutWheel.fbx',SuspensionNode='ScoutHub'+str(i),
                    Radius=str(.43/.0254),Width=str(.34/.0254))
    fields(w,SuspensionStiffness=54000,SuspensionDamping=8100,Mass=115,
           BrakeMainMax=1150,BrakeParkMax=1150,BrakeFriction=500)
    loc(w.find('Position'),*centers[i])
root.find('RoadDynamics').attrib.update(FrontBar='8200',RearBar='7500',FrontDamper='.78',RearDamper='.78')
root.find('.//ElectricDrive').attrib.update(PowerKW='90',BatteryKWh='98',RegenNm='60')
fields(root.find('.//XMLMotor'),PeakTorque=395,MaxRPM=3900)
fields(root.find('.//Transmission'),DriveRatio=11.6)
seats=root.find('Interior/OperatorPositions')
seats.append(copy.deepcopy(seats[0]))
for seat,s in zip(seats,[1,-1]):
    seat.attrib.update(Name='Pilot' if s>0 else 'Surveyor',AcousticOpening='Left' if s>0 else 'Right')
    for key in ['Location','VRLocation']:loc(seat.find(key),eyeX,seatY*s,eyeZ)
lights=root.find('Lights')
spot=lights.find('Spot')
lights.clear()
ET.SubElement(lights,'LightArrays')
for source,material,mode in [('Engine',head,'White'),('Engine',tail,'Dim'),('Brake',tail,'Bright'),
                             ('Brake',brake,'Bright'),('Reverse',back,'White'),('SignalLeft',left,'Bright'),
                             ('SignalRight',right,'Bright'),('Engine',ready,'Bright')]:
    ET.SubElement(lights,'Lens',Source=source,Material=materials[material].name,Mode=mode)
for s in signs:
    l=copy.deepcopy(spot)
    l.attrib.update(X='2.265',Y=str(.725*s),Z='.275',Yaw=str(5*s),Pitch='-7',Size='.049')
    lights.append(l)
sections=root.find('Controls/Sections')
steer=sections.find("XMLAxisSection[@Name='Steering']")
fields(steer,Gain=-30,Max=30,Min=-30,RotationType='XAxis',Scaler=1.65)
for (name,y,v,_),source,units in zip(gauges,['WheelRPM','FuelQty'],['KilometersPerHour','Percent']):
    section=copy.deepcopy(steer)
    section.set('Name',name)
    fields(section,Gain=1,Exponent=1,Max=360,Min=-360,Scaler=1,SpeedScale=1)
    fields(section.find('Affects'),Target='None',Disabled='true')
    ET.SubElement(section.find('NodeNames'),'XMLSectionNodeName',Name=name)
    visual=ET.SubElement(section,'VisualMap')
    fields(visual,Enabled='true',Kind='Segments')
    pts=ET.SubElement(visual,'Points')
    for a,b in [(0,0),(v,-260)]:ET.SubElement(pts,'XMLVisualMapPoint',Input=str(a),Output=str(b))
    sections.append(section)
    g=ET.SubElement(root.find('Controls/Groups'),'XMLAxisGroup',Name=name,Source='None',
                    SourceIndex='0',ControllerID='-1',Exponent='1')
    ET.SubElement(ET.SubElement(g,'Sections'),'XMLAxisGroupSections',SectionName=name,Scaler='1',Relative='false')
    av=ET.SubElement(root.find('Avionics/Inputs'),'XMLAvionicInput')
    fields(av,Source=source,Units=units,Index=0)
    ET.SubElement(ET.SubElement(av,'Groups'),'string').text=name
for name,_,_ in pedals:
    section=sections.find(f"XMLAxisSection[@Name='{name}']")
    fields(section,RotationType='YAxis',Scaler=-13)
    ET.SubElement(section.find('NodeNames'),'XMLSectionNodeName',Name='Scout'+name)
ET.SubElement(steer.find('NodeNames'),'XMLSectionNodeName',Name='ScoutSteer')
ET.indent(root)
ET.ElementTree(root).write(out/'Scout.veh',encoding='utf-8',xml_declaration=True)



# Check both eyes at the nominal seat position, including the moving yoke.
def visible(start,end):
    path=Vector(end)-Vector(start)
    return not bpy.context.scene.ray_cast(bpy.context.evaluated_depsgraph_get(),start,
                                          path.normalized(),distance=path.length)[0]
for s in signs:
    assert visible((-1.655+.215*s,0,1.115),(s*5,0,1.115)), 'Mast view blocked'
    for offset in (-.032,.032):
        eye=(eyeX,seatY*s+offset,eyeZ)
        for y in (-.194,0,.194):
            for h in (-.12125,0,.12125):
                assert visible(eye,(1.17+sin(tilt)*h,y,.615+cos(tilt)*h)), 'Survey screen blocked'
        if s>0:
            for name,y,_,_ in gauges:
                for dy,dh in [(0,0),(-.047,0),(.047,0),(0,.047),(0,-.047)]:
                    assert visible(eye,D(-.019,y+dy,dialH+dh)), 'Gauge blocked'
for gravity in (1.352,9.80665):
    scale=min(1,float(root.get('SuspensionScale'))*gravity/float(root.get('SuspensionReferenceGravity')))
    spring=sum(float(w.findtext('SuspensionStiffness')) for w in root.iter('XMLWheel'))
    sag=float(lbs)*.45359237*gravity/(scale*spring)
    assert 0<sag<.10
    print('Estimated static ride height (m)',.72-sag,'at gravity',gravity)
