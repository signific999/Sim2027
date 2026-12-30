"""Build from p-38-1.blend in background Blender. All dimensions below are millimetres.
Coordinates are forward, port, up. Bind poses are preserved in object space.
"""
import bpy, bmesh, json, math, os, sys
from math import sin,cos,radians,pi
from mathutils import Vector as V, Matrix
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fit import EYE_Z
import undercarriage
D=bpy.data
if not bpy.app.background:raise RuntimeError('Build with blender --background')
home=Path(D.filepath).parent
assert Path(D.filepath).name=='p-38-1.blend'
tex=home/'textures'
areas=json.loads((tex/'FlightDeck.json').read_text())
obj=D.objects
root=obj['p38fuselage']
scene=bpy.context.scene
bpy.context.view_layer.objects.active=root
bpy.ops.object.select_all(action='DESELECT')
detail=[]
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
def material(name,filename=None):
    m=D.materials.new(name)
    if not m.node_tree:m.use_nodes=True
    bs=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    nodes=m.node_tree.nodes
    link=m.node_tree.links.new
    def texture(stem,y,data=False):
        t=nodes.new('ShaderNodeTexImage')
        t.image=D.images.load(str(tex/(stem+'.png')),check_existing=True)
        t.image.filepath='//textures/'+stem+'.png'
        t.location=(-950,y)
        if data:t.image.colorspace_settings.name='Non-Color'
        return t
    if filename:
        base=texture(filename,420)
        link(base.outputs[0],bs.inputs['Base Color'])
        if filename=='Lightning':
            bump=texture(filename+'_normal',-220,True)
            normal=nodes.new('ShaderNodeNormalMap')
            normal.location=(-430,-210)
            link(bump.outputs[0],normal.inputs['Color'])
            link(normal.outputs[0],bs.inputs['Normal'])
            orm=texture(filename+'_orm',80,True)
            sep=nodes.new('ShaderNodeSeparateColor')
            sep.location=(-440,110)
            link(orm.outputs[0],sep.inputs[0])
            link(sep.outputs[1],bs.inputs['Roughness'])
            link(sep.outputs[2],bs.inputs['Metallic'])
        else:
            base.image.alpha_mode='CHANNEL_PACKED'
            link(base.outputs[0],bs.inputs['Emission Color'])
            link(base.outputs[1],bs.inputs['Emission Strength'])
    else:
        bs.inputs['Base Color'].default_value=(.22,.29,.33,1)
        bs.inputs['Alpha'].default_value=.065
        bs.inputs['Roughness'].default_value=.16
    return m
paint=material('P38.Enamel','Lightning')
printmat=material('P38.Luminous','FlightDeck')
secondary=material('P38.Secondary','Secondary')
second_keys={'QTY','HEADING','GYRO','TIME','TURN','HORIZON'}
crystal=material('Glass_Gauge_P38')
def coords(key,u,v):
    x,y,w,h=areas[key]
    return ((x+u*w)/2048,1-(y+(1-v)*h)/(1024 if key in second_keys else 2048))
