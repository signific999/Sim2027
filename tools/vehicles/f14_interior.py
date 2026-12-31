"""Run in background Blender on f14b-fullinterior.blend, from the repo root."""
from math import cos, sin, tau, pi
from pathlib import Path
import bpy
import numpy as np
from mathutils import Vector as V

out = Path('vehicles/F14B').resolve()
work = Path('build/f14-interior').resolve()
work.mkdir(exist_ok=True)
scene = bpy.context.scene
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import f14_seats
import f14_gauges
far=scene.objects.get('GRU7A far proxy')
if far is None or '--rebuild-seats' in sys.argv:
    seats,far=f14_seats.replace(scene,out)
else:
    seats=[o for o in scene.objects if o.name.startswith('GRU7A ') and o!=far]
original=[o for o in scene.objects if o.type=='MESH' and o.visible_get() and o not in seats and o!=far]
assert len(original) in (702,703) and len(seats)==10
palette = {
    'Enamel': (.026,.030,.032), 'Seal': (.009,.011,.012),
    'Gunmetal': (.068,.074,.075), 'Steel': (.19,.18,.158),
    'Canvas': (.101,.108,.052), 'Binding': (.045,.050,.027),
    'Web': (.132,.141,.108), 'Index': (.61,.59,.48)}
# One shared palette texture. Leave gutters around each tile for mip filtering.
palette.update({'Parkerized':(.048,.052,.048),'Nickel':(.28,.27,.233),
                'Leather':(.039,.034,.026),'Restraint':(.165,.155,.096),
                'Ochre':(.75,.425,.012),'Cord':(.016,.019,.017),
                'Sage':(.076,.09,.058),'Flank':(.105,.118,.119)})
