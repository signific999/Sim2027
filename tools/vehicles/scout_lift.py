"""Generate the Raceta transverse lift in forward/left/up metres. No body FBX edits.
From the simulator root run Blender 5.2 --background --factory-startup --disable-autoexec
--python-exit-code 1 --python tools/vehicles/scout_lift.py.
"""
import math
import shutil
import xml.etree.ElementTree as ET
from pathlib import Path
from collections import defaultdict
import bmesh
import bpy
from mathutils import Matrix as M, Vector as V

assert bpy.app.background
folder = Path("vehicles/Raceta").resolve()
body = ET.parse(folder/"Raceta.veh").find("MeshList/XMLMeshLOD")
assert body.get("Filename") == "Raceta.fbx"
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.import_scene.fbx(filepath=str(folder/"Raceta.fbx"), use_image_search=False)
model = bpy.data.objects["cargo"]
# UFBX retains the source FBX scale. Blender importer normalizes units to metres.
bm = bmesh.new()
bm.from_mesh(model.data)
bm.transform(M.Scale(float(body.get("MeshScale"))*.3048*100, 4) @ model.matrix_world)
installed_span = max(v.co.x for v in bm.verts)-min(v.co.x for v in bm.verts)
assert 14.58 < installed_span < 14.60
# Preserve the original container faces and UVs on both sides of the new bay.
# A recessed divider closes each cut. No original faces remain behind the rover.
pieces = []
for s in [-1,1]:
    part = bm.copy()
    bmesh.ops.bisect_plane(part, geom=list(part.verts)+list(part.edges)+list(part.faces),
                           plane_co=(s*1.937,0,0), plane_no=(s,0,0), dist=1e-6, clear_inner=True)
    assert min(s*v.co.x for v in part.verts)>1.93699
    pieces.append(part)
bm.free()
fbm=folder/"ScoutLift.fbm"
fbm.mkdir(exist_ok=True)
used = sorted(set(f.material_index for p in pieces for f in p.faces))
materials=[model.data.materials[i] for i in used]
for mat in materials:
    for node in mat.node_tree.nodes:
        if node.type == "TEX_IMAGE" and node.image:
            file=Path(node.image.filepath).name
            src=folder/"Raceta.fbm"/file
            if src.is_file():
                shutil.copy2(src,fbm/file)
                node.image.filepath=str(fbm/file)
            else:
                raise RuntimeError(f"Missing retained cargo texture {file}")
for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj,do_unlink=True)
retained=[]
for name,p in zip(["CargoRear","CargoForward"],pieces):
    for f in p.faces:f.material_index=used.index(f.material_index)
    m=bpy.data.meshes.new(name)
    p.to_mesh(m)
    p.free()
    for mat in materials:m.materials.append(mat)
    m.update()
    obj=bpy.data.objects.new(name,m)
    bpy.context.collection.objects.link(obj)
    retained.append(obj)
print("Retained:",[(obj.name,len(obj.data.polygons)) for obj in retained],
      [mat.name for mat in materials])

palette=[]
def paint(name,color,rough=.55,metal=.0):
    m=bpy.data.materials.new(name)
    if not m.use_nodes:m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    m.diffuse_color=(*color,1.)
    shader.inputs['Base Color'].default_value=m.diffuse_color
    shader.inputs['Roughness'].default_value=rough
    shader.inputs['Metallic'].default_value=metal
    palette.append(m)
    return len(palette)-1

