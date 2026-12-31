"""Replacement F-15D instrument bodies. All dimensions in raw model millimetres."""
from pathlib import Path
from math import sin, cos, pi, tau
import numpy as np

# Object, rear object, front plate centre, aperture, half sizes, depth, adjuster.
stations=[
 ('a_mount.001','a_mount_3.001',(7279.46,142.4,996.4),37.7,42.45,42.45,6.4,[(31,-34,6)]),
 ('case.001','case.004',(7278.75,-169.9,994.5),39.55,43.68,44.85,6.8,[(33,-31,7)]),
 ('I_mount','I_mount.001',(7280.85,-12.5,986.1),48,53.9,51.95,6,[(-41,-42,7.5)]),
 ('vsi-mount','vsi-mount.001',(7275.25,-154.87,917.19),26.45,32.05,31.94,10,[]),
 ('clock-case','case.005',(7281.3,-151.76,854.75),24.35,28.6,28.6,5,[]),
 ('case','case.003',(7281.18,132.3,856),26.05,30.87,30.71,5.25,[(25,-25,5)]),
 ('cabin-pressure-case','cabin-pressure-case.001',(7277.41,-372,782.78),23.6,28.81,28.65,9,[]),
 ('HSI-bkg.002','HSI-bkg',(7282.16,-12.4,869.5),42.15,66,56.5,4.21,[(-50,-40,10),(48,-41,10)]),
 ('ag_mount','ag_mount_1',(7282.66,131.85,919.5),22.82,30.12,29.94,5,[]),
 ('balt-mount',None,(7275.98,-82.7,770.95),25.7,32.05,31.94,10,[(24,-24,7.4)]),
 ('basi-case',None,(7278.81,57.25,772.05),25.7,32.05,31.94,10,[]),
 ('adi-mount',None,(7276.69,-13,771.42),22.65,31.88,31.87,9.6,[(-21,-21,6)])]
# Common co-planar face on each engine instrument. Keep the stock fuel panel,
# hydraulic scales and every digit, bug and needle on its existing node.
engine=[(-244.18,1012.85,24.65,27.35),(-299.94,1012.85,24.65,27.35),
        (-242.65,955.83,24.55,26.74),(-299.86,955.75,24.55,26.74),
        (-212.74,894.6,24.6,27.35),(-269.61,894.33,24.6,27.35),
        (-374.15,1022.01,12.55,14.52),(-341.62,1021.59,12.55,14.52),
        (-343.09,954.24,13.5,15.22),(-375.78,954.16,13.5,15.22),
        (-213.03,843.19,18.85,20.84),(-268.29,843.19,18.85,20.84),
        (-357.65,989.39,11.96,13.5)]
knobs=[('knob','a_knob',6.05),('barometric-pressure-knob','a_barometric-pressure-knob',6.85),
       ('course-knob','h_course-knob',9.84),('heading-set-knob','h_heading-set-knob',9.84),
       ('balt-pressure-knob',None,7.2)]
pitch=512
def span(i):
    return 2*max(stations[i][4:6])+9 if i<12 else 64
