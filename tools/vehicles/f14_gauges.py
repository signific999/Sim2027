"""Both Tomcat instrument panels. Run in system Python for textures, Blender for the mesh cook."""
from pathlib import Path
from math import cos,sin,tau,pi
import numpy as np

# Source-frame datum in mm, aperture offset in the tilted panel, bore radius,
# shell half-width and height, corner cut, mounting depth and adjustment shaft.
gauges=[
 ('Mach','Parenta_mount.001_', (8227.1,185.9,948.3),(.23,1.45),39,44.7,44.75,2.7,6.8,[(30,-33.8,6.1)]),
 ('Altimeter','Parentcase_case.',(8203.2,190,853.6),(.85,.2),42,47.6,49,3,7.1,[(36.55,-34.2,7.1),(-36.4,-39.35,5.6)]),
 ('Radar altitude','Parentra_mount.001_', (8203.5,287,854.5),(.12,1.15),41.4,46.5,46.55,12,10,[(37.7,-37.85,6.5)]),
 ('Vertical speed','Parentv_mount_v_', (8221.5,274.9,941.5),(0,1.15),32.9,37.8,37.5,2.5,7,[])]
# The other banks have different station datums, tilt and knee-panel cant.
# The final four pressure gauges share a tile but retain independent transforms.
gauges.extend([
 ('Acceleration','ParentA1_case_A1_case.',(8234.53,-233.69,962.92),(0,-.2),27.25,32.45,32.45,3,5.4,[(25.7,-23,5)]),
 ('Standby attitude','Parentsa_mount_sa_', (8246.4,-159.14,935.17),(0,.78),33.8,37.45,37.55,3,21,[(-29.43,-29.24,6.5)]),
 ('Pilot compass','ParentA1_case.001_', (8202.92,-169.90,853.39),(0,0),39.65,46.45,46.5,12,11,[]),
 ('Oxygen','Parentlg_mount_', (8234.86,-284.68,737.34),(0,0),26.75,30.7,30.1,9,4.5,[]),
 ('Clock','Parentc_mount.003_', (8227.54,-283.9,653.42),(-.55,-.26),34.75,40.2,39.9,3,10.5,[(29,-28,7.2),(-26,29,5.6)]),
 ('RIO Mach','Parenta_mount_4.001_', (6503.96,376.23,960.79),(.05,.25),39,44.7,44.75,2.7,6.8,[(30,-33.8,6.1)]),
 ('RIO altimeter','ParentA1a_case_', (6505.13,277.32,962.69),(-.06,.02),42,47.6,49,3,7.1,[(36.55,-34.2,7.1),(-36.4,-39.35,5.6)]),
 ('RIO attitude','Parentsa_mount_1_', (6545.81,326.24,1046.43),(0,.53),33.8,37.45,37.55,3,21,[(-29.43,-29.24,6.5)]),
 ('RIO pressure','ParentA1p_cabin-pressure-mount_', (6521.50,-254.86,1043.77),(0,0),24.35,30.3,30.2,3,9.5,[]),
 ('RIO fuel','Parentfgr_mount_', (6520.64,-329.48,1051.46),(.18,.29),24.8,30.1,29.8,6,10,[]),
 ('RIO compass','ParentA1_case.002_', (6500.35,-278.68,965.68),(0,0),39.65,46.45,46.5,12,11,[]),
])
pressure=[('ParentopgR_mount_opgR_mount.mesh.001',(8230.39,309.28,693)),
          ('ParentopgR_mount_opgR_mount.mesh.002',(8223.65,345.34,692.95)),
          ('ParentngL_mount_', (8226.29,344.27,726.49)),
          ('ParentngR_mount_', (8233.24,307.59,726.49))]
for i,(name,center) in enumerate(pressure):
    gauges.append(('Knee gauge '+str(i+1),name,center,(0,0),13.8,16.45,16.4,2.5,3.28,[]))

def frame(i):
    normal=(-.966,0,.259)
    if i in (7,8):normal=(-.981,.173,.087)
    if 9<=i<=14:normal=(-.9775,0,.211)
    if i>=15:normal=(-.980,-.173,.096)
    if i<=6:normal=(-cos(pi/12),0,sin(pi/12))
    normal=np.array(normal)/np.linalg.norm(normal)
    across=np.cross(normal,[0,0,1])
    across/=np.linalg.norm(across)
    up=np.cross(across,normal)
    _,_,base,(dy,dz),*_=gauges[i]
    offset=[0,0,0,0,2.72,31,3.91,2.15,6.77,2.27,3.6,30.85,4.75,5.03,3.91]
    center=np.array(base)+across*dy+up*dz+normal*(offset[i] if i<15 else 1.64)
    return center,across,up,normal

