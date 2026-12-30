"""Check installed P-38 wheel, suspension and door travel in the native cache.
Run with Blender --background --factory-startup --python-exit-code 1 --python tools/vehicles/p38/check_fit.py
"""
import sys, re, shlex, subprocess
from pathlib import Path
import xml.etree.ElementTree as ET
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import Matrix,Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fit import LEGS

definition=Path("vehicles/P38/P-38.veh")
log=subprocess.run(["build/Release/Sim2027.exe","--check-vehicle",str(definition)],check=True,
                   capture_output=True,text=True)
src=Path(re.search(r'cache "(.+?)"',log.stdout+log.stderr)[1])
veh=ET.parse(definition)
lines=(src/'index.txt').read_text().splitlines()
v=np.memmap(src/'geometry.bin',mode='r',dtype='f').reshape(-1,12)[:,:3].astype(float)
batches=[list(map(int,l.split())) for l in lines if len(l.split())==6 and '"' not in l]
nodes={}
for line in lines:
    if '"' in line:
        i,m,k,parent,*params=shlex.split(line)
        nodes[k]=(int(i),np.array(params[:3],float)*1000,np.array(params[3:],float).reshape(3,3))
def mesh(mi,id):
    return np.vstack([v[start:start+n] for m,node,t,start,n,c in batches if m==mi and node==id])
def pos(el):
    return np.array([float(el.findtext(c)) for c in 'ZXY'])*[304.8,-304.8,304.8]
def bvh(pts):
    return BVHTree.FromPolygons(pts.tolist(),np.arange(len(pts)).reshape(-1,3).tolist(),all_triangles=True)

def linkage(name):
    section=veh.find(f".//XMLAxisSection[@Name='{name}']")
    k=section.find('NodeNames/*').get('Name')
    i,pivot,axes=nodes[k]
    axis=axes['XYZ'.index(section.findtext('RotationType')[0])]
    curve=np.array([(float(pt.get('Input')),float(pt.get('Output'))) for pt in section.findall('VisualMap/Points/Point')])
    def turn(t):
        return np.array(Matrix.Rotation(np.deg2rad(-np.interp(t,*curve.T)),3,Vector(axis))).T
    return mesh(0,i)*1000,pivot,turn

body=np.vstack([mesh(0,-1),mesh(1,-1)])*1000
fixed=bvh(body)
canopy_closed=bvh(mesh(0,nodes['p38canope'][0])*1000)
bad={}
def check(a,b,points,name,t):
    pairs=a.overlap(b)
    if pairs:
        q=points.reshape(-1,3,3)[pairs[0][0]].mean(axis=0).round()
        if name not in bad:bad[name]=[round(t,3),None,q,len(pairs)]
        bad[name][1]=round(t,3)
        if len(pairs)>bad[name][-1]:bad[name][2:]=[q,len(pairs)]

