"""Cook supplemental Utah drivable-road pages from the roads.py OSM graph.

Run from the simulator root. Segments use the Utah atlas metre frame.
Directories cover 1/8 degree per axis, without rebasing original coordinates.
"""
import argparse
import gzip
import json
from pathlib import Path
import xml.etree.ElementTree as ET

import sys
sys.path[:0]=["build/taxi-tools","deps/python"]
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree

ORIGIN = np.array([-112.03125, 40.1875])
SCALE = np.array([84900., 111060.])
TILE = SCALE / 4096
SIDE = 512
SOURCE = Path("build/utah-roads.json.gz")
OUT = Path("data/utah-roads")
# Extraction envelopes (west, south, east, north), degrees. These are
# offline content choices for named routes, never runtime selectors.
CORRIDORS = {
    "I 15": (-112.25, 39.67, -111.4, 41.60),
    "I 80": (-114.1, 40.5, -111.36, 40.95),
    "I 84": (-112.1, 40.92, -111.46, 41.36),
    "US 89": (-112.2, 40.84, -111.32, 41.9999),
    "US 91": (-112.15, 41.43, -111.68, 41.88),
    "US 189": (-111.72, 40.18, -111.31, 40.77),
    "US 40": (-111.56, 40.42, -111.28, 40.77),
    "SR 36": (-112.55, 40.38, -112.15, 40.8),
    "SR 39": (-112.08, 41.15, -111.71, 41.35),
}
FIELDS = "KBMC KSPK 42U KTVY KENV KOGD KLGU KHCR KBTF KSVR KPVU KSLC".split()
MAJOR = {"motorway", "trunk", "primary", "secondary", "tertiary"}


def centres():
    for code in FIELDS:
        runway = ET.parse("airports/"+code+"/Airport.xml").find("Runway")
        a, b = runway.find("Start"), runway.find("End")
        yield tuple((float(a.get(k))+float(b.get(k)))/2 for k in ("Lon", "Lat"))


def selected():
    airports = list(centres())
    with gzip.open(SOURCE, "rt", encoding="utf8") as roads:
        for line in roads:
            kind, one, name, ref, lanes, surf, layer, pts = json.loads(line)
            _, x, y = pts[0]
            if not (-114.15 < x < -111.15 and 39.58 < y < 42.05):
                continue
            if surf in ("dirt", "gravel", "unpaved", "compacted", "ground", "sand", "grass"):
                continue
            road = kind.removesuffix("_link")
            primary = road in MAJOR
            raised = bool({"I 80","I 15","US 89","US 91"}.intersection(ref.split(";")))
            corridor = any(w <= x <= e and s <= y <= n for key in ref.split(";")
                           if key in CORRIDORS for w,s,e,n in [CORRIDORS[key]])
            if not corridor:
                if road == "motorway" and kind.endswith("_link"):
                    corridor = any(w <= x <= e and s <= y <= n for w,s,e,n in list(CORRIDORS.values())[:3])
                radius = 6500 if primary or "airport" in name.lower() else 1600
                if not corridor and not any(((x-a)*84900)**2+((y-b)*111060)**2 < radius**2 for a,b in airports):
                    continue
            count = min(6,max(1,int(lanes))) if lanes.isdigit() else (1 if one else 2)
            width = max(count*1.8+(.95 if primary else .28), 2.25 if one else 3.25)
            code = (count if one else -count) if primary else 0
            p = (np.array([q[1:] for q in pts])-ORIGIN)*SCALE
            delta = np.diff(p, axis=0)
            lengths = np.hypot(*delta.T)
            keep = lengths > .1
            if keep.any():
                yield np.column_stack((p[:-1][keep],delta[keep],np.full(keep.sum(),width),
                                       np.full(keep.sum(),code),np.r_[0.,lengths.cumsum()[:-1]][keep],
                                       np.full(keep.sum(),int(surf=="concrete")),np.full(keep.sum(),raised)))


def segments():
    raw = np.vstack(list(selected()))
    length = np.hypot(raw[:,2],raw[:,3])
    steps = np.ceil(length/12).astype(int)
    merged = np.repeat(raw,steps,axis=0)
    t = np.arange(len(merged))-np.repeat(steps.cumsum()-steps,steps)
    merged[:,2:4] /= np.repeat(steps,steps)[:,None]
    merged[:,:2] += t[:,None]*merged[:,2:4]
    merged[:,6] += t*np.hypot(merged[:,2],merged[:,3])
    print(len(merged),"segments",round(length.sum()/1000),"km before excluding legacy pages",flush=True)
    return merged


