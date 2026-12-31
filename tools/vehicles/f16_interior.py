"""Build the F-16 close and middle-distance overlays using background Blender."""
from pathlib import Path
from math import cos, sin, pi, tau
import xml.etree.ElementTree as ET
import bpy
import numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

if not bpy.app.background:
    raise RuntimeError("Run the F-16 interior cook in a separate Blender process with -b --factory-startup")

folder = Path("vehicles/F16").resolve()
work = Path("build/f16-interior").resolve()
work.mkdir(exist_ok=True, parents=True)
vehicle = ET.parse(folder/"f-16.veh")
body = vehicle.find("MeshList/XMLMeshLOD")
# Blender interprets FBX cm on import. NativeMesh retains the raw coordinates.
scale = float(body.get("MeshScale")) * .3048 * 100
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(folder/body.get("Filename")))
scene = bpy.context.scene
source = {o.name:o for o in scene.objects if o.type == 'MESH'}
assert len(source)==871
for o in scene.objects:
    if not o.parent:
        o.scale *= scale
        o.location *= scale
bpy.context.view_layer.update()
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import f16_gauges as gauges
gauges.replace(source)
X,Y,Z = V((1,0,0)), V((0,1,0)), V((0,0,1))
palette = {
    'Seal': (.007,.008,.009), 'Satin': (.025,.028,.030),
    'Steel': (.13,.126,.115), 'Rim': (.065,.068,.069), 'Phosphor': (.006,.016,.014),
    'Web': (.105,.112,.077), 'Binding': (.044,.049,.032), 'Thread': (.21,.205,.158),
    'Lens': (.08,.10,.11), 'Nickel':(.23,.24,.23),
    'Key':(.21,.24,.25), 'Atlas':(.31,.32,.25)}
