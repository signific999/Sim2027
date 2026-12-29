"""Run with Blender 5.2 in background on a COPY of uss_truman9_wbridge.blend."""
import bpy, bmesh, math
from mathutils import Vector as V, Matrix
from pathlib import Path
from math import pi,cos,sin
out=Path.cwd()/'vehicles/Truman'
S=bpy.context.scene
O=S.objects
K=12.7*.3048
origin=V((9.14,-9,10.4604))
deck=(6.5417-origin.z)*K
assert 'bridge_interior' in O and 'BridgeFloor' not in O
# Sim2027 generates the wake at runtime. The obsolete sheet references an
# external FlightGear installation and would distort the asset bounds.
if 'Wake' in O:bpy.data.objects.remove(O['Wake'],do_unlink=True)
if 'wake.rgb' in bpy.data.images:bpy.data.images.remove(bpy.data.images['wake.rgb'],do_unlink=True)
def world(p):return origin+V(p)/K
def local(p):return (V(p)-origin)*K
for im in bpy.data.images:
    path=out/im.name
    if path.is_file():im.filepath=str(path)
for o in O:
    if o.name.startswith('JBD-'):
        o.hide_set(False)
        o.hide_viewport=False
old=O['bridge_interior']
for o in list(old.children_recursive)+[old]:
    bpy.data.objects.remove(o,do_unlink=True)

# Clip only the local cutaway. Split the candidate faces so an intersection
# cannot change unrelated surfaces. Keep the original UV interpolants.
def cut(o,lo,hi):
    bm=bmesh.new()
    bm.from_mesh(o.data)
    bm.transform(o.matrix_world)
    planes=[(i,world(p)[i],sign) for p,sign in ((lo,1),(hi,-1)) for i in range(3)]
    inside=[f for f in bm.faces if all(any((v.co[i]-d)*s>=0 for v in f.verts) for i,d,s in planes)]
    if not inside:
        bm.free()
        return
    for i,d,s in planes:
        normal=V((0,0,0));normal[i]=s
        geom=set(inside)
        for f in inside:
            geom.update(f.edges);geom.update(f.verts)
        result=bmesh.ops.bisect_plane(bm,geom=list(geom),dist=1e-6,plane_co=normal*(s*d),plane_no=normal)
        inside=[f for f in result['geom'] if isinstance(f,bmesh.types.BMFace) and f.is_valid and (f.calc_center_median()[i]-d)*s>=-1e-6]
    bmesh.ops.delete(bm,geom=inside,context='FACES')
    bm.transform(o.matrix_world.inverted())
    bm.to_mesh(o.data);bm.free()
for name in ['bridge','island','island_details','island_details_2','island_details.001']:
    cut(O[name],(.24,-11.53,deck+.01),(3.28,-5.39,.012))
    # Forward painted hatch, island_details faces 1734/1788 in the source.
    cut(O[name],(-2.03,-6.105,deck-.01),(.23,-4.925,deck+2.31))
    cut(O[name],(-1.77,-6.91,deck-.01),(.24,-5.42,deck+2.26))
# Keep the deck crew clear of the new hatch.
for o in O:
    if o.name.startswith('crew_') and o.type=='MESH':
        p=local(o.matrix_world@sum((V(v) for v in o.bound_box),V())/8)
        if -5<p.x<-2 and -11.9<p.y<-10.05 and p.z<deck+2:
            # This figure's armature compensates for object transforms.
            # Freeze its existing pose before moving it off the threshold.
            evaluated=o.evaluated_get(bpy.context.evaluated_depsgraph_get())
            posed=bpy.data.meshes.new_from_object(evaluated)
            o.modifiers.clear()
            o.data=posed
            matrix=o.matrix_world.copy()
            matrix.translation.y-=2.2/K
            o.matrix_world=matrix
        elif -5<p.x<-2 and -6.9<p.y<-4.2 and p.z<deck+2:
            matrix=o.matrix_world.copy()
            matrix.translation.y+=2.6/K
            o.matrix_world=matrix
for o in list(O):
    if o.name.startswith('elevator-door-') or o.name=='island_details_2':
        bm=bmesh.new();bm.from_mesh(o.data)
        bad=[f for f in bm.faces if f.calc_area()<1e-9 or o.data.polygons[f.index].area<1e-9]
        bmesh.ops.delete(bm,geom=bad,context='FACES')
        bm.to_mesh(o.data);bm.free()

palette=dict(enamel='abbaba',frame='596e73',trim='243538',rubber='101b20',brass='c19750',
    edge='e7af39',steel='808e92',linen='d4d8cc',red='ae3a27',teal='326664',
    green='5fd9a1',blue='22536b',glass='99bbc2',black='070e12',leather='273d45')
