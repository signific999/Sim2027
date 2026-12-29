"""Static station lightmaps. Run after the geometry cooks; no ray tracer is needed at runtime."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'build/light-tools'))
import numpy as np
from scipy.spatial import cKDTree
from embreex.rtcore_scene import EmbreeScene
from embreex.mesh_construction import TriangleMesh
from time import perf_counter
import math

def cushion(quad,x,y,z,w,d,h,col,rot=0):
    """Rolled upholstery with a recessed welt, inside the original collision envelope."""
    cr,sr=math.cos(rot),math.sin(rot)
    r=min(.094,w*.32,d*.32,h*.42)
    seam=tuple(k*.61 for k in col[:3])+col[3:]
    last=None
    for offset,inset in [(-h/2,.81),(-h/2+.29*r,.22),(-h/2+.78*r,0),
                         (.08*h,0),(.08*h+.006,.054),(h/2-.61*r,0),
                         (h/2-.18*r,.31),(h/2,.81)]:
        ring=[]
        for k,(sx,sy) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]):
            for j in range(3):
                a=math.pi*(k*.5+j*.25)
                u=sx*(w/2-r)+r*(1-inset)*math.cos(a)
                v=sy*(d/2-r)+r*(1-inset)*math.sin(a)
                ring.append((x+cr*u-sr*v,y+sr*u+cr*v,z+offset))
        for i in range(len(ring)):
            if last:quad(last[i-1],last[i],ring[i],ring[i-1],seam if inset==.054 else col)
            if abs(offset)==h/2:
                a,b=ring[i-1],ring[i]
                if offset<0:a,b=b,a
                quad((x,y,z+offset),a,b,b,col)
        last=ring

W=4096
H=2048
def length(v):return np.linalg.norm(v,axis=-1)
def dot(a,b):return np.einsum('ij,ij->i',a,b)
def unit(v):return v/np.maximum(length(v)[:,None],1.e-7)

def faces(v,mask):
    # Join the two triangles emitted by quad(), preserving clipped single triangles.
    same=np.all(v[:-1,0,:3]==v[1:,0,:3],axis=1)&np.all(v[:-1,2,:3]==v[1:,1,:3],axis=1)
    same&=np.all(v[:-1,0,3:6]==v[1:,0,3:6],axis=1)&mask[:-1]&mask[1:]
    same[1:] &= ~same[:-1].copy()
    pair=np.r_[same,False]
    ids=np.where(mask&~np.r_[False,same])[0]
    paired=pair[ids]
    q=v[ids,:,:3]
    q=np.concatenate([q,v[ids+paired.astype(int),2:3,:3]],axis=1)
    # Use the longer edge as first axis for triangles. Allocate the bounding rectangle.
    p=q[:,0]
    n=v[ids,0,3:6]
    edge=q[:,1]-p
    U=unit(edge)
    V=unit(np.cross(n,U))
    coord=np.stack([np.einsum('ijk,ik->ij',q-p[:,None],axis) for axis in [U,V]],axis=-1)
    lo=coord.min(axis=1)
    size=coord.max(axis=1)-lo
    start=p+U*lo[:,0:1]+V*lo[:,1:]
    return ids,paired,start,U,V,n,size,coord-lo[:,None]

def fixture_cloud(v,area):
    # Stratify long linear luminaires and merge coincident back faces.
    idx=np.where((v[:,0,11]==-13)&(area>.012))[0]
    q=v[idx,:,:3]
    center=q.mean(axis=1)
    ok=(center[:,2]>-4.1)&(abs(center[:,0])<255)
    q=q[ok];idx=idx[ok]
    a=q[:,0];b=q[:,1];c=q[:,2]
    points=[]
    for x,y,z in [(a,b,c),(b,c,a),(c,a,b)]:
        points.append(.66*x+.17*(y+z))
    p=np.concatenate(points)
    cells=np.floor(p*1.35).astype(int)
    _,order,inv=np.unique(cells,axis=0,return_index=True,return_inverse=True)
    inv=inv.ravel()
    weights=np.tile(area[idx]/3,3)
    total=np.bincount(inv,weights)
    centers=np.stack([np.bincount(inv,weights*k)/total for k in p.T],axis=1)
    return centers.astype('f4'),np.clip(total**.55,.106,1.75).astype('f4')

def distant_mesh(path,counts,v,mars):
    """Thin whole connected features, keeping the station's original ENU frame."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    group=np.repeat(np.arange(len(counts)),counts//3)
    exterior=[0,2,3,4,5] if mars else [0,2,3,4,5,42,43,44,45]
    mesh=v[np.isin(group,exterior)]
    p=mesh[:,:,:3]
    # Weld positions only for feature selection. Retain original shading splits.
    points,idx=np.unique(np.round(p.reshape(-1,3),4),axis=0,return_inverse=True)
    tri=idx.reshape(-1,3)
    edges=coo_matrix((np.ones(2*len(tri)),(tri[:,0].repeat(2),tri[:,1:].ravel())),
                     shape=(len(points),len(points)))
    num,labels=connected_components(edges,directed=False)
    bounds=np.full((num,3),np.inf)
    top=-bounds
    np.minimum.at(bounds,labels,points)
    np.maximum.at(top,labels,points)
    size=top-bounds
    keep=(size.max(axis=1)>=1.35)&(top[:,2]>=0)
    # Keep the curbs, landing targets and tile beds, even where panel clipping
    # split them into many short pieces.
    if not mars:
        keep|=(bounds[:,0]<-200)&(top[:,0]>-280)&(top[:,2]>=0)
    opaque=mesh[keep[labels[tri[:,0]]]]
    glass=v[group==1]
    assert 0<len(opaque)<len(mesh) and len(glass)
    with path.with_suffix('.lod').open('wb') as out:
        np.array([3*len(opaque),3*len(glass)],'<u4').tofile(out)
        for batch in (opaque,glass):
            batch[:,:,6:8]=0 # No near-field light atlas at orbital distances.
            batch.tofile(out)
    print(path,'distant triangles',len(opaque)+len(glass),'of',len(v))