def finish(out):
    from PIL import Image,ImageDraw,ImageFont
    col=Image.new('RGBA',(2048,2048))
    orm=Image.new('RGB',col.size,(255,207,8))
    normals=Image.new('RGB',col.size,(128,128,255))
    rng=np.random.default_rng(1515)
    row,column=np.indices((pitch,pitch))
    for i in range(16):
        x=(255.5-column)*span(i)/pitch
        y=(255.5-row)*span(i)/pitch
        d=np.hypot(x,y)
        def texture(n):
            return np.asarray(Image.fromarray(rng.normal(size=(n,n)).astype('f')).resize((pitch,pitch),Image.Resampling.BICUBIC))
        grain,scuff,patch=texture(512),texture(158),texture(17)
        val=1+.051*grain+.034*scuff+.033*patch
        height=.034*grain+.025*scuff
        if i<12:
            _,_,_,r,w,h,_,shafts=stations[i]
            edge=np.minimum(w-abs(x),h-abs(y))
        else:
            r,w,shafts=engine[{12:0,13:6,14:10,15:12}[i]][2],0,[]
            edge=2.2+r-d
        rub=np.clip(.37+.26*scuff+.28*patch+.14*grain,0,1)
        rub*=np.exp(-abs(edge-.27)*3)+.44*np.exp(-abs(d-r-1.07)*2.6)
        ao=1-.28*np.exp(-abs(edge)*1.2)
        rough=.82+.018*grain+.028*patch-.25*rub
        metal=.046+.58*rub
        rgb=val[:,:,None]*[35,37,39]+rub[:,:,None]*[64,62,57]
        for u,v,a in shafts:
            q=np.hypot(x-u,y-v)
            ao*=1-.7*np.exp(-np.maximum(q-a,0)/2.1)
            rough-=.17*np.exp(-abs(q-a-1)/2.5)
        if i<12:
            pad=6 if w>36 else 5
            for side in [-1,1]:
                for end in [-1,1]:
                    cx,cy=side*(w-pad),end*(h-pad)
                    if any(np.hypot(cx-u,cy-v)<a+4 for u,v,a in shafts):
                        continue
                    dx,dy=x-cx,y-cy
                    q=np.hypot(dx,dy)
                    angle=rng.uniform(-1.34,1.34)
                    slot=(q<1.91)&(abs(dx*cos(angle)+dy*sin(angle))<.32)
                    ao*=1-.64*np.exp(-abs(q-2.88)*1.6)
                    rgb[q<2.99]=[17,18,19]
                    mask=q<2.44
                    rgb[mask]=val[mask,None]*[70,69,65]
                    rgb[slot]=[12,13,13]
                    height+=np.clip((2.5-q)*2,0,1)*.96-slot*.84
                    rough[mask]=.54
                    metal[mask]=.71
        cavity=np.clip((r+1.38-d)/1.45,0,1)
        ao*=1-.56*cavity
        rgb*=1-.38*cavity[:,:,None]
        rough+=.08*cavity
        # Reuse empty space inside the first five aperture UVs for the adjusters.
        if i<5:
            sleeve=(abs(x)<20)&(y>0)&(y<14)
            rib=np.cos(x*tau*20/36)
            rgb[sleeve]=(val[sleeve]+.141*rib[sleeve])[:,None]*[44,46,45]
            rough[sleeve]=.56
            height[sleeve]=rib[sleeve]*.69
            ao[sleeve]=.88
            cap=np.hypot(x,y+10)<10
            rgb[cap]=val[cap,None]*[33,35,36]
            rough[cap]=.64
            ao[cap]=1
        gy,gx=np.gradient(height)
        n=np.stack([-gx,gy,np.ones_like(gx)],axis=-1)
        n/=np.linalg.norm(n,axis=-1,keepdims=True)
        xy=(i%4*512,i//4*512)
        normals.paste(Image.fromarray(np.rint((1+n)*127.5).astype('uint8')),xy)
        orm.paste(Image.fromarray(np.rint(255*np.clip(np.stack([ao,rough,metal],axis=-1),0,1)).astype('uint8')),xy)
        tile=Image.fromarray(np.clip(rgb,0,255).astype('uint8'))
        emission=Image.new('L',tile.size)
        draw=ImageDraw.Draw(emission)
        def text(x,y,mm,label):
            f=ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf',round(512*mm/span(i)))
            draw.multiline_text((256-x*512/span(i),256-y*512/span(i)),label,font=f,fill=225,anchor='mm',spacing=0,align='center')
        if i==7:
            text(48,21.7,3.35,'MILES')
            text(-48,21.7,3.35,'COURSE')
        if i in (2,3):
            text(0,-10,3.12,'COURSE\nSET' if i==2 else 'HEADING\nSET')
        tile.paste((218,215,201),mask=emission)
        tile.putalpha(emission)
        col.paste(tile,xy)
    col.save(out/'EagleGauges.png')
    normals.save(out/'EagleGauges_normal.png')
    orm.save(out/'EagleGauges_orm.png')

if __name__=='__main__':
    finish(Path('vehicles/F15D'))

def rebuild(scene,out):
    import bpy
    from mathutils import Vector as V
    from mathutils.geometry import tessellate_polygon
    material=bpy.data.materials.get('Eagle instrument enamel')
    if not material:
        material=bpy.data.materials.new('Eagle instrument enamel')
    material.use_nodes=True
    tree=material.node_tree
    for node in list(tree.nodes):
        if node.type not in ('BSDF_PRINCIPLED','OUTPUT_MATERIAL'):
            tree.nodes.remove(node)
    surface=next(node for node in tree.nodes if node.type=='BSDF_PRINCIPLED')
    for suffix in ('','_normal','_orm'):
        tex=tree.nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(out/('EagleGauges'+suffix+'.png')),check_existing=True)
        if suffix:
            tex.image.colorspace_settings.name='Non-Color'
        if suffix=='_normal':
            n=tree.nodes.new('ShaderNodeNormalMap')
            tree.links.new(tex.outputs[0],n.inputs['Color'])
            tree.links.new(n.outputs[0],surface.inputs['Normal'])
        elif suffix=='_orm':
            channels=tree.nodes.new('ShaderNodeSeparateColor')
            tree.links.new(tex.outputs[0],channels.inputs[0])
            tree.links.new(channels.outputs[1],surface.inputs['Roughness'])
            tree.links.new(channels.outputs[2],surface.inputs['Metallic'])
        else:
            tree.links.new(tex.outputs[0],surface.inputs['Base Color'])

    def install(o):
        mesh=bpy.data.meshes.new(o.name+' enamel')
        inv=o.matrix_world.inverted()
        old=o.data
        # Keep only the inner standby attitude reticle and graduations which
        # were authored on the same mesh as the retired outer casting.
        keep=[]
        if o.name=='adi-mount':
            remap={}
            oldpts=[o.matrix_world@v.co for v in old.vertices]
            for p in old.polygons:
                if old.materials[p.material_index]==material:
                    continue
                if all((oldpts[j]*1e5-c).yz.length<24.9 for j in p.vertices):
                    keep.append(p)
                    for j in p.vertices:
                        if j not in remap:
                            remap[j]=len(points)
                            points.append(oldpts[j])
                    faces.append(tuple(remap[j] for j in p.vertices))
                    uv.append([tuple(old.uv_layers.active.data[j].uv) for j in p.loop_indices])
            assert keep
        mesh.from_pydata([inv@p for p in points],[],faces)
        assert not mesh.validate(),o.name
        mesh.materials.append(material)
        if keep:
            mesh.materials.append(old.materials[keep[0].material_index])
        layer=mesh.uv_layers.new()
        for i,(p,coords) in enumerate(zip(mesh.polygons,uv,strict=True)):
            p.use_smooth=i in smooth
            if i>=len(faces)-len(keep):
                p.material_index=1
            for k,q in zip(p.loop_indices,coords,strict=True):
                layer.data[k].uv=q
        o.data=mesh
        if not old.users:
            bpy.data.meshes.remove(old)

    def tile(i,x,y):
        return ((i%4+.5-x/span(i))*.25,(3-i//4+.5+y/span(i))*.25)
    def point(x,y,depth):
        return (c+V((depth,x,y)))*.00001
    def face(ids,coords,soft=False):
        if soft:
            smooth.add(len(faces))
        faces.append(ids)
        uv.append(coords)
    def casting(i,r,w,h,depth):
        n=40 if w else 32
        roll=min(1.45,.52*(w-r)) if w else min(1.04,(h-r)*.66)
        local=[]
        def add(x,y,z):
            local.append((x,y,z))
        for rad,z in [(r,depth)]+[(r+roll*(1-cos(t)),roll*(1-sin(t))) for t in (0,pi/6,pi/3,pi/2)]:
            for k in range(n):
                a=k*tau/n
                add(rad*cos(a),rad*sin(a),z)
        base=len(points)
        def poly(ids,soft=False):
            coords=[]
            for j in ids:
                x,y,z=local[j]
                f=.95 if j<n else .985 if abs(z-depth)<.001 else 1
                coords.append(tile(i,x*f,y*f))
            face(tuple(base+j for j in ids),coords,soft)
        for k in range(n):
            for row in range(4):
                a=k+row*n
                b=(k+1)%n+row*n
                poly((a,b,b+n,a+n),row>0)
        if not w:
            for z in (0,depth):
                for k in range(n):
                    add(h*cos(k*tau/n),h*sin(k*tau/n),z)
            for k in range(n):
                a=k+4*n
                b=(k+1)%n+4*n
                poly((a,b,b+n,a+n))
                poly((a+n,b+n,b+2*n,a+2*n),True)
        else:
            cut=2.5
            outside=[]
            for j,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
                for p,q in ((0,cut),(.293*cut,.293*cut),(cut,0)):
                    if j%2:p,q=q,p
                    outside.append((sx*(w-p),sy*(h-q)))
            paths=[outside,[(x,y) for x,y,_ in local[4*n:]][::-1]]
            if i==7:
                # Keep the travelling drums and OFF flag visible through the plate.
                for left,right in [(40.15,56.65),(-55.1,-40.85)]:
                    paths.append([(left,25.75),(left,32.85),(right,32.85),(right,25.75)])
            ids=list(range(5*n,5*n+len(outside)))+list(range(5*n-1,4*n-1,-1))
            for path in paths[2:]:
                ids.extend(range(max(ids)+1,max(ids)+1+len(path)))
            for path in [outside]+paths[2:]:
                for x,y in path:add(x,y,0)
            for tri in tessellate_polygon([[V((x,y,0)) for x,y in path] for path in paths]):
                a,b,d=[ids[j] for j in tri]
                if (V(local[b])-V(local[a])).cross(V(local[d])-V(local[a])).z>0:
                    b,d=d,b
                poly((a,b,d))
            for path,start in [(outside,5*n)]+[(p,5*n+len(outside)+4*j) for j,p in enumerate(paths[2:])]:
                back=len(local)
                for x,y in path:add(x,y,depth)
                for j in range(len(path)):
                    k=(j+1)%len(path)
                    poly((start+j,start+k,back+k,back+j))
        assert min(p[2] for p in local)>=0
        points.extend(point(*p) for p in local)

    for rear in (False,True):
        for i,(front,back,position,r,w,h,depth,_) in enumerate(stations):
            if rear and not back:continue
            c=V(position)+V((-1463.5,8.8,137.5))*int(rear)
            if rear and i==6:c=V((5822.8,-365.3,922.1))
            if rear and i==5:c.x=5821.2
            points,faces,uv,smooth=[],[],[],set()
            casting(i,r,w,h,depth)
            if i==5:
                # The original G-counter reset is part of the casing mesh.
                # Rebuild it on the same node and retain the separate rear label.
                base=len(points)
                for rad,d in [(3.9,1.2),(3.9,-7.9),(3.35,-9)]:
                    points.extend(point(25+rad*cos(tau*j/16),-25+rad*sin(tau*j/16),d) for j in range(16))
                for k in range(2):
                    for j in range(16):
                        a=base+k*16+j
                        b=base+k*16+(j+1)%16
                        face((a,a+16,b+16,b),[tile(4,36*m/16-18,1+5*t) for m,t in
                            ((j,k),(j,k+1),(j+1,k+1),(j+1,k))],True)
                face(tuple(range(base+47,base+31,-1)),[tile(4,7*cos(tau*j/16),-10+7*sin(tau*j/16))
                     for j in range(15,-1,-1)])
            install(scene.objects[back if rear else front])
        points,faces,uv,smooth=[],[],[],set()
        for i,(y,z,r,h) in enumerate(engine):
            c=V((7280.95,y,z))+V((-1463.5,8.8,137.5))*int(rear)
            casting(12 if i<6 else 13 if i<10 else 14 if i<12 else 15,r,0,h,5.5)
        install(scene.objects['bezels.002' if rear else 'bezels.001'])
        for i,(front,back,r) in enumerate(knobs):
            if rear and not back:continue
            obj=scene.objects[back if rear else front]
            a=np.array([tuple(obj.matrix_world@v.co) for v in obj.data.vertices])*1e5
            c=V((a.max(0)+a.min(0))*.5)
            c.x=a[:,0].min()
            length=float(np.ptp(a[:,0]))
            points,faces,uv,smooth=[],[],[],set()
            n=24
            for radius,z in [(r*.70,length+1),(r*.70,length*.73),(r,length*.67),(r,.73),(r-.7,0)]:
                points.extend(point(radius*cos(tau*j/n),radius*sin(tau*j/n),z) for j in range(n))
            for k in range(4):
                for j in range(n):
                    a=k*n+j
                    b=k*n+(j+1)%n
                    face((a,a+n,b+n,b),[tile(i,36*m/n-18,1+3*t) for m,t in
                         ((j,k),(j,k+1),(j+1,k+1),(j+1,k))],True)
            face(tuple(range(n*5-1,n*4-1,-1)),[tile(i,8*cos(tau*j/n),-10+8*sin(tau*j/n))
                         for j in range(n-1,-1,-1)])
            install(obj)
    # The aft fuel gauge uses the small pressure-gauge casting.
    c=V((5821.85,-333.25,1033.04))
    points,faces,uv,smooth=[],[],[],set()
    casting(6,23.6,28.81,28.65,9)
    install(scene.objects['cabin-pressure-case.002'])
    for index in [2,3,4,6,7,8,11,12,13,14,15,16]:
        old=scene.objects.get('fixings.%03d'%index)
        if old:
            assert not old.children
            bpy.data.objects.remove(old,do_unlink=True)

def soften_masks(scene):
    """Keep the integrated display and fuel legends. Round their inner wall edges in place."""
    import bpy,bmesh
    for name,plane,width in [('I_panel',7278.45,1.25),('inner-bezek',7285.34,.69)]:
        obj=scene.objects[name]
        bm=bmesh.new()
        bm.from_mesh(obj.data)
        bm.transform(obj.matrix_world)
        selected=[]
        for edge in bm.edges:
            if not edge.is_manifold or edge.calc_face_angle(0)<.78:continue
            if any(abs(v.co.x*1e5-plane)>.11 for v in edge.verts):continue
            if name=='I_panel' and any(abs(np.hypot(v.co.y*1e5+209.75,v.co.z*1e5-1120.91)-62.4)>1 for v in edge.verts):continue
            selected.append(edge)
        assert len(selected)>=12,(name,len(selected))
        bmesh.ops.bevel(bm,geom=selected,offset=width*1e-5,segments=3,profile=.5,clamp_overlap=True)
        bm.transform(obj.matrix_world.inverted())
        bm.to_mesh(obj.data)
        bm.free()
        print('Rounded in place',name,len(selected))