def curve(i):
    return (24,.65) if i>=15 else (32,1.15) if i in (4,7,12,13) else (40,1.45)

def scale(i):
    return 44. if i>=15 else 106.

def layer(i):
    return min(15,i)
def finish():
    from PIL import Image,ImageDraw,ImageFont
    out=Path('vehicles/F14B')
    atlas=np.zeros((2048,2048,3),dtype=np.uint8)
    normals=atlas.copy()
    orm=atlas.copy()
    rng=np.random.default_rng(1414)
    row,col=np.indices((512,512))
    def noise(n):
        return np.asarray(Image.fromarray(rng.normal(size=(n,n)).astype('f')).resize((512,512),Image.Resampling.BICUBIC))
    for i,(_,_,_,_,r,w,h,corner,depth,knobs) in enumerate(gauges[:16]):
        span=scale(i)
        roll=curve(i)[1]
        x=(255.5-col)*span/512
        y=(255.5-row)*span/512
        radial=np.hypot(x,y)
        grain=noise(512)
        blotch=noise(15)
        fleck=noise(140)
        # Phosphate fasteners and fine, uneven wear confined to touched edges.
        paint=np.array([(34,36,37),(37,39,40),(31,34,35),(33,36,37)])[i%4]
        value=1+.052*blotch+.043*fleck+.051*grain
        edge=np.minimum(w-abs(x),h-abs(y))
        wear=np.clip(.51+.29*blotch+.26*fleck+.18*grain,0,1)
        rub=wear*(np.exp(-abs(edge-.28)*3.3)+.56*np.exp(-abs(radial-r-.85)*2.4))
        rgb=paint*value[:,:,None]+rub[:,:,None]*[63,60,54]
        relief=grain*.037+fleck*.032
        ao=1-.26*np.exp(-abs(edge)*.95)
        rough=.82+grain*.025+blotch*.024-rub*.25
        metal=.05+rub*.63
        for u,v,a in knobs:
            dist=np.hypot(x-u,y-v)
            ao*=1-.74*np.exp(-np.maximum(0,dist-a)/2.7)
            rough-=.16*np.exp(-abs(dist-a-1)/4)
        for s in (-1,1):
            for t in (-1,1):
                pad=8.8 if i==2 else 5.4 if w<36 else 6.4
                if i==15 or np.hypot(w-pad,h-pad)<r+roll+3.2:continue
                u,v=s*(w-pad),t*(h-pad)
                if any(np.hypot(u-k,v-l)<a+4 for k,l,a in knobs):
                    continue
                dx,dy=x-u,y-v
                d=np.hypot(dx,dy)
                angle=rng.uniform(-1.2,1.2)
                slot=(abs(dx*cos(angle)-dy*sin(angle))<.35)&(d<2.19)
                ao*=1-.61*np.exp(-abs(d-3.18)*1.8)
                rgb[d<3.24]=[24,25,24]
                m=d<2.73
                rgb[m]=np.array([74,74,69])*value[m,None]
                rgb[slot]=[19,20,19]
                metal[m]=.73
                rough[m]=.52
                relief+=np.clip((2.85-d)*1.7,0,1)*1.1-slot*.88
        # The bore is matte and darkens gradually into the instrument.
        cavity=np.clip((r+roll-radial)/1.75,0,1)
        ao*=1-.57*cavity
        rgb*=1-.42*cavity[:,:,None]
        rough+=.09*cavity
        # Use the unused centre of each dial tile for the shaft and cap UVs.
        if i in (0,1,2,5,8,9,10,11):
            barrel=(abs(x)<24)&(y>0)&(y<21)
            flutes=np.cos((x+21)*tau*22/42)
            rgb[barrel]=np.array([45,47,46])*(value[barrel]+flutes[barrel]*.16)[:,None]
            relief[barrel]=flutes[barrel]*.68
            rough[barrel]=.57
            ao[barrel]=np.clip((y[barrel]-2)*.09+.51,.5,1)
            cap=(x*x+(y+12)**2)<10**2
            contact=np.hypot(x,y+12)
            rgb[cap]=np.array([29,31,30])*(value[cap]+.32*np.exp(-abs(contact[cap]-7)*2))[:,None]
            ao[cap]=1
            rough[cap]=.56
        gy,gx=np.gradient(relief)
        n=np.stack([-gx,gy,np.ones_like(gx)],axis=-1)
        n/=np.linalg.norm(n,axis=-1,keepdims=True)
        region=np.s_[i//4*512:i//4*512+512,i%4*512:i%4*512+512]
        normals[region]=np.rint((n+1)*127.5).astype('uint8')
        orm[region]=np.rint(255*np.clip(np.stack([ao,rough,metal],axis=-1),0,1)).astype('uint8')
        atlas[region]=np.clip(rgb,0,255).astype('uint8')
    color=Image.fromarray(atlas)
    # Preserve panel illumination on the lettering only. No alpha cutout.
    emission=Image.new('L',color.size)
    draw=ImageDraw.Draw(emission)
    def lettering(i,x,y,size,txt):
        span=scale(i)
        font=ImageFont.truetype('C:/Windows/Fonts/bahnschrift.ttf',size)
        draw.multiline_text((i%4*512+256-x*512/span,i//4*512+256-y*512/span),
                            txt,font=font,fill=224,anchor='mm',align='center',spacing=0)
    for i in (0,9):
        lettering(i,0,-12,18,'MACH\nPUSH\nLIMIT')
    for i in (1,10):
        lettering(i,-22,-45,18,'RESET')
        lettering(i,-44.6,-28,16,'S\nT\nB\nY')
    color.paste((223,218,204),mask=emission)
    color.putalpha(emission)
    color.save(out/'PilotCluster.png')
    Image.fromarray(normals).save(out/'PilotCluster_normal.png')
    Image.fromarray(orm).save(out/'PilotCluster_orm.png')

if __name__=='__main__':
    finish()

def replace(objects,out,*,rebuild=False):
    import bpy
    from mathutils import Vector as V
    prior=bpy.data.materials.get('Pilot cluster enamel')
    if prior and not rebuild and prior.get('both_stations'):
        result=[]
        for i,(label,prefix,_,_,r,*_) in enumerate(gauges):
            obj=next(o for o in objects if o.name.startswith(prefix))
            assert obj.active_material==prior,label
            center,port,up,front=map(V,frame(i))
            result.append((label,center*.001,r*.001,port,up,front,curve(i)[0]))
        return result
    material=prior or bpy.data.materials.new('Pilot cluster enamel')
    material['both_stations']=True
    material.use_nodes=True
    tree=material.node_tree
    for node in list(tree.nodes):
        if node.type not in ('BSDF_PRINCIPLED','OUTPUT_MATERIAL'):
            tree.nodes.remove(node)
    surface=next(node for node in tree.nodes if node.type=='BSDF_PRINCIPLED')
    for suffix in ('','_normal','_orm'):
        tex=tree.nodes.new('ShaderNodeTexImage')
        tex.image=bpy.data.images.load(str(out/('PilotCluster'+suffix+'.png')),check_existing=True)
        if suffix:
            tex.image.colorspace_settings.name='Non-Color'
        if suffix=='_normal':
            n=tree.nodes.new('ShaderNodeNormalMap')
            tree.links.new(tex.outputs[0],n.inputs[1])
            tree.links.new(n.outputs[0],surface.inputs['Normal'])
        elif suffix=='_orm':
            channels=tree.nodes.new('ShaderNodeSeparateColor')
            tree.links.new(tex.outputs[0],channels.inputs[0])
            tree.links.new(channels.outputs[1],surface.inputs['Roughness'])
            tree.links.new(channels.outputs[2],surface.inputs['Metallic'])
        else:
            tex.image.alpha_mode='NONE'
            tree.links.new(tex.outputs[0],surface.inputs['Base Color'])
    apertures=[]
    for i,(label,prefix,_,_,r,w,h,cut,depth,knobs) in enumerate(gauges):
        housing=next(o for o in objects if o.name.startswith(prefix))
        center,port,up,front=map(V,frame(i))
        tile=layer(i)
        span=scale(i)
        segments,roll=curve(i)
        def point(x,y,d):
            return (center+port*x+up*y+front*d)*.001
        def install(obj,verts,faces,coords,smooth):
            transform=obj.matrix_world.inverted()
            mesh=bpy.data.meshes.new(label+' '+obj.name.split('_')[0])
            mesh.from_pydata([transform@point(*p) for p in verts],[],faces)
            assert not mesh.validate(),obj.name
            mesh.materials.append(material)
            layer=mesh.uv_layers.new()
            for j,poly in enumerate(mesh.polygons):
                poly.use_smooth=j in smooth
                for k,(x,y) in zip(poly.loop_indices,coords[j],strict=True):
                    layer.data[k].uv=((tile%4+.5-x/span)/4,(3-tile//4+.5+y/span)/4)
            # Replace data only. All pivot transforms, parenting and animation names survive.
            old=obj.data
            obj.data=mesh
            if not old.users:
                bpy.data.meshes.remove(old)
        n=segments
        profile=[(r,-depth)]+[(r+roll*(1-cos(a)),roll*(sin(a)-1)) for a in (0,pi/6,pi/3,pi/2)]
        verts=[(radius*cos(tau*j/n),radius*sin(tau*j/n),d) for radius,d in profile for j in range(n)]
        faces=[]
        for row in range(len(profile)-1):
            for j in range(n):
                a=row*n+j
                b=row*n+(j+1)%n
                faces.append((a,b,b+n,a+n))
        smooth=set(range(n,len(faces)))
        # Fan each sector to two outer corners without tessellating the straight walls.
        # The radar housing has three broadly clipped corners and a square knob corner.
        outer=len(verts)
        outline=[]
        for k,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            c=3 if tile==2 and k==3 else cut
            for dx,dy2 in ((0,c),(.293*c,.293*c),(c,0)):
                if k%2:dx,dy2=dy2,dx
                outline.append((sx*(w-dx),sy*(h-dy2)))
        for d in (0,-depth):
            verts.extend((x,y,d) for x,y in outline)
        ring=outer-n
        for k in range(4):
            mid=k*n//4+n//8
            corner=outer+3*k
            faces.extend([(ring+mid,corner+1,corner),(ring+mid,corner+2,corner+1)])
            end=outer+(3*k+3)%12
            for j in range(mid,mid+n//4):
                faces.append((ring+j%n,ring+(j+1)%n,corner+2 if j<mid+n//8 else end))
            faces.append((ring+((mid+n//8)%n),end,corner+2))
        for k in range(12):
            a=outer+k
            b=outer+(k+1)%12
            faces.append((a,b,b+12,a+12))
        # Project the throat walls into the dark part of the tile instead of collapsing the UVs.
        coords=[]
        for face in faces:
            coords.append([(verts[j][0]*(.94 if j<n else 1),verts[j][1]*(.94 if j<n else 1)) for j in face])
        assert max(p[2] for p in verts)<=0
        if i>=15:
            # Each original pressure dial combines the marked face and extruded rim.
            # Keep only the original fan of 16 printed triangles behind the opening.
            import bmesh
            dial=housing.parent
            if len(dial.data.vertices)==65:
                bm=bmesh.new()
                bm.from_mesh(dial.data)
                discard=[v for v in bm.verts if abs((dial.matrix_world@v.co*1000-center).dot(front)+2.12)>.1]
                bmesh.ops.delete(bm,geom=discard,context='VERTS')
                assert len(bm.faces)==16
                bm.to_mesh(dial.data)
                bm.free()
            assert len(dial.data.polygons)==16
        install(housing,verts,faces,coords,smooth)
        apertures.append((label,center*.001,r*.001,port,up,front,segments))
        fittings=list(housing.children)
        if i in (9,10):
            fittings=[next(o for o in objects if o.name.startswith('ParentA1_knob.001_' if i==9 else 'Parentfa_barometric-pressure-knob'))]
        if i in (5,11):
            # The caging control was part of the old casting. Rebuild it on its own pivot-free node.
            knob_name=label+' cage control'
            knob=bpy.data.objects.get(knob_name)
            if not knob:
                knob=bpy.data.objects.new(knob_name,bpy.data.meshes.new(knob_name))
                housing.users_collection[0].objects.link(knob)
                objects.append(knob)
            fittings=[knob]
        for obj in fittings:
            if i not in (5,9,10,11) and not obj.name.startswith(('Parentknob_knob.','Parentbarometric-pressure-knob','Parentlimit-altitude-knob','ParentA1_knob_A1_')):
                continue
            u,v,radius=knobs[0]
            length=11.5 if i in (5,11) else max((obj.matrix_world@vtx.co*1000-center).dot(front) for vtx in obj.data.vertices)
            count=24
            verts=[]
            faces=[]
            coords=[]
            smooth=set()
            for rad,d in ((radius*.71,-.4),(radius*.71,3.6),(radius,4.1),(radius,length-.82),(radius-.8,length)):
                verts.extend((u+rad*cos(tau*j/count),v+rad*sin(tau*j/count),d) for j in range(count))
            for k in range(4):
                for j in range(count):
                    a=k*count+j
                    b=k*count+(j+1)%count
                    smooth.add(len(faces))
                    faces.append((a,a+count,b+count,b))
                    coords.append([(-21+42*m/count,2+verts[t][2]) for m,t in zip((j,j,j+1,j+1),faces[-1])])
            faces.append(tuple(range(count*5-1,count*4-1,-1)))
            coords.append([(8*cos(tau*j/count),-12+8*sin(tau*j/count)) for j in faces[-1]])
            install(obj,verts,faces,coords,smooth)
    # Retire free-standing compass trim and the RIO pressure plate's baked screw duplicates.
    for obj in list(objects):
        if obj.name.startswith(('Parentbevel.001_','ParentA1_bevel.001_','ParentA1p_fixings_')):
            assert not obj.children
            objects.remove(obj)
            bpy.data.objects.remove(obj,do_unlink=True)
    return apertures