materials={}
def mat(key):
    if key in materials:return materials[key]
    m=bpy.data.materials.new(key)
    m.use_nodes=True
    nt=m.node_tree
    bs=next(n for n in nt.nodes if n.type=='BSDF_PRINCIPLED')
    rgb=tuple((c/255)**2.2 for c in bytes.fromhex(palette.get(key,'ffffff')))
    bs.inputs['Base Color'].default_value=(*rgb,1)
    bs.inputs['Roughness'].default_value=.38 if key in ('enamel','steel','frame') else .68
    m.diffuse_color=(*rgb,1)
    if key=='glass':
        m.name='Glass_Bridge'
        bs.inputs['Alpha'].default_value=.07
        bs.inputs['Roughness'].default_value=.055
        m.diffuse_color=(*rgb,.07)
    def tex(file):
        t=nt.nodes.new('ShaderNodeTexImage')
        t.image=bpy.data.images.load(str(out/(file+'.png')),check_existing=True)
        t.location=(-560,0)
        return t.outputs['Color']
    if (out/(key+'.png')).exists():
        color=tex(key)
        nt.links.new(color,bs.inputs['Base Color'])
        if key in ('worklight','helm','order','gyro','shaft','turnscale','digits','hdg','sog','turn','gyrotag','rpmtag','power','control'):
            nt.links.new(color,bs.inputs['Emission Color'])
            bs.inputs['Emission Strength'].default_value=2 if key=='worklight' else .55
        if (out/(key+'_orm.png')).exists():
            orm=tex(key+'_orm');orm.node.image.colorspace_settings.name='Non-Color'
            orm.node.location.y=-680
            sep=nt.nodes.new('ShaderNodeSeparateColor');sep.location=(-265,-600)
            nt.links.new(orm,sep.inputs[0])
            nt.links.new(sep.outputs[1],bs.inputs['Roughness'])
            nt.links.new(sep.outputs[2],bs.inputs['Metallic'])
        if (out/(key+'_normal.png')).exists():
            n=nt.nodes.new('ShaderNodeNormalMap');n.location=(-270,-310)
            t=tex(key+'_normal');t.node.image.colorspace_settings.name='Non-Color'
            t.node.location.y=-340
            nt.links.new(t,n.inputs['Color']);nt.links.new(n.outputs[0],bs.inputs['Normal'])
    materials[key]=m
    return m

# Resolve original material images by their linked color socket.
for m in bpy.data.materials:
    if not m.node_tree:continue
    tree=m.node_tree
    bs=next((node for node in tree.nodes if node.type=='BSDF_PRINCIPLED'),None)
    if not bs or not bs.inputs['Base Color'].is_linked:continue
    src=bs.inputs['Base Color'].links[0].from_node
    if src.type!='TEX_IMAGE' or not src.image:continue
    stem=Path(src.image.name).stem
    path=out/(stem+'_normal.png')
    if not path.exists():continue
    node=tree.nodes.new('ShaderNodeTexImage');node.location=(-640,-440)
    node.image=bpy.data.images.load(str(path),check_existing=True)
    node.image.colorspace_settings.name='Non-Color'
    normal=tree.nodes.new('ShaderNodeNormalMap');normal.location=(-290,-350)
    tree.links.new(node.outputs['Color'],normal.inputs['Color'])
    tree.links.new(normal.outputs[0],bs.inputs['Normal'])
    bs.inputs['Roughness'].default_value=.86 if stem in ('deck_all_75','h_deck') else .54
    mask=tree.nodes.new('ShaderNodeTexImage');mask.location=(-640,-810)
    mask.image=bpy.data.images.load(str(out/(stem+'_orm.png')),check_existing=True)
    mask.image.colorspace_settings.name='Non-Color'
    sep=tree.nodes.new('ShaderNodeSeparateColor');sep.location=(-270,-710)
    tree.links.new(mask.outputs['Color'],sep.inputs[0])
    tree.links.new(sep.outputs[1],bs.inputs['Roughness'])
    tree.links.new(sep.outputs[2],bs.inputs['Metallic'])
# Author in true metres relative to the helm floor, +Y toward the bow.
shell=O['bridge'].data.materials[0].copy()
shell.name='IslandShell'
materials[shell.name]=shell

sets={}
pivots={}
def face(name,key,points,uv=None):
    sets.setdefault(name,[]).append((key,list(map(V,points)),uv))
def box(n,m,c,d):
    a,b,h=V(d)/2
    v=[V(c)+V((x,y,z)) for z in (-h,h) for y in (-b,b) for x in (-a,a)]
    for ids in [(0,2,3,1),(4,5,7,6),(0,1,5,4),(3,2,6,7),(2,0,4,6),(1,3,7,5)]:
        face(n,m,[v[i] for i in ids])
def rod(n,m,a,b,r,k=12):
    a,b=V(a),V(b)
    z=(b-a).normalized();x=z.orthogonal().normalized();y=z.cross(x)
    ring=[r*(x*cos(2*pi*i/k)+y*sin(2*pi*i/k)) for i in range(k)]
    face(n,m,[a+v for v in reversed(ring)])
    face(n,m,[b+v for v in ring])
    for i,v in enumerate(ring):
        w=ring[(i+1)%k]
        face(n,m,[a+v,a+w,b+w,b+v])
def panel(n,m,x,y,z,w,h,side=-1):
    a=w*.5*(-side)
    face(n,m,[(x-a,y,z-h/2),(x+a,y,z-h/2),(x+a,y,z+h/2),(x-a,y,z+h/2)])
