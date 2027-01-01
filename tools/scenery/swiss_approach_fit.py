"""Refit selected approach corridors in a staged Swiss road atlas.

Run after swiss_local_grades.py. WGS84 sites and OSM way endpoints in the
review list select support only. Elevations come from the atlas (m EGM2008).
Preserve no-data and deck end supports, including adjacent lanes.
"""
import argparse
import csv
import json
import shutil
from pathlib import Path
import sys
sys.path[:0]=["build/taxi-tools","deps/python"]
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse import csr_matrix, vstack
from swiss_local_grades import (ways, decks, measure, TAGS, Survey, basis, layouts,
                               write_pack, rail_points, grade_rows)


def solve(z, free, terms):
    """Minimise squared excess slopes and displacement of control posts."""
    matrix=vstack([a.multiply(np.asarray(w).reshape(-1,1)) for a,_,w in terms],format='csr')
    limit=np.concatenate([np.broadcast_to(b*w,(a.shape[0],)) for a,b,w in terms])
    bias=matrix@z
    a=matrix[:,free]
    active=a.getnnz(axis=1)>0
    a=a[active]
    limit,bias=limit[active],bias[active]
    trans=a.T.tocsr()
    penalty=.000012
    mag=abs(a)
    step=1/(penalty+mag.T@(mag@np.ones(a.shape[1])))
    prev=trial=np.zeros(a.shape[1])
    for k in range(1400):
        value=bias+a@trial
        d=np.clip(trial-step*(penalty*trial+trans@(value-np.clip(value,-limit,limit))),-6,6)
        trial=d+(k/(k+3))*(d-prev)
        prev=d
    result=z.copy()
    result[free]+=prev
    return result