def project(pts,n,k):
    a,b=((1,2),(0,2),(0,1))[max(range(3),key=lambda i:abs(n[i]))]
    def axis(i):
        lo=min(v[i] for v in pts)
        hi=max(v[i] for v in pts)
        scale=max(315,hi-lo+10)
        return [.5+(v[i]-(lo+hi)/2)*.96/scale for v in pts]
    return [((k%4+u)/4,1-(k//4+v)/4) for u,v in zip(axis(a),axis(b))]
def refinish(o,k):
    m=o.data
    m.materials.clear()
    m.materials.append(paint)
    layer=m.uv_layers.active or m.uv_layers.new()
    for p in m.polygons:
        pts=[o.matrix_world@m.vertices[j].co*1000 for j in p.vertices]
        n=(o.matrix_world.to_3x3().inverted().transposed()@p.normal).normalized()
        for j,uv in zip(p.loop_indices,project(pts,n,k)):
            layer.data[j].uv=uv
def hide(*keys):
    for k in keys:
        obj[k].hide_set(True)
        obj[k].hide_render=True
def basis(n):
    a=Z if abs(n.z)<.95 else X
    u=a.cross(n).normalized()
    return u,n.cross(u)
class Part:
    def __init__(self):
        self.v=[];self.faces=[];self.tags=[]
    def face(self,pts,tag,uv=None,smooth=False):
        self.faces.append(tuple(range(len(self.v),len(self.v)+len(pts))))
        self.v.extend(pts)
        self.tags.append((tag,uv,smooth))
    def make(self,name,parent=root,near=True):
        o=obj.get(name)
        m=D.meshes.new(name+'.geometry')
        if o is None:
            o=D.objects.new(name,m)
            scene.collection.objects.link(o)
            if near:detail.append(o)
            elif parent:
                o.parent=parent
                o.matrix_parent_inverse=parent.matrix_world.inverted()
        else:
            o.data=m
        inv=o.matrix_world.inverted()
        m.from_pydata([inv@(V(p)*.001) for p in self.v],[],self.faces)
        m.update()
        layer=m.uv_layers.new()
        for mat in [paint,printmat,crystal,secondary]:m.materials.append(mat)
        for p,(tag,uv,smooth) in zip(m.polygons,self.tags):
            if type(tag)==str:
                p.material_index=3 if tag in second_keys else 1
                uv=[coords(tag,u,v) for u,v in (uv or [(.5,.5)]*len(p.vertices))]
            elif tag==-1:
                p.material_index=2
                uv=[(0,0)]*len(p.vertices)
            else:
                pts=[V(self.v[j]) for j in p.vertices]
                uv=project(pts,(pts[1]-pts[0]).cross(pts[2]-pts[0]),tag)
            p.use_smooth=smooth
            for j,t in zip(p.loop_indices,uv):layer.data[j].uv=t
        # Weld only matching positions, keeping loop UVs on either side of each seam.
        bm=bmesh.new()
        bm.from_mesh(m)
        bmesh.ops.remove_doubles(bm,verts=bm.verts[:],dist=.0000002)
        bm.to_mesh(m);bm.free()
        m.update()
        return o
    def bridge(self,a,b,k,smooth=False):
        for i in range(len(a)):self.face([a[i-1],a[i],b[i],b[i-1]],k,smooth=smooth)
    def box(self,c,size,k=0,b=0,rot=None):
        c=V(c)
        x,y,z=V(size)*.5
        b=min(x*.8,y*.8,z*.8,b)
        def pts(h,t):
            a=x-t;d=y-t;r=b-t*.6
            return [c+(rot@V((i,j,h)) if rot else V((i,j,h))) for i,j in
                ([(-a+r,-d),(a-r,-d),(a,-d+r),(a,d-r),(a-r,d),(-a+r,d),(-a,d-r),(-a,-d+r)] if b else [(-a,-d),(a,-d),(a,d),(-a,d)])]
        rings=[pts(-z,b),pts(-z+b,0),pts(z-b,0),pts(z,b)] if b else [pts(-z,0),pts(z,0)]
        self.face(rings[0][::-1],k)
        for a,d in zip(rings,rings[1:]):self.bridge(a,d,k)
        self.face(rings[-1],k)
    def rod(self,a,b,r,k=2,n=12,r2=None):
        a,b=V(a),V(b)
        u,v=basis((b-a).normalized())
        ds=[u*cos(i*2*pi/n)+v*sin(i*2*pi/n) for i in range(n)]
        aa=[a+t*r for t in ds];bb=[b+t*(r2 or r) for t in ds]
        self.face(aa[::-1],k);self.bridge(aa,bb,k,True);self.face(bb,k)
    def ring(self,c,normal,profile,k,n=48):
        u,v=basis(normal)
        prev=None
        for h,r in profile:
            row=[V(c)+normal*h+(u*cos(i*2*pi/n)+v*sin(i*2*pi/n))*r for i in range(n)]
            if prev:self.bridge(prev,row,k,True)
            prev=row
    def bolt(self,c,n,r=3.1,k=2,slot=True):
        c=V(c);u,v=basis(n)
        self.rod(c,c+n*1.4,r,k,10,r*.84)
        if slot:
            t=(c.x+c.y*3+c.z)*.38
            a=u*cos(t)+v*sin(t);d=n.cross(a)*.42
            mid=c+n*1.51
            self.face([mid+a*r*.72+d,mid-a*r*.72+d,mid-a*r*.72-d,mid+a*r*.72-d],14)
    def decal(self,c,u,v,w,h,key):
        c=V(c);a=u*w*.5;b=v*h*.5
        self.face([c-a-b,c+a-b,c+a+b,c-a+b],key,[(0,0),(1,0),(1,1),(0,1)])
    def dial(self,c,r,key):
        uv=[(.5+.5*cos(j*pi/32),.5+.5*sin(j*pi/32)) for j in range(64)]
        self.face([V(c)-Y*(2*u-1)*r+Z*(2*v-1)*r for u,v in uv],key,uv)
    def wire(self,pts,r,k=3):
        for a,b in zip(pts,pts[1:]):self.rod(a,b,r,k,8)
    def switch(self,c,n):
        c=V(c)
        self.rod(c,c+n*2,6,11,6)
        self.rod(c+n*2,c+n*5,4,2,10,3)
        tip=c+n*19+(X if n==Z else Z)*6
        self.rod(c+n*4,tip,1.9,2,8,2.8)
        self.rod(tip,tip+n*2,2.8,6,8)
def rotation(a,axis='Y'):return Matrix.Rotation(radians(a),3,axis)
def point(o):return o.matrix_world.translation*1000
undercarriage.build(obj,Part)
def translate(name,delta):
    o=obj[name]
    mat=o.matrix_world.copy()
    mat.translation+=V(delta)*.001
    o.matrix_world=mat
    bpy.context.view_layer.update()

# Move the seat pan and retain the shoulder and head armor behind the pilot.
def lower_pan(p):
    p.z-=88*min(1,max(0,(735-p.z)/490))
    return p
for name in ('seatseat1','seatseat2'):
    o=obj[name]
    for v in o.data.vertices:
        v.co=o.matrix_world.inverted()@(lower_pan(o.matrix_world@v.co*1000)*.001)
for s in (-1,1):
    translate(('Left' if s>0 else 'Right')+'RudderCarage',(0,32 if s>0 else -16,-64))
# Keep the combiner under the sloping windshield at the new eye height.
translate('revibase',(-59,0,30))
for name,k in [('interiorinterieur',10),('interiorinterieur2',0),('panelpanel',1),('yokebase',1),
               ('interiorintcanope',0),('interiorintfenD',10),('interiorintfenG',10),
               ('interiorinttour',1),('interiorinttourcanope',1),('interiorinttourfenD',1),('interiorinttourfenG',1),
               ('seatseat1',9),('seatseat2',10),('revibase',1),('reviroue1',11),('reviroue2',11),('revisupport',1)]:
    refinish(obj[name],k)
# Use a single layer of canopy glass. The optical surface alone receives the K14 projection.
hide('interiorintvitrefenD','revilentille')
obj['p38vitrefenD'].hide_set(False)
obj['HUDGlass'].hide_set(False)
obj['HUDGlass'].hide_render=False
# Raise the top of the combiner slightly to allow tracking above the nominal eye.
for v in obj['HUDGlass'].data.vertices:
    o=obj['HUDGlass']
    p=o.matrix_world@v.co
    p.y*=1.64
    p.z+=.010
    v.co=o.matrix_world.inverted()@p
# Keep the metal uprights outside the binocular sight picture.
sight=Part()
sight.box((1096,0,731),(110,151,11),1,3)
for sign in [-1,1]:
    sight.box((1093,sign*73,740),(109,7,14),1,2)
    sight.rod((1140,sign*72,743),(1042,sign*72,845),3.7,1)
    sight.bolt((1039,sign*72,845),-X,4)
    sight.rod((1075,sign*44,678),(1075,sign*61,678),14,11,20)
    sight.rod((1075,sign*61,678),(1075,sign*76,678),17,7,24)
    for j in range(14):
        a=j*pi/7
        c=V((1075+17*sin(a),sign*62,678+17*cos(a)))
        sight.rod(c,c+sign*Y*13,1.3,11,6)
    sight.bolt((1075,sign*76,678),Y*sign,7)
    for z in [650,698]:sight.bolt((1041,sign*32,z),-X,3.4)
sight.ring((1096,0,736),Z,[(0,37),(3,36),(4,33),(2,30)],11)
sight.rod((1096,0,736),(1096,0,738),31,7,36)
sight.v=[V(v)+V((-59,0,30)) for v in sight.v]
sight.box((1091,0,683),(102,93,25),1,4)
sight.make('revisupport')
# One transform per blade, with the pivot on its own radial pitch axis.
for side,sgn in [('G',1),('D',-1)]:
    o=obj['p38helice'+side]
    assert len(o.data.vertices)==162
    for j in range(3):
        blade=o.copy();blade.data=o.data.copy();blade.name=o.name+str(j)
        scene.collection.objects.link(blade)
        m=blade.data
        bm=bmesh.new();bm.from_mesh(m)
        bmesh.ops.delete(bm,geom=[v for v in bm.verts if v.index//54!=j],context='VERTS')
        bm.to_mesh(m);bm.free()
        assert len(m.polygons)==51
        shaft=V((2.40,sgn*2.404,.129))
        radial=sum((o.matrix_world@v.co-shaft for v in m.vertices),V()).normalized()
        pivot=shaft+radial*.32
        m.transform(Matrix.Translation(-(o.matrix_world.inverted()@pivot)))
        blade.matrix_world=Matrix.Translation(pivot-o.matrix_world.translation)@o.matrix_world
    hide(o.name)
# The gate plates are concentric with their respective lever shafts.
quad=Part()
quad.box((812,282,176),(407,135,309),10,10)
quad.box((809,281,45),(424,141,32),1,5)
quad.box((807,213,179),(370,5,213),0,2)
for x in [640,797,970]:
    for z in [89,266]:quad.bolt((x,210,z),-Y,4)
quad.box((805,208,183),(198,7,92),1,3)
for j,k in enumerate(['LIGHTS','FUEL PUMPS','FEATHER']):
    x=741+j*65
    quad.decal((x,204,211),X,Z,58,13,k)
    for d in (-12,12):quad.switch((x+d,204,177),-Y)
for x in [635,765,991]:
    quad.box((x,275,22),(21,154,32),11,3)
# Recess the lower enclosure and switches outboard of the pilot's left shin.
quad.v=[V((x,350+(y-350)*.58,z)) for x,y,z in quad.v]
quad.rod((668,249,239),(668,281,239),12,11,16)
def gate(cx,cz,r,edges,lo,hi):
    for j,(y1,y2) in enumerate(zip(edges,edges[1:])):
        gap=j%2
        radius=r-14 if gap else r
        def arc(y,rad):
            return [V((cx+sin(radians(t))*rad,y,cz+cos(radians(t))*rad)) for t in [lo+(hi-lo)*i/24 for i in range(25)]]
        a,b=arc(y1,radius),arc(y2,radius)
        for i in range(24):
            quad.face([a[i],a[i+1],b[i+1],b[i]],14 if gap else 1)
        if not gap:
            for y,points,sign in [(y1,a,1),(y2,b,-1)]:
                inner=arc(y,r-19)
                for i in range(24):
                    q=[inner[i],inner[i+1],points[i+1],points[i]]
                    quad.face(q if sign==1 else q[::-1],11)
                if y in (edges[0],edges[-1]):
                    q=[V((cx,y,cz-18))]+inner
                    quad.face(q[::-1] if sign==1 else q,10)
    for y in [edges[0]+4,edges[-1]-4]:
        for t in (lo+8,hi-8):
            n=V((sin(radians(t)),0,cos(radians(t))))
            quad.bolt(V((cx,y,cz))+n*r,n,2.5)
gate(695,339,65,[208,229,237,273,281,303,311,326,334,349],-77,60)
gate(939,339,59,[218,252,260,268,276,304,312,326,334,349],-77,65)
for x,k,r,y in [(695,'power',65,220),(695,'speed',65,292),(939,'mix',59,292)]:
    for j in range(20):
        q=[]
        for t,d in [(j,-5),(j+1,-5),(j+1,5),(j,5)]:
            a=radians(-63+t*5.5)
            q.append((x+(r+.45)*sin(a),y+d,339+(r+.45)*cos(a)))
        quad.face(q,k,[(j/20,0),((j+1)/20,0),((j+1)/20,1),(j/20,1)])
for x,k in [(665,'THROTTLE'),(752,'PROPELLER'),(942,'MIXTURE')]:
    quad.box((x,214,303),(81,6,18),11,1.5)
    quad.decal((x,210.8,303),X,Z,78,16,k)
for x,k in [(665,'THROTTLE'),(753,'PROPELLER'),(942,'MIXTURE')]:
    quad.box((x,344,375),(74,10,50),10,2)
    quad.decal((x,344,400.3),X,Y,71,9,k)
for x in (695,939):
    quad.rod((x,201,339),(x,350,339),10,11,20)
    quad.bolt((x,201,339),-Y,7)
quad.make('throttlebase')
for k,ys,angle,length,color in [('throttle',[277,233],-62,128,7),('mixture',[330,307],-62,106,5),
                              ('propeller',[330,308,272,256],-50,101,4)]:
    for i,y in enumerate(ys):
        name='throttle'+k+'manette'+(str(i+1) if k=='propeller' else 'LR'[i])
        p=Part()
        origin=point(obj[name]);origin.y=y
        rot=rotation(angle)
        direction=rot@Z
        if i>=2:length=84;color=6
        end=origin+direction*length
        p.box(origin+direction*length*.5,(12,4.6,length),11,1.1,rot)
        p.rod(end-direction*22,end,5,2,12)
        if k=='throttle':
            p.ring(end,Y,[(-18,.2),(-18,10),(-15,15),(-10,17),(10,17),(15,15),(18,10),(18,.2)],7,24)
            for j in [-11,-7,-3,1,5,9]:
                p.ring(end,Y,[(j,16.8),(j+.7,17.6),(j+1.5,16.8)],1,20)
            p.bolt(end-Y*18,-Y,6)
        elif k=='mixture':
            p.box(end,(26,17,23),color,6,rot)
            p.rod(end-Y*9,end+Y*9,4,2,10)
        else:
            p.ring(end,direction,[(-12,4),(-9,7),(-4,8),(7,8),(11,6),(12,.2)],color,16)
        p.make(name)
# Central instruments. Each pointer keeps its original .veh node and axis.
panel=Part()
glass=Part()
def bezel(x,y,z,r):
    c=V((x,y,z))
    panel.ring(c,-X,[(-7,r+3),(1,r+3),(3,r+2),(4,r),(4,r-2.2),(2,r-3),(-3,r-3)],1,56)
    panel.ring(c,-X,[(3.75,r-.5),(4.16,r-.9),(4.16,r-1.3)],11,56)
def instrument(key,face,diam,ptrs):
    o=obj[face]
    x,y,z=point(obj[ptrs[0]])
    if key=='PITCH':z=576
    x=1139
    r=diam*.5
    bezel(x-5,y,z,r)
    disk=Part()
    disk.dial((x,y,z),r-2,key)
    disk.make(face)
    glass.dial((x-6.8,y,z),r-3,-1)
    panel.rod((x-6.6,y,z),(x-4.8,y,z),3.8,11,20)
    panel.bolt((x-6.6,y,z),-X,2)
    for j,name in enumerate(ptrs):
        o=obj[name]
        if key=='PITCH':
            m=o.matrix_world.copy();m.translation.z=z/1000;o.matrix_world=m
            bpy.context.view_layer.update()
        p=Part()
        a=x-4.8+j*1.45
        scale=[.88,.56,.31][j] if key=='ALT' else [.89,.73][j]
        width=1.3 if j==0 else 2.4
        tip=r*scale
        k='hand'+str(j)
        p.face([(a,y+width,z-7),(a,y-width,z-7),(a,y-width,z+tip-6),(a,y,z+tip),(a,y+width,z+tip-6)],k)
        p.rod((a,y,z),(a+.8,y,z),4.2,k,16)
        p.make(name)
    for dy in [-1,1]:
        for dz in [-1,1]:
            panel.bolt((1140,y+dy*r*.82,z+dz*r*.82),-X,2.7)
instrument('ALT','altface',87,['altalt-Needle1','altalt-Needle2','altalt-Needle3'])
instrument('ASI','asiface',86,['asineedle'])
instrument('RPM','rpmface',92,['rpmneedle1','rpmneedle2'])
instrument('VSI','vsiface',82,['vsineedle'])
instrument('MP','face.002',85,['manneedle1.001','manneedle2.001'])
instrument('PITCH','ammeterface.001',71,['prop_pitch_needle'])
instrument('QTY','fuelface',72,['fuelneedle1'])
hide('fuelvitre','fuelvisses')
hide('rpmvitre','asivitre','altvitre','vsivitre','ammetervitre.001','altingh','bezel.002',
     'rpmvisses','vsivisses','altvisses','asivisses','ammetervisses.001')
for name in ['rpmfond','asifond','altfond','vsifond','prop_pitch']:
    refinish(obj[name],1)
glass.make('P38.Crystals',near=False)
for y,z,r in [(0,526,56),(122,517,42),(100,616,31),(70,416,42),(-224,493,46),(-117,493,46),(-215,392,36)]:
    bezel(1137,y,z,r)
# Moving card, clock, turn needle and ball. Reuse the legacy housings and glass.
def move_pivot(name,c):
    m=obj[name].matrix_world.copy()
    m.translation=V(c)*.001
    obj[name].matrix_world=m
    bpy.context.view_layer.update()
hide('compassface','turnbackground','aifond2')
move_pivot('compassCompass',(1142,122,517))
move_pivot('turnneedle',(1141,70,416))
move_pivot('turnball',(1141,70,403))
for name,c,r,k in [('compassCompass',(1142,122,517),40,'HEADING'),
                   ('turnface',(1142.5,70,416),39,'TURN'),('clockface',(1143,100,616),30,'TIME')]:
    p=Part();p.dial(c,r,k);p.make(name)
panel.face([(1139,126,556),(1139,118,556),(1139,122,546)],'hand2')
panel.box((1139,122,508),(1,19,2),'hand1')
panel.box((1139,122,507),(1,2,10),'hand1')
for name,y,z,h,w,x,k in [('clockheures',100,616,14,1.6,1141.1,'hand0'),('clockminutes',100,616,22,1,1141.7,'hand0'),
                        ('clocksecondes',100,616,26,.53,1142,'hand1'),('turnneedle',70,416,32,2,1141,'hand0')]:
    p=Part()
    p.face([(x,y+w,z-3),(x,y-w,z-3),(x,y-w,z+h-4),(x,y,z+h),(x,y+w,z+h-4)],k)
    p.rod((x-.23,y,z),(x,y,z),2.5,11)
    p.make(name)
p=Part();p.rod((1140,70,403),(1142,70,403),5.7,7,20);p.make('turnball')
# A deep moving horizon sits behind the circular panel cutout. Only the index rotates.
hide('aiface')
p=Part();p.dial((1150,0,526),65,'HORIZON');p.make('horizon')
p=Part()
p.face([(1141,4,563),(1141,-4,563),(1141,0,570)],'hand1')
p.make('vertical_tick')
for a in [-90,-60,-30,-20,-10,0,10,20,30,60,90]:
    rot=rotation(a,'X')
    panel.box(V((1139,0,526))+rot@Z*48,(.6,1.9,6 if a%30 else 9),'hand0',0,rot)
for s in [-1,1]:
    panel.box((1139,s*21,526),(.7,26,2.4),'hand1')
    panel.box((1139,s*9,524),(.7,2,5),'hand1')
panel.rod((1138,0,526),(1140,0,526),2,'hand1',14)
# Coaming, seams, photoluminescent plates, switch shelf and starter guards.
for sign in [-1,1]:
    line=[(1140,sign*y,z) for y,z in [(0,708),(167,708),(228,676),(284,630),(348,551),(367,474),(373,349)]]
    panel.wire(line,5,3)
    for x,y,z in line[1:]:
        panel.bolt((1143,y*.967,z-8),-X,3.2,11)
panel.box((1020,0,342),(10,748,15),1,3)
for y in range(-345,350,115):panel.bolt((1014,y,342),-X,3)
for y,z,w,k in [(187,597,46,'FLIGHT'),(202,484,61,'INSTRUMENTS'),(-181,663,87,'L   ENGINE   R'),
                (-304,481,49,'WARNING'),(318,488,49,'GEAR')]:
    panel.box((1142,y,z),(4,w+5,18),11,1)
    panel.decal((1139.8,y,z),-Y,Z,w,13,k)
for y in [319,-310]:
    for z in [442,414]:
        panel.rod((1144,y,z),(1137,y,z),9,11,16)
        panel.rod((1137,y,z),(1134,y,z),6.2,4 if z==442 else 13,16,5)
for y in [256,164]:
    for sign in [-1,1]:
        panel.wire([(1033,y+sign*13,343),(1033,y+sign*13,355),(1052,y+sign*13,355),(1052,y+sign*13,343)],1.6,2)
panel.decal((1035,210,344.5),-Y,X,61,13,'L     START     R')
for y in [230,190]:
    panel.rod((1085,y,344),(1085,y,353),10,7,16)
    panel.box((1085,y,358),(24,7,12),7,2)
    panel.box((1091,y,364),(7,2,1),6)
panel.decal((1128,210,344),-Y,X,68,13,'IGNITION')
for y,k in [(82,'BATTERY'),(0,'GEN   L       GEN   R'),(-105,'LIGHTS'),(-204,'FUEL PUMPS'),(-298,'LANDING')]:
    panel.box((1081,y,346),(88,77,5),1,2)
    panel.decal((1107,y,349),-Y,X,71,15,k)
    for delta in [-17,17]:panel.switch((1070,y+delta,349),Z)
    for delta in [-30,30]:panel.bolt((1044,y+delta,349),Z,2.6)
for y,k in [(-306,'RADIO'),(-76,'LIGHTS'),(0,'PUSH TO RESET'),(76,'MAIN'),(306,'AUXILIARY')]:
    # Leave the two shin paths open below the primary instrument shelf.
    panel.box((1020,y,314),(16,75,48),1,3)
    for d in [-32,-16,0,16,32]:
        panel.rod((1012,y+d,305),(1005,y+d,305),5,3,12)
        panel.rod((1005,y+d,305),(1002,y+d,305),3.3,6,10)
    panel.decal((1011.5,y,325),-Y,Z,70,13,k)
panel.make('P38.Instrument rails',near=False)
# Knurled central hub, thumb switches and yoke hardware move with the existing wheel.
p=Part()
p.ring((651,0,438),-X,[(-12,29),(0,29),(2,26),(3,23),(4,.2)],1,32)
for j in range(6):
    a=j*pi/3
    p.bolt((648,20*sin(a),438+20*cos(a)),-X,2.2)
p.rod((648,0,438),(643,0,438),12,11,22,10)
for sign in [-1,1]:
    p.rod((671,sign*124,539),(671,sign*124,555),9,7)
    p.rod((671,sign*124,555),(671,sign*124,559),6,4)
p.make('P38.Wheel fittings',obj['yokeyoke'],False)
# Side framing, canopy channels and latches. Split moving lid parts off at the hinge.
sides=Part()
lid=Part()
for s in [-1,1]:
    sides.box((551,369*s,399),(982,46,12),10,4)
    for y,k in [(353,11),(367,3),(383,2)]:
        sides.box((530,s*y,407),(922,6,7),k,1.8)
    for x in range(100,1000,88):
        sides.bolt((x,354*s,411),Z,2.8)
    for x in [142,342,550,794,980]:
        sides.box((x,347*s,189),(34,12,386),10,4)
        sides.box((x,338*s,180),(19,9,354),0,2)
        for z in [38,99,171,243,315,367]:sides.bolt((x,333*s,z),-Y*s,2.5,11,False)
    for z in [55,88,120]:
        sides.wire([(60,s*311,z+42),(165,s*321,z),(336,s*325,z),(534,s*326,z),(609,s*326,z+18)],4.7,3)
        for x in [240,420]:
            sides.box((x,325*s,z),(11,18,19),11,2)
    for x in [75,720]:
        a=V((x,s*422,411));b=V((x,s*293,763))
        sides.rod(a,b,6,3,10)
        for j in range(7):sides.bolt(a.lerp(b,(j+.5)/7),-s*Y,3,2)
    lid.rod((87,s*293,765),(713,s*293,765),5,3)
    lid.rod((87,s*300,775),(713,s*300,775),3,11)
    lid.box((608,s*287,766),(102,16,27),10,4)
    lid.rod((648,s*285,764),(648,s*261,764),9,11)
    lid.box((611,s*262,764),(88,12,12),4,3)
    lid.decal((608,s*278,756),X*s,Z,51,11,'LOCK')
    for x in [330,925]:
        sides.box((x,s*363,414),(92,23,9),11,3)
        for d in [-34,34]:sides.bolt((x+d,s*362,419),Z,3)
        sides.rod((x,s*361,420),(x,s*361,432),9,7)
        sides.box((x-19,s*361,434),(51,11,8),1,3)
lid.make('P38.Catches',obj['p38canope'],False)
sides.make('P38.Sills and ribs')
# Keep the entire right-hand yoke arm sweep clear, including at full pitch.
rack=Part()
rack.box((449,-301,160),(326,96,258),10,8)
rack.box((746,-326,175),(265,41,307),10,7)
rack.box((928,-301,160),(94,96,258),10,7)
radio_start=len(rack.v)
rack.box((651,-285,281),(372,107,97),1,6)
rack.box((645,-285,331),(349,102,4),11,2)
rack.box((645,-285,334),(343,96,4),1,1)
for x in [486,801]:
    for y in [-324,-246]:rack.bolt((x,y,336),Z)
for x,k in [(527,'VOLUME'),(630,'A     B     C     D'),(747,'INTERPHONE')]:
    rack.decal((x,-317,336.3),-X,-Y,84,14,k)
    if x==630:
        for j in range(4):
            rack.box((x+22*(j-1.5),-278,339),(20,39,7),14,2)
            rack.box((x+22*(j-1.5),-278,345),(16,31,9),6 if j else 4,2)
    else:
        rack.rod((x,-277,337),(x,-277,342),24,11,26)
        rack.ring((x,-277,342),Z,[(0,18),(6,19),(17,17),(19,14),(20,.1)],7,24)
        for j in range(16):
            a=j*pi/8
            c=V((x+18*cos(a),-277+18*sin(a),345))
            rack.rod(c,c+Z*12,1.5,1,6)
        rack.box((x,-269,362),(2.6,12,1),6)
        for j in range(11):
            a=radians(j*26-130)
            rack.rod((x+21*sin(a),-277+21*cos(a),342),(x+21*sin(a),-277+21*cos(a),343),1.1,6,6)
rack.decal((650,-244,336.6),-X,-Y,65,12,'RADIO')
for j in range(radio_start,len(rack.v)):
    x,y,z=rack.v[j]
    rack.v[j]=V((447+(x-651)*.86,y,z))
for x,k in [(344,'FLOOD'),(449,'PANEL'),(554,'CABIN'),(928,'VENT')]:
    rack.box((x,-250,162),(90,13,121),1,3)
    rack.decal((x,-243,201),-X,Z,68,14,k)
    rack.switch((x,-242,157),Y)
    for d in [-33,33]:rack.bolt((x+d,-243,116),Y)
for y in [-325,-270]:
    rack.wire([(320,y,279),(266,y,279),(244,y,261),(244,y,213),(217,y,193),(137,y,193)],5)
for x in [315,585,944]:rack.box((x,-300,46),(23,103,34),11,3)
for x in (634,860):
    for z in (59,159,259):
        rack.bolt((x,-305,z),Y,4)
# Trim wheel with finger grips adjacent to the quadrant.
rack.box((510,303,187),(183,85,195),10,9)
rack.ring((510,251,230),Y,[(-8,66),(-8,71),(-4,76),(5,76),(9,71),(9,66),(5,62),(-4,62),(-8,66)],7)
for i in range(6):
    a=i*pi/3
    rack.rod((510,251,230),(510+66*cos(a),251,230+66*sin(a)),4.5,11)
rack.rod((510,235,230),(510,268,230),19,11,22)
rack.bolt((510,235,230),-Y,10)
rack.rod((510,248,296),(510,219,296),8,7,14)
rack.decal((509,260,154),X,Z,66,16,'TRIM')
rack.decal((510,304,285),X,Y,95,21,'NOSE   UP')
rack.make('P38.Console equipment')
# Flap and gear handles use the original rig nodes. Place their axes clear of new casework.
def relocate(o,c):
    m=o.matrix_world.copy();m.translation=V(c)*.001;o.matrix_world=m
    bpy.context.view_layer.update()
for key,c,a,r,k in [('flapsmanetteflaps',(861,-319,346),-30,85,6),('throttlegearmanette',(668,249,239),-69,75,3)]:
    relocate(obj[key],c)
    p=Part();end=V(c)+rotation(a)@Z*r
    p.box(V(c).lerp(end,.5),(11,5,r),11,2,rotation(a))
    p.rod(end-Y*14,end+Y*14,14,k,20)
    p.rod(end-Y*15,end+Y*15,7,2,16)
    p.make(key)
refinish(obj['flapsbase'],1)
# Seat cushion, stitched edge, harness webbing, rear protection and heel rails.
seat=Part()
seat.box((291,0,173),(353,343,65),8,25)
seat.box((33,0,464),(64,338,544),9,27,rotation(-10))
seat.box((-56,0,752),(82,235,121),9,26,rotation(-10))
seat.box((-95,0,485),(24,425,670),10,8,rotation(-10))
for s in [-1,1]:
    seat.rod((134,150*s,205),(437,150*s,205),3,9)
    seat.rod((132,160*s,213),(44,160*s,708),3,8)
    seat.box((266,187*s,117),(414,22,46),11,5)
    seat.box((284,184*s,213),(193,42,9),8,3,rotation(-7))
    seat.box((360,184*s,229),(46,53,13),2,3,rotation(-7))
    seat.box((360,184*s,236),(25,31,3),7,1,rotation(-7))
    seat.box((73,123*s,494),(10,47,488),8,4,rotation(-10))
    seat.box((54,123*s,614),(17,58,48),11,4,rotation(-10))
    seat.box((44,123*s,615),(4,44,27),8,1,rotation(-10))
    seat.box((20,123*s,733),(89,47,11),8,3)
    for dz in [-15,15]:
        seat.rod((43,s*99,614+dz),(43,s*147,614+dz),3.8,2,12)
    seat.box((42,s*123,615),(3,35,15),8,1)
    seat.rod((40,s*123,615),(35,s*123,615),5,15)
    seat.box((396,s*182,240),(32,39,8),9,3)
    for j in range(21):
        z=285+j*20
        seat.box((81-(z-494)*.176,s*142,z),(1.2,1.4,11),6,0,rotation(-10))
seat.v=[lower_pan(V(p)) for p in seat.v]
for s in [-1,1]:
    seat.box((925,s*194,-83),(719,108,13),10,5)
    for y in [146,242]:
        seat.box((926,s*y,-73),(701,12,11),11,3)
        for x in range(604,1250,104):seat.bolt((x,s*y,-67.5),Z,3.5)
    for j in range(8):seat.box((845+j*35,s*194,-74),(10,82,6),3,2)
    # Folded edge and recessed fasteners on the wheel housing.
    for x in range(505,1026,65):
        seat.bolt((x,s*132,-90+undercarriage.crown(x,132)),Z,3.4,2)
    pedal=Part()
    y=185*s
    for j in range(6):
        pedal.box((1205+4*j,y,-38+18*j),(8,108,8),3,2)
    pedal.rod((1211,y-65,-51),(1211,y+65,-51),8,11)
    pedal.make('P38.Tread.'+str(s),obj['LeftRudderPedal' if s>0 else 'RightRudderPedal'],False)
# Small flush cover on the dome and the oxygen unit just ahead of it.
seat.rod((754,0,72),(754,0,83),56,10,40)
seat.ring((754,0,78),Z,[(-7,58),(5,59),(7,54),(5,50)],11)
seat.rod((754,0,83),(754,0,85),14,11,20)
seat.box((754,0,86),(20,4,2),2,1)
for j in range(8):
    a=j*pi/4
    seat.bolt((754+55*cos(a),55*sin(a),84),Z,3,2)
seat.box((1082,0,-27),(86,149,119),1,7)
seat.box((1076,0,33),(76,145,4),11,2)
seat.box((1076,0,36),(73,142,4),1,2)
seat.decal((1100,0,38.2),-Y,X,76,14,'OXYGEN')
seat.rod((1065,38,38),(1065,38,49),18,11,24)
seat.rod((1065,38,49),(1065,38,63),16,7,16)
seat.box((1065,42,63),(3,14,1),6,.4)
seat.rod((1065,-34,38),(1065,-34,47),15,15,16)
seat.rod((1065,-34,47),(1065,-34,50),12,3,16)
seat.wire([(1120,31,8),(1140,31,8),(1165,31,33),(1165,31,255),(1135,31,304),(1135,31,343)],6,3)
seat.make('P38.Seat and footwell')
# Fuel cap hardware follows each original cap plane, including wing dihedral.
caps=Part()
o=obj['p38bouchons']
for i in range(6):
    vs=[o.matrix_world@v.co*1000 for v in o.data.vertices if i*97<=v.index<(i+1)*97]
    c=sum(vs,V())/len(vs)
    import numpy as np
    n=V(np.linalg.eigh(np.cov(np.asarray(vs).T))[1][:,0])
    if n.z<0:n=-n
    c+=n*max((p-c).dot(n) for p in vs)
    u,v=basis(n)
    caps.ring(c,n,[(-4,75),(1,75),(3,72),(3,57),(1,54)],11)
    caps.rod(c,c+n*2,54,1,36)
    caps.rod(c+n*2,c+n*5,32,11,28)
    caps.rod(c+n*9-u*29,c+n*9+u*29,5,2,10)
    for j in range(8):
        a=j*pi/4
        caps.bolt(c+n*3+(u*cos(a)+v*sin(a))*64,n,4)
caps.make('P38.Filler caps')
import exterior
exterior_mats=exterior.setup(scene)
# Preserve primary mesh hierarchy for the native loader. Auxiliary fixed parts have their own range.
bpy.context.view_layer.update()
def export(filename,objects):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(home/filename),use_selection=True,apply_unit_scale=False,
        global_scale=1.,apply_scale_options='FBX_SCALE_UNITS',bake_anim=False,add_leaf_bones=False,path_mode='RELATIVE',use_mesh_modifiers=True)
visible=[o for o in scene.objects if o.visible_get()]
export('P38-detail.fbx',detail)
export('p-38.fbx',[o for o in visible if o not in detail])
bpy.ops.object.select_all(action='DESELECT')
print('Visible triangles',sum(len(o.data.loops)-2*len(o.data.polygons) for o in visible if o.type=='MESH'))
# Authoring preview only. The simulator instantiates the wheels separately.
undercarriage.preview(scene,obj,home)
exterior.preview(exterior_mats,'USAAFBF')
scene.render.resolution_x=1600
scene.render.resolution_y=1000
scene.render.resolution_percentage=100
# Set a pilot inspection view in the saved copy only.
from mathutils import Quaternion
for screen in bpy.context.workspace.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            sp=area.spaces.active
            sp.clip_start=.008;sp.lens=30
            sp.overlay.show_overlays=False
            rv=sp.region_3d
            f=V((1,.13,-.47)).normalized()
            rv.view_distance=.72;rv.view_rotation=f.to_track_quat('-Z','Y')
            rv.view_location=V((.285,0,EYE_Z*.001))+f*.72
            sp.shading.type='MATERIAL'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(home/'P-38-VR.blend'),compress=True)