def bins(data):
    start = data[:,:2]
    end = start + data[:,2:4]
    pad = data[:,4:5]+4
    lo = np.floor((np.minimum(start,end)-pad)/TILE).astype(int)
    hi = np.floor((np.maximum(start,end)+pad)/TILE).astype(int)
    n,m = (hi-lo+1).T
    size = n*m
    ids = np.repeat(np.arange(len(data)),size)
    sub = np.arange(len(ids))-(size.cumsum()-size)[ids]
    x,y = lo[ids].T
    x += sub%n[ids]
    y += sub//n[ids]
    return x,y,ids


# Patch centres use the same grid, survey precedence and edge blend as World::rawHeight.
class Elevation:
    def __init__(self):
        self.survey = np.memmap('data/slc.bin','<i2','r',shape=(10240,12288))
        self.world = np.memmap('data/earth/76.bin','<i2','r',shape=(3600,3600))
        # Only coarse lakes outside the regional mask. A map of the water
        # codes in tile 76 avoids projecting pavement onto broad lakes.
        self.lakes = np.zeros((3600,3600),'<f4')
        runs = np.memmap('data/hydrolakes.bin','<i4','r').reshape(-1,5)
        subset = runs[np.searchsorted(runs[:,0],10800):np.searchsorted(runs[:,0],14400)]
        for y,x,end,code,lake in subset[(subset[:,1]<18000)&(subset[:,2]>14400)]:
            self.lakes[y-10800,max(0,x-14400):end-14400] = 1278.625 if lake==67 else (code-4000)/4

    def sample(self,p,water=False,level_only=False):
        lon,lat = (p/SCALE+ORIGIN).T
        x,y = (lon+120)*240,(45-lat)*240
        if x.min()<1 or y.min()<1 or x.max()>3599 or y.max()>3599:
            raise ValueError("Road beyond available DEM")
        h = map_coordinates(self.world,[y-.5,x-.5],order=1,output=float)
        u,v = (lon+112.5)/1.25,(41-lat)/.95
        edge = np.minimum(np.minimum(u,1-u),np.minimum(v,1-v))
        t = np.clip((edge-.001)/.034,0,1)
        idx = t>0
        if idx.any():
            z = map_coordinates(self.survey,[v[idx]*10240-.5,u[idx]*12288-.5],order=1,output=float)/8
            h[idx] += (z-h[idx])*t[idx]**2*(3-2*t[idx])
        if water or level_only:
            level = self.lakes[y.astype(int),x.astype(int)]
            if level_only:return np.where(t==0,level,0)
            return (level>0)&(h<level+5)&(t==0)
        return h


def bounded_profile(p, heights, road_class, floor):
    # Enforce a longitudinal grade on the OSM graph, including across
    # way splits. Two shortest-path envelopes give the lowest and highest
    # profiles respecting every grade constraint. Their average avoids a
    # systematic cut or fill bias on steep, coarse valley DEM samples.
    key = np.rint(p*100).astype(np.int64)
    _, pos, node = np.unique(key[:,0]*100000000+key[:,1],return_index=True,return_inverse=True)
    node = node.ravel()
    a,b = node.reshape(-1,3)[:,:2].ravel(), node.reshape(-1,3)[:,1:].ravel()
    limit = np.repeat(np.where(road_class!=0,.063,.105),2)
    distance = np.linalg.norm(p[pos[a]]-p[pos[b]],axis=1)*limit
    n = len(pos)
    i = np.r_[a,b,np.full(n,n)]
    j = np.r_[b,a,np.arange(n)]
    base = heights[pos]
    def envelope(h):
        graph = csr_matrix((np.r_[distance,distance,h],(i,j)),shape=(n+1,n+1))
        return dijkstra(graph,indices=n)[:n]
    result = (envelope(base)+5000.-envelope(5000.-base))*.5
    # Propagate the road embankment floor back along the same network
    # to avoid an abrupt transition at a water-cell boundary.
    np.maximum.at(result,node,floor)
    return (5000.-envelope(5000.-result))[node]


def protected_pages(legacy):
    """Read-only original offsets remain valid for cuts, crossings and raised spans."""
    import struct
    protected = np.zeros((2816,2816),bool)
    with Path('data/roadside.bin').open('rb') as f:
        tag,cuts,walks,tiles = struct.unpack('<4sIII',f.read(16))
        if tag!=b'RDS1':
            raise ValueError('Expected RDS1 Utah roadside')
        refs = []
        for count,stride in [(cuts,17),(walks,5)]:
            refs.extend(np.fromfile(f,'<u4',count*stride).reshape(count,stride)[:,0])
        if refs:
            protected |= np.isin(legacy[:2816**2].reshape(2816,2816),refs)
        for _ in range(tiles):
            _,_,n = struct.unpack('<iiI',f.read(12))
            triangles = np.fromfile(f,'<f4',n*12).reshape(n,3,4)
            decks = triangles[triangles[:,0,3]==20,:,:2]
            # Reserve a 32 m guard including neighbouring segment copies.
            lo = np.floor((decks.min(axis=1)-32)/TILE).astype(int)
            hi = np.floor((decks.max(axis=1)+32)/TILE).astype(int)
            for (x,y),(i,j) in zip(lo,hi):
                protected[max(0,y):j+1,max(0,x):i+1] = True
    return protected


