"""Stage the exposed Bahnhofstrasse service-road bank above the Aare.

The mapped OSM access lane is wider than its dry footprint. Retain the
RIV1 water column. The supported road surface and concrete are estimates
in road-pack metres EGM2008. Input is a clean Swiss RDS1/road atlas pair.
"""
import argparse
import gzip
import json
from pathlib import Path
import struct

from swiss_bridges import CACHE, Survey, River, layouts, sample_line, np
from swiss_road_audit import profile, decks, deck_faces


def delta_span(s,path,river):
    """Join the OSM 221.4 split way to the existing deck on the wooded island."""
    from collections import defaultdict
    from swiss_bridges import emit
    with gzip.open(CACHE/(s.city+'.gz'),'rt') as f:
        for line in f:
            if '12278769082' not in line or '6497725016' not in line:
                continue
            nodes=json.loads(line)[8]
            if [n[0] for n in nodes]==[12278769082,6497725016]:
                break
        else:
            raise ValueError('Review delta bridge alignment')
    a,b=(np.array([n[1:] for n in nodes])-s.origin)*s.scale
    axis=(b-a)/np.linalg.norm(b-a)
    right=axis[::-1]*[1,-1]
    # The earlier dry landing extends six metres past the split node.
    points=deck_faces(path).reshape(-1,3)
    offset=points[:,:2]-a
    row=np.unique(points[(abs(offset@axis-6)<.02)&(abs(offset@right)<6)],axis=0)
    if len(row)!=5:
        raise ValueError('Changed delta landing')
    row=row[np.argsort(row[:,:2]@right)]
    run=np.arange(0.,39.,2.)
    xy=row[None,:,:2]+run[:,None,None]*axis
    # Open the right shoulder toward the ramp beyond the east bank.
    xy[:,3:]+=np.clip((run-25)/13,0,1)[:,None,None]*np.array([1.,2.])[:,None]*right
    z=profile(s,xy.reshape(-1,2))[0].reshape(xy.shape[:2])
    # Carry a short steep edge into the preceding rows at 14% or less.
    for i in reversed(range(len(run)-1)):
        z[i]=np.maximum(z[i],z[i+1]-.14*(run[i+1]-run[i]))
    grid=np.dstack([xy,z])
    grid[0]=row
    valid,wet,water,_=river.sample(grid.reshape(-1,3)[:,:2])
    if (not valid.all() or wet[-5:].any() or not wet[5:75].any()
            or np.min((grid[:,:,2].ravel()-water)[wet])<1.
            or np.max(abs(np.diff(grid[:,:,2],axis=0)))>.30):
        raise ValueError('Review delta support or clearance')
    tiles=defaultdict(list)
    emit(tiles,grid,np.tile(axis,(len(run),1)),run,close_ends=True)
    return np.vstack(list(tiles.values())).astype('<f4').reshape(-1,3,4)


def alignment(s):
    with gzip.open(CACHE/(s.city+'.gz'),'rt') as f:
        for line in f:
            if not line.startswith('["street"'):continue
            row=json.loads(line)
            nodes=row[8]
            a,b=nodes[0][0],nodes[-1][0]
            if {a,b}!={6513469190,6513469198}:continue
            if row[1]!='service' or row[7]!='0':
                raise ValueError('Review changed access road')
            if a!=6513469190:nodes.reverse()
            return (np.asarray(nodes)[:,1:]-s.origin)*s.scale
    raise ValueError('Missing Bahnhofstrasse service way')


