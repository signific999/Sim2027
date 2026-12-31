"""F-16 instrument castings. Run system Python for the atlas, background Blender to rebuild the primary FBX."""
from pathlib import Path
from math import cos, sin, radians, tau, pi
import numpy as np

folder=Path('vehicles/F16').resolve()
work=Path('build/f16-interior').resolve()
base='F16-GaugeShell'
# Centre at the existing front plane in native mm, normal family, atlas cell.
mounts={
    'asiASI_mount':((5009.469,42.541,444.986),20,0),
    'altimetermount':((5008.522,-41.311,445.300),20,1),
    'adiADI_mount':((4979.872,.001,364.341),20,2),
    'rwrmount':((5074.607,124.96,589.129),13.8,3),
    'hsiHSI_mount':((4928.60,.001,295.16),53,4),
    'aoa-gaugeAOA_mount':((4978.918,60.799,364.747),20,5),
    'vsiVSI_mount':((4978.918,-60.684,364.747),20,6),
    'CLOCKCLOCK_mount':((4788.953,-452.958,187.585),0,7),
    'CABIN_PRESSURECAB_PRESS_mount':((4797.893,-383.043,175.141),0,8),
    'FUEL.001FUEL.000':((4988.417,-349.946,348.404),0,9),
    'ENGINEFTIT_cylinder':((4980.444,-272.641,396.453),25,10),
    'ENGINERPM_cylinder':((5004.13,-257.894,447.248),25,11),
    'ENGINENOZ_POS_cylinder':((5025.555,-253.996,493.021),25,12),
    'ENGINEOIL_cylinder':((5041.78,-249.141,527.525),25,13),
    'RIGHT_AUX_CONSOLE_GRPEPU_FUEL_cylinder':((4839.666,-439.189,229.397),0,14),
    'RIGHT_AUX_CONSOLE_GRPLIQ_OXY_cylinder':((4876.787,-402.126,254.646),0,15),
    'RIGHT_AUX_CONSOLE_GRPHYD_PRESS_A_cylinder':((4925.037,-384.235,296.309),0,13),
    'RIGHT_AUX_CONSOLE_GRPHYD_PRESS_B_cylinder':((4905.948,-406.684,284.333),0,13)}
# Outer half spans, clear radius (half-width for tapes), depth, inward roll.
cases=[(41.46,41.46,36.12,6.49,1.3),(41.46,41.46,36.35,7.1,1.3),
       (41.46,41.46,35.85,5,1.15),(41.22,41.22,35.3,9.4,1.2),
       (41.46,41.46,30.25,5,1.05),(16.0,41.35,11.82,5.98,.8),
       (16.0,41.35,12.85,5.98,.8),(29.7,29.7,26.3,5.5,.92),
       (29.7,29.7,26.2,5.5,.92),(29.14,29.14,26.22,2.6,.82),
       (24,24,21.6,2.8,.7),(23.98,23.98,21.6,2.8,.7),
       (18.72,18.72,16.6,2.75,.65),(12.91,12.91,11.49,2.6,.47),
       (24,24,21.6,2.8,.7),(24,24,21.6,2.8,.7)]
caps={
    'asiASI_knob':('asiASI_mount',27.14,-29.66,5.78,14.24),
    'knobsknob':('altimetermount',31.15,-31.24,6.30,10.97),
    'adiADI_knob':('adiADI_mount',-30.42,-29.69,6.96,14.7),
    'HSI_knobsHSI_hdg-knob':('hsiHSI_mount',33.88,-32.44,6.28,10.35),
    'HSI_knobsHSI_course-knob':('hsiHSI_mount',-33.59,-32.44,6.28,10.35),
    'rwrbutton':('rwrmount',33.39,33.95,5.4,15.3),
    'CLOCKCLOCK_knob':('CLOCKCLOCK_mount',18.79,-23.12,5.32,9.43),
    'CLOCKCLOCK_button':('CLOCKCLOCK_mount',-20.49,22.64,4.07,5.44)}