def floor(n,x1,x2,y1,y2,z,z2=None,m='deckmat'):
    if z2 is None:z2=z
    face(n,m,[(x1,y1,z),(x2,y1,z),(x2,y2,z2),(x1,y2,z2)])
def build(name,items):
    pivot=V(pivots.get(name,(0,0,0)))
    mesh=bpy.data.meshes.new(name)
    points=[];indices=[];keys=[];uvs=[];face_keys=[]
    for m,pts,uv in items:
        if m.startswith('level'):
            row=int(m[5:])
            m='directory'
            uv=[((row//10+x)/3,1-(row%10+1-y)/10) for x,y in [(.003,.01),(.997,.01),(.997,.99),(.003,.99)]]
        if m=='IslandShell' and uv is None:
            # Project each generated steel face inside the solid paint swatch.
            # World-position UVs can cross alpha cutouts elsewhere on this atlas.
            normal=(pts[1]-pts[0]).cross(pts[2]-pts[0])
            axes=sorted(range(3),key=lambda i:abs(normal[i]))[:2]
            spans=[max(p[i] for p in pts)-min(p[i] for p in pts) for i in axes]
            if spans[1]>spans[0]:axes.reverse();spans.reverse()
            i,j=axes
            scale=min(24,200/max(spans[0],.001),36/max(spans[1],.001))
            x0=min(p[i] for p in pts)+spans[0]*.5
            y0=min(p[j] for p in pts)+spans[1]*.5
            uv=[((1275+scale*(p[i]-x0))/2048,1-(1585-scale*(p[j]-y0))/2048) for p in pts]
        face_keys.append(m)
        if m not in keys:keys.append(m)
        indices.append(tuple(range(len(points),len(points)+len(pts))))
        points.extend((p-pivot)/K for p in pts)
        if uv is None:
            if m=='deckmat':uv=[(p.x/2.4,p.y/2.4) for p in pts]
            elif m in palette and (out/(m+'_orm.png')).exists():
                normal=(pts[1]-pts[0]).cross(pts[2]-pts[0])
                i,j=[k for k in range(3) if k!=max(range(3),key=lambda k:abs(normal[k]))]
                scale=.32 if m in ('steel','rubber','brass','leather') else 1.8
                uv=[(p[i]/scale,p[j]/scale) for p in pts]
            else:uv=[(0,0),(1,0),(1,1),(0,1)] if len(pts)==4 else [(0,0)]*len(pts)
        uvs.extend(uv)
    mesh.from_pydata(points,[],indices);mesh.update()
    for key in keys:mesh.materials.append(mat(key))
    for f,key in zip(mesh.polygons,face_keys):f.material_index=keys.index(key)
    layer=mesh.uv_layers.new()
    for l,uv in zip(layer.data,uvs):l.uv=uv
    ob=bpy.data.objects.new(name,mesh)
    collection.objects.link(ob)
    ob.location=world(pivot)
    return ob
collection=bpy.data.collections.new('CVN 75 | Bridge retrofit')
S.collection.children.link(collection)
room='BridgeStructure'
exec(compile(Path('tools/vehicles/truman/truman_fittings.py').read_text(encoding='utf-8-sig'),'tools/vehicles/truman/truman_fittings.py','exec'))
for script in ('tools/vehicles/truman/truman_layout.py','tools/vehicles/truman/truman_shell.py'):
    exec(compile(Path(script).read_text(encoding='utf-8-sig'),script,'exec'))
# Wheelhouse and independent animation pivots.
n='HelmPedestal'
soft(n,'frame',(.21,.35,.51),(1.13,.63,1.02),.042)
box(n,'rubber',(.21,.35,.075),(1.2,.69,.15))
soft(n,'trim',(.21,.35,1.02),(1.2,.73,.07),.021)
box(n,'teal',(.21,.56,1.165),(1.13,.27,.26))
soft(n,'rubber',(.21,.56,1.302),(1.19,.32,.026),.01)
# Gauges are a quarter of the original diameter, independent of control reach.
panel(n,'station',.21,.031,.63,.48,.105)
box(n,'trim',(.21,.404,1.174),(1.094,.053,.224))
for x,key in [(-.246,'gyro'),(.321,'shaft')]:
    z=1.177
    rod(n,'steel',(x,.379,z),(x,.361,z),.0405,40)
    rod(n,'black',(x,.36,z),(x,.355,z),.038,40)
    card='CompassCard' if key=='gyro' else n
    pivots['CompassCard']=(-.246,.353,z)
    ring=[(cos(i*pi/24),sin(i*pi/24)) for i in range(48)]
    face(card,key,[(x+.0355*u,.353,z+.0355*v) for u,v in ring],[(.5+.5*u,.5+.5*v) for u,v in ring])
    panel(n,'gyrotag' if key=='gyro' else 'rpmtag',x,.375,1.234,.089,.015)
    if key=='gyro':
        face(n,'edge',[(x-.003,.35,z+.038),(x,.35,z+.03),(x+.003,.35,z+.038)])
    else:
        pivots['ShaftNeedle']=(x,.35,z)
        rod('ShaftNeedle','edge',(x,.35,z-.006),(x,.35,z+.029),.0014)
        rod(n,'steel',(x,.347,z),(x,.352,z),.0038)
for x,w,key in [(0,.0975,'helm'),(.454,.08,'order'),(.151,.108,'turnscale')]:
    box(n,'black',(x,.37,1.174),(w+.013,.018,.057))
    panel(n,key,x,.359,1.18,w,.02325 if key!='turnscale' else .036)
    if key=='turnscale':panel(n,'turn',x,.375,1.234,.11,.018)
for name,x in [('HelmIndex',0),('OrderIndex',.454-.03375),('TurnIndex',.151)]:
    pivots[name]=(x,.357,1.16)
    box(name,'edge',(x,.357,1.161),(.0024,.002,.015))
for group,x in enumerate([-.123,.584]):
    panel(n,'hdg' if group==0 else 'sog',x,.375,1.234,.106,.018)
    box(n,'black',(x,.37,1.177),(.104,.017,.065))
    for j in range(3):
        u=x+(j-1)*.029+(.004 if group and j==2 else 0)
        face('BridgeDigit'+str(3*group+j),'digits',[(u+dx,.359,1.177+dz) for dx,dz in
            [(-.014,-.022),(.014,-.022),(.014,.022),(-.014,.022)]],[(.001,0),(.099,0),(.099,1),(.001,1)])
    if group:box(n,'edge',(x+.015,.357,1.163),(.004,.003,.004))
for x,title in [(-.056,'control'),(.44,'power')]:
    panel(n,title,x,.375,1.095,.176,.026)
for x in [-.316,.235,.693]:
    for i in range(3):
        z=1.14+i*.038
        rod(n,'black',(x,.377,z),(x,.365,z),.012)
        rod(n,['green','edge','red'][i],(x,.365,z),(x,.361,z),.007)
for x in [-.318,-.187,.064,.247,.395,.658,.736]:
    for z in [1.265,1.082]:
        rod(n,'steel',(x,.378,z),(x,.372,z),.004,8)
        box(n,'black',(x,.371,z),(.005,.001,.0009))
for j in range(5):
    x=-.262+.051*j
    box(n,'black',(x,.238,1.061),(.041,.078,.016))
    box(n,'frame',(x,.238,1.072),(.035,.065,.012))
    box(n,'linen' if j!=3 else 'edge',(x,.255,1.079),(.027,.009,.003))
for x in (-.24,.22):
    for j in range(4):box(n,'trim',(x,.03,.31+j*.035),(.14,.018,.012))
box('panel_buttons_on','green',(.28,.12,1.066),(.05,.06,.02))
wheel='HelmWheel'
pivots[wheel]=(0,-.104,1.09)
rod(n,'steel',(0,.16,1.09),(0,-.09,1.09),.054,24)
def rim(i):return V((.192*cos(i*pi/32),-.104,1.09+.192*sin(i*pi/32)))
for i in range(64):
    rod(wheel,'brass' if i in (15,16) else 'rubber',rim(i),rim(i+1),.017,10)
for i in [3,29,48]:
    rod(wheel,'steel',pivots[wheel],rim(i),.013)
rod(wheel,'frame',(0,-.147,1.09),(0,-.075,1.09),.049,32)
rod(wheel,'brass',(0,-.151,1.09),(0,-.146,1.09),.029,24)
box(n,'rubber',(.435,.185,1.062),(.104,.323,.021))
for j in range(11):
    box(n,'linen',(.51,.042+j*.029,1.059),(.031 if j%5==0 else .016,.004,.007))
lever='OrderLever'
pivots[lever]=(.435,.185,1.033)
rod(lever,'steel',pivots[lever],(.435,.185,1.174),.016)
rod(lever,'black',(.377,.185,1.174),(.493,.185,1.174),.026,24)
rod(lever,'edge',(.493,.185,1.174),(.5,.185,1.174),.024)
# Aft lockers, chart desk, command chair and grab handles.
n='WatchStation'
for x in [6.45,7.17,7.89,8.61,9.33,10.05]:
    box(n,'frame',(x,-4.955,.54),(.7,.47,1.08))
    box(n,'enamel',(x,-4.705,.54),(.65,.035,1.03))
    rod(n,'trim',(x+.22,-4.64,.85),(x+.22,-4.64,1.08),.017)
    for j in range(5):box(n,'trim',(x,-4.682,.35+j*.032),(.32,.015,.01))
box(n,'trim',(8.25,-4.945,1.106),(4.36,.58,.052))
for x in [-.52,4.14]:
    box(n,'frame',(x,-4.76,.46),(2.32,.82,.92))
    soft(n,'trim',(x,-4.74,.93),(2.37,.9,.07),.024)
    for i in [-.8,.8]:
        for j in range(4):
            box(n,'enamel',(x+i,-4.338,.17+.21*j),(.64,.025,.18))
            box(n,'steel',(x+i,-4.305,.19+.21*j),(.18,.04,.018))
    rod(n,'brass',(x+.75,-4.96,.96),(x+.75,-4.96,1.42),.018)
    rod(n,'brass',(x+.75,-4.96,1.42),(x+.43,-4.7,1.42),.018)
    box(n,'teal',(x+.43,-4.7,1.42),(.33,.12,.08))
    box(n,'worklight',(x+.43,-4.7,1.377),(.3,.1,.01))
box(n,'trim',(-.52,-5.12,1.83),(2.26,.08,.89))
panel(n,'diagram',-.52,-5.075,1.83,2.18,.73,1)
panel(n,'watch',4.14,-5.15,1.92,1.44,.36,1)
panel(n,'locker',7.17,-4.68,1.33,.53,.135,1)
box(n,'trim',(8.25,-4.945,1.106),(4.36,.58,.052))
for x in [-.52,4.14]:
    # Rack radios, shallow stowage, handset and coiled lead.
    box(n,'trim',(x,-4.996,1.237),(.84,.33,.52))
    for i in range(3):
        h=1.08+i*.158
        box(n,'frame',(x,-4.819,h),(.797,.039,.142))
        box(n,'black',(x+.065,-4.792,h),(.3,.022,.094))
        for dx in [-.32,-.22,.306]:
            rod(n,'rubber',(x+dx,-4.802,h),(x+dx,-4.743,h),.038,20)
            box(n,'linen',(x+dx,-4.74,h+.021),(.006,.004,.024))
    rod(n,'rubber',(x-.52,-4.8,1.13),(x-.52,-4.8,1.43),.031)
    for z in [1.13,1.43]:rod(n,'black',(x-.52,-4.87,z),(x-.52,-4.77,z),.057,16)
    desk_details(x)
for x in (3.5,7.3):chair(x)
n='Companionway'
# Return the interior liner to the coaming without changing the outer skin.
box(n,'enamel',(-1.875,-6.55,deck+1.14),(.065,.79,2.28))
# Recessed vestibule at the original forward rounded door. The locker stays aft.
for x,y,w,d in [(-.77,-6.93,2.21,.10),(-.77,-4.88,2.21,.10),(.30,-5.14,.13,.52)]:
    box(n,'enamel',(x,y,deck+1.14),(w,d,2.28))
box(n,'linen',(-.77,-5.905,deck+2.284),(2.21,2.06,.072))
box(n,'worklight',(-.89,-5.85,deck+2.228),(.74,.18,.034))
cy=-5.515
cz=deck+1.155
def outline(x,w,h,r):
    return [V((x,cy+sy*(w-r)+r*cos(a),cz+sz*(h-r)+r*sin(a)))
            for i,(sy,sz) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)])
            for j in range(6) for a in [(i+j/5)*pi/2]]