atlas=bpy.data.images.load(str(folder/'F16-InteriorFinishes.png'))
materials={}
for key, rgb in palette.items():
    m=bpy.data.materials.new('Glass_Gauge_Engine' if key=='Lens' else 'Falcon_'+key)
    m.diffuse_color=(*rgb,.03 if key=='Lens' else 1.)
    m.use_nodes=True
    m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*rgb,1.)
    if key=='Atlas':
        tex=m.node_tree.nodes.new('ShaderNodeTexImage')
        tex.image=atlas
        m.node_tree.links.new(tex.outputs['Color'],m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
    materials[key]=m

def points(o):
    return np.array([tuple(o.matrix_world@p.co) for p in o.data.vertices])

def mid(a):
    return V((a.min(0)+a.max(0))*.5)

def make(name,vertices,faces,colors,smooth=False):
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    assert not mesh.validate(),name
    obj=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(obj)
    slots=list(dict.fromkeys(colors))
    for key in slots:
        mesh.materials.append(materials[key])
    for poly,key in zip(mesh.polygons,colors,strict=True):
        poly.material_index=slots.index(key)
        poly.use_smooth=smooth
    if slots==['Lens']:
        obj.display_type='WIRE'
    layer.append(obj)
    return mesh

def map_tile(mesh,tile,coords):
    uv=mesh.uv_layers.new()
    for i,loop in enumerate(mesh.loops):
        u,v=coords[loop.vertex_index]
        uv.data[i].uv=((tile%8+.045+.91*u)/8,1-(tile//8+.955-.91*v)/4)

def sweep(name,rows,colors,closed=True,smooth=False):
    faces,ids=[],[]
    n=len(rows[0])
    for j,color in enumerate(colors):
        for i in range(n if closed else n-1):
            a,b=n*j+i,n*j+(i+1)%n
            faces.append((a,b,b+n,a+n))
            ids.append(color)
    return make(name,[p for row in rows for p in row],faces,ids,smooth)

def tube(name,path,radius,color,sides=8):
    rows=[]
    for j,p in enumerate(path):
        t=(path[min(j+1,len(path)-1)]-path[max(j-1,0)]).normalized()
        u=t.orthogonal().normalized() if not j else (u-t*t.dot(u)).normalized()
        v=t.cross(u)
        rows.append([p+radius*(u*cos(i*tau/sides)+v*sin(i*tau/sides)) for i in range(sides)])
    sweep(name,rows,[color]*(len(rows)-1),smooth=True)

def plane(tilt):
    return V((-cos(tilt),0,sin(tilt))), V((sin(tilt),0,cos(tilt)))

def ring(name,c,axis,radius,segments,glass=False):
    h=Y.cross(axis).normalized()
    w=axis.cross(h)
    def loop(r,d):
        return [c+axis*d+(w*cos(i*tau/segments)+h*sin(i*tau/segments))*r for i in range(segments)]
    if close:
        profile=[(-.00025,-.001),(.0001,.0017),(.0006,.0022),(.0011,.0023),
                 (.0015,.002),(.002,.002),(.0026,.0014),(.0027,-.002)]
        colors=['Seal','Satin','Rim','Seal','Satin','Rim','Satin']
    else:
        profile=[(0,-.001),(.0006,.0015),(.0025,.0015),(.0026,-.0015)]
        colors=['Seal','Rim','Satin']
    sweep(name,[loop(radius+r,d) for r,d in profile],colors)
    if glass and close:
        make(name+' lens',loop(radius,.0012),[tuple(reversed(range(segments)))],['Lens'])

def surround(name,c,tilt,w,h,corner,lip):
    # Stepped rectangular rabbets leave the physical screen and all key legends visible.
    axis,up=plane(tilt)
    def loop(dr,d):
        a=[]
        for q,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for t in (0,.5,1):
                angle=(q+t)*pi/2
                a.append(c+axis*d+Y*(sx*(w-corner)+(corner+dr)*cos(angle))
                         +up*(sy*(h-corner)+(corner+dr)*sin(angle)))
        return a
    offsets=[(0,-1.5),(0,.6),(.26,1),(.76,1),(1,.6),(1,-1.6)]
    sweep(name,[loop(i*lip,j*lip) for i,j in offsets],['Seal','Satin','Rim','Satin','Seal'])

def lenses(primary):
    # Just one clear plane per dial, behind the flush front tangent.
    for name,(datum,angle,i) in gauges.mounts.items():
        if (i in (0,1))!=primary or i in (3,4,5,6):continue
        port,up,front=gauges.basis(angle)
        radius=gauges.cases[i][2]
        pts=[(V(datum)+port*x+up*y-front*.19)*.001 for x,y in gauges.circle(radius)]
        make(name+' lens',pts,[tuple(reversed(range(len(pts))))],['Lens'])

def instruments():
    if not close:return
    lenses(False)
    for idx,y in enumerate((.155787,-.15791)):
        # MFD front edge follows the housing, 6 mm proud of the emissive surface.
        axis,up=plane(.241)
        c=V((5.053343,y,.47835))+axis*.006
        surround('MFD aperture',c,.241,.0554,.0548,.006,.0019)
        for edge in 'TLBR':
            for i in range(1,6):
                p=points(source[f'MFD{idx+1}MFDButton{edge}{i}'])
                center=mid(p)
                surround('Option key seat',center,.241,.00514,.00517,.001,.00105)
    for key in list('1234567890')+['entr','rcl']:
        p=points(source['DED_buttons'+key])
        c=mid(p)
        c.x=p[:,0].min()
        surround('ICP key seal',c,0,.0071,.0071,.0012,.0011)
    for key in ['com1','com2','iff','list','a-a','a-g']:
        p=points(source['DED_buttons'+key])
        c=mid(p)
        c.x=p[:,0].min()+.0017
        ring('ICP mode key',c,-X,.0071,32)
    tube('ICP rolled top',[V((4.8444,y,.707)) for y in (-.083,.083)],.0029,'Satin',12)
    # Metal ferrules sit at the foot of each original switch. The shafts stay in place.
    for name,o in source.items():
        if not name.startswith(('LeftConsoleSW_','RightConsole','HUD')) or len(o.data.loop_triangles)!=66:
            continue
        p=points(o)
        if len(p)!=35:
            continue
        side=1 if p[:,1].mean()>0 else -1
        axis=V((0,-side*sin(pi/18),cos(pi/18)))
        base=p[(p@axis)<min(p@axis)+.002]
        if len(base)<5:
            continue
        c=mid(base)
        ring('Toggle ferrule',c,axis,.0028,12)

def upholstery():
    cushion=source['cushionsback-cushion']
    surface=BVHTree.FromPolygons(points(cushion).tolist(),[list(p.vertices) for p in cushion.data.polygons])
    def back(y,z,d):
        hit=surface.ray_cast(V((5,y,z)),-X)[0]
        assert hit is not None,(y,z)
        return hit+X*d
    for side in (-1,1):
        def path_y(t):
            return side*(.13-.061*t+.012*sin(t*pi))
        # Span the rib crests under the complete webbing width, including the
        # transition between the lumbar pad and upper bolster.
        stations=np.linspace(0,1,181)
        crests=[max(back(path_y(t)+u,.116+.486*t,0).x
                    for u in np.linspace(-.024,.024,17)) for t in stations]
        if close:
            # Span sharp rises between sampled rows, especially at the lumbar roll.
            crests=[max(crests[max(i-5,0):i+6]) for i in range(len(crests))]
        def strap(t,u,d=.005):
            x=np.interp(t,stations,crests)
            return V((x+d,path_y(t)+u,.116+.486*t))
        steps=46 if close else 10
        rows=[[strap(i/steps,u) for u in (-.024,-.021,.021,.024)] for i in range(steps+1)]
        mesh=sweep('Shoulder webbing',rows,['Atlas' if close else 'Web']*steps,False,True)
        if close:
            map_tile(mesh,24,[(u/3,abs((i%12)/6-1)) for i in range(steps+1) for u in range(4)])
        if not close:
            continue
        for u in (-.023,.023):
            tube('Edge binding',[strap(i/steps,u) for i in range(steps+1)],.0018,'Binding')
            tube('Stitch line',[strap(i/steps,u*.84,.0056) for i in range(steps+1)],.00037,'Thread',5)
        for t in (.39,.438,.49):
            tube('Adjuster bar',[strap(t,u,.010) for u in (-.029,0,.029)],.003,'Steel',10)
        for u in (-.029,.029):
            tube('Adjuster end',[strap(t,u,.010) for t in (.39,.438,.49)],.0032,'Rim',10)
        tube('Cushion welt',[back(side*.151,z,.0003) for z in np.linspace(.13,.585,42)],.002,'Binding')

def screw(c,axis,r=.0031):
    """Countersunk, slotted captive screw. Vary clocking deterministically."""
    right=axis.orthogonal().normalized()
    up=axis.cross(right)
    t=sin(c.x*911+c.y*577+c.z*779)*pi
    u=right*cos(t)+up*sin(t)
    v=axis.cross(u)
    rows=[[c+axis*d*r+(u*cos(i*pi/6)+v*sin(i*pi/6))*s*r for i in range(12)]
          for s,d in [(1.18,-.23),(1.15,.10),(.94,.10),(.86,.27),(.78,.30)]]
    sweep('Captive washer',rows,['Seal','Satin','Steel','Rim'])
    make('Fastener face',rows[-1],[tuple(range(12))],['Rim'])
    make('Slot',[c+axis*.34*r+r*(x*u*.66+y*v*.12)
                 for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]],[(0,1,2,3)],['Seal'])

def cap(c,axis,right,w,h,tile=None,round_key=False):
    """Bevelled phenolic cap with recessed edge and independent face UV."""
    up=axis.cross(right)
    shape=[]
    for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        for t in range(6 if round_key else 4):
            a=(i+t/(6 if round_key else 3))*pi*.5
            shape.append((cos(a),sin(a)) if round_key else
                         (.76*sx+.24*cos(a),.76*sy+.24*sin(a)))
    rows=[[c+axis*depth+s*(w*x*right+h*y*up) for x,y in shape]
          for depth,s in [(-.0011,1),(.00075,1),(.00125,.952),(.00152,.895)]]
    sweep('Key bevel',rows,['Satin','Rim','Steel'])
    mesh=make('Key face',rows[-1],[tuple(range(len(shape)))],['Atlas' if tile is not None else 'Key'])
    if tile is not None:
        map_tile(mesh,tile,[(.5+.5*x,.5+.5*y) for x,y in shape])

def controls():
    keys=list('1234567890')+['entr','rcl','com1','com2','iff','list','a-a','a-g','plrt']
    for i,key in enumerate(keys):
        p=points(source['DED_buttons'+key])
        c=mid(p)
        c.x=p[:,0].min()
        w=.00524 if i==18 else .00696
        cap(c,-X,-Y,w,w,i,i>=12)
    for k in ['flir_ud','cursor-up']:
        p=points(source['DED_buttons'+k])
        if k=='cursor-up':
            p=np.concatenate((p,points(source['DED_buttonscursor-down'])))
        c=mid(p)
        c.x=p[:,0].min()
        cap(c,-X,-Y,.0053,.01025,23)
    for name in ('ICPrtn_seq','ICPgain_auto','ICPdrift'):
        p=points(source[name])
        c=mid(p)
        c.x=4.8422
        ring('Switch bushing',c,-X,.003,24)
    for y in [-.067,.068]:
        for z in [.6002,.6993]:
            screw(V((4.8421,y,z)),-X,.0038)
    for n in ['ICPsym','ICPdepr_ret','ICPcont','ICPbrt']:
        c=mid(points(source[n]))
        for i in range(-6,7):
            a=i*pi/21
            d=c+.0181*(-X*cos(a)+Z*sin(a))
            tube('Thumbwheel rib',[d-Y*.0037,d+Y*.0037],.00062,'Rim',6)
    axis,up=plane(.241)
    for idx in (1,2):
        for k in [e+str(i) for e in 'TLBR' for i in range(1,6)]+['Gain','Sym','Brightness','Con']:
            p=points(source['MFD%dMFDButton%s'%(idx,k)])
            c=mid(p)
            c+=axis*(max(p@axis)-c.dot(axis))
            tile={'Gain':19,'Sym':20,'Brightness':21,'Con':22}.get(k)
            cap(c,axis,-Y,.00505,.0051 if tile is None else .0078,tile)
def console_details():
    hardware=[]
    for n,o in source.items():
        if not n.endswith('_1') or len(o.data.loop_triangles)!=2:
            continue
        p=np.unique(points(o),axis=0)
        if len(p)!=4 or not (4.01<p[:,0].min()<4.755 and .26<abs(p[:,1].mean())<.55 and
                             .08<p[:,2].min()<.16):continue
        c=mid(p)
        axis=V(np.linalg.svd(p-p.mean(0),full_matrices=False)[2][-1])
        if axis.z<0:axis=-axis
        if axis.z<.9:continue
        # Sort the corners around each tilted plate. Fit edge piping inside the panel.
        corners=sorted([V(v) for v in p],key=lambda v:np.arctan2(v.y-c.y,v.x-c.x))
        path=[v.lerp(c,.018)+axis*.00032 for v in corners]
        tube('Panel edge',path+[path[0]],.00058,'Rim',6)
        for i,v in enumerate(corners):
            t=v+.004*((corners[i-1]-v).normalized()+(corners[(i+1)%4]-v).normalized())
            if all((t-a).length>.009 for a in hardware):
                screw(t,axis,.0023)
                hardware.append(t)
    print('Console fasteners',len(hardware))
    for n,o in source.items():
        if 'knob' not in n.lower():continue
        p=points(o)
        c=mid(p)
        if not (4<c.x<4.75 and abs(c.y)>.255 and .08<c.z<.18):continue
        axis=V((-.097 if c.x>4.45 else 0,-np.sign(c.y)*.1763,1)).normalized()
        c+=axis*(min(p@axis)-c.dot(axis)+.0005)
        r=max((V(v)-c).cross(axis).length for v in p)
        if .005<r<.016:
            ring('Selector foot',c,axis,r-.0006,20)
    # Static stick boot surround and fluted cuff. Leave the stick and throttle nodes free.
    c=mid(points(source['F-16-FSGrommet']))
    c.z=.1726
    ring('Pressure seal',c,Z,.0204,48)
    for i in range(4):
        a=pi*.25+i*pi*.5
        screw(c+.024*(X*cos(a)+Y*sin(a)),Z,.00225)

def framing():
    for side in (-1,1):
        # Two sloping portions of the fixed inner sill, sampled from cockpit_border.
        p=points(source['COCKPIT_GRPcockpit_border'])
        p=p[p[:,1]*side>0]
        ends=[sorted([V(v) for v in np.unique(group,axis=0)],key=lambda v:v.z)
              for group in (p[p[:,0]<4],p[p[:,0]>4])]
        def pos(t,u):
            a,b=ends
            return a[1].lerp(b[1],t).lerp(a[2].lerp(b[2],t),u)
        for u,r,key in [(.10,.0031,'Seal'),(.24,.001,'Steel'),(.88,.0028,'Satin')]:
            tube('Sill channel',[pos(t,u) for t in np.linspace(.09,.843,10)],r,key,10)
        for t in np.linspace(.115,.823,11):
            axis=(pos(t,.9)-pos(t,.2)).cross(pos(.8,.5)-pos(.1,.5)).normalized()*-side
            screw(pos(t,.56),axis,.004)
        edge=[V((4.8323,.0829*side,.8472)),V((4.8469,.0829*side,.8098)),
              V((4.8594,.076*side,.6917))]
        tube('HUD edge protector',edge,.0032,'Satin',12)
        tube('HUD inset', [v-X*.0028 for v in edge],.00075,'Rim',8)
        for j in (.12,.88):
            screw(edge[1].lerp(edge[2],j),-X,.0027)
        path=[V((x,y*side+(-.002 if side<0 else -.003),z)) for x,y,z in
              [(4.947,.080,.683),(4.951,.183,.683),(4.95,.197,.675),
               (4.934,.267,.598),(4.928,.278,.579),(4.927,.278,.566)]]
        tube('Coaming roll',path,.0057,'Satin',14)
        tube('Coaming welt',[v-X*.005 for v in path],.0012,'Rim',8)
        # Stamped heel guards attached to the horizontal portion of the footwell.
        center=V((5.23,side*.159,.0039))
        corners=[center+.176*X*i+.075*Y*j for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]
        plate=[v+Z*.0018 for v in corners]
        sweep('Scuff edge',[corners,plate],['Rim'])
        mesh=make('Scuff plate',plate,[(0,1,2,3)],['Atlas'])
        map_tile(mesh,26,[(0,0),(1,0),(1,1),(0,1)])
        for v in plate:
            screw(v.lerp(center,.10),Z,.0035)
        for k in range(16):
            c=V((5.083+.019*k,side*.159,.0058))
            tube('Heel tread',[c-Y*.063,c+Y*.063],.0018,'Satin',6)

def seat_finish():
    def bvh(n):
        o=source[n]
        return BVHTree.FromPolygons(points(o).tolist(),[list(p.vertices) for p in o.data.polygons])
    pad=bvh('cushionsseat-cushion')
    rest=bvh('detailshead-rest')
    def surface(x,y):
        hit=pad.ray_cast(V((x,y,.4)),-Z)[0]
        assert hit is not None,(x,y)
        return hit
    for side in (-1,1):
        for y in (.07,.105):
            path=[rest.ray_cast(V((5,side*y,z)),-X)[0] for z in np.linspace(.728,.862,8)]
            assert all(v is not None for v in path)
            tube('Head pad welt',path,.0022,'Binding')
        # Each bolster follows the actual seat surface and clears the ejection grip.
        for j in range(3):
            outer=j>0
            rows=[]
            for i in range(19):
                row=[]
                for k in range(9):
                    x=4.505+(.371 if outer else .255)*i/18
                    border=.020*max(0,(i-12)/6) if j==1 else 0
                    y=side*((.002,.071,.141)[j]+border+(.066-border)*k/8)
                    d=.0013+.007*sin(k*pi/8)**.7*sin(i*pi/18)**.65
                    row.append(surface(x,y)+Z*d)
                rows.append(row if side<0 else row[::-1])
            mesh=sweep('Quilted cushion',rows,['Atlas']*18,False,True)
            map_tile(mesh,25,[(k/8,i/18) for i in range(19) for k in range(9)])
            tube('Pan piping',[row[0] for row in rows],.0017,'Binding')
            tube('Pan hem',rows[-1],.0014,'Binding')
        # Lap webbing and two metal keepers follow the loaded cushion.
        def lap(t,u,d=.010):
            return surface(4.512+.146*t+u,side*(.187-.128*t))+Z*(d+.005*sin(t*pi))
        rows=[[lap(i/18,-u*side) for u in (-.021,-.017,.017,.021)] for i in range(19)]
        mesh=sweep('Lap restraint',rows,['Atlas']*18,False,True)
        map_tile(mesh,24,[(k/3,i/18) for i in range(19) for k in range(4)])
        for u in (-.021,.021):
            tube('Lap binding',[lap(i/18,u) for i in range(19)],.0018,'Binding')
            tube('Lap stitching',[lap(i/18,u*.78,.0106) for i in range(19)],.00045,'Thread',5)
        for t in (.76,.86,.96):
            tube('Lap buckle',[lap(t,u,.014) for u in (-.026,0,.026)],.003,'Nickel')
        for u in (-.026,.026):
            tube('Lap keeper',[lap(t,u,.014) for t in (.76,.86,.96)],.0033,'Steel')

layer=[]
lenses(True)
bpy.ops.object.select_all(action='DESELECT')
for o in layer:o.select_set(True)
bpy.context.view_layer.objects.active=layer[0]
bpy.ops.export_scene.fbx(filepath=str(folder/'F16-CockpitDetail.fbx'),use_selection=True,
    apply_unit_scale=True,axis_forward='-Y',axis_up='Z',bake_anim=False,add_leaf_bones=False)
for close in (True,False):
    layer=[]
    instruments()
    upholstery()
    if close:
        controls()
        console_details()
        framing()
        seat_finish()
    bpy.ops.object.select_all(action='DESELECT')
    for o in layer:
        o.select_set(True)
    bpy.context.view_layer.objects.active=layer[0]
    name='F16-InteriorNear' if close else 'F16-InteriorMid'
    bpy.ops.export_scene.fbx(filepath=str(folder/(name+'.fbx')),use_selection=True,
        apply_unit_scale=True,axis_forward='-Y',axis_up='Z',bake_anim=False,add_leaf_bones=False)
    print('CHECK',name,len(layer),sum(len(o.data.loop_triangles) for o in layer))
    group=bpy.data.collections.new(name)
    scene.collection.children.link(group)
    for o in layer:
        group.objects.link(o)
        scene.collection.objects.unlink(o)
        o.hide_set(not close)
        o.hide_render=not close
bpy.ops.object.select_all(action='DESELECT')
# Keep the original control hierarchies intact. Give artists a working pilot view
# and a separate camera for inspecting the pan, harnesses and head restraint.
for label,pos,target,lens in [
        ('Seat details',(4.84,-.06,.817),(4.36,.014,.349),22),
        ('Starboard console',(4.48,-.006,.687),(4.68,-.41,.187),32),
        ('Port console',(4.48,.006,.687),(4.68,.41,.187),32),
        ('ICP',(4.578,-.022,.738),(4.851,.0,.639),35),
        ('Pilot',(4.356,0,.793),(4.95,0,.526),21)]:
    camera=bpy.data.objects.new(label,bpy.data.cameras.new(label))
    scene.collection.objects.link(camera)
    camera.location=V(pos)
    camera.rotation_euler=(V(target)-V(pos)).to_track_quat('-Z','Y').to_euler()
    camera.data.clip_start=.002
    camera.data.lens=lens
    camera.data.display_size=.025
    scene.camera=camera
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.overlay.show_overlays=False
        space.clip_start=.002
        space.region_3d.view_perspective='CAMERA'
        space.shading.color_type='TEXTURE'
        space.shading.show_cavity=True
        space.shading.studio_light='paint.sl'
bpy.ops.wm.save_as_mainfile(filepath=str(work/'F16-Review.blend'),copy=True)