def bank_controls(s,river):
    # Pull alternating DEM controls at the quay toe into the supporting
    # embankment. Keep the main-road landing and every wet post untouched.
    from scipy.spatial import cKDTree
    p=alignment(s)
    line=sample_line(p,.1)
    cell=s.scale/16384
    x,y=np.mgrid[tuple(slice(int(a)-2,int(b)+3) for a,b in zip(p.min(0)/cell,p.max(0)/cell))].reshape(2,-1)
    points=np.c_[x,y]*cell
    distance,i=cKDTree(line).query(points)
    station=i*np.linalg.norm(np.diff(p,axis=0),axis=1).sum()/(len(line)-1)
    valid,wet,_,_=river.sample(points)
    keep=valid & ~wet & (distance<6.2)&(station<28)
    page=s.pages[y//4,x//4]
    if not page[keep].all():raise ValueError('Missing control page')
    data=s.data.copy()
    at=4*page+4+x%4+4*(y%4)
    # Estimated 9% rise from the mapped service entrance at 563.35 m.
    data[at[keep]]=563.35+station[keep]*.09
    s.data=data


def shelf(s,river):
    path=alignment(s)
    length=np.linalg.norm(np.diff(path,axis=0),axis=1).sum()
    if not 47<length<49:raise ValueError('Review changed quay extent')
    line=sample_line(path,.8)
    distance=np.linspace(0,length,len(line))
    use=(distance>=4)&(distance<length-5.)
    line=line[use]
    final=path[-1]-path[-2]
    final/=np.linalg.norm(final)
    line=np.vstack([line,path[-1]-4.8*final])
    axis=np.gradient(line,axis=0)
    axis/=np.linalg.norm(axis,axis=1)[:,None]
    right=axis[:,::-1]*[1,-1]
    lateral=np.array([-2.55,-1.6,-.8,0,.8,1.6,2.15])
    xy=line[:,None]+right[:,None]*lateral[None,:,None]
    # Match both dry landings along the full width. Measure station along
    # each strip so the tight inside bend doesn't compress its grade.
    support=profile(s,xy.reshape(-1,2))[0].reshape(xy.shape[:2])
    run=np.linalg.norm(np.diff(xy,axis=0),axis=2)
    d=np.vstack([np.zeros(len(lateral)),np.cumsum(run,axis=0)])
    u=d/d[-1]
    z=support[0]+u*(support[-1]-support[0])
    t=np.clip(d/16,0,1)
    z+=(support[0,3]-support[0])*(1-u)*t
    valid,wet,water,depth=river.sample(xy[:,0])
    if not valid.all() or not wet.any() or (z[:,0]<water+.8).any():
        raise ValueError('Invalid quay survey coverage or clearance')
    # The intersecting secondary road crosses the channel immediately
    # west. Match the access opening to its deck rather than closing the
    # end face against the water column.
    along=np.r_[np.arange(-18,-3),lateral,np.arange(3,8)]
    across=np.linspace(-4.8,4.8,9)
    main=path[-1]+right[-1]*along[:,None,None]-final*across[None,:,None]
    levels=profile(s,main.reshape(-1,2))[0].reshape(main.shape[:2])
    levels+=.18*np.clip(np.minimum(along+18,7-along)/3,0.,1.)[:,None]
    # Hold the eastern joint at the existing grade. Work back from it,
    # limiting the longitudinal drop even where the deck eases into the
    # landward edge. The opening and the access landing share one row.
    for i in reversed(range(len(along)-1)):
        levels[i]=np.minimum(levels[i],levels[i+1]+.141*(along[i+1]-along[i]))
    z+=u*(levels[np.searchsorted(along,lateral),-1]-z[-1])
    return (np.dstack([xy,z]),axis,water-np.maximum(.5,depth+.25),
            np.dstack([main,levels]),along)


def faces(grid,axis,foot,main,along):
    rows=[]
    def quad(kind,a,b,c,d,param=0):
        rows.extend(([*a,kind,*b,param,*c,0],[*a,kind,*c,param,*d,1]))
    def base(p,i):
        return np.r_[p[:2],foot[i]]
    for i,(a,b) in enumerate(zip(grid,grid[1:])):
        heading=10+np.arctan2(axis[i,1],axis[i,0])
        for j in range(len(a)-1):
            quad(20,a[j],a[j+1],b[j+1],b[j],heading)
        for k in (0,-1):
            quad(24,base(a[k],i),base(b[k],i+1),b[k],a[k])
        # Only the exposed river edge carries a collidable parapet.
        if 2<=i<len(grid)-4:
            quad(23,a[0],b[0],b[0]+[0,0,.75],a[0]+[0,0,.75])
    for a,b in zip(grid[0],grid[0,1:]):
        quad(24,base(a,0),base(b,0),b,a)
    soffit=np.array([0,0,.75])
    direction=main[-1,0,:2]-main[0,0,:2]
    heading=10+np.arctan2(direction[1],direction[0])
    for i,(a,b) in enumerate(zip(main,main[1:])):
        for j in range(len(a)-1):
            quad(20,a[j],a[j+1],b[j+1],b[j],heading)
        quad(24,a[0]-soffit,a[-1]-soffit,b[-1]-soffit,b[0]-soffit)
        for k in (0,-1):
            if k==-1 and -2.55<=along[i]<2.15:continue
            quad(24,a[k]-soffit,b[k]-soffit,b[k],a[k])
            if -15<=along[i] and along[i+1]<=-2.55:
                quad(23,a[k],b[k],b[k]+soffit,a[k]+soffit)
    return np.asarray(rows,dtype='<f4').reshape(-1,3,4)


def cook(source,dest,dem,river,delta):
    layout=next(l for l in layouts() if Path(l[-1]).name=='oberland')
    s=Survey(layout,source,dem)
    path=source/layout[-1]/'roadside.bin'
    out=dest/layout[-1]/'roadside.bin'
    if path.resolve()==out.resolve():raise ValueError('Use a staging directory')
    patch=River(river,s)
    bank_controls(s,patch)
    mesh=faces(*shelf(s,patch))
    import shapely as sh
    spans=decks(path)
    if spans is None:raise ValueError('Missing original Oberland crossing catalog')
    overlap=spans.query(sh.polygons(mesh[mesh[:,0,3]==20,:,:2]),predicate='intersects')
    if overlap.size:raise ValueError('Overlapping deck or already cooked')
    if delta.is_file():
        extension=delta_span(s,path,River(delta,s))
        polygons=sh.polygons(extension[extension[:,0,3]==20,:,:2])
        a,b=spans.query(polygons,predicate='intersects')
        if sh.area(sh.intersection(polygons[a],spans.geometries[b])).sum()>.01:
            raise ValueError('Delta bridge overlaps existing support')
        mesh=np.vstack([mesh,extension])
    raw=path.read_bytes()
    count=struct.unpack_from('<I',raw,12)[0]
    block=np.floor(mesh[:,0,:2]/512).astype(int)
    blocks=np.unique(block,axis=0)
    out.parent.mkdir(parents=True,exist_ok=True)
    with out.with_name('roads.bin').open('wb') as f:
        s.pages.tofile(f)
        s.data.tofile(f)
    with out.open('wb') as f:
        f.write(struct.pack('<4sIII',b'RDS1',0,0,count+len(blocks)))
        f.write(raw[16:])
        for xy in blocks:
            tile=mesh[(block==xy).all(axis=1)]
            f.write(struct.pack('<iiI',*xy,len(tile)))
            f.write(tile.tobytes())
    print(out,len(mesh),'additional triangles')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--dest',type=Path,required=True)
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--river',type=Path,default=Path('data/surveys/interlaken.riv'))
    parser.add_argument('--delta',type=Path,default=Path('data/surveys/thun-delta.riv'))
    cook(**vars(parser.parse_args()))