dark=paint("Lift graphite",(.028,.040,.055))
black=paint("Lift rubber",(.008,.013,.019),.88)
steel=paint("Lift gunmetal",(.10,.135,.162),.48,.59)
alum=paint("Lift brushed alloy",(.30,.35,.39),.35,.78)
chrome=paint("Clearcoat_Lift piston",(.41,.47,.51),.21,.90)
ivory=paint("Lift ceramic",(.54,.58,.59))
white=paint("Lift legends",(.86,.91,.91))
ochre=paint("Lift amber",(.95,.43,.038))
orange=paint("Lift vermilion",(.80,.094,.019))
teal=paint("Lift aqua",(.04,.58,.56))
red=paint("Clearcoat_Lift interlock",(.67,.016,.009))
ink=paint("Lift stencil",(.014,.037,.067))
rubber=paint("Lift traction",(.047,.057,.069),.86)
work=paint("Lift work lens",(.85,.93,1.))
lamp=paint("Lift locator lens",(.17,.86,.78))
ui=paint("Lift control lens",(.015,.057,.087))
axle=M.Identity(3)
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
pi=math.pi
def rot(axis,a):return M.Rotation(a,3,axis)

# Vertex normals and fillets are baked once. Each moving group has one native pivot.
parts=defaultdict(list)
group="LiftFrame"
pivots={"LiftRampL":V((0,3.30,-3.20)),"LiftRampR":V((0,-3.30,-3.20))}
def raw(points,faces,material):
    parts[group].append(([V(v) for v in points],faces,material))
def bevel_cube(c,dims,m,b=0,orient=axle):
    # Small bevels are reserved for visible outer skins, controls and lips.
    c=V(c)
    if not b:
        pts=[c+orient@V((x*dims[0]/2,y*dims[1]/2,z*dims[2]/2)) for z in [-1,1] for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        raw(pts,[(3,2,1,0),(4,5,6,7)]+[(i,(i+1)%4,(i+1)%4+4,i+4) for i in range(4)],m)
        return
    bm=bmesh.new()
    bmesh.ops.create_cube(bm,size=1)
    bmesh.ops.scale(bm,vec=V(dims),verts=bm.verts)
    bmesh.ops.bevel(bm,geom=list(bm.edges),offset=min(b,.45*min(dims)),segments=1,affect="EDGES")
    bm.verts.index_update()
    raw([c+orient@v.co for v in bm.verts],[tuple(v.index for v in f.verts) for f in bm.faces],m)
    bm.free()
box=bevel_cube
def tube(a,b,r,m,num=10):
    a,b=V(a),V(b)
    n=(b-a).normalized()
    u=n.cross(Z if abs(n.z)<.8 else X).normalized()
    v=n.cross(u)
    pts=[o+r*(u*math.cos(i*2*pi/num)+v*math.sin(i*2*pi/num)) for o in [a,b] for i in range(num)]
    faces=[tuple(reversed(range(num))),tuple(range(num,2*num))]
    for i in range(num):
        j=(i+1)%num
        faces.append((i,j,num+j,num+i))
    raw(pts,faces,m)
def beam(a,b,w,d,m):
    a,b=V(a),V(b)
    n=(b-a).normalized()
    u=n.cross(Z if abs(n.z)<.8 else X).normalized()
    box((a+b)/2,(w,d,(b-a).length),m,0,M((u,n.cross(u),n)).transposed())
def letter(text,center,width,material,side=1,height=None):
    # Font outlines become triangles, with their baseline horizontal from either side.
    font=bpy.data.curves.new("legend","FONT")
    font.body=text;font.align_x='CENTER';font.align_y='CENTER'
    font.resolution_u=3
    ob=bpy.data.objects.new("legend",font)
    bpy.context.collection.objects.link(ob)
    bpy.context.view_layer.update()
    ob=ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh=ob.to_mesh()
    pts=[v.co.copy() for v in mesh.vertices]
    bounds=[(min(p[i] for p in pts),max(p[i] for p in pts)) for i in range(2)]
    sx=width/(bounds[0][1]-bounds[0][0])
    sy=height/(bounds[1][1]-bounds[1][0]) if height else sx
    pts=[V(center)+V((-side*sx*(p.x-sum(bounds[0])/2),0,sy*(p.y-sum(bounds[1])/2))) for p in pts]
    raw(pts,[tuple(t.vertices) for t in mesh.polygons],material)
    ob.to_mesh_clear()
    bpy.data.objects.remove(ob.original,do_unlink=True)
    bpy.data.curves.remove(font)
def plate(c,w,h,side,material):
    # A single decal quad, with its normal facing the approach.
    center=V(c)
    raw([center-X*side*x*w+Z*z*h for x,z in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]],[(0,1,2,3)],material)
