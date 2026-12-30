"""Validate the runtime caches of every P-38 livery. Run from repository root."""
from pathlib import Path
import argparse, hashlib, subprocess, re, shlex, xml.etree.ElementTree as ET
import numpy as np
from PIL import Image
cli=argparse.ArgumentParser(description=__doc__)
cli.add_argument('--root',type=Path,default=Path('vehicles/P38'))
args=cli.parse_args()
definition=args.root/'P-38.veh'
root=ET.parse(definition)
out=Path('build/p38')
out.mkdir(parents=True,exist_ok=True)
def nodes(path):
    entries={}
    parents={}
    for l in (path/'index.txt').read_text().splitlines():
        if '"' not in l:continue
        i,mesh,name,parent,*coord=shlex.split(l)
        parents[i]=name
        entries[name]=(parents.get(parent),np.array(coord,dtype=float))
    return entries
def validate(folder,livery):
    index=(folder/'index.txt').read_text().splitlines()
    span=float(index[0].split()[0])
    assert 15.7<span<15.9,span
    n=nodes(folder)
    names={e.get('Name') for e in root.findall('.//XMLSectionNodeName')}
    names.update(e.text for e in root.findall('.//Transmission/VisualNodes/string'))
    assert not (names-n.keys()),names-n.keys()
    for side in 'DG':
        for j in range(3):
            assert n['p38helice'+side+str(j)][0]=='p38bol'+side
    assert n['horizon'][0]=='vertical_tick'
    assert n['yokeyoke'][0]=='yokebase'
    # Check the actual vertex flags. ORM is a negative slot in the R channel.
    a=np.memmap(folder/'geometry.bin',mode='r',dtype='f').reshape(-1,12)
    assert np.isfinite(a).all()
    # Full bounding extents alone cannot detect a sideways wheel. The hub
    # and tread must form a circle in the XZ plane after native normalization.
    wheel_mesh=len(root.findall('MeshList/XMLMeshLOD'))
    batches=[list(map(int,line.split())) for line in index if len(line.split())==6 and '"' not in line]
    wheel=np.concatenate([a[first:first+count,:3] for mesh,_,_,first,count,_ in batches if mesh==wheel_mesh])
    radius=np.hypot(wheel[:,0],wheel[:,2])
    assert radius.max()<1.001 and abs(wheel[:,1]).max()<=.501
    angles=np.arctan2(wheel[radius>.99,2],wheel[radius>.99,0])
    assert np.histogram(angles,bins=16,range=(-np.pi,np.pi))[0].min()>0
    code=a[:,11].astype(int)
    mapped=(a[:,8]<0)&(code>=0)&((code&127)<32)
    assert mapped.sum()>40000
    assert ((code[mapped]>>7)&63).min()>0
    orm=set((-1-a[mapped,8]).astype(int))
    assert len(orm)==3,orm
    # Match the selected livery's color and linear ORM buffers to their
    # actual geometry slots. A fallback image can have the same dimensions.
    normals=set()
    covered=0
    for stem,side,expected in [('texture',4096,36858),('Nose',2048,1276)]:
        with Image.open(livery/(stem+'.png')) as im:
            assert im.size==(side,side)
            raw=im.convert('RGBA').tobytes()
        options=[i for i in range(int(index[0].split()[-1])) if index[1+i]==f'{side} {side} 10']
        def matches(i):
            with (folder/f'paint{i}.rgba').open('rb') as f:
                return f.read(len(raw))==raw
        slot,=[i for i in options if matches(i)]
        painted=(code>=0)&((code&127)==slot)
        assert painted.sum()==3*expected and mapped[painted].all(),stem
        covered+=expected
        normal,=set(((code[painted]>>7)&63)-1)
        assert (folder/f'normal{normal}.rg').stat().st_size==sum(max(4,side>>i)**2 for i in range(10))
        normals.add(int(normal))
        packed,=set((-1-a[painted,8]).astype(int))
        side//=2
        with Image.open(livery/(stem+'_orm.png')) as im:
            assert im.size==(side,side)
            linear=np.asarray(im.convert('RGB'))
        t=np.arange(256,dtype=float)/255.
        encode=np.rint(255*np.where(t<=.0031308,12.92*t,1.055*t**(1/2.4)-.055)).astype('uint8')
        encoded=np.memmap(folder/f'paint{packed}.rgba',mode='r',dtype='uint8',shape=(side,side,4))
        assert np.array_equal(encoded[:,:,:3],encode[linear]),stem
    assert len(normals)==2 and covered==38134 and mapped.sum()==3*(71888+covered)
    lamp=set(code[(code>=0)&((code&96)==32)]&31)
    assert len(lamp)>=2
    images=[*folder.glob('paint*.rgba'),*folder.glob('normal*.rg')]
    return len(a)//3,round(sum(f.stat().st_size for f in images)/2**20,2),len(n),int(mapped.sum())//3
report=[]
common=None
for e in root.findall('.//XMLMeshLivery'):
    name=e.get('Name')
    run=subprocess.run(['build/Release/Sim2027.exe','--check-vehicle',str(definition),'--livery',name],
                       capture_output=True,encoding='utf-8',check=True)
    log=run.stdout+run.stderr
    assert '3 normal maps' in log and 'Livery '+name+' (' in log,log
    assert not re.search('Missing|Skipping|Unbound|Inactive',log),log
    path=Path(re.search(r'cache "(.+?)"',log)[1])
    values=validate(path,definition.parent/e.findtext('SourcePath'))
    shared=[hashlib.sha256(f.read_bytes()).digest() for f in
            [path/'geometry.bin',*sorted(path.glob('normal*.rg'))]]
    if common is None:common=shared
    assert common==shared,name
    print(name,path,*values,flush=True)
    report.append((name,str(path),*values))
(out/'liveries.tsv').write_text('Name\tCache\tTriangles\tImage MiB\tPivots\tORM triangles\n'+
                                ''.join('\t'.join(map(str,row))+'\n' for row in report))
