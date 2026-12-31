"""Blender background cook. Run after the three geometry surveys, using a pristine definition."""
import bpy, json, re, sys
from pathlib import Path
from mathutils import Vector
from xml.etree import ElementTree as ET
assert bpy.app.background
bpy.ops.wm.read_factory_settings(use_empty=True)
work=Path('vehicles/Raceta').resolve()
args=sys.argv[sys.argv.index('--')+1:]
source=Path(args[0]).read_text(encoding='utf-8-sig')
assert 'CoverDiameter=' not in source and source.count('<XMLMeshLOD ')==2
data={}
for file in ['strips','hardware','reuse']:
    if file=='reuse' and '--partial' in args:continue
    block=json.loads(Path('tools/'+file+'.json').read_text(encoding='utf-8-sig'))
    assert not data.keys() & block.keys()
    data.update(block)
materials={35:'lights_1_VANlighs',32775:'engflames_1_VANengfl',35846:'subgate_1_VANsubga',
           36234:'reargate_1_VANrearg',51972:'rearout2_1_VANrear2'}
regions={}
for sign,indices in [(1,[15,52,53]),(-1,[36,54,55])]:
    for idx,(code,lo,hi) in zip(indices,[(51972,[-12.59,1.04,-1.4],[-12.56,1.06,.4]),
            (36234,[-15,.43,-2.5],[-13.9,.45,-2]),(35846,[-15.6,.515,-2.6],[-13.5,.56,-2])]):
        lo[1],hi[1]=sorted((lo[1]*sign,hi[1]*sign))
        regions[idx]=[(code,lo+hi)]
if '--partial' not in args:
    for line in Path('src/vehicles/raceta/reuse.inc').read_text(encoding='utf-8-sig').splitlines():
        if not line.strip().startswith('{'):continue
        i,code,*bounds=map(float,re.findall(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?',line.split('//')[0]))
        assert len(bounds)==6
        regions.setdefault(int(i),[]).append((int(code),bounds))
def surface(name,rgb,rough):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*rgb,1)
    m.use_nodes=True
    shader=m.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value=(*rgb,1)
    shader.inputs['Roughness'].default_value=rough
    m.roughness=rough
    return m
case=surface('Fixture graphite',(.032,.042,.055),.39)
rim=surface('Clearcoat_Brushed titanium',(.17,.2,.22),.26)
dark=surface('Fixture baffle',(.007,.009,.012),.85)
def make(name,faces,pivot,glass):
    p=Vector(pivot)
    m=bpy.data.meshes.new(name)
    m.from_pydata([Vector(v)-p for f in faces for v in f[1:]],[],[(j,j+1,j+2) for j in range(0,3*len(faces),3)])
    for mat in [case,rim,glass,dark]:m.materials.append(mat)
    for poly,f in zip(m.polygons,faces):poly.material_index=f[0]%10
    m.update()
    # Smooth adjacent shallow rings without rounding the trim steps or lens edges.
    groups={}
    for poly in m.polygons:
        for j in poly.vertices:
            key=(tuple(m.vertices[j].co),poly.material_index)
            groups.setdefault(key,[]).append(poly.normal.copy())
    normals=[]
    for poly in m.polygons:
        poly.use_smooth=True
        for j in poly.vertices:
            others=groups[(tuple(m.vertices[j].co),poly.material_index)]
            normals.append(sum((v for v in others if v.dot(poly.normal)>.72),Vector((0,0,0))).normalized())
    m.normals_split_custom_set(normals)
    o=bpy.data.objects.new(name,m)
    bpy.context.collection.objects.link(o)
    o.location=p
num=0
def generate(match):
    global num
    i=num;num+=1
    lamp=ET.fromstring(match[0])
    if str(i) not in data:return match[0]
    d=data[str(i)]
    if d.get('At'):lamp.set('At',d['At'])
    if 'End' in d:
        if d['End']:lamp.set('End',d['End'])
        else:lamp.attrib.pop('End',None)
    if i in (0,2,3,21,23,24):
        lamp.attrib.update(Mesh='0',Node='WingLeft' if i<21 else 'WingRight')
        return ET.tostring(lamp,encoding='unicode')
    if i in (9,30):lamp.attrib.pop('End',None)
    lamp.set('CoverDiameter',str(round(d['Diameter'],6)))
    if i==51:lamp.set('ShareEmitter','50')
    if d.get('Owner'):lamp.attrib.update(Mesh='0',Node=d['Owner'])
    tint={'Beacon':'.36 .008 .004','Formation':'.025 .16 .115','Main':'.014 .032 .041',
          'Threshold':'.048 .086 .074'}.get(lamp.get('Circuit'),'.085 .103 .126')
    for j,(code,bounds) in enumerate(regions.get(i,[])):
        e=ET.SubElement(lamp,'Emitter',Mesh='0',Material=materials[code],Bounds=' '.join(map(str,bounds)),Tint=tint)
        for key in ['Shift','Rotate','Pivot']:
            if key in d:e.set(key,d[key])
            if key+'s' in d:e.set(key,d[key+'s'][j])
    faces=d.get('triangles',[])
    if faces:
        name=f'Optic_{i:02d}'
        glass=surface(name+' lens',tuple(map(float,tint.split())),.12)
        fixed=[f for f in faces if f[0]<10]
        moving=[f for f in faces if f[0]>=10]
        if fixed:make(name,fixed,(0,0,0),glass)
        if moving:
            make(name+'_head',moving,tuple(map(float,d['Pivot'].split())),glass)
            lamp.attrib.update(Mesh='2',Node=name+'_head',RestAxis=d['Rest'])
        if any(f[0]%10==2 for f in faces):
            e=ET.SubElement(lamp,'Emitter',Mesh='2',Material=glass.name,Tint=tint)
            if d.get('Owner'):e.set('Mount',name)
    assert len(lamp) or i==51,i
    ET.indent(lamp,space='  ',level=2)
    return ET.tostring(lamp,encoding='unicode')
out=re.sub(r'<AircraftLight\s[^>]+/>',generate,source)
if 'DefaultVariant' not in ET.fromstring(out).attrib:
    out=out.replace('<XMLObject ', '<XMLObject DefaultVariant="true" ', 1)
assert num==62
out=out.replace('  </MeshList>','''    <XMLMeshLOD Filename="Raceta_Optics.fbx" Primary="true" ViewRange="4900" CastShadow="true" MakeMipMaps="true">
      <CoordinateSystem ScaleMode="Meters" />
    </XMLMeshLOD>
  </MeshList>''')
if 'Role="DetachableCargo"' not in out:
    assert '  <Stores>\n    <MountPoints />\n    <Items />\n  </Stores>' in out
    out=out.replace('  <Stores>\n    <MountPoints />\n    <Items />\n  </Stores>',"""  <Stores>
    <MountPoints>
      <XMLMountPoint Name="Belly" Node="cargo" IncludedKg="1200" />
    </MountPoints>
    <Items>
      <XMLStore Role="DetachableCargo" MountName="Belly" Name="Freight"><Loader>Modules/StandardPod.veh</Loader></XMLStore>
    </Items>
  </Stores>""")
(work/'Raceta.veh').write_bytes(out.encode())
bpy.ops.export_scene.fbx(filepath=str(work/'Raceta_Optics.fbx'),global_scale=.01,
    axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,object_types={'MESH'},mesh_smooth_type='OFF')
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(work/'Raceta_Optics.blend'))
print('Optics',len(data),'fixture records',sum(len(o.data.polygons) for o in bpy.data.objects),'added triangles')