def bake(mars):
    name='meridian' if mars else 'copernicus'
    path=Path('data')/('mars' if mars else 'moon')/(name+'.mesh')
    count=10 if mars else 48
    raw=bytearray(path.read_bytes())
    counts=np.frombuffer(raw,'<u4',count=count)
    v=np.frombuffer(raw,'<f4',offset=4*count).reshape(-1,3,12)
    v[:,:,6:8]=0
    group=np.repeat(np.arange(count),counts//3)
    static=np.isin(group,[0,6,7,8,9] if mars else [0,42,46,47])
    P=v[:,:,:3]
    area=length(np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]))*.5
    opaque=static&(v[:,0,11]!=-13)
    lamps,power=fixture_cloud(v,area)
    tree=cKDTree(lamps)
    scene=EmbreeScene()
    geometry=TriangleMesh(scene,np.ascontiguousarray(P[opaque&(area>1.e-6)]))
    ids,paired,p,u,w,n,size,coord=faces(v,opaque)
    x,y,z=p.T
    if mars:
        primary=(abs(x)<17)&(abs(y)<17) | (abs(abs(x)-72)<15)&(y< -9)&(y> -43)
        rate=np.where(primary,9.,np.where(z<0,5.,1.6))
    else:
        primary=(abs(x)<14)&(abs(y)<21) | (abs(x-85)<18)&(abs(y)<57)
        rate=np.where(primary,8.,np.where((z<0)|(group[ids]==46),4.5,1.4))
    ok=(size.min(axis=1)>.045)&(size.prod(axis=1)>.028)
    # A texture per site. Keep 2D bilinear footprints within each island, even at grazing angles.
    scale=1
    for _ in range(10):
        dims=np.clip(np.ceil(size*rate[:,None]*scale)+1,2,330).astype(int)
        order=np.where(ok)[0]
        order=order[np.argsort(-dims[order,1],kind='stable')]
        xy=np.zeros_like(dims)
        X=Y=row=0
        for i in order:
            a,b=dims[i]
            if X+a>W:X=0;Y+=row;row=0
            xy[i]=X,Y;X+=a;row=max(row,b)
        if Y+row<=H:break
        scale*=.9
    assert Y+row<=H
    uv=((xy[:,None]+.53)+coord/np.maximum(size[:,None],1.e-6)*(dims[:,None]-1.06))/[W,H]
    # Sign of U flags surfaces exposed to the sky. Include glass as a dust barrier.
    shell=EmbreeScene()
    shellMesh=TriangleMesh(shell,np.ascontiguousarray(P[(opaque|(group==1))&(area>1.e-6)]))
    center=P[ids].mean(axis=1)+n*.012
    up=np.zeros_like(center)
    up[:,2]=1
    exposed=(shell.run(center,up,query='DISTANCE')>80)&(n[:,2]>-.1)&(center[:,2]>-.2)
    uv[exposed,:,0]*=-1
    v[ids[ok],:,6:8]=uv[ok,:3]
    both=ok&paired
    v[ids[both]+1,:,6:8]=uv[both][:,[0,2,3]]
    atlas=np.zeros((H,W,2),'u1')
    rng=np.random.default_rng(8312)
    cum=np.cumsum(dims[order].prod(axis=1))
    print(name,'samples',cum[-1],'scale',scale,'emitters',len(lamps),flush=True)
    start=perf_counter()
    first=0
    while first<len(order):
        end=np.searchsorted(cum,cum[first]+92000)
        chosen=order[first:end]
        first=end
        total=dims[chosen].prod(axis=1)
        i=np.repeat(chosen,total)
        k=np.arange(len(i))-np.repeat(np.cumsum(total)-total,total)
        a=k%dims[i,0];b=k//dims[i,0]
        st=(np.stack([a,b],axis=1)/(dims[i]-1)).astype('f4')
        inset=np.minimum(.021,size[i]*.13)
        st=inset+(size[i]-2*inset)*st
        N=n[i];U=u[i];V=w[i]
        pos=p[i]+U*st[:,:1]+V*st[:,1:]+N*.016
        # Cosine hemisphere, near-field visibility plus broader room-scale occlusion.
        rot=rng.random(len(pos),dtype='f4')*6.2831853
        ao=np.zeros(len(pos),'f4')
        samples=24
        for j in range(samples):
            theta=rot+j*2.39996323
            r=math.sqrt((j+.5)/samples)
            direction=N*math.sqrt(1-r*r)+(U*np.cos(theta)[:,None]+V*np.sin(theta)[:,None])*r
            d=scene.run(pos,direction,query='DISTANCE')
            ao+=.51*np.maximum(0,1-d*.52)**2+.49*np.maximum(0,1-d*2.4)**2
        ao/=samples
        lux=np.zeros(len(pos),'f4')
        near=tree.query(pos,k=10,workers=4)[1]
        for j in range(near.shape[1]):
            source=near[:,j]
            delta=lamps[source]-pos
            d=length(delta)
            L=unit(delta)
            cos=dot(N,L)
            good=(cos>.005)&(d<13)
            dist=scene.run(pos[good],L[good],query='DISTANCE') if good.any() else np.zeros(0)
            visible=dist>d[good]-.19
            lux[good]+=visible*power[source[good]]*cos[good]/(.94+d[good]**2)
        # Small, island-clamped five-tap denoise. Avoid bleeding across room partitions.
        data=np.stack([ao,1-np.exp(-lux*1.4)],axis=1)
        idx=np.arange(len(i))
        nb=np.stack([idx-(a>0),idx+(a+1<dims[i,0]),idx-(b>0)*dims[i,0],idx+(b+1<dims[i,1])])
        data=data*.52+data[nb].mean(axis=0)*.48
        atlas[xy[i,1]+b,xy[i,0]+a]=np.clip(data*255+.5,0,255).astype('u1')
    atlas.tofile(path.with_suffix('.rg'))
    path.write_bytes(raw)
    distant_mesh(path,counts,v,mars)
    print(name,'baked seconds',round(perf_counter()-start,2),flush=True)

if __name__=='__main__':
    for name in sys.argv[1:] or ['moon','mars']:
        if name not in ('moon','mars'):raise ValueError(name)
        bake(name=='mars')

