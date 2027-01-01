"""Refine surface streets after swiss_cities.py and swiss_bridges.py.

Use the unrefined, matching road and deck pair as input. Stage results in
another directory, then run swiss_road_audit.py on that directory. No new
pavement strokes or runtime layers. All coordinates use the atlas WGS84
local metre frame. Missing control heights use DEM1 metres EGM2008.
"""
import argparse
import json
from pathlib import Path
import shutil
import struct

from swiss_bridges import TAGS, Survey, basis, layouts
from swiss_road_audit import decks, measure, ways, LIMITS, profile
from swiss_mountain_review import protected, hairpin_mask
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
from scipy.sparse import csr_matrix, vstack


def grade_rows(xy, tangent, cell, cols, n):
    """Directional derivatives of the uniform cubic tire spline."""
    x,y = ((xy/cell)%1).T
    def derivative(t):
        return np.stack([-.5*(1-t)**2,1.5*t*t-2*t,
                         2*(1-t)-1.5*(1-t)**2,.5*t*t],axis=1)
    def product(a,b):
        return (a[:,None,:]*b[:,:,None]).reshape(-1,16)
    dx = product(derivative(x),np.stack(basis(y),axis=1))/cell[0]
    dy = product(np.stack(basis(x),axis=1),derivative(y))/cell[1]
    def project(u,v):
        values = dx*u[:,None]+dy*v[:,None]
        return csr_matrix((values.ravel(),cols.ravel(),np.arange(0,cols.size+1,16)),
                          shape=(len(cols),n))
    return project(*tangent.T),project(tangent[:,1],-tangent[:,0])


def fit(z, xy, tangent, cell, cols, pair, free):
    """Joint bounded least-squares fit across connected streets.

    Cubic basis derivatives are in m/m. The soft limits leave space for
    sharp curves where imposing a hard grade could move the other lane
    into the embankment. Edge differences regularize the terrain triangles.
    """
    along,across = grade_rows(xy,tangent,cell,cols,len(z))
    diff = along[pair]-along[pair-1]
    a,b = cols[:,5],cols[:,6]
    c = cols[:,9]
    pick = np.unique(a,return_index=True)[1]
    pairs = np.vstack([np.c_[a[pick],b[pick]],np.c_[a[pick],c[pick]]])
    span = np.repeat(cell,len(pick))
    edges = csr_matrix(((np.array([-1.,1.])/span[:,None]).ravel(),
                        pairs.ravel(),np.arange(len(pairs)+1)*2),shape=(len(pairs),len(z)))
    # Squared distance outside each gradient band plus a small dimensional
    # penalty for moving controls away from the surveyed hillside.
    A = vstack([along,across,diff,edges*.5],format='csr')
    limit = np.repeat([.106,.034,.038,.078],[len(xy),len(xy),len(pair),len(pairs)])
    bias = A@z
    A = A[:,free]
    AT = A.T.tocsr()
    # A diagonal upper bound on curvature from the absolute row sums
    # keeps iteration stable for crowded junctions and isolated ends.
    penalty = .00024
    magnitude = abs(A)
    step = 1/(penalty+magnitude.T@(magnitude@np.ones(A.shape[1])))
    del magnitude
    d = trial = np.zeros(A.shape[1])
    for k in range(50):
        slope = A@trial+bias
        residual = slope-np.clip(slope,-limit,limit)
        new = np.clip(trial-step*(penalty*trial+AT@residual),-6.,6.)
        trial = new+(k/(k+3))*(new-d)
        d = new
    result = z.copy()
    result[free] += d
    return result


