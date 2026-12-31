"""Bake F-15D near trim and distant cockpit from the original exported interior.
Run in a fresh Blender 5.2 background process from the repository root.
"""
from pathlib import Path
from math import cos, sin, pi, tau
from mathutils import Vector as V
import sys
import subprocess
import json
import bpy
import numpy as np

if not bpy.app.background:
    raise RuntimeError('Use background Blender. This cook creates a temporary scene.')
out = Path('vehicles/F15D').resolve()
work = Path('build/f15-interior').resolve()
work.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
# Optionally supply a legacy source FBX to rebuild the primary castings.
base=Path(sys.argv[sys.argv.index('--legacy-source')+1]).resolve() if '--legacy-source' in sys.argv else out/'f15d-interior.fbx'
bpy.ops.import_scene.fbx(filepath=str(base))
# Resolve aliases used by the imported legacy Blender materials inside the review scene.
for im in bpy.data.images:
    filename=Path(im.filepath).name
    local=out/'f15d-interior.fbm'/filename
    if filename.startswith('EagleGauges'):
        local=out/filename
    if filename=='all-interior-0.jpg':
        local=local.with_suffix('.png')
    if filename=='digital-numbers-amber.rgb':
        local=out/'digital-numbers-amber.png'
    if local.is_file():
        im.filepath=str(local)

objects = [o for o in scene.objects if o.type == 'MESH' and len(o.data.vertices)]
sys.path.insert(0,str(Path(__file__).parent))
import f15_gauges as castings
if not bpy.data.materials.get('Eagle instrument enamel'):
    assert sum(len(o.data.loop_triangles) for o in objects)==171621
    castings.rebuild(scene,out)
    castings.soften_masks(scene)
    objects=[o for o in scene.objects if o.type=='MESH' and len(o.data.vertices)]
    # Only primary geometry is present here. Keep the detail and proxy out of it.
    bpy.ops.export_scene.fbx(filepath=str(out/'f15d-interior.next.fbx'),apply_unit_scale=True,path_mode='RELATIVE',
                          global_scale=1,axis_forward='-Y',axis_up='Z',bake_anim=False,add_leaf_bones=False)
    (out/'f15d-interior.next.fbx').replace(out/'f15d-interior.fbx')
print('Primary triangles',sum(len(o.data.loop_triangles) for o in objects))

# Blender honours FBX centimetres. Fit in raw coordinates used by the native loader.
def coords(o):
    return np.array([tuple(o.matrix_world @ v.co) for v in o.data.vertices]) * 100

source = {o.name: coords(o) for o in objects}
source_points = np.vstack(list(source.values()))
lo, hi = source_points.min(0), source_points.max(0)
assert np.allclose(hi-lo, [3.724672, 1.270388, 1.284955], atol=.0002)

# Shared linear-RGB finish swatches with a woven webbing inset.
colors = dict(
    seal=(.008,.009,.011), enamel=(.022,.026,.029), nickel=(.165,.16,.143),
    rim=(.071,.078,.082), web=(.131,.130,.080), seam=(.066,.066,.038),
    bluegray=(.067,.083,.095))
colors.update(canvas=(.095,.104,.056),seat=(.081,.089,.049),
              oxide=(.35,.021,.009),
              slate=(.045,.058,.068),grip=(.018,.017,.016))
keys=['OFLY|FRZ','UP|DATE','SEL|O/S','+|1','N|2','-|3','W|4','A|5','E|6','R|7','S|8','B|9','CLR','0','ENTR','MARK']
for key in keys:
    colors['legend '+key]=(.069,.079,.087)
for key in ['F-15D','LIFT','EMERG JETT','STEER MODE','EMERG BK','STEER','BEACON','MODE','DATA SELECT','DEST DATA']:
    colors['legend '+key]=(.019,.022,.025)
colors['legend PUSH TO|JETT']=(.084,.022,.016)
atlas=out/'EagleFinishes.png'
subprocess.run(['python',str(Path(__file__).with_name('f15_finishes.py')),str(atlas)],
               input=json.dumps(colors),text=True,check=True)