def extra_segments(data,ids,counts,keys,old,original,blocked):
    """Keep existing page geometry first. Reject redundant centreline copies."""
    pages = np.repeat(keys,counts[keys])
    use = ~blocked[pages]
    # Match each new midpoint against legacy pavement segments in the
    # same page. An actual crossing is not a redundant parallel lane.
    both = np.flatnonzero(use & (old[pages]>0))
    for chunk in range(0,len(both),16384):
        current = both[chunk:chunk+16384]
        offsets = old[pages[current]]
        n = original[offsets].astype(int)
        rows = np.repeat(np.arange(len(n)),n)
        target = current[rows]
        steps = np.arange(len(rows))-(n.cumsum()-n)[rows]
        source = original[(offsets[rows]+20+8*steps)[:,None]+np.arange(8)]
        proposed = data[ids[target]]
        vec = source[:,2:4]
        d = proposed[:,:2]+.5*proposed[:,2:4]-source[:,:2]
        length2 = np.sum(vec*vec,axis=1)
        t = np.clip(np.sum(d*vec,axis=1)/length2,0,1)
        near = np.linalg.norm(d-t[:,None]*vec,axis=1)<source[:,4]
        parallel = np.sum(vec*proposed[:,2:4],axis=1)**2 > .88*length2*np.sum(proposed[:,2:4]**2,axis=1)
        use[target[near & parallel]] = False
    count = np.bincount(pages[use],minlength=len(counts))
    return ids[use],count,count.cumsum()-count


