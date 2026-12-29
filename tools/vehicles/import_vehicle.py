"""Compile the PCFS .veh, its FBX bind poses and local textures for Sim2027."""
from pathlib import Path
import argparse
import collections
import json
import subprocess
import xml.etree.ElementTree as ET
import numpy as np
from PIL import Image

parser = argparse.ArgumentParser()
parser.add_argument('definition',type=Path)
parser.add_argument('--blender',default=r'C:\Program Files\Blender Foundation\Blender 3.4\blender.exe')
parser.add_argument('--reuse',action='store_true',help='Use the last FBX extraction for this folder')
args=parser.parse_args()
folder=args.definition.parent
stage=Path('build')/'fbx'/folder.name
stage.mkdir(parents=True,exist_ok=True)
root=ET.parse(args.definition).getroot()
meshes=root.find('MeshList')
wheels=root.find('Chassis/Wheels')
motors=root.find('Motors/Motors')
foils=root.find('Aerodynamics/Airfoils')
sections=root.find('Controls/Sections')
groups=root.find('Controls/Groups')
actuators=root.find('Avionics/Actuators')
def local(name):
    if Path(name).name!=name or ':' in name: raise ValueError(name)
    return Path(name).with_suffix('.fbx').name
assets=[local(m.get('Filename')) for m in meshes]
wheel_files={local(w.get('MeshFile')) for w in wheels}
if len(wheel_files)!=1 or len(motors)!=2 or len(wheels)!=3: raise ValueError("Expected twin engines and tricycle gear with one wheel asset")
assets.extend(wheel_files)
(stage/'assets.json').write_text(json.dumps(assets))
if not args.reuse:
    subprocess.run([args.blender,'--background','--factory-startup','--disable-autoexec','--python-exit-code','1','--python','tools/vehicles/fbx_extract.py','--',str(folder),str(stage)],check=True)
def xyz(e):
    return np.array([float(e.findtext(k)) for k in 'XYZ'])
def legacy(v):
    return np.array([v[2],-v[0],v[1]])*.3048
def vec(v):
    return ' '.join(map(str,v))
def indexed(items):
    ids={e.get('Name'):i for i,e in enumerate(items)}
    if len(ids)!=len(items): raise ValueError('duplicate ID')
    return ids
section_id=indexed(sections)
group_id=indexed(groups)
act_id={e.findtext('Name'):i for i,e in enumerate(actuators)}
animated={(int(s.findtext('MeshIndex','0')),n.get('Name')) for s in sections for n in s.find('NodeNames')}
animated.update((1,w.get('ParentObject')) for w in wheels)
emissive={e.text for e in root.find('MaterialsAlphaEmissive')}
textures={}
batches=collections.defaultdict(list)
node_ids={}
nodes=[]
def texture(path):
    if path in textures: return textures[path]
    if not path.exists(): raise FileNotFoundError(path)
    idx=len(textures)
    if idx>=24: raise ValueError('too many vehicle textures')
    image=Image.open(path).convert('RGBA')
    image.thumbnail((4096,4096),Image.Resampling.LANCZOS)
    width,height=image.size
    levels=min(10,max(width,height).bit_length())
    with (folder/f'paint{idx}.rgba').open('wb') as out:
        for i in range(levels):
            if i: image=Image.merge("RGBA",[band.resize((max(1,width>>i),max(1,height>>i)),Image.Resampling.LANCZOS) for band in image.split()])
            out.write(image.tobytes())
    textures[path]=(idx,width,height,levels)
    return textures[path]