def span(i):
    return max(cases[i][:2])*2.25

def finish():
    from PIL import Image,ImageDraw,ImageFont
    out=Image.new('RGBA',(2048,2048))
    normal=Image.new('RGB',out.size)
    orm=Image.new('RGB',out.size)
    rng=np.random.default_rng(1616)
    def noise(n):
        a=Image.fromarray(rng.standard_normal((n,n)).astype('f'))
        return np.asarray(a.resize((512,512),Image.Resampling.BICUBIC))
    for i,(w,h,r,d,fillet) in enumerate(cases):
        yy,xx=np.indices((512,512))
        x,y=(255.5-xx)*span(i)/512,(255.5-yy)*span(i)/512
        radius=np.hypot(x,y+(4.2 if i==4 else 0))
        edge=np.minimum(w-abs(x),h-abs(y)) if i<9 else w-radius
        bore=np.maximum(abs(x)-r,abs(y+.64)-28.95) if i in (5,6) else radius-r
        grain,spot,patch=noise(512),noise(128),noise(17)
        value=1+.048*grain+.039*spot+.044*patch
        wear=np.clip(.46+.26*spot+.27*patch+.13*grain,0,1)
        wear*=np.exp(-abs(edge-.23)*4)+.5*np.exp(-abs(bore-fillet)*3.4)
        cavity=np.clip(1-bore/fillet,0,1)
        rgb=value[:,:,None]*[36,38,39]+wear[:,:,None]*[56,53,50]
        rgb*=1-.37*cavity[:,:,None]
        ao=(1-.27*np.exp(-abs(edge)*1.1))*(1-.54*cavity)
        rough=.81+.023*grain+.027*patch-.23*wear+.09*cavity
        metal=.055+.57*wear
        relief=.033*grain+.034*spot
        hardware=[]
        if i in (5,6):
            hardware=[(0,36),(0,-36)]
        elif i<9:
            hardware=[(sx*(w-5.4),sy*(h-5.4)) for sx in (-1,1) for sy in (-1,1)]
        knobs={0:[(27,-30)],1:[(31,-31),(-33,-31)],2:[(-30,-30)],3:[(33,34)],
               4:[(-33,-32),(33,-32)],7:[(21,-21),(-21,21)]}.get(i,[])
        for x0,y0 in knobs:
            distance=np.hypot(x-x0,y-y0)
            ao*=1-.61*np.exp(-np.maximum(0,distance-5.3)/2.2)
            rough-=.13*np.exp(-abs(distance-6.3)/3.5)
        for x0,y0 in hardware:
            if any(np.hypot(a-x0,b-y0)<10 for a,b in knobs):continue
            a=rng.uniform(0,pi)
            dx,dy=x-x0,y-y0
            dist=np.hypot(dx,dy)
            slot=(dist<2.05)&(abs(dx*cos(a)+dy*sin(a))<.35)
            ao*=1-.58*np.exp(-abs(dist-3)*2)
            rgb[dist<3.1]=[21,23,22]
            head=dist<2.57
            rgb[head]=value[head,None]*[66,68,65]
            rgb[slot]=[16,18,17]
            rough[head]=.49
            metal[head]=.7
            relief+=.9*np.clip((2.76-dist)*2,0,1)-.8*slot
        if i==0:
            # The unused centre of the ASI tile carries the flutes and top surface.
            side=(abs(x)<23)&(y>0)&(y<20)
            flutes=np.cos(22*tau*(x+21)/42)
            relief[side]=.55*flutes[side]
            rgb[side]=np.array([47,48,48])*(value[side]+.21*flutes[side])[:,None]
            rough[side]=.60
            ao[side]=np.clip(.43+.075*y[side],.5,1)
            cap=np.hypot(x,y+12)
            top=cap<10
            rgb[top]=np.array([35,37,37])*(value[top]+.31*np.exp(-abs(cap[top]-7.6)*2))[:,None]
            ao[top]=1
            rough[top]=.57
        gy,gx=np.gradient(relief)
        n=np.stack((-gx,gy,np.ones_like(gx)),axis=-1)
        n/=np.linalg.norm(n,axis=-1,keepdims=True)
        emission=Image.new('L',(512,512))
        pen=ImageDraw.Draw(emission)
        def label(x,y,size,text):
            pen.multiline_text((256-x*512/span(i),256-y*512/span(i)),text,
                font=ImageFont.truetype('bahnschrift.ttf',size),anchor='mm',align='center',spacing=0,fill=220)
        if i==1:
            label(-22,-38.7,16,'ELEC')
            label(-39,-21,13,'P\nN\nE\nU')
        if i==4:
            label(28.9,21.8,16,'MILES')
            label(-26.8,21.8,16,'COURSE')
            for a in np.arange(8)*pi/4:
                pen.line([(256-512*cos(a)*rad/span(i),256-512*(sin(a)*rad-4.2)/span(i))
                          for rad in (31,34)],fill=221,width=4)
        color=Image.fromarray(np.clip(rgb,0,255).astype('uint8'))
        color.paste((234,228,211),mask=emission)
        color.putalpha(emission)
        pos=(512*(i%4),512*(i//4))
        out.paste(color,pos)
        normal.paste(Image.fromarray(np.rint((1+n)*127.5).astype('uint8')),pos)
        orm.paste(Image.fromarray(np.rint(255*np.clip(np.stack((ao,rough,metal),axis=-1),0,1)).astype('uint8')),pos)
    for img,suffix in [(out,''),(normal,'_normal'),(orm,'_orm')]:
        img.save(folder/(base+suffix+'.png'))

def basis(angle):
    from mathutils import Vector as V
    a=radians(angle)
    front=V((-cos(a),0,sin(a))) if angle else V((-.68577,.21164,.69637)).normalized()
    up=V((0,1,0)).cross(front).normalized()
    return front.cross(up),up,front

def rounded(w,h,r,cy=0,cx=0):
    return [(cx+sx*(w-r)+r*cos((i+j/4)*pi/2),cy+sy*(h-r)+r*sin((i+j/4)*pi/2))
        for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))) for j in range(5)]