def build(data,output):
    dem = Elevation()
    centres = data[:,:2]+.5*data[:,2:4]
    wet = dem.sample(centres,water=True)
    levels = dem.sample(centres,level_only=True)
    # Only mapped through highways across shallow, coarse lake cells are
    # raised. Keep deep water and unrelated wetland roads out of this cook.
    embank = (data[:,8]>0)&(levels>0)&(dem.sample(centres)>=levels-1.5)
    skip = wet&~embank
    print("Skipped",int(skip.sum()),"wet segments; raised",int((wet&embank).sum()),flush=True)
    # The global water test accepts terrain within 5 m of lake level.
    # Leave a metre of allowance for spline and lattice interpolation.
    floor = np.repeat(np.where(embank,levels+6.,0.)[~skip],3)
    data = data[~skip,:8]
    x,y,ids = bins(data)
    # Sort with a signed, collision-free key and build sparse grade support.
    stride = 65536
    def encode(x,y):
        return y*stride+x+32768
    def decode(k):
        return k%stride-32768,k//stride
    order = encode(x,y).argsort(kind='stable')
    binsorted,starts,counts = np.unique(encode(x[order],y[order]),return_index=True,return_counts=True)
    ids = ids[order]
    # One extra page is enough for the 12 m grade blend.
    keys = np.unique((binsorted[:,None]+np.array([a+b*stride for a in (-1,0,1) for b in (-1,0,1)])).ravel())
    x,y = decode(keys)
    index = np.searchsorted(binsorted,keys).clip(max=len(binsorted)-1)
    count = np.where(binsorted[index]==keys,counts[index],0)
    if count.max()>=1024:
        raise ValueError("Too many segments on a road page")
    # The base directory and all offsets referenced by roadside.bin stay intact.
    legacy = np.memmap("data/roads.bin","<u4","r")
    original = legacy[2816**2:].view("<f4")
    old = np.zeros(len(keys),dtype=int)
    mask = (x>=0)&(x<2816)&(y>=0)&(y<2816)
    old[mask] = legacy[y[mask]*2816+x[mask]].astype(int)*4
    protected = protected_pages(legacy)
    blocked = np.zeros(len(keys),bool)
    blocked[mask] = protected[y[mask],x[mask]]
    blocked |= (old!=0)&np.any(original[old[:,None]+np.arange(1,4)]!=0,axis=1)
    ids,count,starts = extra_segments(data,ids,count,np.flatnonzero(count),old,original,blocked)
    include = ~blocked&((old==0)|(count>0))
    previous = np.where(old>0,original[old],0).astype(int)
    if np.any((previous+count)[include]>=1024):
        raise ValueError("Merged page exceeds segment budget")
    ix = np.flatnonzero(include)
    group = encode(x[ix]//SIDE,y[ix]//SIDE)
    order = group.argsort(kind="stable")
    groups,first = np.unique(group[order],return_index=True)
    tiles = list(zip(*decode(groups)))
    output.mkdir(parents=True,exist_ok=True)
    catalog = "".join(f"{a} {b}\n" for a,b in sorted(tiles))
    print(len(groups),"regions",len(ix),"pages",flush=True)
    # Grade the centre of each short chord, then blend its local terrain
    # profile across the crown. Shared samples span every directory boundary.
    samples = np.repeat(data,3,axis=0)
    pts = samples[:,:2]+samples[:,2:4]*np.tile([.0,.5,1.],len(data))[:,None]
    z = dem.sample(pts)
    tree = cKDTree(pts)
    # Smooth between adjacent centreline samples including across OSM way ends.
    z0 = z.copy()
    for k in range(0,len(pts),65536):
        p = pts[k:k+65536]
        d,j = tree.query(p,k=8,workers=6)
        w = np.exp(-(d/12.)**2)
        z[k:k+len(p)] = (z0[j]*w).sum(axis=1)/w.sum(axis=1)
    z = bounded_profile(pts,z,data[:,5],floor)
    offset = np.array([(i,j) for j in range(4) for i in range(4)])
    def grade(q):
        p = ((np.stack((x[q],y[q]),axis=1)[:,None,:]*4+offset)*TILE/4).reshape(-1,2)
        raw = dem.sample(p)
        d,j = tree.query(p,k=3,workers=6)
        w = np.exp(-(d/6)**2)
        goal = (z[j]*w).sum(axis=1)/np.maximum(w.sum(axis=1),1.e-30)
        edge = np.min(d-samples[j,4],axis=1)
        # Extend causeway tops across all four samples of the contact
        # spline. Feather earthworks outside the road, leaving the water
        # surface beyond the embankment unmodified.
        near_bank = floor[j].max(axis=1)>0
        a = np.clip((edge-np.where(near_bank,9,3))/12,0,1)
        h = raw+(goal-raw)*(1-a*a*(3-2*a))
        return np.where(edge<np.where(near_bank,22,16),h,0).reshape(-1,16)

    used = np.zeros(len(data),bool)
    for (tx,ty),idx in zip(tiles,np.split(ix[order],first[1:])):
        directory = np.zeros((SIDE,SIDE),'<u4')
        # Directory values address float4 rows. Each page holds five
        # header rows and two float4 rows per segment.
        length = 5+(count[idx]+previous[idx])*2
        start = length.cumsum()-length+1
        directory[y[idx]%SIDE,x[idx]%SIDE] = start
        output_rows = np.zeros(((length.sum()+4096)//4096*4096,4),'<f4')
        output_rows[start,0] = count[idx]+previous[idx]
        prior = np.repeat(np.arange(len(idx)),previous[idx])
        step = np.arange(len(prior))-(previous[idx].cumsum()-previous[idx])[prior]
        before = original[(old[idx[prior]]+20+step*8)[:,None]+np.arange(8)]
        output_rows[(start[prior]+5+step*2)[:,None]+np.arange(2)] = before.reshape(-1,2,4)
        for k in range(0,len(idx),4096):
            q = idx[k:k+4096]
            values = grade(q)
            original_rows = old[q]>0
            values[original_rows] = original[old[q[original_rows],None]+4+np.arange(16)]
            output_rows[start[k:k+len(q),None]+np.arange(1,5)] = values.reshape(-1,4,4)
        each = np.repeat(np.arange(len(idx)),count[idx])
        which = idx[each]
        step = np.arange(len(each))-(count[idx].cumsum()-count[idx])[each]
        chosen = ids[starts[which]+step]
        used[chosen] = True
        output_rows[(start[each]+5+(step+previous[which])*2)[:,None]+np.arange(2)] = data[chosen].reshape(-1,2,4)
        folder = output/f"{tx}_{ty}"
        folder.mkdir(exist_ok=True)
        tmp = folder/"roads.building"
        with tmp.open("wb") as stream:
            directory.tofile(stream)
            output_rows.tofile(stream)
        tmp.replace(folder/"roads.bin")
    (output/"index.txt").write_text(catalog,encoding='ascii')
    print(round(np.hypot(data[used,2],data[used,3]).sum()/1000),"km supplemental segments",flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=OUT)
    args = parser.parse_args()
    build(segments(),args.output)