def deck_mark(x,y,w,d,z,m):
    raw([(x-w,y-d,z),(x+w,y-d,z),(x+w,y+d,z),(x-w,y+d,z)],[(0,1,2,3)],m)
def diagonal(x,y,z,w,h,off,side,m):
    raw([(x+sign*w+up*off,y,z+up*h) for sign,up in [(-side,-1),(side,-1),(side,1),(-side,1)]],[(3,2,1,0)],m)

# Retained pods meet sealed divider plates. Their bottom edges are level
# with the original crate rails. The overhead gantry is bolted to the keel.
for f in [-1,1]:
    box((f*1.936,0,-2.035),(.092,6.99,2.49),dark,.018)
    box((f*1.881,0,-2.055),(.028,6.80,2.23),steel)
    for y in [-2.34,-.78,.78,2.34]:
        box((f*1.861,y,-2.03),(.024,1.48,1.99),alum,.008)
        box((f*1.845,y,-1.99),(.012,1.29,1.75),steel)
        for dz in [-.55,-.40,-.25,-.10]:
            box((f*1.835,y,-1.95+dz),(.012,1.06,.042),dark)
        for n in [-1,1]:
            box((f*1.832,y+n*.62,-1.94),(.022,.032,1.37),alum)
        box((f*1.835,y,-1.34),(.019,1.06,.059),ivory)
    for s in [-1,1]:
        # Retracted rams still overlap the sleeve through the full 570 mm stroke.
        x,y=f*1.744,s*2.945
        tube((x,y,-2.59),(x,y,-.848),.079,dark,14)
        tube((x,y,-2.49),(x,y,-1.04),.084,ochre,14)
        for z in [-2.59,-2.45,-1.15,-1.015]:
            tube((x,y,z-.028),(x,y,z+.028),.095,steel,12)
        box((x,y,-.876),(.267,.34,.141),alum,.022)
        for z in [-2.44,-1.14]:
            box((f*1.815,y,z),(.18,.25,.068),dark)
        box((f*1.749,s*3.49,-2.08),(.187,.188,2.47),steel,.023)
        box((f*1.749,s*3.594,-2.05),(.114,.034,2.25),black)
        for j in range(8):
            box((f*1.749,s*3.615,-3.04+j*.276),(.12,.013,.108),ochre,0,rot('Y',-.25*f))
        # Side skirts seal off the void behind the stationary elevator channels.
        box((f*1.92,s*3.706,-2.05),(.151,.58,2.46),dark)
        box((f*2.653,s*3.799,-2.048),(1.59,.112,2.44),steel,.024)
        for x1 in [2.03,2.53,3.04,3.40]:
            box((f*x1,s*3.848,-2.045),(.062,.095,2.19),alum)
        for z in [-3.17,-1.00]:
            box((f*2.69,s*3.888,z),(1.69,.07,.091),dark)
        box((f*3.672,s*4.015,-2.052),(.116,.249,2.506),alum,.02)
        box((f*3.676,s*4.138,-2.052),(.07,.034,2.39),ink)
        for z in [-3.19,-2.05,-1.01]:
            box((f*3.672,s*3.77,z),(.135,.62,.103),steel)
    box((f*1.715,0,-.848),(.264,7.89,.179),dark,.012)
    for y in [-2.88,-1.47,0,1.47,2.88]:
        box((f*.83,y,-.889),(1.72,.116,.112),alum,.009)
        # Recessed ceiling lamps with a guard.
        box((f*.806,y,-.957),(.771,.212,.071),dark,.01)
        box((f*.806,y,-.995),(.70,.166,.012),work)
        for offset in [-.22,0,.22]:
            box((f*.806+offset,y,-1.006),(.014,.194,.012),steel)