def band(obj,key,a,b):
    for k in range(len(a)):face(obj,key,[a[k-1],a[k],b[k],b[k-1]])
# Infill the square corners of the cut with a rolled coaming and dark gasket.
for x in [-1.985,-1.836]:
    outer=outline(x,.656,1.172,.008)
    inner=outline(x,.54,1.10,.227)
    band(n,'frame',inner,outer)
    band(n,'steel',outer,outline(-1.915,.656,1.172,.008))
band(n,'enamel',outline(-1.985,.54,1.10,.227),outline(-1.836,.54,1.10,.227))
band(n,'rubber',outline(-1.994,.545,1.105,.23),outline(-1.994,.59,1.15,.27))
box(n,'trim',(-1.998,cy,deck+2.487),(.13,1.28,.36))
face(n,'entry',[(-2.071,cy+y,deck+z) for y,z in [(.57,2.34),(-.57,2.34),(-.57,2.63),(.57,2.63)]])
n='IslandHatch'
pivots[n]=(-2.105,cy+.576,deck)
outside=outline(-2.088,.568,1.127,.256)
inside=outline(-2.003,.568,1.127,.256)
band(n,'frame',outside,inside)
face(n,'enamel',outside[::-1])
face(n,'enamel',inside)
for side,x in [(-1,-2.088),(1,-2.003)]:
    band(n,'steel',outline(x+side*.005,.526,1.087,.22),outline(x+side*.005,.495,1.056,.194))
    for z in [.51,1.08,1.72]:
        box(n,'frame',(x+side*.023,cy,deck+z),(.044,.951,.048))
        for y in [-.458,.458]:
            rod(n,'trim',(x,cy+y,deck+z),(x+side*.071,cy+y,deck+z),.043,10)
            box(n,'steel',(x+side*.081,cy+y,deck+z+.031),(.025,.049,.169))
    for y in [-.38,.38]:
        rod(n,'steel',(x+side*.055,cy+y,deck+.35),(x+side*.055,cy+y,deck+1.87),.013,8)
    hub=V((x+side*.145,cy,deck+1.08))
    rod(n,'frame',(x,cy,deck+1.08),hub,.049)
    def rimpoint(j):return hub+V((0,.184*cos(j*pi/12),.184*sin(j*pi/12)))
    for j in range(24):
        rod(n,'trim',rimpoint(j),rimpoint(j+1),.016,8)
        if j%6==0:rod(n,'steel',hub,rimpoint(j),.012,8)
    rod(n,'brass',hub,hub+V((side*.028,0,0)),.036)
    face(n,'red',[(x+side*.006,cy+y,deck+1.927+z) for y,z in [(0,-.101),(-.101,0),(0,.101),(.101,0)]][:: -side])