for i,asset in enumerate(assets):
    objects,mats=json.loads((stage/f'{i}.json').read_text())
    stream=np.fromfile(stage/f'{i}.bin',np.float32).reshape(-1,9)
    low=stream[:,:3].min(0)
    high=stream[:,:3].max(0)
    print(asset,len(objects),'nodes',len(stream)//3,'triangles','extent',np.round(high-low,3))
    if i==1:
        if not 18<high[0]-low[0]<21: raise ValueError('Unexpected F-15 length')
        span=high[1]-low[1]
    if i==len(meshes):
        # Normalized axle is X, forward is Y. Rotate to body frame.
        stream[:,:3]=(stream[:,:3]-(low+high)*.5)/((high-low)*[1,.5,.5])
        for j in (0,3):
            stream[:,j:j+2]=stream[:,[j+1,j]]*[1,-1]
    attributes=[]
    for m in mats:
        image=Path(m['image']).name
        slot=-1
        color=m['color'][:3]
        if image:
            src=Path(image)
            options=[src.name,src.with_suffix('.png').name,src.with_suffix('._jpg').name]
            path=next((d/n for d in [folder/(Path(asset).stem+'.fbm'),folder] for n in options if (d/n).is_file()),None)
            if path:
                slot=texture(path)[0]+(32 if m["name"] in emissive else 0)
                color=[1,1,1]
            else: print("Missing image",image)
        attributes.append([*color,slot])
    attributes=np.array(attributes+[[.4,.4,.4,-1]],np.float32)
    owner={'':-1}
    for obj in objects:
        name=obj['name']
        parent=owner[obj['parent']]
        if (i,name) in animated:
            mat=np.array(obj['matrix'])
            axes=mat[:3,:3].T
            axes/=np.linalg.norm(axes,axis=1)[:,None]
            node_ids[i,name]=len(nodes)
            nodes.append((parent,mat[:3,3],axes,name))
            parent=len(nodes)-1
        owner[name]=parent
        if not obj['count']:continue
        glass=name in ('WindscreenGlass','CanopyGlass','CanopyGlassInside','HUDGlass') or i==2
        data=stream[obj['start']:obj['start']+obj['count']]
        verts=np.column_stack((data[:,:8],attributes[data[:,8].astype(int)]))
        verts[:,7]=1-verts[:,7]
        batches[glass,i,parent].append(verts)
if animated-set(node_ids): raise ValueError(f'Missing nodes {animated-set(node_ids)}')
print(len(nodes),'animated pivots',len(textures),'local textures')
rig=(folder/'rig.txt').open('w',encoding='utf8')
def emit(*fields):
    print(*(json.dumps(v) if isinstance(v,str) else v for v in fields),file=rig)
emit('PCFS1',len(textures))
for idx,width,height,levels in textures.values():emit(width,height,levels)
emit(len(nodes))
for parent,pivot,axes,name in nodes: emit(name,parent,*pivot,*axes.flatten())
emit(len(batches))
with (folder/'geometry.bin').open('wb') as out:
    for (glass,i,owner),chunks in sorted(batches.items()):
        emit(i,owner,int(glass),out.tell()//48,sum(map(len,chunks)),float(meshes[i].get('ViewRange')) if i<len(meshes) else 200)
        for chunk in chunks: chunk.tofile(out)
emit(len(sections))
for s in sections:
    names=[node_ids[int(s.findtext('MeshIndex','0')),n.get('Name')] for n in s.find('NodeNames')]
    a=s.find('Affects')
    effect='None' if a.findtext('Disabled')=='true' else a.findtext('Target')
    emit(s.get('Name'),s.findtext('Behavior'),'XYZ'.index(s.findtext('RotationType')[0]),
         *(float(s.findtext(k)) for k in 'Gain Min Max PreOffset Scale Offset Exponent'.split()),
         int(s.findtext('Squared')=='true'),int(s.findtext('Stairstep/Steps')) if s.findtext('Stairstep/Active')=='true' else 0,
         *(float(s.findtext(k)) for k in 'SpeedScale Inertia Damping Floor Stairstep/Percent'.split()),s.findtext('VisibilityFilter',''),float(s.findtext('VisibilityValue','0')),effect,
         int(a.findtext('MotorIndex' if effect=='Motor' else 'Index')),float(a.findtext('Scaler')),float(a.findtext('Offset')),len(names),*names)
sources={}
for a in root.find('Avionics/Actions'):
    if a.findtext('Active')!='true': continue
    for j,g in enumerate(a.find('Data')):
        if g.text in group_id:sources[g.text]=(a.findtext('Name'),j)
for a in root.find('Avionics/Inputs'):
    for g in a.find('Groups'):sources[g.text]=(a.findtext('Source'),int(a.findtext('Index')))
for a in actuators:
    for g in a.find('Groups'):sources[g.text]=('Actuator',act_id[a.findtext('Name')])
for suffix in 'LRN':sources['GearSafe'+suffix]=('Actuator',act_id['Gear Struts'])
emit(len(groups))
for g in groups:
    name=g.get('Name')
    source,index=sources.get(name,(g.get('Source'),int(g.get('SourceIndex'))))
    emit(name,source,index,len(g.find('Sections')))
    for item in g.find('Sections'):
        emit(section_id[item.get('SectionName')],float(item.get('Scaler')),int(item.get('Relative')=='true'))
emit(len(actuators))
for a in actuators:
    emit(a.findtext('Name'),float(a.get('Value')),float(a.get('Rate')))
    for event in ('OnOpened','OnClosed'):
        targets=[act_id[n.text] for n in a.findall(event+'/Arguments/string')]
        emit(len(targets),*targets)
for w in wheels:emit(node_ids[1,w.get('ParentObject')],float(w.get('Width'))*.0254)
seat=root.find('Interior/OperatorPositions')[0]
emit(*legacy(xyz(seat.find('Location'))),*legacy(xyz(seat.find('VRLocation'))),float(seat.findtext('Orientation/X')))
for m in motors:
    if m.get('Type')!='TurbofanEngine':raise ValueError('expected turbofan')
    emit(*(float(m.findtext(k)) for k in 'DryThrust Afterburner MaxMilitaryThrottlePosition IdleRPM MaxRPM NormalFuelRate AfterburnerFuelRate FuelLbs'.split()))
engine=motors[0]
emit(*(float(engine.findtext(k)) for k in ['FlameoutAltitudeFt','FlameoutDensityRatio','ThrustLapseExponent']),int(engine.findtext('RamDragEnabled')=='true'))
for table,key in [('ThrustAltitudeTableAb','AltitudeFt'),('ThrustMachTable','Mach')]:
    emit(len(engine.find(table)))
    for row in engine.find(table):emit(float(row.get(key)),float(row.get('Multiplier')))
rig.close()
props=root.find('Properties')
mass=float(props.get('Mass_Empty'))*.45359237
fuel=sum(float(m.findtext('FuelLbs')) for m in motors)*.45359237
rating=sum(float(m.findtext('DryThrust'))+float(m.findtext('Afterburner')) for m in motors)*4.448221615
area=sum(float(f.get('Area')) for f in foils[:2])*.3048**2
# PCFS inertia is slug ft^2 about right, up, forward. Convert to forward, left, up.
inertia=xyz(props.find('Inertia'))[[2,0,1]]*1.35581795
vehicle=ET.Element('vehicle',version='1',kind='wing',engine='turbofan',mass=str(mass),fuel=str(fuel),
                   inertia=vec(inertia),area=str(area),span=str(span),rating=str(rating),
                   consumption='0.000017',ratio='1',radius='11.5',rig='PCFS1')
ET.SubElement(vehicle,'aero',drag=foils[0].get('Cd'),zeroLift='.32',slope='4.9',maxLift='1.55',
              induced=foils[0].get('K'),authority='.10 .16 .09')
for w in wheels:
    parent=nodes[node_ids[1,w.get('ParentObject')]]
    mount=parent[1]+legacy(xyz(w.find('Position')))
    ET.SubElement(vehicle,'wheel',mount=vec(mount),radius=str(.0254*float(w.get('Radius'))),
                  steer=str(int(w.get('Steer')=='true')),drive=str(int(w.get('Drive')=='true')),
                  stiffness=w.findtext('SuspensionStiffness'),damping=w.findtext('SuspensionDamping'))
ET.indent(vehicle)
ET.ElementTree(vehicle).write(folder/'vehicle.xml')
print(len(sections),'sections',len(groups),'groups',len(actuators),'actuators')