for y in [-3.53,-2.17,-.73,.73,2.17,3.53]:
    box((0,y,-.812),(3.283,1.356,.119),steel)
for x in [-1.34,-.22,.22,1.34]:
    box((x,0,-.914),(.064,7.88,.066),dark)
for s in [-1,1]:
    # A cantilevered weather hood supports the sliding pocket doors.
    box((0,s*4.002,-.808),(7.46,.362,.282),dark,.026)
    box((0,s*4.004,-.659),(7.32,.30,.174),steel)
    box((0,s*4.19,-.769),(7.24,.026,.106),alum)
    box((0,s*4.186,-.887),(7.22,.032,.063),black)
    for x in [-3.46,-2.15,-.75,.75,2.15,3.46]:
        box((x,s*4.196,-.888),(.224,.021,.062),lamp)
    for f in [-1,1]:
        # Sliding doors. The frames are separate from the central ramp.
        group="LiftDoorF" if f>0 else "LiftDoorA"
        y=s*4.014
        box((f*.89,y,-2.11),(1.761,.085,2.306),ink,.02)
        # Undertray lips follow their respective door pockets. They clear the
        # extended jack shoes by travelling only with the platform stowed.
        box((f*.89,y,-3.304),(1.764,.094,.098),dark,.01)
        box((f*.89,s*3.683,-3.353),(1.765,.751,.042),steel,.011)
        for x in [.21,.88,1.55]:
            box((f*x,s*3.685,-3.385),(.067,.628,.023),dark)
        for js in range(6):
            plate((f*(.14+js*.295),s*4.062,-3.30),.146,.018,s,alum)
        box((f*.89,y+s*.043,-2.112),(1.699,.037,2.193),alum,.015)
        for j,z in enumerate([-1.384,-2.097,-2.816]):
            box((f*.89,y+s*.065,z),(1.629,.022,.666),ivory if j!=1 else dark,.01)
            if j==1:
                plate((f*.887,y+s*.078,z+.199),1.56,.015,s,teal)
                plate((f*.887,y+s*.078,z-.198),1.56,.015,s,teal)
                caption='SCOUT' if f==s else 'BAY 01'
                letter(caption,(f*.89,y+s*.079,z),1.23,white,s,.241)
            else:
                for t in [-.22,-.115,.115,.22]:
                    box((f*.885,y+s*.078,z+t),(1.399,.014,.026),alum)
        for x in [.012,1.741]:
            box((f*x,y+s*.053,-2.11),(.024,.052,2.217),steel)
        for x in [.238,.88,1.521]:
            tube((f*x,y-.061,-.946),(f*x,y+.061,-.946),.074,steel,10)
        for j in range(9):
            diagonal(f*(.143+j*.188),y+s*.078,-3.178,.052,.037,.036*f,s,ink)
        for x in [.131,1.652]:
            for z in [-1.134,-2.125,-3.054]:
                tube((f*x,y+s*.077,z),(f*x,y+s*.086,z),.018,steel,6)
    group="LiftFrame"
    # Each EVA station is suspended OUTSIDE the path of the doors.
    cx=2.16
    for ex in [-.275,.275]:
        box((cx+ex,s*4.151,-1.533),(.053,.069,1.49),steel,.009)
        box((cx+ex,s*4.185,-1.51),(.037,.017,1.276),ivory)
    box((cx,s*4.157,-2.43),(.694,.105,.865),steel,.025)
    box((cx,s*4.211,-2.43),(.644,.014,.799),dark)
    box((cx,s*4.238,-2.003),(.757,.26,.036),alum,.012)
    box((cx,s*4.238,-2.019),(.616,.139,.01),work)
    box((cx,s*4.219,-2.155),(.59,.011,.169),black)
    for ex in [-.317,.317]:
        for z in [-2.04,-2.82]:
            tube((cx+ex,s*4.211,z),(cx+ex,s*4.223,z),.011,chrome,6)
    suffix='L' if s>0 else 'R'
    group='LiftStatus'+suffix
    plate((cx,s*4.225,-2.155),.554,.14,s,ui)
    group='LiftFrame'
    for j,row in enumerate([('OPEN','CLOSE'),('OUT','IN'),('STOP','RESUME')]):
        z=-2.335-j*.165
        for sign,title in zip([1,-1],row):
            x=cx+sign*s*.145
            box((x,s*4.222,z),(.27,.022,.147),black,.008)
            group='LiftButton'+suffix+'_'+title
            material={'STOP':red,'RESUME':teal,'OPEN':ochre,'CLOSE':alum}.get(title,steel)
            box((x,s*4.230,z),(.255,.010,.126),material,.004)
            letter(title,(x,s*4.236,z),min(.201,.043*len(title)),ink if material in [ochre,teal,alum] else white,s,.048)
            group='LiftFrame'
    letter('CARGO    /    01',(cx,s*4.220,-2.787),.37,white,s,.032)