for z in [.4,1.1,1.83]:
    rod(n,'steel',(-2.105,cy+.576,deck+z-.108),(-2.105,cy+.576,deck+z+.108),.045)
    box(n,'frame',(-2.099,cy+.504,deck+z),(.051,.159,.109))
# Construct the four portals, hangar services and optical unit.
exec(compile(Path('tools/vehicles/truman/truman_hangar.py').read_text(encoding='utf-8-sig'),'tools/vehicles/truman/truman_hangar.py','exec'))
# Navigation sectors and recessed deck fixtures. Evaluate the actual top
# triangles so lamps never bridge an elevator cutout or float over water.
import xml.etree.ElementTree as ET
from mathutils.bvhtree import BVHTree
config=ET.parse(out/'Truman.veh')
exec(compile(Path('tools/vehicles/truman/truman_wings.py').read_text(encoding='utf-8-sig'),'truman_wings.py','exec'))
exec(compile(Path('tools/vehicles/truman/truman_aft.py').read_text(encoding='utf-8-sig'),'truman_aft.py','exec'))
exec(compile(Path('tools/vehicles/truman/truman_levels.py').read_text(encoding='utf-8-sig'),'truman_levels.py','exec'))
lights=config.find('Lights')
for prior in lights.findall('ShipLamps'):lights.remove(prior)
lamps=ET.SubElement(lights,'ShipLamps')
deckobj=O['Flightdeck']
exec(compile(Path('tools/vehicles/truman/truman_equipment.py').read_text(encoding='utf-8-sig'),'tools/vehicles/truman/truman_equipment.py','exec'))
outfit()
md=deckobj.data
verts=[(deckobj.matrix_world@v.co)*K for v in md.vertices]
surface=BVHTree.FromPolygons(verts,[list(f.vertices) for f in md.polygons])
def top(x,y):
    p=surface.ray_cast(V((x,y,30)),V((0,0,-1)),6)[0]
    return p