for i,(leg,wheel) in enumerate(zip(LEGS,veh.findall('.//XMLWheel'),strict=True)):
    prefix=['Nose','Left','Right'][i]
    upper,pivot,turn=linkage(prefix+'Gear')
    axle=pivot+pos(wheel.find('Position'))
    lower=mesh(0,nodes[wheel.get('SuspensionNode')][0])*1000
    doors=[linkage(name) for name in (['FrontGearDoor'] if not i else [prefix+tag+'GearDoor' for tag in 'LR'])]
    tire=mesh(2,-1)*np.array([float(wheel.get(k)) for k in ('Radius','Width','Radius')])*25.4
    np.testing.assert_allclose(np.ptp(tire,axis=0),np.array([leg.diameter,leg.width,leg.diameter])*25.4,atol=.1)
    np.testing.assert_allclose(axle,leg.axle,atol=.1)
    legpoints=np.vstack([upper,lower])
    # Only the rubber sidewall and tread, excluding the axle and brake drum.
    tire_tris=tire.reshape(-1,3,3)
    rubber=tire_tris[(np.hypot(tire_tris[:,:,0],tire_tris[:,:,2])>.56*leg.diameter*12.7).all(axis=1)].reshape(-1,3)
    check(bvh(rubber+axle),bvh(legpoints),rubber+axle,prefix+' sidewall/strut',0.)
    print(prefix,'axle up',np.round(pivot+(axle-pivot)@turn(2),1))
    opened=bvh(np.vstack([p+(d-p)@r(0) for d,p,r in doors]))
    for sag in (0,40,80,120,160,200,230):
        for angle in ([0] if i else range(-60,61,5)):
            ry=np.array(Matrix.Rotation(np.deg2rad(angle),3,'Z')).T
            center=axle+[0,0,sag]
            fork=center+(lower-axle)@ry
            tireground=center+tire@ry
            check(bvh(fork),fixed,fork,prefix+' fork/body ground',sag)
            check(bvh(fork),opened,fork,prefix+' fork/door ground',sag)
            check(bvh(tireground),fixed,tireground,prefix+' tire/body ground',sag)
            check(bvh(tireground),opened,tireground,prefix+' tire/door ground',sag)
            check(bvh(tireground),bvh(upper),tireground,prefix+' tire/upper ground',sag)
    for t in np.linspace(0,2,401):
        R=turn(t)
        up=pivot+(tire+axle-pivot)@R
        struts=pivot+(legpoints-pivot)@R
        panels=np.vstack([p+(d-p)@r(t) for d,p,r in doors])
        tires=bvh(up)
        gear=bvh(struts)
        door=bvh(panels)
        check(tires,door,up,prefix+' tire/door',t)
        check(tires,fixed,up,prefix+' tire/bay',t)
        check(gear,door,struts,prefix+' strut/door',t)
        check(gear,fixed,struts,prefix+' strut/bay',t)
        if t==2:
            for label,tree in [('bay',fixed),('door',door)]:
                dist,pt=min(((tree.find_nearest(p)[3],n) for n,p in enumerate(up)))
                print(' stowed tire to',label,'nearest vertex gap',round(dist,2),'at',up[pt].round())
    # Recheck the final pose through a full facet step of the 32-segment tire.
    for spin in np.linspace(0,11.25,10):
        roll=np.array(Matrix.Rotation(np.deg2rad(spin),3,'Y')).T
        pts=pivot+(tire@roll+axle-pivot)@turn(2)
        check(bvh(pts),fixed,pts,prefix+' rotated tire/bay',spin)
        check(bvh(pts),door,pts,prefix+' rotated tire/door',spin)
        sidewall=rubber@roll+axle
        check(bvh(sidewall),bvh(legpoints),sidewall,prefix+' rotating tire/strut',spin)
    print('Checked 401 gear positions and loaded suspension for',prefix,flush=True)

def static_angle(name,t):
    section=veh.find(f".//XMLAxisSection[@Name='{name}']")
    k=section.find('NodeNames/*').get('Name')
    i,pivot,axes=nodes[k]
    axis=axes['XYZ'.index(section.findtext('RotationType')[0])]
    R=np.array(Matrix.Rotation(np.deg2rad(-float(section.findtext('Gain'))*t),3,Vector(axis))).T
    def apply(pts):return pivot+(pts-pivot)@R
    return mesh(0,i)*1000,apply

for root,tip,angles in [('LeftRudderCarage','LeftRudderPedal',[0,.5,1]),('RightRudderCarage','RightRudderPedal',[0,.5,1]),('YokePitch','YokeBank',[-1,-.5,0,.5,1])]:
    for t in np.linspace(-1,1,21):
        base,apply=static_angle(root,t)
        check(bvh(apply(base)),fixed,apply(base),root,t)
        for q in angles:
            pts,move=static_angle(tip,q)
            pts=apply(move(pts))
            check(bvh(pts),fixed,pts,tip,t)

assert not bad,bad
print("Pedals, brakes, yoke and undercarriage cleared tested positions")
# Ray measurements at the same stations used in the initial cockpit audit.
def height(x,y,start,sign,tree=fixed):
    p,_,_,_=tree.ray_cast(Vector((x,y,start)),Vector((0,0,sign)))
    assert p is not None,(x,y,start)
    return p.z
for y in [-185,185]:
    gap=height(1021,y,100,1)-height(1021,y,100,-1)
    print('Shin opening at',y,'mm',round(gap,1))
    assert gap>400
x,y,z=pos(veh.find('.//VRLocation'))
seat=height(x,y,z,-1)
canopy=height(x,y,z,1,canopy_closed)
print('Seat to eye / eye to canopy',round(z-seat,1),round(canopy-z,1))
assert 710<z-seat<740 and canopy-z>195