image=bpy.data.images.load(str(atlas))
paint = bpy.data.materials.new('Eagle interior hardware')
if not paint.node_tree:
    paint.use_nodes = True
tex = paint.node_tree.nodes.new('ShaderNodeTexImage')
tex.image = image
paint.node_tree.links.new(tex.outputs[0],paint.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
glass = bpy.data.materials.new('Glass_Gauge_Eagle')
glass.diffuse_color = (.08,.10,.11,.04)
detail = []

def part(label, points, faces, finishes, uv=None, smooth=False):
    mesh = bpy.data.meshes.new(label)
    mesh.from_pydata([tuple(V(p)*.01) for p in points], [], faces)
    assert not mesh.validate(), label
    o = bpy.data.objects.new(label,mesh)
    scene.collection.objects.link(o)
    if finishes is None:
        mesh.materials.append(glass)
        o.display_type='WIRE'
    else:
        mesh.materials.append(paint)
        layer = mesh.uv_layers.new()
        for poly,finish in zip(mesh.polygons,finishes,strict=True):
            poly.use_smooth = smooth
            slot=list(colors).index(finish)
            for k in poly.loop_indices:
                u,v=uv[mesh.loops[k].vertex_index] if uv else (.5,.5)
                layer.data[k].uv=((slot%8+.08+.84*u)/8,(slot//8+.08+.84*v)/8)
    detail.append(o)
    return o

def strip(label, rows, finishes, closed=True, smooth=False):
    n = len(rows[0])
    faces, materials = [], []
    for j in range(len(rows)-1):
        for k in range(n if closed else n-1):
            a,b=j*n+k,j*n+(k+1)%n
            faces.append((a,b,b+n,a+n))
            materials.append(finishes[j])
    uv=[(k/(n-1),j/(len(rows)-1)) for j in range(len(rows)) for k in range(n)]
    return part(label,[v for row in rows for v in row],faces,materials,uv,smooth)

X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
def ring(label, c, profile, finishes, steps, u=Y, v=Z):
    front = v.cross(u)
    rows=[[V(c)+front*d+r*(u*cos(tau*i/steps)+v*sin(tau*i/steps))
           for i in range(steps)] for r,d in profile]
    strip(label,rows,finishes)

def pipe(label, points, radius, finish, steps=8):
    p=list(map(V,points))
    rows=[]
    for i,c in enumerate(p):
        t=(p[min(i+1,len(p)-1)]-p[max(i-1,0)]).normalized()
        u=t.orthogonal().normalized() if not i else (u-t*t.dot(u)).normalized()
        v=t.cross(u)
        rows.append([c+radius*(u*cos(tau*j/steps)+v*sin(tau*j/steps)) for j in range(steps)])
    strip(label,rows,[finish]*(len(rows)-1),smooth=True)

# A single transparent cover per aperture. All castings are in the primary mesh.
aft=V((-1.4635,.0088,.1375))
def lens(label,c,r,n=48):
    edge=[c+X*.00032+r*(Y*cos(tau*i/n)-Z*sin(tau*i/n)) for i in range(n)]
    part(label+' lens',edge,[list(range(n))],None)
for rear in (False,True):
    for i,(front,back,position,r,*_) in enumerate(castings.stations):
        if rear and not back:continue
        c=V(position)*.001+aft*int(rear)
        if rear and i==6:c=V((5.8228,-.3653,.9221))
        if rear and i==5:c.x=5.8212
        lens(front,c,r*.001)
    for y,z,r,h in castings.engine:
        lens('Engine',V((7280.95,y,z))*.001+aft*int(rear),r*.001,36)

lens('Aft fuel quantity',V((5.82185,-.33325,1.03304)),.0236)
# Rolled front lip, at the original HUD shade edge below the combiner.
lip=[(7.1348,-.1382,1.2695),(7.1066,-.1157,1.2814),(7.1066,.0867,1.2814),(7.1348,.1206,1.2695)]
pipe('Glare shield roll',lip,.0045,'enamel',14)
pipe('Edge braid',[(x-.0043,y,z) for x,y,z in lip],.00055,'rim')

# Recessed octagonal borders around the 20 existing MPCD button faces.
for name,a in source.items():
    if not name.startswith(('button-left-','button-right-','button-top-','button-bottom-')):
        continue
    c=V((a.max(0)+a.min(0))*.5)
    c.x=a[:,0].min()
    boundary=[(1,.75),(.75,1),(-.75,1),(-1,.75),(-1,-.75),(-.75,-1),(.75,-1),(1,-.75)]
    rows=[[c-X*d+Y*(r*y)+Z*(r*z) for y,z in boundary]
          for r,d in ((.0051,-.0025),(.0051,-.00035),(.00555,.0001),(.00615,-.00025),(.00635,-.003))]
    strip('Button edging',rows,['seal','rim','enamel','seal'])

# Static twin-console toggles already have individual stems. Seat a machined
# washer against each panel at the base of the stem and add a keyed hex nut.
for name,a in source.items():
    if 'switch' not in name:
        continue
    dx,dy,dz=np.ptp(a,axis=0)
    if not (.003<dx<.011 and .003<dy<.011 and .016<dz<.032):
        continue
    c=V((a.max(0)+a.min(0))*.5)
    if abs(c.y)<.28:
        continue
    offset=.1375 if c.x<6 else 0
    c.z=(.6761 if c.y<0 else .6615)+offset
    ring('Toggle washer',c,[(.0032,-.002),(.0032,.0009),(.0065,.0009),(.00695,.00045),(.00695,-.002)],
         ['seal','rim','nickel','enamel'],16,X,-Y)
    ring('Hex nut',c,[(.0033,.0008),(.0033,.0024),(.0049,.0024),(.0055,.00195),(.0055,.0008)],
         ['seal','nickel','rim','enamel'],6,X,-Y)

# The airframe already contains the ACES seat structures. The two seat pads
# differ from the instrument station spacing, so use their measured offsets.
for shift in (V((0,0,0)),V((-1.46624,0,-.02175))):
    for side in (-1,1):
        def strap(t,u):
            z=.686+.61*t
            y=side*(.162-.074*t+.006*sin(pi*t))+u
            x=np.interp(z,[.686,.73,.82,.90,.95,1,1.05,1.13,1.22,1.25,1.278,1.296],
                        [6.57,6.635,6.637,6.624,6.607,6.579,6.558,6.545,6.548,6.549,6.546,6.492])
            return shift+V((x+.002+.013*np.exp(-((z-1.027)/.024)**2)+.0014*(1-(u/.022)**2),y,z))
        rows=[[strap(j/48,u) for u in (-.022,-.019,0,.019,.022)] for j in range(49)]
        strip('Shoulder harness',rows,['web']*48,False,True)
        for u in (-.022,.022):
            pipe('Binding',[strap(j/48,u) for j in range(49)],.00125,'seam')
        for u in (-.026,.026):
            pipe('Buckle side',[strap(t,u)+X*.003 for t in (.55,.61)],.003,'rim')
        for t in (.55,.58,.61):
            pipe('Buckle bar',[strap(t,u)+X*.003 for u in (-.026,.026)],.003,'nickel')

def pad(name,c,w,h,d,finish,u=-Y,v=Z,edge='rim'):
    # Clockwise side wall from the raised face down to its mounting plane.
    normal=u.cross(v)
    a,b=w*.5,h*.5
    bevel=min(a,b,d)*.22
    points=[]
    uvs=[]
    faces=[]
    mats=[]
    for i,(inset,z) in enumerate(((bevel,d),(0,d-bevel),(0,0))):
        j=i*8
        x,y=a-inset,b-inset
        for k,(p,q) in enumerate([(x,y-bevel),(x-bevel,y),(-x+bevel,y),(-x,y-bevel),
                                    (-x,-y+bevel),(-x+bevel,-y),(x-bevel,-y),(x,-y+bevel)]):
            points.append(c+u*p+v*q+normal*z)
            uvs.append((.5+.5*p/x,.5+.5*q/y))
            if i:
                t=j+(k+1)%8
                faces.append((j+k,t,t-8,j+k-8))
                mats.append(edge if i==1 else 'seal')
    part(name,points,[tuple(range(8))]+faces,[finish]+mats,uvs)

def dzus(c,u=-Y,v=Z):
    axis=u.cross(v)
    ring('Captive fastener',c,[(.00005,.00125),(.0031,.00125),(.00375,.0007),(.00385,-.0003)],
         ['rim','nickel','seal'],12,-u,v)
    pad('Quarter turn slot',c+axis*.00119,.0047,.00085,.0002,'seal',u,v,'seal')

# Removable blanking panels cover the unused equipment positions in the aft tub.
for y,z,w,h in [(.260,1.066,.117,.190),(-.207,1.250,.124,.098)]:
    c=V((5.822,y,z))
    pad('Blanking plate gasket',c,w+.004,h+.004,.002,'seal')
    pad('Powder coated access plate',c-X*.0018,w,h,.003,'slate')
    for k in [-1,1]:
        for side in [-1,1]:
            dzus(c-X*.0048+Y*(side*(w/2-.009))+Z*(k*(h/2-.009)))
    if y>0:
        pad('Data plate',c-X*.0048,.061,.033,.0016,'legend F-15D')
        for k in range(6):
            pad('Cooling vent',c-X*.0048+Z*(.045+k*.006),.07,.0027,.0014,'seal',edge='enamel')
    else:
        for k in range(8):
            pad('Equipment louvre',c-X*.0048+Z*(-.0245+k*.007),.083,.0037,.003,'enamel',edge='rim')

# The navigation keypad was part of a painted panel. Key centres measured
# from a 240 mm ortho view with the top surface at 676.1 mm.
for shift in [V(),aft]:
    for i,key in enumerate(keys):
        row,col=divmod(i,3)
        x,y=(7.1145,-.353) if i==15 else (7.0946-.017*row,-.3584-.0208*col)
        c=shift+V((x,y,.6761))
        pad('Key socket',c,.0179,.0149,.0012,'seal',-Y,X,'enamel')
        pad('Nav key '+key,c+Z*.001,.0148,.0118,.0043,'legend '+key,-Y,X)
    for y in [-.273,.30]:
        pipe('Console edge bead',[shift+V((x,y,.651 if y>0 else .661)) for x in (6.64,7.25)],
             .0022,'grip')

# Machined outer ferrules around the existing selector bases. Keep the face
# and index visible, with their original UVs and all input references.
for name,a in source.items():
    dx,dy,dz=np.ptp(a,axis=0)
    c=V((a.min(0)+a.max(0))*.5)
    if 'knob' not in name or abs(c.y)<.28 or not (.015<dx<.028 and .015<dy<.028 and .008<dz<.022):
        continue
    r=float(max(dx,dy))*.5
    c.z=a[:,2].min()
    ring('Selector foot',c,[(r*.83,-.001),(r*.84,.0021),(r+.001,.0021),(r+.0019,.0015),(r+.0019,-.001)],
         ['grip','enamel','rim','seal'],20,X,-Y)

# Clear covers and outside recesses fitted to the actual screen polygons.
# Keep the screen UVs and the existing live image untouched behind the glass.
for name in ('I_panel','vsd-mount.001','mpcd-mount'):
    obj=next(o for o in objects if o.name==name)
    slot=next(i for i,m in enumerate(obj.material_slots) if m.material.name.startswith('VDI_Screen'))
    indices={i for p in obj.data.polygons if p.material_index==slot for i in p.vertices}
    face=source[name][sorted(indices)]
    c=V((face.max(0)+face.min(0))*.5)
    polar=np.arctan2(face[:,2]-c.z,face[:,1]-c.y)
    order=np.argsort(polar)
    for shift in ([V(),aft] if name=='vsd-mount.001' else [V()]):
        edge=[shift+V(face[i])-X*.001 for i in reversed(order)]
        if name!='I_panel':
            part('Optical cover lens',edge,[list(range(len(edge)))],None)
        if name!='I_panel':pipe('Display seal',edge+[edge[0]],.0015,'seal')
        if name=='I_panel':
            lens('Threat scope',c+shift-X*.005,.062,64)

# Frame the function pushbuttons on both identical mode selectors. The lit
# faces remain in front of the original pushbuttons and inside the new rims.
for name in ['ag-light-on','adi-light-on','vi-light-on','am_ag-light-on','am_adi-light-on','am_vi-light-on']:
    a=source[name]
    c=V((a.min(0)+a.max(0))*.5)
    frame=[(1,.8),(.8,1),(-.8,1),(-1,.8),(-1,-.8),(-.8,-1),(.8,-1),(1,-.8)]
    rows=[[c-X*d+(Y*y+Z*z)*r for y,z in frame]
          for r,d in ((.007,-.002),(.007,.0014),(.0077,.002),(.0094,.002),(.010,.001),(.010,-.003))]
    strip('Annunciator lip',rows,['seal','nickel','rim','enamel','seal'])

# Radially fluted sleeves on fixed panel controls. Leave the face, graduation
# and pointer markings unobstructed. The moving throttles and stick stay clear.
for name,a in source.items():
    if not name.endswith(('vsd-radar','vsd-contrast')):
        continue
    height,dy,dz=np.ptp(a,axis=0)
    c=V((a.max(0)+a.min(0))*.5)
    r=float(max(dy,dz))*.5
    c.x=a[:,0].min()
    rows=[]
    for scale,d,gain in [(.86,-.001,0),(.96,.00055,0),(1.02,.00045,0),
                          (1.045,-.00065,.06),(1.045,-float(height)*.8,.06),(1,-float(height)*.86,0)]:
        rows.append([c-X*d+(Y*cos(tau*i/32)+Z*sin(tau*i/32))*((scale+(i%2)*gain)*r) for i in range(32)])
    strip('Milled adjustment collar',rows,['seal','enamel','rim','grip','enamel'])

for shift in [V(),aft]:
    for label,x,y,z,w,h in [
        ('EMERG JETT',7.274,.070,.9671,.0365,.0062),
        ('STEER MODE',7.274,.070,.958,.0365,.0057),
        ('EMERG BK',7.274,.073,.8832,.029,.0056),
        ('BEACON',7.284,-.096,.9161,.026,.006)]:
        pad('Engraved '+label,shift+V((x,y,z)),w,h,.001,'legend '+label,edge='enamel')
    for label,x,y,w in [('DATA SELECT',7.060,-.323,.037),('DEST DATA',7.108,-.319,.031),
                         ('MODE',7.010,-.321,.021),('STEER',7.108,-.387,.022)]:
        pad('Engraved '+label,shift+V((x,y,.6761)),w,.006,.0004,'legend '+label,-Y,X,'enamel')
    a=source['jett-button-casing']
    c=V((a.max(0)+a.min(0))*.5)+shift
    c.x=a[:,0].min()+shift.x
    ring('Jettison safety surround',c,[(.0147,-.001),(.0155,.0007),(.0161,.0007),(.0166,-.002)],
         ['seal','nickel','enamel'],40)
    pad('Jettison marking',shift+V((7.2597,.0676,1.0045)),.016,.011,.00035,'legend PUSH TO|JETT',edge='oxide')

# Add tailored canvas to the ribbed seat backs and seat pans. Sample the
# original padded form directly, then bring the fabric just above the pleats.
from mathutils.bvhtree import BVHTree
cushion=next(o for o in objects if o.name=='seat-cushion.001')
bvh=BVHTree.FromPolygons(source[cushion.name],[p.vertices[:] for p in cushion.data.polygons])
for shift in (V(),V((-1.46624,0,-.02175))):
    for j in range(6):
        lines=[]
        for row in range(49):
            z=.674+.594*row/48
            line=[]
            for col in range(9):
                y=-.158+.05267*j+.05267*col/8
                hit=bvh.ray_cast(V((6.78,y,z)),-X)[0]
                assert hit and hit.x>6.4
                # Bridge the two cushion halves over the crosswise bolster.
                bridge=float(np.interp(z,[.97,1.01,1.028,1.047,1.07],[6.45,6.568,6.574,6.551,6.45]))
                hit.x=max(hit.x,bridge)
                line.append(hit+shift+X*(.0045+.003*sin(pi*col/8)))
            lines.append(line)
        strip('Seat back fluting',lines,['canvas']*48,False,True)
        pipe('Cushion welt',[line[0] for line in lines],.001,'seam',6)
    lines=[]
    for j in range(17):
        x=6.646+.298*j/16
        line=[]
        for k in range(25):
            y=.187-.374*k/24
            hit=bvh.ray_cast(V((x,y,.74)),-Z)[0]
            assert hit and .60<hit.z<.665
            line.append(hit+shift+Z*(.004+.003*sin(k*pi/6)**2))
        lines.append(line)
    strip('Seat pan textile',lines,['seat']*16,False,True)
    pipe('Seat piping',lines[-1],.002,'seam')
    for side in [-1,1]:
        path=[(.178,6.596,.709),(.165,6.634,.679),(.141,6.682,.659),
              (.11,6.709,.655),(.075,6.720,.655),(.021,6.722,.655)]
        lines=[[V((x+side*u,y*side,z))+shift for u in [-.022,0,.022]] for y,x,z in path]
        # Outward normals face up on both straps.
        strip('Lap belt',[list(reversed(row)) for row in lines],['web']*5,False,True)
        pad('Latch tongue',shift+V((6.722,side*.04,.656)),.043,.036,.005,'nickel',-Y,X)
    hub=shift+V((6.722,0,.657))
    pad('Restraint latch',hub,.063,.054,.011,'enamel',-Y,X)
    ring('Release rim',hub,[(.019,.011),(.019,.016),(.023,.016),(.024,.011)],
         ['grip','nickel','rim'],32,X,-Y)
    pad('Release tab',hub+Z*.012,.031,.017,.008,'oxide',-Y,X,'oxide')
    pad('Buckle legend',hub+Z*.020,.026,.009,.0003,'legend LIFT',-Y,X,'oxide')

def export(items,filename):
    bpy.ops.object.select_all(action='DESELECT')
    for o in items:
        o.select_set(True)
    bpy.context.view_layer.objects.active=items[0]
    bpy.ops.export_scene.fbx(filepath=str(out/filename),use_selection=True,apply_unit_scale=True,
                             global_scale=1,axis_forward='-Y',axis_up='Z',bake_anim=False,add_leaf_bones=False)
    print('CHECK',filename,len(items),sum(len(o.data.loop_triangles) for o in items))

assert len([o for o in detail if o.name.startswith('Nav key ')])==32
assert len([o for o in detail if o.data.materials[0]==glass])==52
assert sum(len(o.data.loop_triangles) for o in detail)<100000
assert all((coords(o)>=lo-.0001).all() and (coords(o)<=hi+.0001).all() for o in detail)
export(detail,'EagleDetail.fbx')

# Preserve both cushions, the tub, display hoods and full panel silhouettes.
# Decimate only the two dense source panels and cushions. No rotating parts.
keep = {'seat-cushion','seat-cushion.001','main-instrument-panel.001','backseat-instrument-panel',
        'HudGlareShield','SideBeams','Consoles','Consoles.001','FrontSides','casing','hud-glass-mount',
        'throttle-base','throttle-base.001','vsd-mount.001','mpcd-mount','vm_vsd-mount.001'}
assert keep <= source.keys()
verts, triangles, finishes = [], [], []
for o in objects:
    if o.name not in keep:
        continue
    copy=o.copy()
    scene.collection.objects.link(copy)
    if len(o.data.loop_triangles)>1500:
        copy.modifiers.new('Silhouette','DECIMATE').ratio=.42
    reduced=copy.evaluated_get(bpy.context.evaluated_depsgraph_get())
    base=len(verts)
    original = source[o.name]
    # Keep decimation inside each original envelope. part() takes raw coordinates.
    verts.extend(np.clip(coords(reduced),original.min(0),original.max(0)))
    finish='bluegray' if o.name.startswith(('seat','Consoles','main','backseat')) else 'enamel'
    seen=set()
    for tri in reduced.data.loop_triangles:
        key=tuple(sorted(tri.vertices))
        if key in seen or len(set(key))<3:
            continue
        seen.add(key)
        triangles.append(tuple(base+i for i in tri.vertices))
        finishes.append(finish)
    bpy.data.objects.remove(copy,do_unlink=True)
proxy=part('Eagle distant cockpit',verts,triangles,finishes)
expected=np.vstack([source[name] for name in keep])
actual=coords(proxy)
assert np.allclose([actual.min(0),actual.max(0)],[expected.min(0),expected.max(0)],atol=.002)
assert (actual>=lo-.0001).all() and (actual<=hi+.0001).all()
export([proxy],'EagleDistant.fbx')
proxy.hide_set(True)
proxy.hide_render=True
bpy.ops.object.select_all(action='DESELECT')

# Assemble the review scene only after exporting. Include the ACES structures
# from the body file so that the belts and cushion attachments can be checked.
existing=set(scene.objects)
bpy.ops.import_scene.fbx(filepath=str(out/'f15d-exterior.fbx'))
added=set(scene.objects)-existing
seats=[o for o in added if o.name in ('aces2','aces2.001')]
assert len(seats)==2
for obj in seats:
    world=obj.matrix_world.copy()
    obj.parent=None
    obj.matrix_world=world
for obj in added-set(seats):
    bpy.data.objects.remove(obj,do_unlink=True)
for obj in detail:
    if obj.data.materials[0]==glass:
        obj.hide_render=True
        obj.hide_set(True)
for im in bpy.data.images:
    local=out/'f15d-exterior.fbm'/Path(im.filepath).name
    if local.name=='canopy-lights.rgb':
        local=out/'canopy-lights.png'
    if not Path(im.filepath).is_file() and local.is_file():
        im.filepath=str(local)
    im.alpha_mode='NONE'

scene.render.engine='BLENDER_WORKBENCH'
scene.render.resolution_x=1920
scene.render.resolution_y=1280
scene.render.resolution_percentage=100
def review(shading):
    shading.type='SOLID'
    shading.color_type='TEXTURE'
    shading.light='STUDIO'
    shading.show_cavity=True
    shading.cavity_type='BOTH'
review(scene.display.shading)
views=[
    ('Pilot',(6.71,0,1.419),(7.285,0,.957),24),
    ('Aft',(5.28,0,1.51),(5.84,0,1.02),24),
    ('Seat',(7.11,-.26,1.31),(6.60,0,.912),27),
    ('Restraints',(6.91,-.08,1.01),(6.7,0,.65),28),
    ('Navigation',(6.962,-.332,.865),(7.08,-.353,.676),31),
    ('Instruments',(7.04,-.022,1.069),(7.285,0,.956),35),
    ('Aft instruments',(5.53,.05,1.167),(5.82,.012,1.083),36),
    ('Engine instruments',(7.026,-.217,1.06),(7.285,-.261,.937),32)]
for frame,(name,pos,target,lens) in enumerate(views,1):
    bpy.ops.object.camera_add()
    cam=bpy.context.object
    cam.name=name+' review'
    cam.data.clip_start=.000025
    cam.location=V(pos)*.01
    cam.rotation_euler=(V(target)-V(pos)).to_track_quat('-Z','Y').to_euler()
    cam.data.lens=lens
    marker=scene.timeline_markers.new(name,frame=frame)
    marker.camera=cam
    if frame==1:
        scene.camera=cam
    if '--review' in sys.argv:
        scene.frame_set(frame)
        scene.render.filepath=str(work/(name+'.png'))
        bpy.ops.render.render(write_still=True)
scene.frame_end=len(views)
scene.frame_set(1)
scene.render.filepath=str(work/'Eagle-')
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        review(space.shading)
        space.clip_start=.000025
        space.overlay.show_overlays=False
        space.region_3d.view_perspective='CAMERA'
bpy.ops.object.select_all(action='DESELECT')
bpy.ops.wm.save_as_mainfile(filepath=str(work/'EagleReview.blend'),copy=True)