# Lift tray, moving shoes, cartridge posts and captive rod ends.
group="LiftDeck"
z0=-3.20
box((0,0,z0-.061),(3.3,6.6,.090),dark,.011)
box((0,0,z0-.025),(3.264,6.575,.032),steel,.007)
for x in [-1.55,-.47,.47,1.55]:
    box((x,0,z0-.109),(.104,6.44,.014),alum)
for y in [-2.84,-2.21,-1.55,-.77,0,.77,1.55,2.21,2.84]:
    box((0,y,z0-.108),(3.088,.072,.016),steel)
for i in range(9):
    y=(i-4)*.72
    box((0,y,z0-.011),(.92,.699,.016),dark)
    for x in [-.38,.38]:
        box((x,y,z0-.002),(.094,.684,.004),steel)
    for j in range(8):
        deck_mark(0,y+(j-3.5)*.081,.26,.012,z0-.002,black)
    for x in [-.337,.337]:
        deck_mark(x,y,.011,.329,z0+.0002,ivory)
for f in [-1,1]:
    box((f*.96,0,z0-.007),(.696,6.589,.014),rubber)
    # Direction-neutral wheel lanes with alternating embedded cleats.
    for j in range(72):
        y=(j-35.5)*.09
        for t in [-1,1]:
            x=f*.96
            raw([(x,y-.024,z0+.0006),(x+t*.284,y+.006,z0+.0006),(x+t*.284,y+.03,z0+.0006),(x,y,z0+.0006)],
                [(0,1,2,3) if t>0 else (3,2,1,0)],steel)
    for x in [.584,1.337]:
        box((f*x,0,z0-.006),(.035,6.537,.012),ochre)
    for j in range(11):
        y=(j-5)*.58
        box((f*1.49,y,z0-.006),(.201,.558,.012),steel)
        deck_mark(f*1.485,y,.016,.213,z0+.0005,teal)
    for s in [-1,1]:
        x,y=f*1.744,s*2.945
        tube((x,y,-3.245),(x,y,-1.831),.047,chrome,14)
        tube((x,y,-3.224),(x,y,-3.112),.067,alum,14)
        tube((x,y,-3.145),(x,y,-3.120),.074,ochre,12)
        box((f*1.674,y,-3.229),(.324,.264,.151),steel,.021)
        tube((f*1.788,y,-3.217),(f*1.841,y,-3.217),.053,alum)
        tube((f*1.828,y,-3.217),(f*1.853,y,-3.217),.024,black,6)
    for y in [-1.55,0,1.55]:
        box((f*1.547,y,z0+.022),(.513,.275,.046),dark,.006)
        for s in [-1,1]:
            tube((f*1.313,y+s*.084,z0+.065),(f*1.799,y+s*.084,z0+.065),.023,steel,8)
    if f==1:
        box((1.548,.70,z0+.021),(.501,.269,.046),dark,.006)
        for s in [-1,1]:
            tube((1.309,.70+s*.078,z0+.066),(1.799,.70+s*.078,z0+.066),.024,chrome,8)
    # Transport restraints seat against the outer sidewalls. Release by
    # sliding 380 mm, leaving the full width of both drive lanes clear.
    group="LiftLockF" if f>0 else "LiftLockA"
    for y in [-1.55,0,1.55]:
        box((f*1.385,y,z0+.262),(.091,.192,.419),ochre,.016)
        box((f*1.361,y,z0+.078),(.146,.238,.075),steel,.009)
        box((f*1.25,y,z0+.428),(.211,.158,.099),alum,.018)
        box((f*1.163,y,z0+.428),(.055,.206,.156),rubber,.009)
        box((f*1.205,y,z0+.428),(.028,.227,.174),dark,.006)
        tube((f*1.358,y-.12,z0+.43),(f*1.358,y+.12,z0+.43),.043,steel,10)
        for s in [-1,1]:
            tube((f*1.358,y+s*.108,z0+.43),(f*1.358,y+s*.135,z0+.43),.021,chrome,6)
    if f==1:
        y=.70
        # Service arm retracts with the positive-X clamp. Paired high-current
        # conductors feed a recessed 100 mm charging plug on the Scout flank.
        box((1.372,y,z0+.514),(.106,.135,.942),dark,.015)
        box((1.37,y,z0+.083),(.135,.224,.106),steel,.014)
        box((1.37,y,z0+.537),(.116,.140,.523),alum,.008)
        for side in [-1,1]:
            tube((1.382,y+side*.077,z0+.13),(1.382,y+side*.077,z0+.895),.014,orange,8)
            tube((1.382,y+side*.077,z0+.895),(1.32,y+side*.035,z0+.971),.014,orange,8)
        for a,b,r,m in [(1.384,1.442,.079,dark),(1.27,1.384,.069,orange),
                        (1.22,1.27,.067,black),(1.194,1.22,.049,chrome)]:
            tube((a,y,z0+.97),(b,y,z0+.97),r,m,12)
        for dy in [-.021,.021]:
            tube((1.191,y+dy,z0+.97),(1.205,y+dy,z0+.97),.009,ochre,6)
    group="LiftDeck"