colors={'navRed':(2,.013,.004),'navGreen':(.009,1.55,.07),'navWhite':(1.8,1.72,1.43),
        'edgeBlue':(.025,.28,1.65),'stripAmber':(1.6,.72,.045),'stripWhite':(1.24,1.24,1.14)}
palette.update(navRed='ed3921',navGreen='24c989',navWhite='fff6dd',edgeBlue='368af2',
               stripAmber='f9bf39',stripWhite='f0efe1')
def lamp(group,color,p,size=.19,bearing=0,sector=360):
    xyz=V(p)
    at=xyz-origin*K
    r,g,b=colors[color]
    running=group in ('Running','Obstruction')
    h=.26 if running else .016
    radius=.17 if running else .068
    rod(group,'trim',at-V((0,0,.065)),at+V((0,0,h*.5)),radius,8)
    rod(group,color,at+V((0,0,h*.5)),at+V((0,0,h)),radius*.76,8)
    ET.SubElement(lamps,'Lamp',Circuit=group,Forward='%.4f'%xyz.y,Port='%.4f'%-xyz.x,
                  Up='%.4f'%(xyz.z+h+.035),Size=str(size),Bearing=str(bearing),Sector=str(sector),
                  R=str(r),G=str(g),B=str(b))
for y in range(-187,236,8):
    for side in [-1,1]:
        hit=next((p for j in range(235,-1,-1) if (p:=top(side*j*.25,y)) is not None),None)
        if hit is None:continue
        p=top(hit.x-.48*side,y)
        if p is not None:lamp('Perimeter','edgeBlue',p,.29)
# Trace the center stripe in both islands of the legacy UV atlas, then
# interpolate between the seam endpoints and offset the two landing rows.
def stripe(u,v):
    for tri in md.loop_triangles:
        uv=[md.uv_layers.active.data[k].uv for k in tri.loops]
        a,b,c=[V((t.x*600,(1-t.y)*300)) for t in uv]
        det=(b-a).cross(c-a)
        if abs(det)<1e-6:continue
        d=V((u,v))-a
        j=d.cross(c-a)/det;k=(b-a).cross(d)/det
        if min(1-j-k,j,k)>=-1e-5:
            x,y,z=[verts[i] for i in tri.vertices]
            return x+(y-x)*j+(z-x)*k
    raise RuntimeError('Deck UV outside painted stripe '+str((u,v)))
md.calc_loop_triangles()
guide=[stripe(u,v) for u,v in [(568,225),(470,239.38),(550,72.5),(350,102),(200,124)]]
print('Landing stripe',guide)
# Leave the atlas first for FBX and the original catapult materials.
deckmat=md.materials[0].copy()
deckmat.name='RecoveryDeck'
md.materials[0]=deckmat
atlas=md.uv_layers.active.name
tile=md.uv_layers.new(name='RecoveryTile')
for loop in md.loops:
    v=verts[loop.vertex_index]
    tile.data[loop.index].uv=(v.x/8,v.y/8)
