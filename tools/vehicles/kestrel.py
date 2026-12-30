"""Blender background build from Sim2027 root. Body axes forward, left, up."""
import bpy,bmesh,math,copy
from mathutils import Vector,Matrix
from pathlib import Path
import xml.etree.ElementTree as ET
out=Path.cwd()/'vehicles'/'Kestrel'
out.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
palette=[(.82,.81,.73),(.045,.062,.076),(.24,.28,.31),(.96,.235,.035),(.02,.31,.39),(.018,.023,.026),(.54,.61,.62),(.85,.59,.19),(.6,.8,.9),(.9,.94,1),(.62,.03,.01)]
materials=[]
for i,c in enumerate(palette):
    m=bpy.data.materials.new(['Ceramic','Basalt','Titanium','Rescue','Teal','Carbon','Satin','Foil','Glass_Outer_Cabin','KestrelLED','KestrelBrake'][i])
    m.diffuse_color=(*c,1)
    m.use_nodes=True
    m.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(*c,1)
    materials.append(m)
def part(p,d,c,b=.012,angle=(0,0,0),sides=0,order='XYZ'):
    m=bmesh.new()
    if sides:bmesh.ops.create_cone(m,cap_ends=True,cap_tris=False,segments=sides,radius1=.5,radius2=.5,depth=1)
    else:bmesh.ops.create_cube(m,size=1)
    from mathutils import Euler
    m.transform(Matrix.Diagonal((*d,1)))
    m.normal_update()
    if b:bmesh.ops.bevel(m,geom=list(m.edges),offset=min(b,min(d)*.28),segments=2,affect='EDGES')
    m.transform(Matrix.Translation(p)@Euler(angle, order).to_matrix().to_4x4())
    for f in m.faces:f.material_index=c
    m.to_mesh(tmp)
    bm.from_mesh(tmp)
    m.free()
def rod(a,b,r,c):
    a,b=Vector(a),Vector(b)
    part((a+b)/2,(2*r,2*r,(b-a).length),c,0,(b-a).to_track_quat('Z','X').to_euler(),12)
def finish(name):
    mesh=bpy.data.meshes.new(name)
    for mat in materials:mesh.materials.append(mat)
    bm.to_mesh(mesh)
    print('Materials',set(p.material_index for p in mesh.polygons))
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,apply_unit_scale=False,apply_scale_options='FBX_SCALE_ALL',bake_anim=False)
    bm.clear()
    return obj
bm=bmesh.new()
tmp=bpy.data.meshes.new('part')
for mat in materials:tmp.materials.append(mat)
pi=math.pi
# Keel, shielded pressure shell, upper and lower window rails.
part((0,0,-.34),(5.98,1.93,.65),1,.16)
part((0,0,.07),(5.86,2.26,.38),0,.09)
part((2.86,0,.49),(.18,2.38,.71),0,.08)
part((2.93,0,.39),(.09,2.43,.18),3)
part((-2.81,0,1.16),(.15,2.39,1.95),0)
for s in (-1,1):
    y=1.15*s
    part((0,y,.58),(5.8,.14,.76),0,.05)
    part((-1.42,y,1.51),(2.8,.16,1.17),0,.05)
    part((0,1.23*s,.8),(5.73,.04,.15),3)
    for x in [-2.66,-1.51,-.2]:
        part((x,y*1.018,1.46),(.115,.15,1.25),1)
        part((x,1.24*s,1.51),(.076,.045,1.11),6)
    for x in [-2.09,-.85]:
        part((x,1.25*s,1.49),(1.06,.08,.89),2,.04)
        for j in range(11):part((x,1.304*s,1.17+.062*j),(.9,.038,.036),1,.004)
    for x in [-2.32,0,2.32]:
        rod((x-.47,.83*s,-.34),(x,1.61*s,-.47),.079,2)
        rod((x+.47,.83*s,-.34),(x,1.61*s,-.47),.079,2)
        rod((x,1.06*s,.48),(x,1.6*s,-.49),.094,3)
        part((x,s*1.67,.48),(1.68,.8,.105),1,.045)
        part((x,s*2.03,.50),(1.51,.056,.074),6)
    # Two crew seats, side consoles, restraints and handholds.
    a=.55*s
    part((1.24,a,.46),(.58,.52,.44),2)
    part((1.25,a,.71),(.68,.56,.14),1,.05)
    part((.92,a,1.06),(.16,.59,.86),1,.065,(0,-.12,0))
    part((.84,a,1.58),(.16,.37,.24),2,.06)
    for t in [-1,1]:
        part((1.025,a+t*.18,1.08),(.045,.06,.72),3)
        part((1.34,a+t*.34,.94),(.57,.1,.11),2)
    rod((1.49,a,.91),(1.43,a,1.09),.036,1)
    part((1.43,a,1.1),(.074,.085,.076),3)
    part((2.22,a,.84),(.67,.92,.35),1,.07)
    part((2.02,a,1.04),(.22,.63,.27),2,.035,(0,.28,0))
    part((1.906,a,1.073),(.022,.6,.218),1,.005,(0,.28,0))
    for j in range(12):
        z=.038+.091*(.5+.5*math.sin(j*1.48))
        part((1.882+.14*z,a-.264+j*.029,1.002+z/2),(.012,.022,z),4 if j<9 else 3,.002,(0,.28,0))
    for j in range(5):part((1.879,a+.113+j*.034,1.03),(.018,.027,.041),6 if j else 3,.003)
    for j in range(3):
        part((-2.25+j*.77,s*.89,1.12),(.72,.35,1.65),2,.045)
        for k in range(3):
            part((-2.25+j*.77,s*.697,.65+k*.48),(.64,.05,.42),0)
            part((-2.25+j*.77,s*.657,.76+k*.48),(.21,.035,.04),1)
    part((2.994,.91*s,.665),(.15,.46,.23),1,.04)
    for j in range(3):part((3.076,s*(.77+.14*j),.67),(.029,.111,.118),9)
    part((-2.942,s*.984,.79),(.07,.31,.12),10)
    rod((-2.66,s*.57,-.14),(-3.39,s*.57,-.93),.042,2)