def circle(r,cy=0,n=48):
    return [(r*cos(tau*j/n),cy+r*sin(tau*j/n)) for j in range(n)]

def shape(i):
    from mathutils import Vector as V
    from mathutils.geometry import tessellate_polygon
    w,h,r,depth,roll=cases[i]
    outer=rounded(w,h,2.4) if i<9 else circle(w)
    def bore(s):
        if i in (5,6):return rounded(r+s,28.95+s,2.1+s,-.64)
        return circle(r+s,-4.2 if i==4 else 0)
    vertices,faces,uv=[],[],[]
    def row(shape,z,scale=1):
        ids=[]
        for x,y in shape:
            ids.append(len(vertices))
            vertices.append((x,y,z))
            uv.append(((i%4+.5-x*scale/span(i))/4,(3-i//4+.5+y*scale/span(i))/4))
        return ids
    def join(a,b):
        for j in range(len(a)):
            faces.append((a[j-1],a[j],b[j],b[j-1]))
    a=row(bore(0),-depth,.95)
    join(a,b:=row(bore(0),-roll))
    smooth_start=len(faces)
    for angle in (pi/6,pi/3,pi/2):
        join(b,c:=row(bore(roll*(1-cos(angle))),roll*(sin(angle)-1)))
        b=c
    smooth_end=len(faces)
    frame=row(outer,0)
    join(frame,row(outer,-depth,1.04))
    loops=[frame,b[::-1]]
    if i==4:
        for x in (-26.2,29.6):
            window=rounded(6.15,2.55,.42,27.57,x)
            ids=row(window,0)
            join(row(window,-2.85,.98),ids)
            loops.append(ids[::-1])
    ids=sum(loops,[])
    for tri in tessellate_polygon([[V(vertices[k]) for k in loop] for loop in loops]):
        face=[ids[k] for k in tri]
        a,b,c=[V(vertices[k]) for k in face]
        if (b-a).cross(c-a).z>0:face.reverse()
        faces.append(face)
    assert max(z for x,y,z in vertices)<=0
    return vertices,faces,uv,range(smooth_start,smooth_end)

def shaft(name):
    _,x,y,r,length=caps[name]
    n=24
    vertices,faces,coords=[],[],[]
    def uv(u,v):return ((.5-u/span(0))/4,(3.5+v/span(0))/4)
    for k,(radius,d) in enumerate(((r*.71,-.5),(r*.71,1.9),(r,2.5),(r,length-.78),(r-.71,length))):
        for j in range(n+1):
            t=tau*j/n
            vertices.append((x+radius*cos(t),y+radius*sin(t),d))
            coords.append(uv(-21+42*j/n,2+d))
            a=len(vertices)-1
            if k and j:faces.append((a-n-2,a-1,a,a-n-1))
    smooth=range(len(faces))
    for j in range(n):
        t=tau*j/n
        vertices.append((x+(r-.71)*cos(t),y+(r-.71)*sin(t),length))
        coords.append(uv(8*cos(t),-12+8*sin(t)))
    faces.append(tuple(reversed(range(len(vertices)-n,len(vertices)))))
    return vertices,faces,coords,smooth

def transplant(original,donor,geometry_map):
    """Replace selected geometry records without round-tripping aircraft transforms or rigs."""
    from io_scene_fbx import parse_fbx,encode_bin
    def child(node,key):
        return next(e for e in node.elems if e.id==key)
    def name(e):
        return e.props[1].split(b'\0')[0].decode()
    def graph(tree):
        table={o.props[0]:o for o in child(tree,b'Objects').elems}
        links=child(tree,b'Connections').elems
        byname={name(o):k for k,o in table.items() if o.id==b'Model'}
        geos={c.props[2]:table[c.props[1]] for c in links if c.props[1] in table and table[c.props[1]].id==b'Geometry'}
        return table,links,byname,geos
    root,version=parse_fbx.parse(str(original))
    other,_=parse_fbx.parse(str(donor))
    src,links,models,geos=graph(root)
    added,wire,targets,parts=graph(other)
    material=next((k for k,e in src.items() if e.id==b'Material' and name(e)==base),None)
    if material is None:
        # Add only the shader and its image. Keep original material definitions used by other meshes.
        retained={k:e for k,e in added.items() if e.id in (b'Material',b'Video',b'Texture')}
        assert len(retained)==3 and not retained.keys() & src.keys()
        for item in retained.values():
            for elem in item.elems:
                if elem.id in (b'RelativeFilename',b'RelativeFileName'):elem.props[0]=(base+'.png').encode()
        child(root,b'Objects').elems.extend(retained.values())
        links.extend(c for c in wire if c.props[1] in retained and c.props[2] in retained)
        material=next(k for k,e in retained.items() if e.id==b'Material')
        counts=child(root,b'Definitions')
        child(counts,b'Count').props[0]+=len(retained)
        for kind in counts.elems:
            if kind.id==b'ObjectType' and kind.props[0] in (b'Material',b'Video',b'Texture'):
                child(kind,b'Count').props[0]+=1
    for original_name,part_name in geometry_map.items():
        key=models[original_name]
        record=geos[key]
        assert sum(1 for v in geos.values() if v is record)==1
        record.elems[:]=parts[targets[part_name]].elems
        slots=[c for c in links if c.props[2]==key and c.props[1] in src and src[c.props[1]].id==b'Material']
        assert slots,original_name
        for extra in slots[1:]:
            links.remove(extra)
        slots[0].props[1]=material
    kinds=dict(zip('BCZYILFDRSilfdbc','bool char int8 int16 int32 int64 float32 float64 bytes string int32_array int64_array float32_array float64_array bool_array byte_array'.split()))
    def encode(node):
        result=encode_bin.FBXElem(node.id)
        for code,value in zip(node.props_type,node.props,strict=True):
            getattr(result,'add_'+kinds[chr(code)])(value)
        result.elems.extend(encode(c) for c in node.elems)
        return result
    staged=work/'Falcon-primary.fbx'
    encode_bin.write(str(staged),encode(root),version)
    checked,_=parse_fbx.parse(str(staged))
    after,_,bound,records=graph(checked)
    assert models==bound
    for key,geo in records.items():
        if key not in {models[n] for n in geometry_map}:
            assert child(geo,b'Vertices').props==child(geos[key],b'Vertices').props
    staged.replace(original)

def replace(source):
    import bpy
    from mathutils import Vector as V
    assert bpy.app.background
    mat=bpy.data.materials.get(base) or bpy.data.materials.new(base)
    mat.use_nodes=True
    tree=mat.node_tree
    surface=next(n for n in tree.nodes if n.type=='BSDF_PRINCIPLED')
    for node in list(tree.nodes):
        if node.type not in ('BSDF_PRINCIPLED','OUTPUT_MATERIAL'):tree.nodes.remove(node)
    tex=tree.nodes.new('ShaderNodeTexImage')
    tex.image=bpy.data.images.load(str(folder/(base+'.png')))
    tex.image.alpha_mode='NONE'
    tree.links.new(tex.outputs['Color'],surface.inputs['Base Color'])
    bpy.ops.object.select_all(action='DESELECT')
    donors={}
    for name,(center,angle,i) in {**mounts,'rwrbkg':mounts['rwrmount'],
                                  **{n:mounts[v[0]] for n,v in caps.items()}}.items():
        obj=source[name]
        port,up,front=basis(angle)
        if name in caps:
            pts,faces,coords,smooth=shaft(name)
        elif name=='rwrbkg':
            pts=[(x,y,-1.68) for x,y in circle(36)]
            faces=[tuple(reversed(range(len(pts))))]
            coords=[(.875+.001*x,.875+.001*y) for x,y,z in pts]
            smooth=[]
        else:
            pts,faces,coords,smooth=shape(i)
        inv=obj.matrix_world.inverted()
        mesh=bpy.data.meshes.new('Flush '+name)
        verts=[inv@((V(center)+x*port+y*up+z*front)*.001) for x,y,z in pts]
        mesh.from_pydata(verts,[],faces)
        assert not mesh.validate(),name
        mesh.materials.append(mat)
        uv=mesh.uv_layers.new()
        for poly in mesh.polygons:
            poly.use_smooth=poly.index in smooth
            for k in poly.loop_indices:uv.data[k].uv=coords[mesh.loops[k].vertex_index]
        obj.data=mesh
        temp=bpy.data.objects.new('Export '+name,mesh)
        bpy.context.scene.collection.objects.link(temp)
        temp.select_set(True)
        bpy.context.view_layer.objects.active=temp
        donors[name]=temp.name
    path=work/'F16-housings.fbx'
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,bake_anim=False,add_leaf_bones=False)
    transplant(folder/'f-16-and-cockpit4.fbx',path,donors)
    for n in donors.values():bpy.data.objects.remove(bpy.data.objects[n],do_unlink=True)
    for suffix in ('_normal','_orm'):
        tex=tree.nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(folder/(base+suffix+'.png')))
        tex.image.colorspace_settings.name='Non-Color'
        if suffix=='_normal':
            target=tree.nodes.new('ShaderNodeNormalMap')
            tree.links.new(tex.outputs['Color'],target.inputs['Color'])
            tree.links.new(target.outputs['Normal'],surface.inputs['Normal'])
        else:
            target=tree.nodes.new('ShaderNodeSeparateColor')
            tree.links.new(tex.outputs['Color'],target.inputs[0])
            tree.links.new(target.outputs[1],surface.inputs['Roughness'])
            tree.links.new(target.outputs[2],surface.inputs['Metallic'])

if __name__=='__main__':
    finish()