md.uv_layers.active=md.uv_layers[atlas]
md.uv_layers[atlas].active_render=True
tree=deckmat.node_tree
coords=tree.nodes.new('ShaderNodeUVMap')
coords.uv_map=tile.name
coords.location=(-950,-515)
for node in list(tree.nodes):
    if node.type=='NORMAL_MAP':node.uv_map=tile.name
    if node.type!='TEX_IMAGE' or not node.image:continue
    key=Path(node.image.name).stem
    if not key.startswith('deck_all_75'):continue
    node.image=bpy.data.images.load(str(out/(key.replace('deck_all_75','RecoveryDeck')+'.png')))
    if key!='deck_all_75':
        node.image.colorspace_settings.name='Non-Color'
        tree.links.new(coords.outputs[0],node.inputs['Vector'])
# Top plates and perimeter strips share the ship's eight-metre detail scale.
# Preserve the first UV and diffuse artwork for Blender and the moving underframe.
liftFinishes={}
for name in ('Elevator','Elevator.02','Elevator-3','Elevator-4'):
    lift=O[name]
    mesh=lift.data
    points=[(lift.matrix_world@v.co)*K for v in mesh.vertices]
    level=max(p.z for p in points)
    first=mesh.uv_layers.active.name
    detail=mesh.uv_layers.new(name='LiftTile',do_init=False)
    mesh.uv_layers.active=mesh.uv_layers[first]
    mesh.uv_layers[first].active_render=True
    counts=[0,0]
    for poly in mesh.polygons:
        if any(level-points[j].z>.025 for j in poly.vertices):continue
        source=mesh.materials[poly.material_index]
        bs=next(t for t in source.node_tree.nodes if t.type=='BSDF_PRINCIPLED')
        diffuse=bs.inputs['Base Color'].links[0].from_node.image
        edge=diffuse.name.startswith('y-r-warning-stripes')
        counts[edge]+=1
        if diffuse.name not in liftFinishes:
            finish=deckmat.copy()
            finish.name='LiftHazard' if edge else 'LiftNonSkid'
            for node in finish.node_tree.nodes:
                if node.type in ('UVMAP','NORMAL_MAP'):node.uv_map=detail.name
                if node.type=='BSDF_PRINCIPLED':
                    node.inputs['Base Color'].links[0].from_node.image=diffuse
            liftFinishes[diffuse.name]=finish
        finish=liftFinishes[diffuse.name]
        if finish.name not in mesh.materials:mesh.materials.append(finish)
        poly.material_index=mesh.materials.find(finish.name)
        for j in poly.loop_indices:
            p=points[mesh.loops[j].vertex_index]
            detail.data[j].uv=(p.x/8,p.y/8)
    assert counts==[4,6],(name,counts)
for y in range(-187,105,5):
    pair=next(((a,b) for a,b in zip(guide,guide[1:]) if a.y<=y<=b.y),None)
    if not pair:pair=guide[:2] if y<guide[0].y else guide[-2:]
    a,b=pair
    x=a.x+(b.x-a.x)*(y-a.y)/(b.y-a.y)
    for dx in [-12.45,0,12.45]:
        p=top(x+dx,y)
        if p is not None:
            lamp('LandingEdges' if dx else 'LandingCenter','stripWhite' if dx else 'stripAmber',p,.24)
for x in range(-7,19,2):
    p=next((p for j in range(40) if (p:=top(x,-190.5+j*.2)) is not None),None)
    if p is not None:lamp('Ramp','navRed',p,.32)
assert sum(l.get('Circuit')=='Ramp' for l in lamps)>=10
for x in range(-16,18,4):
    p=top(x,234)
    if p is not None:lamp('Bow','navWhite',p,.24)
for side in [-1,1]:
    p=next(p for j in range(220,0,-1) if (p:=top(side*j*.25,94)) is not None)
    rod('Running','frame',p-origin*K,p-origin*K+V((side*.64,0,.78)),.083)
    lamp('Running','navRed' if side<0 else 'navGreen',p+V((side*.64,0,.78)),.72,56.25*side,112.5)
for a,b,angle,width in [((0,-190,25.31),(0,-191,25.8),180,135),
                        ((38,-45,81),(38,-45,84.4),0,225)]:
    rod('Running','frame',V(a)-origin*K,V(b)-origin*K,.085)
    lamp('Running','navWhite',b,.8,angle,width)
# Seat the obstruction lenses directly on the two mast tips.
for name in ('mast_fore','mast_main'):
    o=O[name]
    peak=max((o.matrix_world@v.co for v in o.data.vertices),key=lambda p:p.z)
    lamp('Obstruction','navRed',peak*K,.55)
for y in (-49,-62,-75):
    c=bay(32.6,y,30.7)
    rod('IslandFloods','frame',c,c+V((1.1,0,0)),.05)
    box('IslandFloods','trim',c+V((0,0,.09)),(.4,.75,.19))
    box('IslandFloods','worklight',c,(.34,.69,.02))
    lamp('Work','navWhite',(32.37,y,30.68),.2,-90,155)
print('Ship lights',len(lamps))
exec(compile(Path('tools/vehicles/truman/truman_visibility.py').read_text(encoding='utf-8-sig'),'truman_visibility.py','exec'))
ET.indent(config)
config.write(out/'Truman.veh',encoding='utf-8',xml_declaration=True)
close=bpy.data.objects.new('ShipClose',None)
collection.objects.link(close)
zones={}
for name in ['HangarHidden','BridgeHidden','DeckOutfit']:
    zones[name]=bpy.data.objects.new(name,None)
    collection.objects.link(zones[name])
    zones[name].parent=close