pixels = np.ones((1024,1024,4),dtype=np.float32)
normals=np.ones((1024,2048,4),dtype=np.float32)
normals[:,:,:2]=.5
yy,xx = np.indices((256,256))
for i,(key,color) in enumerate(palette.items()):
    tile = pixels[(i//4)*256:(i//4+1)*256,(i%4)*256:(i%4+1)*256,:3]
    tile[:] = color
    if key in ('Canvas','Web','Sage','Restraint'):
        weave = .055*np.sin(xx*pi/2)+.04*np.cos(yy*pi/2)+.026*np.cos((xx+yy)*pi/4)
        tile *= (1+weave)[:,:,None]
    grain=np.random.default_rng(717+i).normal(0,.023,xx.shape)
    if key in ('Leather','Seal','Enamel','Flank','Parkerized'):
        grain+=.024*np.sin(xx*.18+np.sin(yy*.06))*np.cos(yy*.29)
    tile *= (1+grain)[:,:,None]
    # Small tangent-space thread relief and stippled leather. Leave type flat.
    bump=grain*(1.25 if key=='Leather' else .48)
    if key in ('Canvas','Web','Sage','Restraint'):
        bump+=weave*1.4
    dy,dx=np.gradient(bump)
    rgb=np.stack((-dx,-dy,np.ones_like(dx)),axis=-1)
    normals[i//4*256:i//4*256+256,i%4*256:i%4*256+256,:3]=.5+.5*rgb/np.linalg.norm(rgb,axis=-1,keepdims=True)
normal=bpy.data.images.new('InteriorFinishes_normal',2048,1024,float_buffer=True)
normal.colorspace_settings.name='Non-Color'
normal.pixels.foreach_set(normals.ravel())
normal.filepath_raw=str(out/'InteriorFinishes_normal.png')
normal.file_format='PNG'
normal.save()
legends=bpy.data.images.load(str(work/'legends.png'))
marks=np.empty_like(pixels)
legends.pixels.foreach_get(marks.ravel())
# The byte image buffer exposes sRGB. Match the scene-linear palette.
rgb=marks[:,:,:3]
rgb[:]=np.where(rgb<=.04045,rgb/12.92,((rgb+.055)/1.055)**2.4)
pixels=np.concatenate((pixels,marks),axis=1)
image = bpy.data.images.new('InteriorFinishes',2048,1024,float_buffer=True)
image.pixels.foreach_set(pixels.ravel())
image.filepath_raw = str(out/'InteriorFinishes.png')
image.file_format = 'PNG'
image.save()
image = bpy.data.images.load(image.filepath_raw)
materials = []
for key, color in palette.items():
    mat = bpy.data.materials.new('Cockpit_'+key)
    mat.diffuse_color = (*color,1)
    mat.roughness = .48 if key in ('Gunmetal','Steel') else .82
    mat.use_nodes=True
    tex=mat.node_tree.nodes.new('ShaderNodeTexImage')
    tex.image=image
    mat.node_tree.links.new(tex.outputs[0],mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
    materials.append(mat)

detail = []
glass = bpy.data.materials.new('Glass_Gauge_Pilot')
glass.diffuse_color = (.08,.10,.11,.035)
def part(name, verts, faces, colors, smooth=False):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    assert not mesh.validate(), name
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    slots = list(dict.fromkeys(colors))
    for key in slots:
        mesh.materials.append(materials[list(palette).index(key)])
    bounds=[(min(v[j] for v in verts),max(.002,max(v[j] for v in verts)-min(v[j] for v in verts))) for j in range(3)]
    uv=mesh.uv_layers.new()
    for p, key in zip(mesh.polygons,colors,strict=True):
        p.material_index = slots.index(key)
        p.use_smooth = smooth
        k=list(palette).index(key)
        for loop in p.loop_indices:
            v=mesh.loops[loop].vertex_index
            # Dominant-plane projection with an inset border for mip filtering.
            xyz=mesh.vertices[v].co
            axes=sorted(range(3),key=lambda j:abs(p.normal[j]))[:2]
            u,w=[(xyz[j]-bounds[j][0])/bounds[j][1] for j in axes]
            uv.data[loop].uv=((k%4+.08+.84*u)/8,(k//4+.08+.84*w)/4)
    detail.append(obj)
    return obj

def strip(name, rows, colors, close=False, smooth=False):
    n = len(rows[0])
    faces, ids = [], []
    for j in range(len(rows)-1):
        for i in range(n if close else n-1):
            a,b = j*n+i,j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
            ids.append(colors[j])
    return part(name,[v for row in rows for v in row],faces,ids,smooth)

def lathe(name, center, tilt, profile, colors, steps=64):
    # Local tangent plane of the tilted instrument. Positive depth faces the pilot.
    c = V(center)
    up, front = V((sin(tilt),0,cos(tilt))), V((-cos(tilt),0,sin(tilt)))
    rows = [[c+front*d+up*(r*sin(i*tau/steps))+V((0,r*cos(i*tau/steps),0))
             for i in range(steps)] for r,d in profile]
    strip(name,rows,colors,True)

def tube(name, points, radius, color, sides=8):
    path = [V(p) for p in points]
    rows = []
    for i,p in enumerate(path):
        t = (path[min(i+1,len(path)-1)]-path[max(i-1,0)]).normalized()
        u = t.orthogonal().normalized() if not i else (u-t*t.dot(u)).normalized()
        w = t.cross(u)
        rows.append([p+radius*(u*cos(tau*k/sides)+w*sin(tau*k/sides)) for k in range(sides)])
    strip(name,rows,[color]*(len(rows)-1),True,True)

# No solid housing geometry remains in the near layer. Only clear optical covers.
for name,c,r,port,up,front,segments in f14_gauges.replace(original,out,rebuild='--rebuild-cluster' in sys.argv):
    depth=.00052 if name in ('Altimeter','RIO altimeter','Standby attitude','RIO attitude') else -.00042
    face=[c+front*depth+(port*cos(a)+up*sin(a))*r for a in (-tau*i/segments for i in range(segments))]
    lens=part(name+' glass',face,[tuple(range(len(face)))],['Seal'])
    lens.data.materials[0]=glass
    lens.display_type='WIRE'

# The upper coaming follows the original rolled lip, clear of the HUD aperture.
edge=[(8.124,.0098,1.135),(8.127,.077,1.137),(8.136,.133,1.141),
      (8.152,.172,1.142),(8.163,.182,1.138),(8.165,.185,1.13),
      (8.167,.193,1.083),(8.166,.198,1.079),(8.165,.218,1.073),
      (8.162,.251,1.062),(8.154,.269,1.053),(8.145,.293,1.031),(8.136,.331,.986)]
lip=[(x,.0196-y,z) for x,y,z in edge[:0:-1]]+edge
tube('Padded glare shield',lip,.005,'Seal',12)
tube('Folded seam',[(x-.0047,y,z) for x,y,z in lip],.00065,'Gunmetal')

controls={}
# The original toggle meshes have two eight-point rings and a cap centre.
# Resolve their individual axes offline so even inclined console switches fit.
for o in original:
    if 'switch' not in o.name or len(o.data.vertices)!=17:
        continue
    a=np.array([tuple(o.matrix_world@v.co) for v in o.data.vertices])
    _,_,axes=np.linalg.svd(a-a.mean(0),full_matrices=False)
    ordered=a[np.argsort(a@axes[0])]
    if np.linalg.norm(ordered[0]-ordered[:9].mean(0)) < .001 or (
        np.ptp(ordered[:9]@axes[0]) < np.ptp(ordered[-9:]@axes[0])):
        ordered=ordered[::-1]
    base,tip=V(ordered[:8].mean(0)),V(ordered[8:].mean(0))
    axis=(tip-base).normalized()
    length=(tip-base).length
    if not .012 < length < .04:
        continue
    u=axis.orthogonal().normalized()
    v=axis.cross(u)
    radius=max((V(p)-tip).length for p in ordered[8:])
    if not .0015 < radius < .005:
        continue
    profile=[(0,.006),(.001,.006),(.0014,.0056),(.0014,.0048),(.003,.0048),
             (.0035,.0039),(.0035,radius+.0003),(length,radius+.0003),
             (length+.00045,radius-.0002),(length+.0005,.00005)]
    rows=[[base+axis*d+(u*cos(tau*i/12)+v*sin(tau*i/12))*r for i in range(12)]
          for d,r in profile]
    controls[o]=strip('Toggle hardware',rows,['Seal','Gunmetal','Steel','Gunmetal','Steel',
                                  'Seal','Gunmetal','Steel','Gunmetal'],True)

# Fit replacement knobs to the source cap planes. Leave animated shafts alone.
for o in original:
    label=o.name.split('_')[0]
    if label.startswith(('Parenthud-brt-knob','Parenthud-trim-knob','Parentvdi-')):
        if 'knob' not in label:
            continue
        tilt=.367
    elif label.startswith(('Parenthdg-knob','Parentcrs-knob','ParentA1m')) and 'knob' in o.name:
        tilt=.506
    elif label.startswith(('Parent-knob','ParentTID-brightness-knob','Parentcont-knob')):
        tilt=.216
    else:
        continue
    points=[o.matrix_world@v.co for v in o.data.vertices]
    axis=V((-cos(tilt),0,sin(tilt)))
    up=V((sin(tilt),0,cos(tilt)))
    across=V((0,1,0))
    def mid(u):
        values=[v.dot(u) for v in points]
        return (min(values)+max(values))*.5
    c=axis*max(v.dot(axis) for v in points)+up*mid(up)+across*mid(across)
    r=max(v.y for v in points)-c.y
    if not .005 < r < .011:
        continue
    rows=[]
    for radius,depth,flute in [(r+.0003,-.016,0),(r+.0008,-.015,.00055),
                               (r+.0008,0,.00055),(r-.0003,.001,0),(.00008,.001,0)]:
        rows.append([c+axis*depth+(across*cos(tau*i/40)+up*sin(tau*i/40))*
                     (radius+flute*(i%2)) for i in range(40)])
    controls[o]=strip('Knurled cap',rows[::-1],['Enamel','Gunmetal','Enamel','Seal'],True)
    tube('Index line',[c+axis*.0011+up*r*t for t in (.24,.91)],.00054,'Index')
# Recessed retaining ring on the RIO tactical display.
lathe('TID',(6.548,.0101,.8507),.422,[(.141,-.003),(.142,.004),(.143,.006),
      (.145,.006),(.146,.005),(.151,.005),(.153,0),(.153,-.004)],
      ['Seal','Enamel','Gunmetal','Seal','Enamel','Gunmetal','Seal'],128)

# Panel coordinates below are measured on the rest mesh in millimetres.
def mm(x,y,z):
    return V((x,y,z))*.001

def mount(tilt):
    return V((0,1,0)),V((sin(tilt),0,cos(tilt))),V((-cos(tilt),0,sin(tilt)))

def surround(name,c,tilt,w,h,r,band):
    across,up,front=mount(tilt)
    rows=[]
    for offset,d in ((0,-3),(0,.4),(.18*band,1.2),(.42*band,1.3),(.55*band,1),
                     (.84*band,1),(band,.45),(band,-3)):
        row=[]
        for k,(sy,sz) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for j in range(5):
                a=(k+j/4)*pi/2
                row.append(c+.001*(across*(sy*(w/2-r)+(r+offset)*cos(a))+
                                   up*(sz*(h/2-r)+(r+offset)*sin(a))+front*d))
        rows.append(row)
    strip(name,rows,['Seal','Enamel','Parkerized','Gunmetal','Enamel','Parkerized','Seal'],True)

def camlock(c,tilt,r=.003):
    across,up,front=mount(tilt)
    lathe('Captive washer',c,tilt,[(.00008,.0016),(r*.62,.0016),(r*.8,.0011),
          (r*.83,.0006),(r,.0006),(r*1.16,-.0018)],
          ['Parkerized','Gunmetal','Seal','Parkerized','Seal'],12)
    a=sin(c.y*127+c.z*80)*pi
    tangent=r*.55*(across*cos(a)+up*sin(a))
    tube('Recessed drive',[c+front*.00161+tangent,c+front*.00161-tangent],.00028,'Seal',5)

for y in (161,209,257):
    surround('Engine tape channel',mm(8229,y,695),.087,40,126,2,2.8)
surround('Fuel totalizer',mm(8235,-175,692),.087,99,153,4,3)
surround('HSD gasket',mm(8167,10,675),.506,151,180,13,5)
surround('DDD depth mask',mm(6524,9,1176),.216,107,84,11,4)
for y,z in [(244,1089),(-224,1089),(240,1277),(-220,1277),(96,1101),(-76,1101)]:
    camlock(mm(6477+.219*(z-1080),y,z),.216,.004)
def legend(name,c,tilt,width,height,tile,round_cap=False):
    h,u,n=mount(tilt)
    boundary=[(cos(-tau*j/24),sin(-tau*j/24)) for j in range(24)] if round_cap else [
        (1,1),(1,-1),(-1,-1),(-1,1)]
    verts=[c+.0005*(h*x*width+u*y*height) for x,y in boundary]
    plaque=part(name,verts,[tuple(range(len(verts)))],['Enamel'])
    left,top,w,height=tile
    # Local +Y points to the observer’s left.
    for loop,(x,y) in zip(plaque.data.uv_layers.active.data,boundary,strict=True):
        loop.uv=((1024+left+w*.5-x*(w*.5-3))/2048,1-(top+height*.5-y*(height*.5-3))/1024)

for i,label in enumerate(('adj-ac','landing-chk','acl-ready','ap-cplr','cmd-control','10-seconds','tilt','voice')):
    source=next(o for o in original if o.name.startswith('Parentlight-'+label+'_'))
    pts=[source.matrix_world@V(p) for p in source.bound_box]
    c=sum(pts,V())/8+mount(.367)[2]*.00038
    legend('Flight director legend',c,.367,30.6,4.96,((i%2)*512,768+50*(i//2),336,50))
    surround('Annunciator seal',c,.367,30.8,5,.8,.36)
surround('Master caution seal',mm(8227,9,1046),.262,45,15,1,2.7)
# Edge bands follow the actual thirteen separately lettered key faces.
keys=next(o for o in original if o.name.startswith('Parentmodes-buttons-off'))
for face in keys.data.polygons:
    if (keys.matrix_world.to_3x3()@face.normal).x<-.95:
        center=keys.matrix_world@face.center
        uv=keys.data.uv_layers.active.data
        left=min(uv[j].uv.x for j in face.loop_indices)*4096
        top=(1-max(uv[j].uv.y for j in face.loop_indices))*4096
        i=round((left-1795)/73)+(7 if top>7050 else 0)
        assert 0<=i<13
        legend('WCS legend',center+mount(.216)[2]*.00045,.216,17.8,17,((i%4)*192,(i//4)*192,192,192))
        surround('WCS raised key',keys.matrix_world@face.center,.216,17.6,16.8,1.7,1.22)
for obj in original:
    if obj.name.startswith('Parentrng-'):
        points=[obj.matrix_world@v.co for v in obj.data.vertices]
        axis=mount(.216)[2]
        cap=sorted(points,key=lambda v:v.dot(axis),reverse=True)[:11]
        center=sum(cap,V())/len(cap)
        i=['5','10','20','50','100','200'].index(obj.name.split('-')[1])
        legend('Range number',center+axis*.00045,.216,12.6,12.6,(768,i*128,128,128),True)
        lathe('Range collar',center,.216,[(.0062,-.001),(.0063,.0003),
              (.0068,.0007),(.0073,.0004),(.0075,-.006)],
              ['Seal','Parkerized','Gunmetal','Enamel'],24)
# Seal and slotted retainer on the inclined tactical display.
for i in range(12):
    h,u,n=mount(.422)
    a=(i+.5)*tau/12
    camlock(mm(6548,10,850.7)+(h*cos(a)+u*sin(a))*.149+n*.005,.422,.0023)

# Starboard canopy latch above the hook panel. The shaft and grip form one
# moving node. Keep the sleeve on the fixed rail through the full 0.1 ft stroke.
lathe('CanopyHandle_Cylinder',(8.13,-.455,.817),0,
      [(.0001,.050),(.010,.050),(.013,.047),(.013,.044),(.012,.043),
       (.012,.035),(.012,.027),(.012,.019),(.012,.011),(.013,.009),
       (.013,.006),(.010,.004),(.005,.004),(.005,-.050),(.0001,-.050)],
      ['Gunmetal','Ochre','Ochre','Cord','Cord','Ochre','Cord','Ochre',
       'Cord','Ochre','Ochre','Steel','Nickel','Gunmetal'],24)
lathe('Canopy latch bushing',(8.153,-.455,.817),0,
      [(.0052,.014),(.009,.014),(.010,.012),(.010,-.023),(.008,-.025),(.0001,-.025)],
      ['Seal','Steel','Gunmetal','Gunmetal','Enamel'],20)
for x in (8.146,8.168):
    tube('Canopy latch bracket',[(x,-.494,.817),(x,-.459,.817)],.007,'Parkerized',12)

# Quarter-turn fasteners and cable runs below the canopy sills.
for sign in (-1,1):
    for x0,x1,z0,z1,lateral in [(5480,6610,934,874,521),(7216,7819,824,769,504)]:
        def rail(t,d=0,dz=0):
            return mm(x0+t*(x1-x0),10+sign*(lateral+d-t*(17 if x0>7000 else 9)),z0+(z1-z0)*t+dz)
        tube('Sill weatherstrip',[rail(t) for t in (0,.04,.96,1)],.006,'Cord',10)
        tube('Sill edge piping',[rail(t,-4,3) for t in (0,1)],.0014,'Parkerized')
        for k in range(2):
            tube('Loom',[rail(j/24,-2-k*6,-24-k*8-8*sin(j*pi/8)**2) for j in range(25)],
                 .005-k*.001,'Cord' if k else 'Parkerized')
        for j in range(7):
            t=j/6
            tube('Sill P clamp',[rail(t,d,z) for d,z in ((4,-2),(-4,-7),(-13,-19),(-13,-36),(4,-41))],
                 .003,'Gunmetal',6)

def export(objects,filename):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.export_scene.fbx(filepath=str(out/filename),use_selection=True,global_scale=.01,
        apply_unit_scale=True,axis_forward='-Y',axis_up='Z',bake_anim=False,add_leaf_bones=False)
    deps=bpy.context.evaluated_depsgraph_get()
    print('CHECK',filename,len(objects),sum(len(o.evaluated_get(deps).data.loop_triangles) for o in objects))

for replacement in controls.values():
    detail.remove(replacement)
export(detail,'CockpitDetail.fbx')
# A single opaque silhouette batch for distant external viewing.
verts, faces = [], []
for o in original+[far]:
    if max(o.dimensions)<.365 and not o.name.startswith(('ParentCPT-Seat','Parentobject.00')):
        continue
    base = len(verts)
    verts.extend(o.matrix_world@v.co for v in o.data.vertices)
    faces.extend(tuple(base+i for i in t.vertices) for t in o.data.loop_triangles)
faces = list({tuple(sorted(f)): f for f in faces if len(set(f)) == 3}.values())
proxy = part('DistantTub',verts,faces,['Enamel']*len(faces))
export([proxy],'CockpitDistant.fbx')
# Only the distant proxy may use the original control geometry.
for src,replacement in controls.items():
    replacement.data.transform(src.matrix_world.inverted())
    src.data=replacement.data
    bpy.data.objects.remove(replacement,do_unlink=True)
print('Replaced controls',len(controls))
# Work on the animated meshes themselves so edges move with the flight controls.
for obj in original:
    key=obj.name.split('_')[0]
    if key.startswith(('Parenthandle.002','Parentstick-mast','Parentupper-mast',
                       'Parentthrottle-L','Parentr-throttle-arm','Parenttrim-hat',
                       'Parentld-gear-handle','Parenthook-handle','Parentbrake-handle',
                       'Parentwing-sweep-handle','Parentflap-handle','ParentDLC-wheel',
                       'Parentdest-knob','Parentnav-knob','Parentaspect-knob',
                       'Parentelec-fuse-knob','Parentattk-mode-knob','Parentjet-guard')):
        mod=obj.modifiers.new('Moulded edges','BEVEL')
        mod.width=.00085 if max(obj.dimensions)>.08 else .00045
        mod.segments=3
        mod.angle_limit=.47
        mod.harden_normals=True
        obj.modifiers.new('Face weighted normals','WEIGHTED_NORMAL')
export(original+seats,'f14b-fullinterior.fbx')
proxy.hide_set(True)
proxy.hide_render=True
bpy.ops.object.select_all(action='DESELECT')
for im in bpy.data.images:
    if im.name=='all-cockpit-atlas-0.png':
        im.alpha_mode='NONE'
for label,pos,target,lens in [
        ('Pilot',(7.51,0,1.31),(8.22,0,.87),26),
        ('RIO',(5.94,0,1.37),(6.49,0,.92),24),
        ('Pilot seat',(8.18,-.31,1.29),(7.27,.01,.885),16),
        ('Rear seat',(6.43,-.31,1.35),(5.70,.01,.93),14),
        ('Flight instruments',(7.83,.13,1.015),(8.22,.19,.9),44)]:
    data=bpy.data.cameras.new(label)
    data.lens=lens
    data.clip_start=.005
    view=bpy.data.objects.new(label,data)
    scene.collection.objects.link(view)
    view.location=V(pos)
    view.rotation_euler=(V(target)-V(pos)).to_track_quat('-Z','Y').to_euler()
    if label=='Pilot':
        scene.camera=view
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.overlay.show_overlays=False
        space.shading.type='SOLID'
        space.shading.color_type='TEXTURE'
        space.shading.show_cavity=True
        space.region_3d.view_perspective='CAMERA'
bpy.ops.wm.save_as_mainfile(filepath=str(work/'CockpitReview.blend'),copy=True)