for j in range(5):part((-2.88-.141*j,0,.08-.24*j),(.26,1.17,.057),2)
for s in (-1,1):
    part((-2.817+.08*s,0,1.17),(.075,1.28,1.79),1)
    part((-2.817+.123*s,0,1.17),(.055,1.12,1.68),0)
    part((-2.817+.157*s,0,1.52),(.039,.61,.38),1)
    part((-2.817+.185*s,0,1.52),(.03,.5,.29),4)
    part((-2.817+.17*s,0,.9),(.064,.4,.067),3)
# Open crew deck with a roll hoop and an independent sensor pedestal.
for s in (-1,1):
    rod((.46,s*1.08,.86),(.46,s*1.08,2.17),.065,2)
    rod((.46,s*1.08,2.17),(-.64,s*1.08,1.01),.046,2)
    rod((.46,s*1.08,.99),(2.78,s*1.08,.99),.047,3)
    part((-1.43,1.15*s,2.106),(2.86,.21,.095),2)
rod((.46,-1.08,2.17),(.46,1.08,2.17),.065,2)
part((-1.7,0,.68),(.48,.48,.87),1)
rod((-1.7,0,1.04),(-1.7,0,2.91),.073,2)
part((-1.7,0,2.92),(.38,.67,.23),0,.05)
for s in [-1,1]:rod((-1.54,.21*s,2.92),(-1.43,.21*s,2.92),.09,1)
# Glazing sits behind the pressure frame. Narrow rail across the sill.
part((2.76,0,1.159),(.015,2.33,.62),8,0)
part((2.76,0,1.47),(.041,2.37,.036),1)
part((2.8,0,.848),(.18,2.39,.074),1)
for s in [-1,1]:
    rod((2.76,s*1.15,.8),(2.76,s*1.15,1.47),.036,2)
    for j in range(7):
        part((2.47-j*.125,1.238*s,.57),(.071,.021,.176),3,.003,(0,-.32,0))
    for j in range(4):
        part((-2.42+j*.33,s*1.258,.574),(.25,.028,.09),1)
    part((2.94,s*.77,.11),(.33,.82,.13),1)
part((2.36,0,1.29),(.19,.628,.416),1,.028,(0,.23,0))
part((2.41,0,.98),(.1,.23,.39),2)
rod((-1.89,0,2.92),(-1.97,0,2.92),.083,1)
body=finish('Kestrel')
for j in range(48):
    a=j*pi/24
    for s in [-1,1]:part((.644*math.sin(a),s*.117,.644*math.cos(a)),(.048,.235,.046),2,.007,(0,a,s*.21),order='ZXY')
for r,w,c in [(.627,.432,5),(.493,.452,2),(.429,.46,1),(.191,.476,3),(.139,.49,6)]:
    part((0,0,0),(2*r,2*r,w),c,.013,(pi/2,0,0),64)