for name,items in sets.items():
    obj=build(name,items)
    if name not in ('IslandFrames','AftFrames','IslandWindows','BridgeStructure','BridgeGlass','BridgeFloor','LensHousing','Running','Obstruction'):
        obj.parent=close
    if name in ('LandingEdges','LandingCenter','Perimeter','CatTracks','WireFittings'):
        obj.parent=zones['DeckOutfit']
    if name in ('HangarShops','HangarOutfit','OverheadServices'):
        obj.parent=zones['HangarHidden']
    if name in ('TrafficConsole','NavigationConsole','HelmPedestal','WatchStation','BridgeRepeaters','BridgeFittings'):
        obj.parent=zones['BridgeHidden']
bpy.context.view_layer.update()
exec(compile(Path('tools/vehicles/truman/truman_ao.py').read_text(encoding='utf-8-sig'),'tools/vehicles/truman/truman_ao.py','exec'))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type!='VIEW_3D':continue
        space=area.spaces.active
        space.overlay.show_overlays=False
        space.clip_start=.004
        space.lens=24
        r=space.region_3d
        forward=V((0,1,-.32)).normalized()
        r.view_rotation=forward.to_track_quat('-Z','Y')
        r.view_distance=.22
        r.view_location=world((0,-.73,1.59))+forward*r.view_distance
# Blender source stays in the working orientation. FBX uses simulator +X forward.
bpy.context.preferences.filepaths.save_version=0
for im in bpy.data.images:
    path=Path(im.filepath)
    if path.parent==out:im.filepath='//'+path.name
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Bridge.blend'),relative_remap=False)
rot=Matrix.Rotation(-pi/2,4,'Z')
for o in O:
    if not o.parent:o.matrix_world=rot@o.matrix_world
bpy.context.view_layer.update()
def export_mesh(stem,selection=False):
    bpy.ops.export_scene.fbx(global_scale=.01,filepath=str(out/(stem+'.fbx')),use_visible=True,
        use_selection=selection,apply_unit_scale=False,bake_anim=False,axis_forward='-Z',axis_up='Y',path_mode='STRIP')
export_mesh('Bridge')
# Export-only proxies. The main editable file retains full-resolution assets.
def proxy(stem,objects,ratio):
    bpy.ops.object.select_all(action='DESELECT')
    clones=[]
    for obj in objects:
        if obj.type!='MESH' or not obj.visible_get() or not obj.data.polygons:continue
        clone=bpy.data.objects.new(stem+'_'+obj.name,obj.data.copy())
        collection.objects.link(clone)
        clone.matrix_world=obj.matrix_world.copy()
        clones.append(clone)
        clone.select_set(True)
        # Preserve complete sheets of glazing on the distant silhouettes.
        factor=1 if obj.name in ('IslandWindows','BridgeGlass','GalleryPort','GalleryStarboard','AftCovers') else ratio(obj.name)
        if factor<1 and len(clone.data.polygons)>24:
            bm=bmesh.new()
            bm.from_mesh(clone.data)
            bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.00001)
            bm.to_mesh(clone.data);bm.free()
            mod=clone.modifiers.new('Distance simplification','DECIMATE')
            mod.ratio=factor
            mod.use_collapse_triangulate=True
    bpy.context.view_layer.update()
    assert clones
    export_mesh(stem,True)
    for clone in clones:bpy.data.objects.remove(clone,do_unlink=True)
proxy('Approach',list(O['crew'].children_recursive),lambda _: .115)
core=['Flightdeck','deck_n','deck_c','deck_t','hull_1','hull_2','hull_3','island','bridge','IslandFrames','IslandWindows','BridgeStructure','BridgeFloor','BridgeGlass','GalleryPort','GalleryStarboard',
      'mast_main','mast_fore','radomes','Hangar-Walls','Hangar-Deck-Floor','Hangar-Deckhead']
def ratio(name):
    if name in ('Flightdeck','Hangar-Deck-Floor','Hangar-Deckhead'):return 1.
    if name.startswith(('deck_','hull_','island','Hangar-Walls')):return .8
    return .33
# Opaque door inserts at long range, without the moving hardware and frames.
covers=[]
for name,(x,y,z) in pivots.items():
    if name.startswith('AftHatch'):
        for side in (-1,1):
            covers.append(('IslandShell',[V((x,y+side*u,z+v)) for u,v in
                          [(-.66,-.04),(.66,-.04),(.66,2.22),(-.66,2.22)]],None))
cover=build('AftCovers',covers)
bpy.context.view_layer.update()
cover.matrix_world=rot@cover.matrix_world
bpy.context.view_layer.update()
core.append(cover.name)
proxy('Distant',[O[k] for k in core+['island_details','LensHousing','FLOLS_PLAT','vehicles']+['doorframe_'+str(i) for i in range(1,5)]],ratio)
proxy('Horizon',[O[k] for k in core],lambda name:1 if name=='Flightdeck' else .24 if name.startswith(('hull_','deck_','island')) else .105)