# Each hinge rotates through 90 deg plus atan(0.13/1.20). A wedge reduces
# the thickness to zero at the toe. No underside face dips below ground.
L=math.hypot(1.20,.13)
for s in [-1,1]:
    group="LiftDeck"
    for x in [-1.431,-.49,.49,1.431]:
        tube((x-.105,s*3.295,z0-.038),(x+.105,s*3.295,z0-.038),.037,chrome,10)
    group="LiftRampL" if s>0 else "LiftRampR"
    def pt(x,depth,h):
        return (x,s*(3.30+depth),z0+h)
    tip=.00025
    section=[(0,0),(.074,0),(.066,.40),(.024,.86),(tip,L-.014),(0,L)]
    n=len(section)
    pts=[pt(x,t,h) for x in [-1.64,1.64] for t,h in section]
    fs=[tuple(reversed(range(n))),tuple(range(n,2*n))]
    for j in range(n):
        k=(j+1)%n
        fs.append((j,k,k+n,j+n))
    raw(pts,fs if s>0 else [tuple(reversed(f)) for f in fs],steel)
    def mark(x,w,lo,hi,m,d=.00065):
        p=[pt(x-w,-d,lo),pt(x+w,-d,lo),pt(x+w,-d,hi),pt(x-w,-d,hi)]
        raw(p,[(0,1,2,3) if s>0 else (3,2,1,0)],m)
    for f in [-1,1]:
        mark(.96*f,.35,.018,L-.03,rubber)
        for i in range(14):
            h=i*.079+.06
            mark(.96*f,.313,h,h+.024,alum,.00135)
        for x in [.574,1.35]:
            mark(x*f,.018,.04,L-.04,ochre)
        mark(f*1.528,.083,.018,L-.024,black)
        for i in range(7):
            mark(f*1.528,.071,.042+i*.163,.111+i*.163,ochre,.00135)
        for x in [.427,1.401]:
            tube(pt(f*x-.092,.03,.012),pt(f*x+.092,.03,.012),.027,steel,10)
    mark(0,.455,.018,L-.025,dark)
    for i in range(14):
        mark(0,.395,.04+i*.081,.069+i*.081,steel,.00135)
    for i in range(20):
        mark((i-9.5)*.155,.062,L-.039,L-.012,ochre if i%2 else black,.0019)