for j in range(12):
    a=j*pi/6
    part((.305*math.sin(a),0,.305*math.cos(a)),(.07,.47,.224),6,.01,(0,a,0))
wheel=finish('KWheel')
# Check mirrored sidewalls and concentric radial envelopes at every tread pitch.
v=[p.co for p in wheel.data.vertices]
for axis in range(3):
    print(axis,min(p[axis] for p in v),max(p[axis] for p in v))
    assert abs(min(p[axis] for p in v)+max(p[axis] for p in v))<1e-5
for side in [-1,1]:
    radii=[max(p.x*math.sin(j*pi/24)+p.z*math.cos(j*pi/24) for p in v if p.y*side>0) for j in range(48)]
    assert max(radii)-min(radii)<1e-5
    print('Tread runout (m)',max(radii)-min(radii))
for x in [-2.32,0,2.32]:
    for s in [-1,1]:
        o=wheel.copy();bpy.context.collection.objects.link(o);o.location=(x,1.68*s,-.49)
bpy.data.objects.remove(wheel,do_unlink=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Kestrel.blend'))
root=ET.parse('vehicles/ArmoredCar/ArmoredCarEV.veh').getroot()
root.attrib.update(Name='Kestrel 6x6 Expedition Rover',Pressurized='false')
root.attrib.update(ExpeditionMast='true',SuspensionReferenceGravity='1.352',
                   SuspensionScale='0.64',TitanPowerScale='1.25',TitanSlipAllowance='0.65')
mesh=root.find('MeshList')[0]
mesh.attrib.update(Filename='Kestrel.fbx',MeshScale='1')
ET.SubElement(mesh,'CoordinateSystem',ScaleMode='Meters')
def loc(el,x,y,z):
    for k,v in zip('XYZ',(-y,z,x)):
        el.find(k).text=str(v/.3048)
seat=root.find('Interior/OperatorPositions')[0]
seat.set('Name','Pilot')
for tag in ('Location','VRLocation'):loc(seat.find(tag),1.28,.55,1.52)
for path in ['Avionics/Inputs','Mirrors','GroundPoints/Points']:
    el=root.find(path)
    if el is not None:el.clear()
for x in (-2.8,.46,2.8):
    for y in (-1.18,1.18):
        for z in (-.58,.7,1.47 if x>1 else 2.2):
            p=ET.SubElement(ET.SubElement(root.find('GroundPoints/Points'),'XMLGroundContactPointVertex'),'Point')
            for k in 'XYZ':ET.SubElement(p,k)
            loc(p,x,y,z)
wheels=root.find('Chassis/Wheels')
for i in range(2):wheels.append(copy.deepcopy(wheels[i]))
for i,w in enumerate(wheels):
    w.set('SteerRatio',str([-1,1,0][i//2]))
    w.attrib.update(MeshFile='KWheel.fbx',Radius='26.25',Width='19.29')
    loc(w.find('Position'),[-2.32,2.32,0][i//2],1.68*(-1 if i%2 else 1),-.49)
    w.find('SuspensionStiffness').text='83000'
    w.find('SuspensionDamping').text='21800'
root.find('.//ElectricDrive').set('BatteryKWh','360')
for tag in ('Groups','Sections'):
    el=root.find('Controls/'+tag)
    for node in list(el)[3:-1]:el.remove(node)
    for node in el.findall('*/NodeNames'):node.clear()
lights=root.find('Lights')
ET.SubElement(lights,'Lens',Source='Engine',Material='KestrelLED',Mode='White')
ET.SubElement(lights,'Lens',Source='Brake',Material='KestrelBrake',Mode='Bright')
for s in (-1,1):
    ET.SubElement(lights,'Spot',Source='Engine',X='3.11',Y=str(s*.91),Z='.67',Yaw=str(s*6),Pitch='-6',Cone='21',Range='85',R='590',G='615',B='640',Size='.056',DayScale='.012',GlowCone='55',SoftRadius='10',BloomIntensity='1.23',BloomRadius='1.4',GlareIntensity='1',Diffraction='.05')
cmds=root.find('Commands/Cmds')
for cmd in list(cmds):
    if 'Mirror' in cmd.get('Name','') or 'Door' in cmd.get('Name',''):cmds.remove(cmd)
root.find('Avionics/Actuators').clear()
root.find('RoadDynamics').set('Ackermann','1')
ET.indent(root)
ET.ElementTree(root).write(out/'Kestrel.veh',encoding='utf-8',xml_declaration=True)