def controls(s, xy, tangent, pair, fixed, deck):
    cell = s.scale/16384
    stride = s.pages.shape[1]*4
    x,y = np.floor(xy/cell).astype(int).T
    offsets = np.arange(16)%4-1+(np.arange(16)//4-1)*stride
    keys,cols = np.unique((x+y*stride)[:,None]+offsets,return_inverse=True)
    cols = cols.reshape(-1,16).astype(np.int32)
    x,y = keys%stride,keys//stride
    posts = np.c_[x,y]*cell
    page = s.pages[y//4,x//4]
    old = s.data[page*4+4+x%4+4*(y%4)]
    grid = (posts/s.scale+s.origin-s.corner)*s.spacing
    terrain = map_coordinates(s.grid,grid[:,::-1].T,order=1,output=float)/6
    z = np.where((page!=0)&(old!=0),old,terrain)
    # Hold original pavement, reviewed alpine alignments, deck approaches
    # and DEM water posts. Match the full support of the tire spline at decks.
    frozen = s.water(posts)[0].astype(bool)
    if len(fixed):
        frozen |= cKDTree(fixed/cell).query(posts/cell,workers=3,p=np.inf)[0]<2.5
    # Nonzero layers and bridge ways are absent from the surface audit.
    # The actual segment lists also include these and authored approaches.
    key = 4*s.pages[s.pages>0].astype(np.int64)
    if not len(key) or np.max(key)+20>len(s.data):
        raise ValueError('Invalid Swiss road page offset')
    if not np.isfinite(s.data[key]).all():
        raise ValueError('Invalid Swiss road segment count')
    count = s.data[key].astype(int)
    if np.any((count!=s.data[key])|(count<0)|(count>=1024)|(key+20+8*count>len(s.data))):
        raise ValueError('Invalid Swiss road segment count')
    starts = np.cumsum(count)-count
    indices = np.repeat(key+20-8*starts,count)+8*np.arange(count.sum())
    lines = np.unique(s.data[indices[:,None]+np.arange(4)],axis=0)
    if not len(lines) or not np.isfinite(lines).all() or (abs(lines[:,2:])>s.bound).any():
        raise ValueError('Invalid road segment geometry')
    steps = np.maximum(1,np.ceil(np.linalg.norm(lines[:,2:],axis=1)/2).astype(int))
    starts = np.cumsum(steps+1)-(steps+1)
    rep = np.repeat(np.arange(len(lines)),steps+1)
    t = (np.arange(len(rep))-starts[rep])/steps[rep]
    samples = lines[rep,:2]+lines[rep,2:]*t[:,None]
    frozen |= cKDTree(samples/cell).query(posts/cell,p=np.inf,workers=3)[0]<2.23
    if deck is not None:
        import shapely as sh
        vertices = sh.get_coordinates(deck.geometries)
        frozen |= cKDTree(vertices/cell).query(posts/cell,p=np.inf,workers=3)[0]<2.1
    fitted = fit(z,xy,tangent,cell,cols,pair,~frozen)
    dist = cKDTree(xy).query(posts,workers=3)[0]
    t = np.clip((14-dist)/6,0.,1.)
    out = z+(fitted-z)*t*t*(3-2*t)
    write = ~frozen & (t>0) & ((abs(out-z)>.002) | ((old==0)|(page==0)))
    if not np.isfinite(out).all() or np.any(out[write]<=0):
        raise ValueError('Invalid local terrain')
    return x[write],y[write],out[write]


def rail_points(path):
    """Read the two support points of each guardrail after decks() validated RDS1."""
    with path.open('rb') as f:
        _,_,_,count = struct.unpack('<4sIII',f.read(16))
        for _ in range(count):
            _,_,n = struct.unpack('<iiI',f.read(12))
            tile = np.frombuffer(f.read(n*48),'<f4').reshape(n,3,4)
            rails = tile[(tile[:,0,3]==22)&(tile[:,2,3]==0)]
            if len(rails):
                yield rails[:,:2,:2].reshape(-1,2)


def stations(s, deck, roadside):
    with TAGS.open(encoding='utf8') as f:
        bridges = {tuple(sorted((a,b))) for a,b,_,_ in map(json.loads,f)}
    preserve,turns = protected(s)
    with Path(__file__).with_name('swiss_approaches.json').open() as f:
        preserve.update(tuple(sorted((a['abutment'],a['junction']))) for a in json.load(f))
    fixed = list(rail_points(roadside))
    batch,stations,axes,hot,links,masks,check = [],[],[],[],[],[],[]
    def collect():
        ids,xy,run,values,_,valid = measure(s,batch,deck)
        delta = np.vstack([np.diff(p,axis=0) for _,_,p in batch])
        norm = np.linalg.norm(delta,axis=1)
        check.append((xy,delta,run,values,valid.copy(),np.r_[False,(ids[1:]==ids[:-1]) & valid[:-1]]))
        valid &= (norm>.1)&~np.concatenate(masks)
        stations.append(xy[valid])
        axes.append(delta[valid]/norm[valid,None])
        hot.append(xy[valid & (values>LIMITS).any(axis=1)])
        links.append(np.r_[False,(ids[1:]==ids[:-1]) & valid[:-1]][valid])
        batch.clear()
        masks.clear()
    n = 0
    for row in ways(s,bridges,None):
        meta,_,points = row
        if meta[-1]=='main':
            continue
        if meta[2:4] in preserve:
            fixed.append(points)
        else:
            hold = (hairpin_mask(points,row[1]/(len(points)-1))
                    if meta[2:4] in turns else np.zeros(len(points),bool))
            if hold.any():
                fixed.append(points[hold | np.r_[False,hold[:-1]] | np.r_[hold[1:],False]])
            masks.append(hold[:-1]|hold[1:])
            batch.append(row)
            n += len(points)
            if n>=65536:
                collect()
                n = 0
    if batch:
        collect()
    if not hot or not sum(map(len,hot)):
        return None
    xy = np.vstack(stations)
    # Extend each problem area into its neighbours, preserving their slopes
    # in the same objective rather than fitting one street at a time.
    active = cKDTree(np.vstack(hot)).query(xy,workers=3)[0]<32
    link = np.concatenate(links) & np.r_[False,active[:-1]]
    return (xy[active],np.vstack(axes)[active],np.flatnonzero(link[active]),
            np.vstack(fixed) if fixed else []), check


def regressions(atlas, check):
    """Recheck the final mixed DEM/spline, including inactive neighbours."""
    bad = []
    for xy, delta, run, before, valid, link in check:
        norm = np.linalg.norm(delta,axis=1)
        lateral = 1.5*delta[:,::-1]*[1,-1]/np.maximum(norm,1e-8)[:,None]
        a,b,left,right = np.split(profile(atlas,np.vstack(
            [xy-.5*delta,xy+.5*delta,xy-lateral,xy+lateral]))[0],4)
        slope = (b-a)*100/run
        change = np.where(link,np.r_[0,np.diff(slope)],0)
        after = np.abs(np.c_[slope,(right-left)*100/3,change])
        # Slight exceedances can move a few metres when flattening a steep
        # run. Never concentrate a new steep face at the boundary of a fit.
        old = (before/LIMITS).max(axis=1)
        now = (after/LIMITS).max(axis=1)
        mask = valid & (now>np.maximum(1.7,old+.7))
        bad.append(xy[mask])
    return np.vstack(bad)


def write_pack(s, path, x,y,z, check=()):
    """Append plain height-only pages without moving existing segments."""
    pages = s.pages.copy()
    missing = pages[y//4,x//4]==0
    new = np.unique((x[missing]//4)+(y[missing]//4)*pages.shape[1])
    pages.flat[new] = len(s.data)//4+5*np.arange(len(new))
    # Keep the existing float4 offsets and pad to the GPU texture row.
    size = pages.nbytes+s.data.nbytes+80*len(new)
    size += (-size)%65536
    if size-pages.nbytes-s.data.nbytes>10*1024*1024:
        raise ValueError('Additional local grade pages exceed 10 MiB')
    data = np.zeros((size-pages.nbytes)//4,'<f4')
    data[:len(s.data)] = s.data
    slots = pages[y//4,x//4]*4+4+x%4+4*(y%4)
    if check:
        from copy import copy
        candidate = copy(s)
        candidate.pages,candidate.data = pages,data
        old = data[slots].copy()
        posts = np.c_[x,y]*s.scale/16384
        grid = (posts/s.scale+s.origin-s.corner)*s.spacing
        terrain = map_coordinates(s.grid,grid[:,::-1].T,order=1,output=float)/6
        base = np.where(old==0,terrain,old)
        weight = np.ones(len(z))
        for _ in range(5):
            data[slots] = np.where(weight==0,old,base+weight*(z-base))
            points = regressions(candidate,check)
            if not len(points):break
            reach = cKDTree(points).query(posts,workers=3)[0]
            t = np.clip((reach-26)/32,0.,1.)
            weight = np.minimum(weight,t*t*(3-2*t))
        if len(points):
            raise ValueError(f'{s.city}: {len(points)} severe residual changes after fitting')
    else:
        data[slots] = z
    with path.open('wb') as f:
        pages.tofile(f)
        data.tofile(f)
    print(s.city,len(z),'posts',len(new),'new pages',size-pages.nbytes-s.data.nbytes,
          'additional bytes',flush=True)


def cook(layout,source,dest,dem):
    src,root = source/layout[-1],dest/layout[-1]
    if src.resolve()==root.resolve():
        raise ValueError('Stage the reviewed road pair in a separate directory')
    root.mkdir(parents=True,exist_ok=True)
    s = Survey(layout,source,dem)
    deck = decks(src/'roadside.bin')
    rows = stations(s,deck,src/'roadside.bin')
    if rows is not None:
        fit_rows,check = rows
        write_pack(s,root/'roads.bin',*controls(s,*fit_rows,deck),check)
    else:
        shutil.copyfile(src/'roads.bin',root/'roads.bin')
    shutil.copyfile(src/'roadside.bin',root/'roadside.bin')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,default=Path('data'))
    parser.add_argument('--dest',type=Path,default=Path('build/network-grade/stage'))
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--only',choices=[Path(r[-1]).name for r in layouts()])
    args = parser.parse_args()
    for entry in layouts():
        if not args.only or Path(entry[-1]).name==args.only:
            cook(entry,args.source,args.dest,args.dem)