def fit(s, rows, mesh, fixed, tags, river):
    sites=cKDTree((np.array([[float(r['lon']),float(r['lat'])] for r in rows])-s.origin)*s.scale)
    chosen={(int(r['node_a']),int(r['node_b'])) for r in rows}
    batch=list(ways(s,tags,None))
    xy=np.vstack([p for _,_,p in batch])
    near=sites.query(xy,distance_upper_bound=125,workers=3)[0]<125
    batch=[batch[i] for i in np.unique(np.repeat(np.arange(len(batch)),[len(p) for _,_,p in batch])[near])]
    with Path(__file__).with_name('swiss_approaches.json').open() as f:
        preserve={tuple(sorted((r['abutment'],r['junction']))) for r in json.load(f)}
    fixed.extend(p for meta,_,p in batch if meta[2:4] in preserve)
    ids,centres,run,_,_,valid=measure(s,batch,mesh)
    active=valid & (sites.query(centres)[0]<115)
    target=np.array([meta[2:4] in chosen for meta,_,_ in batch])[ids[active]]
    points=np.vstack([p for _,_,p in batch])
    i=(np.arange(len(ids))+ids)[active]
    run=run[active]
    p,q=points[i],points[i+1]
    direction=(q-p)/np.maximum(.01,np.linalg.norm(q-p,axis=1))[:,None]
    side=direction[:,::-1]*[1.5,-1.5]
    centre=centres[active]
    cell=s.scale/16384
    # Explicitly constrain both triangulated visual pavement and tire
    # spline on every primary chord, including the ground below decks.
    page_xy=np.argwhere(s.pages>0)[:,::-1]
    page_xy=page_xy[sites.query((page_xy*4+2)*cell,distance_upper_bound=140)[0]<140]
    addr=s.pages[page_xy[:,1],page_xy[:,0]]*4
    counts=s.data[addr].astype(int)
    start=np.cumsum(counts)-counts
    seg=np.repeat(addr+20-start*8,counts)+8*np.arange(sum(counts))
    lines=np.unique(s.data[seg[:,None]+np.arange(4)].astype(float),axis=0)
    lengths=np.linalg.norm(lines[:,2:],axis=1)
    parts=np.ceil(lengths/3).astype(int)
    idx=np.repeat(np.arange(len(lines)),parts)
    f=(np.arange(len(idx))-(np.cumsum(parts)-parts)[idx])/parts[idx]
    begin=lines[idx,:2]+lines[idx,2:]*f[:,None]
    end=begin+lines[idx,2:]/parts[idx,None]
    keep=sites.query(begin,distance_upper_bound=115)[0]<115
    distances=lengths[idx[keep]]/parts[idx[keep]]
    samples=np.vstack([p,q,centre-side,centre+side,centre,begin[keep],end[keep]])
    uv=samples/cell
    x,y=np.floor(uv).astype(int).T
    stride=4*s.pages.shape[1]
    offsets=np.arange(16)%4-1+(np.arange(16)//4-1)*stride
    keys,cols=np.unique((x+y*stride)[:,None]+offsets,return_inverse=True)
    cols=cols.reshape(-1,16)
    x,y=keys%stride,keys//stride
    posts=np.c_[x,y]*cell
    page=s.pages[y//4,x//4]
    z=s.data[4*page+4+x%4+4*(y%4)].astype(float)
    z[page==0]=0
    wet=s.water(posts)[0].astype(bool)
    if river is not None:
        from swiss_bridges import River
        valid,water,_,_=River(river,s).sample(posts)
        wet=np.where(valid,water,wet)
    free=(page>0)&(z>0)&(sites.query(posts)[0]<90)&~wet
    if fixed:
        free &= cKDTree(np.vstack(fixed)/cell).query(posts/cell,p=np.inf)[0]>2.05
    valid_post=(page>0)&(z>0)
    complete=valid_post[cols[:5*len(p)]].all(axis=1).reshape(5,-1).all(axis=0)
    u,v=uv.T%1
    weight=np.stack(basis(u),axis=1)[:,None,:]*np.stack(basis(v),axis=1)[:,:,None]
    matrix=csr_matrix((weight.ravel(),cols.ravel(),np.arange(len(cols)+1)*16),shape=(len(uv),len(z)))
    # Missing posts substitute the DEM1 height under each query.
    from scipy.ndimage import map_coordinates
    grid=(samples/s.scale+s.origin-s.corner)*s.spacing
    raw=map_coordinates(s.grid,grid[:,::-1].T,order=1,output=float)/6
    fallback=(matrix@(~valid_post).astype(float))*raw
    n=len(p)
    along=(matrix[n:2*n]-matrix[:n]).multiply(1/run[:,None]).tocsr()
    across=(matrix[2*n:3*n]-matrix[3*n:4*n])/3
    pair=np.flatnonzero((np.diff(i)==1))+1
    diff=along[pair]-along[pair-1]
    strength=np.where(target,9.,1.)

    ga,gc=grade_rows(centre,direction,cell,cols[4*n:5*n],len(z))
    terms=[(ga,.126,strength*.6*complete),(gc,.064,strength*.6*complete)]
    # Preserve the visual triangle slopes in the primary road atlas.
    for dx,dy in [(1,0),(0,1),(1,1),(-1,1)]:
        k=keys+dx+dy*stride
        j=np.minimum(len(z)-1,np.searchsorted(keys,k))
        a=np.flatnonzero((keys[j]==k)&valid_post&valid_post[j])
        b=j[a]
        edges=csr_matrix((np.tile([-1.,1.],len(a)),np.c_[a,b].ravel(),2*np.arange(len(a)+1)),shape=(len(a),len(z)))
        terms.append((edges/np.linalg.norm(cell*[dx,dy]),.115,.14))
    upper=u+v>1
    tri=np.zeros((len(cols),16))
    tri[:,6]=np.where(upper,1-v,u)
    tri[:,9]=np.where(upper,1-u,v)
    tri[np.arange(len(cols)),5+5*upper]=abs(1-u-v)
    visual=csr_matrix((tri.ravel(),cols.ravel(),np.arange(len(cols)+1)*16),shape=matrix.shape)
    support=matrix[5*n:]
    tri_support=visual[5*n:]
    terms.append((support-tri_support,.078,8.))
    for m in (matrix,visual):
        a=(m[5*n+len(distances):]-m[5*n:5*n+len(distances)]).multiply(1/distances[:,None]).tocsr()
        a.eliminate_zeros()
        terms.append((a,.14,12.))
    from scipy.sparse import hstack
    def affine(a,offset):
        return hstack([a,csr_matrix(offset[:,None])],format='csr')
    terms=[(affine(a,np.zeros(a.shape[0])),b,w) for a,b,w in terms]
    for m in (support,tri_support):
        terms.append((affine(m,-(m@z)),.20,10.))
    dz=(fallback[n:2*n]-fallback[:n])/run
    dc=(fallback[2*n:3*n]-fallback[3*n:4*n])/3
    terms.extend([(affine(along,dz),.108,strength*1.3),(affine(across,dc),.063,strength*1.5),
                  (affine(diff,dz[pair]-dz[pair-1]),.05,strength[pair])])
    out=solve(np.r_[z,1.],np.r_[free,False],terms)[:-1]
    movement=max(np.max(np.abs(m@(out-z))) for m in (support,tri_support))
    if not np.isfinite(out).all() or movement>.30 or (out[free]<=0).any():
        raise ValueError(f'{s.city}: invalid post height or primary movement above 30 cm')
    print('main max movement',movement)
    use=free&(abs(out-z)>.0001)
    print(s.city,len(p),target.sum(),sum(use),np.max(abs(out-z)),flush=True)
    return x[use],y[use],out[use]


def cook(args):
    with Path(__file__).with_name('swiss_approach_sites.csv').open() as f:
        sites=list(csv.DictReader(f))
    with TAGS.open(encoding='utf8') as f:
        tags={tuple(sorted((a,b))) for a,b,t,w in map(json.loads,f)}
    for layout in layouts():
        name=Path(layout[-1]).name
        src,dst=args.source/layout[-1],args.dest/layout[-1]
        if src.resolve()==dst.resolve():raise ValueError('Stage in a separate directory')
        dst.mkdir(exist_ok=True,parents=True)
        rows=[r for r in sites if r['pack']==name]
        if rows:
            s=Survey(layout,args.source,args.dem)
            mesh=decks(src/'roadside.bin')
            fixed=list(rail_points(src/'roadside.bin'))
            for _,width,line in json.loads((args.reports/(name+'-spans.json')).read_text()):
                for i,j in [(0,1),(-1,-2)]:
                    p=np.asarray(line[i][:2])
                    a=p-np.asarray(line[j][:2])
                    fixed.append(p+np.linspace(-width,width,11)[:,None]*a[::-1]*[1,-1]/np.linalg.norm(a))
            write_pack(s,dst/'roads.bin',*fit(s,rows,mesh,fixed,tags,args.river))
        else:
            shutil.copyfile(src/'roads.bin',dst/'roads.bin')
        shutil.copyfile(src/'roadside.bin',dst/'roadside.bin')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,default=Path('build/network-grade/guarded'))
    parser.add_argument('--dest',type=Path,default=Path('build/network-grade/focus'))
    parser.add_argument('--reports',type=Path,default=Path('build/swiss-cities'))
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--river',type=Path,default=Path('data/surveys/interlaken.riv'))
    cook(parser.parse_args())