# Combine by kinematic owner and compact the material table per object. The
# FBX exporter retains the explicit hinge origins through the native loader.
animated=["LiftDeck","LiftDoorF","LiftDoorA","LiftRampL","LiftRampR","LiftLockF","LiftLockA"]
for name,pieces in parts.items():
    origin=pivots.get(name,V((0,0,0)))
    vertices=[];faces=[];slots=[];local={}
    for pts,polys,m in pieces:
        local.setdefault(m,len(local))
        offset=len(vertices)
        vertices.extend([v-origin for v in pts])
        faces.extend([tuple(offset+i for i in f) for f in polys])
        slots.extend([local[m]]*len(polys))
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    for m in local:mesh.materials.append(palette[m])
    for poly,m in zip(mesh.polygons,slots):poly.material_index=m
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    obj.location=origin
bpy.context.view_layer.update()
def world(name):
    ob=bpy.data.objects[name]
    return [ob.matrix_world@v.co for v in ob.data.vertices]
triangles=0
for o in bpy.data.objects:
    o.data.calc_loop_triangles()
    triangles+=len(o.data.loop_triangles)
print("Lift total",triangles,"triangles")
for n in animated:
    points=world(n)
    print(n,tuple(round(min(v[i] for v in points),3) for i in range(3)),tuple(round(max(v[i] for v in points),3) for i in range(3)))
for sign in [1,-1]:
    ramp="LiftRampL" if sign==1 else "LiftRampR"
    pivot=pivots[ramp]
    for d in range(25):
        rotation=rot('X',-sign*(pi/2+math.atan2(.13,1.2))*d/24)
        pts=[rotation@(v-pivot)+pivot-Z*.57 for v in world(ramp)]
        assert min(v.z for v in pts)>-3.9001
        assert max(abs(v.x) for v in pts)<1.645
    assert abs(min(p.z for p in pts)+3.90)<.0001
    assert abs(max(sign*p.y for p in pts)-4.5)<.0001
    p=world("LiftLockF" if sign==1 else "LiftLockA")
    assert min(v.x*sign for v in p)+.38>1.49
    assert max(v.x*sign for v in p)+.38<1.83
    p=world("LiftDoorF" if sign==1 else "LiftDoorA")
    assert min(v.x*sign for v in p)+1.82>1.80
assert min(p.z for p in world("LiftDeck"))-.57>-3.90
assert all(abs(v.x)>1.935 for o in retained for v in world(o.name))
bpy.ops.export_scene.fbx(filepath=str(folder/"ScoutLift.fbx"),global_scale=.01,
    axis_forward="-Y", axis_up="Z", add_leaf_bones=False,bake_anim=False,
    object_types={'MESH'}, mesh_smooth_type="OFF",path_mode="RELATIVE")
# Drop orphaned import data to leave just the editable, standalone assembly.
bpy.data.orphans_purge(do_recursive=True)
for im in bpy.data.images:
    if im.filepath and Path(im.filepath).parent == fbm:
        im.filepath="//ScoutLift.fbm/"+Path(im.filepath).name
bpy.ops.wm.save_as_mainfile(filepath=str(folder/"ScoutLift.blend"),relative_remap=False)
