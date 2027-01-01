"""Build Utah or Hawaiian directed roads and sparse grade pages from Geofabrik."""
import sys, json, gzip
from pathlib import Path
sys.path[:0]=['build/taxi-tools','deps/python']
import osmium
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import map_coordinates, gaussian_filter1d
from scipy.sparse import csr_matrix
from scipy.sparse.csgraph import dijkstra

pair='--molokai-lanai' in sys.argv
kauai='--kauai' in sys.argv
big='--big' in sys.argv
oahu='--oahu' in sys.argv
island=pair or kauai or big or oahu or '--maui' in sys.argv
root=Path('data/hawaii/molokai-lanai' if pair else 'data/hawaii/kauai' if kauai else 'data/hawaii/big' if big else 'data/hawaii/oahu' if oahu else 'data/hawaii' if island else 'data')
if '--stage-utah' in sys.argv and not island:root=Path('build/utah-stage')
if '--stage-oahu' in sys.argv and oahu:root=Path('build/oahu-stage')
root.mkdir(exist_ok=True)
region='hawaii' if island else 'utah'
side=2560 if pair or kauai else 4608 if big else 3328 if island else 2816
pageRows=2304 if big else side
graph=Path('build/'+region+'-roads.json.gz')
classes='motorway trunk primary secondary tertiary residential unclassified living_street service road'.split()
class Extract(osmium.SimpleHandler):
    def way(self,w):
        t=w.tags
        kind=t.get('highway','')
        if kind.removesuffix('_link') not in classes or t.get('area')=='yes':return
        if island and any(t.get(tag) in ('no','private') for tag in ('motor_vehicle','vehicle','motorcar')):return
        if t.get('access') in ('no','private') or t.get('motor_vehicle')=='no':return
        if t.get('service') in ('driveway','parking_aisle'):return
        direction=t.get('oneway','yes' if kind=='motorway' or t.get('junction')=='roundabout' else 'no')
        pts=[(n.ref,n.lon,n.lat) for n in w.nodes]
        if direction=='-1':pts.reverse()
        if len(pts)>1:
            out.write(json.dumps([kind,direction in ('yes','true','1','-1'),t.get('name',''),t.get('ref',''),
                t.get('lanes',''),t.get('surface',''),t.get('layer','0'),pts])+'\n')

if not graph.exists() or '--extract' in sys.argv:
    with gzip.open(graph.with_suffix('.tmp'),'wt',compresslevel=1) as out:
        Extract().apply_file('build/'+region+'.osm.pbf',locations=True,idx='flex_mem')
    graph.with_suffix('.tmp').replace(graph)
origin=np.array([-157.34375,20.625] if pair else [-159.875,21.75] if kauai else [-156.0625,19.5] if big else [-158.375,21.125] if oahu else [-156.75,20.4375] if island else [-112.03125,40.1875])
scale=np.array([103200.,110800.] if kauai else [104850.,110800.] if big else [103700.,110800.] if oahu else [104100.,110800.] if island else [84900.,111060.])
def original_oahu(x,y):
    return -157.974<x< -157.71 and 21.246<y<21.45

ways=[]
with gzip.open(graph,'rt') as f:
    for line in f:
        kind,one,name,ref,lanes,surf,layer,pts=json.loads(line)
        _,x,y=pts[0]
        if pair and name=='Airport Loop' and surf=='unpaved':surf='compacted'
        if surf in ('unpaved','dirt','gravel','ground'):continue
        if pair:
            if not (-157.34<x< -156.723 and 20.69<y<21.24):continue
        elif kauai:
            if not (-159.84<x< -159.28 and 21.84<y<22.25):continue
        elif big:
            if not (-156.055<x< -154.96 and 19.53<y<20.04):continue
        elif oahu:
            # The Oahu atlas and DEM span the island. Preserve service roads
            # in the original airport/city network, limiting the expansion
            # to through roads and residential streets.
            if not (origin[0]<=x<origin[0]+side/4096 and origin[1]<=y<origin[1]+pageRows/4096):continue
            if kind=='service' and not original_oahu(x,y):continue
        elif island:
            if not (-156.72<x< -155.95 and 20.55<y<21.06):continue
        elif -112.018<x< -111.45 and 40.19<y<40.867 and (
            kind.startswith('motorway') or ref=='SR 92' or
            (40.41<y<40.46 and -111.90<x< -111.72 and (kind.endswith('_link') or name=='East Frontage Road'))):pass
        elif 40.54<=y<40.83 and -112.018<x< -111.42:
            if x> -111.78 and not (kind.startswith('motorway') or '190' in ref or '210' in ref or 'Brighton' in name):continue
        else:
            if not (-111.748<x< -111.39 and 40.19<y<40.54):continue
            if x> -111.63 and y<40.31:continue
            if y>40.34 and '189' not in ref and x< -111.49:continue
            if y>40.34 and x>= -111.49 and '189' not in ref and (y<40.47 or x< -111.45):continue
            if kind.startswith('motorway'):continue
        ways.append((kind,one,name,ref,lanes,surf,layer,pts))
if '--inspect' in sys.argv:
    for k,o,n,r,l,s,z,p in ways:
        if ('189' in r and len(p)>22) or (-111.722<p[0][1]<-111.707 and 40.211<p[0][2]<40.222 and n):
            print(k,o,n,r,l,p[0][1:],p[-1][1:])
    sys.exit()

# Directed shortest path via University Avenue, with penalties for local shortcuts.
nodes={}
edges={}
for i,(kind,one,name,ref,lanes,surf,layer,pts) in enumerate(ways):
    for a,b in zip(pts,pts[1:]):
        for p in (a,b):nodes[p[0]]=p[1:]
        edges[a[0],b[0]]=i
        if not one:edges[b[0],a[0]]=i
ids=list(nodes)
index={k:i for i,k in enumerate(ids)}
xy=(np.array(list(nodes.values()))-origin)*scale
a,b=np.array([(index[a],index[b]) for a,b in edges]).T
cost=np.linalg.norm(xy[a]-xy[b],axis=1)*[0.68 if ways[i][0].startswith('motorway') else 1 if ways[i][0] in classes[:4] else 1.6 for i in edges.values()]
if island and not oahu:
    cost=np.linalg.norm(xy[a]-xy[b],axis=1)*[1 if ways[i][0].startswith(('motorway','trunk','primary','secondary')) else 1.35 for i in edges.values()]
if pair or big or kauai:cost*=np.array([4 if ways[i][0] in ("residential","service","living_street") else 1 for i in edges.values()])
if oahu:cost*=np.array([10 if "Pali Drive" in ways[i][2] else 1 for i in edges.values()])
network=csr_matrix((cost,(a,b)),shape=(len(ids),)*2)
# Restrict snapping to the named road so a nearby parking lot or the
# opposite carriageway cannot accidentally become a waypoint.
def snap(x,y,road):
    idsOnRoad=[index[n[0]] for k,o,name,ref,*_,p in ways if road in (name,ref) for n in p]
    return idsOnRoad[np.argmin(np.linalg.norm(xy[idsOnRoad]-([x,y]-origin)*scale,axis=1))]
def distances(p):
    return np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
def resample(p,step):
    s=distances(p)
    return np.column_stack([np.interp(np.linspace(0,s[-1],int(s[-1]/step)+2),s,v) for v in p.T])
main=set()
def connect(stops):
    route=[stops[0]]
    for start,end in zip(stops,stops[1:]):
        d,prev=dijkstra(network,indices=start,return_predecessors=True)
        if not np.isfinite(d[end]):raise ValueError((nodes[ids[start]],nodes[ids[end]]))
        path=[]
        while end!=start:
            path.append(end)
            end=prev[end]
        route.extend(path[::-1])
    names=[]
    for a,b in zip(route,route[1:]):
        i=edges[ids[a],ids[b]]
        main.add(i)
        name=ways[i][3] or ways[i][2]
        if name and (not names or name!=names[-1]):names.append(name)
    print(nodes[ids[route[0]]],nodes[ids[route[-1]]],ascii(names),round(distances(xy[route])[-1]))
    return resample(xy[route],2)
if pair:
    mk=cKDTree(xy).query(([-157.09353,21.15598]-origin)*scale)[1]
    ny=snap(-156.95,20.79,'HI 441')
    routes={'eastmolokai':connect([mk,snap(-156.73712,21.15818,'HI 450')]),
            'maunaloa':connect([mk,snap(-157.21,21.14,'HI 460')]),
            'lanaicity':connect([ny,snap(-156.92,20.828,'Lanai Avenue')]),
            'manele':connect([ny,snap(-156.89,20.74,'Manele Road')])}
elif kauai:
    airport=snap(-159.346,21.978,'Mokulele Loop')
    routes={'hanalei':connect([airport,snap(-159.502,22.203,'HI 560')]),
            'poipu':connect([airport,snap(-159.455,21.875,'Poipu Road')]),
            'waimea':connect([airport,snap(-159.66,22.14,'HI 550')])}
elif big:
    airport=snap(-156.038,19.738,'Keahole Airport Road')
    turn=snap(-155.46661,19.6891,'Mauna Kea Access Road')
    routes={'saddle':connect([airport,turn,snap(-155.038,19.714,'Airport Road')]),
            'maunakea':connect([turn,snap(-155.4764,19.8233,'Mauna Kea Access Rd')])}
elif oahu:
    airport=snap(-157.919,21.334,'Rodgers Boulevard')
    routes={'pali':connect([airport,snap(-157.84,21.328,'HI 61'),snap(-157.74,21.394,'Kailua Road')]),
            'waikiki':connect([airport,snap(-157.821,21.273,'Kal\u0101kaua Avenue')]),
            'honolulu':connect([airport,snap(-157.86,21.307,'Nimitz Highway')])}
elif island:
    airport=snap(-156.435,20.893,'Lanui Circle')
    outbound=dijkstra(network,indices=airport)
    inbound=dijkstra(network.T,indices=airport)
    routes={}
    for name,x,y in [('hana',-155.988,20.755),('summit',-156.253,20.71),('kihei',-156.452,20.734)]:
        error=np.linalg.norm(xy-([x,y]-origin)*scale,axis=1)
        stop=np.argmin(np.where(np.isfinite(outbound)&np.isfinite(inbound),error,np.inf))
        if error[stop]>200:raise ValueError('Disconnected Maui destination '+name)
        routes[name]=connect([airport,snap(-156.32,20.826,'HI 377'),stop] if name=='summit' else [airport,stop])
else:
    def carriageway(x,y,ref,axis,sign):
        candidates=[index[q[0]] for k,o,n,r,*_,p in ways if k=='motorway' and ref in r.split(';')
                    for q,t in zip(p,p[1:]) if (t[axis]-q[axis])*sign>0]
        dist=np.linalg.norm(xy[candidates]-([x,y]-origin)*scale,axis=1)
        return candidates[np.argmin(dist)]
    airport=snap(-111.981,40.785,'Terminal Drive')
    routes={'provo':connect(cKDTree(xy).query((np.array([[-111.71835,40.21965],[-111.6103488,40.3375408],[-111.41354,40.50027]])-origin)*scale)[1]),
            'parleys':connect([airport,snap(-111.51,40.724,'I 80')]),
            'bigwood':connect([airport,snap(-111.584,40.599,'Big Loop Traffic Circle')]),
            'littlewood':connect([airport,snap(-111.625,40.588,'SR 210')])}
    provo=cKDTree(xy).query(([-111.71835,40.21965]-origin)*scale)[1]
    north=carriageway(-111.911,40.851,'I 15',2,1)
    south=carriageway(-111.911,40.851,'I 15',2,-1)
    belt=carriageway(-111.806,40.704,'I 215',2,1)
    back=carriageway(-111.806,40.704,'I 215',2,-1)
    routes.update({
        'northbound':connect([provo,airport]),
        'southbound':connect([airport,provo]),
        'i15north':connect([carriageway(-111.897,40.55,'I 15',2,1),carriageway(-111.90023,40.588,'I 15',2,1),carriageway(-111.91,40.59,'I 15',2,1),north]),
        'i15south':connect([south,carriageway(-111.91,40.59,'I 15',2,-1),carriageway(-111.90053,40.588,'I 15',2,-1),carriageway(-111.897,40.55,'I 15',2,-1)]),
        'belt':connect([south,carriageway(-111.95,40.73,'I 215',2,-1),carriageway(-111.88,40.63,'I 215',1,1),belt]),
        'beltreturn':connect([back,carriageway(-111.88,40.63,'I 215',1,-1),carriageway(-111.95,40.73,'I 215',2,1),north]),
        'alpine':connect([carriageway(-111.88,40.411,'I 15',2,1),snap(-111.731,40.436,'SR 92'),snap(-111.58,40.391,'SR 92'),snap(-111.5557,40.3655,'SR 92')])})
if '--routes' in sys.argv:sys.exit()

# Smooth the continuous route independently of way boundaries. Blend nearby
# side streets into that profile before baking lattice heights.
from collections import defaultdict
from scipy.interpolate import CubicSpline
if island:
    pages=np.fromfile(Path('data/hawaii/index.bin'),'<i2').reshape(144,312)
    dem=np.memmap(Path('data/hawaii/terrain.bin'),'<i2','r').reshape(-1,904,904)
else:dem=np.memmap('data/slc.bin','<i2','r',shape=(10240,12288))
def heights(p):
    lon,lat=(p/scale+origin).T
    if island:
        x,y=(lon+180)*12,(30-lat)*12
        page=pages[y.astype(int),x.astype(int)]
        if np.any(page==0):raise ValueError('Missing Hawaiian terrain')
        return map_coordinates(dem,[page-1,(y%1)*900+1.5,(x%1)*900+1.5],order=1,output=float)/6
    return map_coordinates(dem,[(41-lat)*10240/.95-.5,(lon+112.5)*12288/1.25-.5],order=1,output=float)/8
def profile(p,sigma,limit):
    z=gaussian_filter1d(heights(p),sigma)
    for i in range(1,len(z)):z[i]=min(z[i],z[i-1]+limit)
    for i in range(len(z)-2,-1,-1):z[i]=min(z[i],z[i+1]+limit)
    return gaussian_filter1d(z,sigma*.6)
# Keep station derivatives on the same route, including at both ends.
profiles=[]
axes=[]
for name,p in routes.items():
    (p/scale+origin).astype('<f8').tofile(root/(name+'-route.bin'))
    # Steep canyon routes need a higher grade limit than the freeway.
    z=profile(p,32,.13) if name=='provo' else profile(p,26,.24 if name.endswith('wood') else .17)
    if name=='alpine':z=profile(p,18,.235)
    elif name in ('northbound','southbound','i15north','i15south','belt','beltreturn'):z=profile(p,44,.12)
    elif pair:z=profile(p,18,.22)
    elif oahu:z=profile(p,30,.17)
    elif island:z=profile(p,17,.32)
    profiles.append(z)
    i=np.arange(len(p))
    lo=np.maximum(0,i-2)
    hi=np.minimum(len(p)-1,i+2)
    axis=p[hi]-p[lo]
    axes.append(axis*((z[hi]-z[lo])/np.maximum(.01,(axis*axis).sum(axis=1)))[:,None])
    for j in ([25,17500] if name=='hana' else [23500] if name=='summit' else [8500] if name=='kihei' else [25,12500] if name=='parleys' else [18000] if name=='bigwood' else [20000] if name=='littlewood' else []):
        v=p[j+3]-p[j-3]
        pos=(p[j]+np.array([v[1],-v[0]])*1.75/np.linalg.norm(v))/scale+origin
        print(name,j,pos,np.degrees(np.arctan2(*v))%360,z[j])
track=np.vstack(list(routes.values()))
tz=np.concatenate(profiles)
slopes=np.vstack(axes)
tree=cKDTree(track)

# 4x4 blocks of the renderer's fixed angular lattice.
cell=scale/16384
tile=4*cell
bins=defaultdict(list)
samples=[]
length=0
degree=defaultdict(int)
for *_,pts in ways:
    for a,b in zip(pts,pts[1:]):
        degree[a[0]]+=1
        degree[b[0]]+=1
for i,(kind,one,name,ref,lanes,surf,layer,pts) in enumerate(ways):
    p=(np.array([q[1:] for q in pts])-origin)*scale
    if not island and i not in main and not kind.startswith('motorway') and ref!='SR 92':
        radius=1800 if p[0,1]<15500 else 700
        if p[0,1]>39000:
            radius=850 if kind.startswith('motorway') or kind in classes[:5] else 260
            if ref in ('SR 190','SR 210') and 'Guardsman' not in name:radius=5000
        if tree.query(p)[0].min()>radius:continue
    if np.any(p<0) or np.any(p>=(np.array([side,pageRows])-1)*tile):
        if i in main:raise ValueError(('Route outside atlas',name,ref,p.min(axis=0),p.max(axis=0)))
        continue
    major=kind in classes[:5]
    count=int(lanes) if lanes.isdigit() else (1 if one else 2)
    count=np.clip(count,1,6)
    width=count*1.8+(.95 if major else .28)
    if not major and not one:width=max(width,3.25)
    code=(count if one else -count) if major else 0
    # Pin junctions. Subdivide long chords and limit spline excursions.
    p=p[np.r_[True,np.diff(distances(p))>.05]]
    if len(p)<2:continue
    s=distances(p)
    cuts=np.unique(np.r_[s,np.arange(0,s[-1],10.)])
    line=np.column_stack([np.interp(cuts,s,v) for v in p.T])
    curve=CubicSpline(s,p,bc_type='natural')(cuts)
    path=line+np.clip(curve-line,-.55,.55)
    path=path[np.r_[True,np.diff(distances(path))>.1]]
    if len(path)<2:continue
    sample=resample(path,3)
    samples.append(np.c_[sample,profile(sample,6,.35),np.full(len(sample),width)])
    length+=s[-1]
    junctions=np.array([q[1:] for q in pts if degree[q[0]]>2])
    junctions=(junctions-origin)*scale if len(junctions) else None
    for a,b,start in zip(path,path[1:],distances(path)):
        delta=b-a
        marked=code
        if junctions is not None and np.min(np.linalg.norm(junctions-(a+b)/2,axis=1))<6:marked=0
        x0,y0=np.floor((np.minimum(a,b)-width-4)/tile).astype(int)
        x1,y1=np.floor((np.maximum(a,b)+width+4)/tile).astype(int)
        seg=(*a,*delta,width,marked,start,2 if (big or pair) and surf=='compacted' else int(surf=='concrete'))
        for y in range(y0,y1+1):
            for x in range(x0,x1+1):
                bins[x,y].append(seg)
print('km',length/1000,'tiles',len(bins))
# Bake feathered shoulders beyond pavement. Zero is the unmodified DEM.
keys=np.array(sorted({(x+dx,y+dy) for x,y in list(bins) for dx in range(-2,3) for dy in range(-2,3)}))
keys=keys[(keys>=0).all(axis=1)&(keys[:,0]<side)&(keys[:,1]<pageRows)]
samples=np.vstack(samples)
streets=cKDTree(samples[:,:2])
offset=np.array([(x,y) for y in range(4) for x in range(4)])
def bake(keys):
    p=((keys[:,None,:]*4+offset)*cell).reshape(-1,2)
    d,j=streets.query(p,k=6,workers=6)
    w=np.exp(-(d/7)**2)
    z=(samples[j,2]*w).sum(axis=1)/np.maximum(w.sum(axis=1),1e-30)
    edge=(d-samples[j,3]).min(axis=1)
    dist,idx=tree.query(p,k=6,workers=6)
    def smooth(t):
        t=np.clip(t,0,1)
        return t*t*(3-2*t)
    priority=1-smooth((dist[:,0]-15)/22)
    # Project onto the local tangent instead of rounding station to a sample.
    center=idx[:,0]
    z+=(tz[center]+((p-track[center])*slopes[center]).sum(axis=1)-z)*priority
    # Broad, shallow crown rounded over a terrain cell.
    z-=.012*(np.sqrt(d[:,0]**2+6)-2.45)
    blend=1-smooth((edge-10)/20)
    raw=heights(p)
    if island:
        # Preserve the ocean edge outside the immediate pavement envelope.
        blend*=np.where(raw<=0,1-smooth((edge-1)/6),1)
        z=np.maximum(z,1.25)
    else:
        # Utah Lake protection ends north of its water mask. Taper the floor
        # through the valley instead of creating a step on I-15 in Draper.
        z=np.maximum(z,1368.5-88.5*smooth((p[:,1]-24000)/9000))
    z=raw+blend*(z-raw)
    return np.where(edge<39,z,0).reshape(-1,16)
index=np.zeros((pageRows,side),'<u4')
with open(root/'roads.bin','wb') as out:
    index.tofile(out)
    out.write(np.zeros(4,'<f4').tobytes())
    for chunk in np.array_split(keys,len(keys)//4096+1):
        for key,z in zip(chunk,bake(chunk)):
            segs=bins.get(tuple(key),[])
            if not segs and not z.any():continue
            x,y=key
            assert 0<=x<side and 0<=y<pageRows
            index[y,x]=(out.tell()-index.nbytes)//16
            out.write(np.asarray([len(segs),0,0,0,*z],'<f4').tobytes())
            out.write(np.asarray(segs,'<f4').tobytes())
    out.write(bytes(-out.tell()%65536))
    print(out.tell()/2**20,'MiB')
    out.seek(0)
    index.tofile(out)
# Fit all through routes together where their spline support overlaps.
def relax(path):
    raw=np.memmap(path,dtype='<f4',mode='r+')
    pages=raw[:side*pageRows].view('<u4').reshape(pageRows,side)
    data=raw[pages.size:]
    line=np.vstack(list(routes.values()))/scale+origin
    points=(line-origin)*16384
    # Candidate posts within a 3-cell radius of any reference station.
    ij=np.round(points).astype(int)
    stride=side*4
    packed=np.unique(np.concatenate([(ij[:,1]+b)*stride+ij[:,0]+a for a in range(-3,4) for b in range(-3,4)]))
    x,y=packed%stride,packed//stride
    distance=cKDTree(points*cell).query(np.c_[x,y]*cell)[0]
    weight=np.clip((17-distance)/8,0,1)
    def posts(a,b):
        i=x+a;j=y+b
        return pages[j//4,i//4]*4+4+i%4+4*(j%4)
    at=posts(0,0)
    for _ in range(3):
        center=data[at]
        correction=np.zeros(len(x))
        for dx in (-1,0,1):
            for dy in (-1,0,1):
                z=data[posts(dx,dy)]
                correction+=np.where(z>0,np.clip(z-center,-.7,.7),0)*(2-abs(dx))*(2-abs(dy))/16
        data[at]=center+weight*np.clip(correction,-.04,.04)
    if len(points):
        # Penalize curvature across the pavement in both dimensions without
        # importing a cliff elevation from the far edge of the shoulder.
        from scipy.sparse import diags
        from scipy.sparse.linalg import spsolve
        selected=np.flatnonzero(distance<14)
        core=packed[selected]
        nodes=np.unique(np.concatenate([core+i+j*stride for i in (-1,0,1) for j in (-1,0,1)]))
        ii,jj=nodes%stride,nodes//stride
        offsets=pages[jj//4,ii//4]*4+4+ii%4+4*(jj%4)
        assert np.all(offsets>20)
        field=data[offsets].astype(float)
        rows=[];cols=[];values=[]
        for j,stencil in enumerate(([(0,1),(1,-2),(2,1)],[(0,1),(stride,-2),(2*stride,1)],[(0,1),(1,-1),(stride,-1),((stride+1),1)])):
            # Center second differences and include mixed derivatives in each cell.
            center=core-[1,stride,0][j]
            for shift,coeff in stencil:
                rows.append(np.arange(len(core))+j*len(core))
                cols.append(np.searchsorted(nodes,center+shift))
                values.append(np.full(len(core),float(coeff)))
        D=csr_matrix((np.concatenate(values),(np.concatenate(rows),np.concatenate(cols))),shape=(3*len(core),len(field)))
        separation=cKDTree(points*cell).query(np.c_[ii,jj]*cell)[0]
        weights=.002+np.exp(-(separation/5)**2)
        # On steep switchbacks constrain the difference between a visible
        # triangle and the spline across both tire tracks and the center.
        def difference(samples,contacts=False):
            x,y=np.floor(samples).astype(int).T
            u,v=(samples-np.floor(samples)).T
            def weights(t):
                return ((1-t)**3/6,2/3-t*t+t**3/2,2/3-(1-t)**2+(1-t)**3/2,t**3/6)
            tri={(0,0):np.maximum(0,1-u-v),(1,0):np.minimum(u,1-v),
                 (0,1):np.minimum(v,1-u),(1,1):np.maximum(0,u+v-1)}
            ids=[];values=[]
            for i,wx in enumerate(weights(u),-1):
                for j,wy in enumerate(weights(v),-1):
                    ids.append((y+j)*stride+x+i)
                    values.append(wx*wy if contacts else wx*wy-tri.get((i,j),0))
            ids=np.asarray(ids).T
            lookup=np.searchsorted(nodes,ids)
            valid=np.all(nodes[np.minimum(lookup,len(nodes)-1)]==ids,axis=1)
            return csr_matrix((np.asarray(values).T[valid].ravel(),lookup[valid].ravel(),
                               np.arange(valid.sum()+1)*16),shape=(valid.sum(),len(nodes)))
        tangent=np.gradient(points*cell,axis=0)
        sideOffset=tangent[:,::-1]*[1,-1]/np.maximum(.01,np.linalg.norm(tangent,axis=1))[:,None]*2.2/cell
        M=difference(np.vstack([points,points-sideOffset,points+sideOffset]))
        # Minimize changes in grade within each path, never across its ends.
        system=diags(weights,format='csc')+1.2*(D.T@D)+(10000 if pair else 1200 if island else 2800)*(M.T@M)
        for pathPoints in routes.values():
            H=difference(pathPoints/cell,True)
            assert H.shape[0]==len(pathPoints)
            curve=H[2:]-2*H[1:-1]+H[:-2]
            system+=(60000 if pair else 8000 if island else 32000)*(curve.T@curve)
        solution=spsolve(system,field*weights)
        data[offsets]=solution
        raw.flush()
        return
    raw.flush()
relax(root/'roads.bin')
from street_grades import smooth_streets
smooth_streets(root/'roads.bin',(pageRows,side),origin,routes)

# The DEM includes the freeway embankment. Continue the cross street
# underneath at its approach elevation, feathering beyond the bridge.
def underpasses(path):
    buf=np.memmap(path,dtype='<f4',mode='r+')
    pages=buf[:side*pageRows].view('<u4').reshape(pageRows,side)
    data=buf[pages.size:]
    for lon,lat,slope in [(-111.9017,40.65475,.12),(-111.9015,40.67443,.01),(-111.9494,40.74044,0),
                          (-111.90038,40.58801,.01),(-111.89995,40.56969,-.02),
                          (-111.905,40.60594,0),(-111.90596,40.61090,.05),(-111.9041,40.62077,-.04)]:
        center=([lon,lat]-origin)*16384
        x,y=np.mgrid[-24:25,-36:37]+np.rint(center).astype(int)[:,None,None]
        key=pages[y//4,x//4]
        idx=4*key+4+(y%4)*4+x%4
        dx,dy=(np.stack([x,y])-center[:,None,None])*scale[:,None,None]/16384
        dy-=slope*dx
        z=data[idx]
        def approach(d):
            strip=(abs(dx-d)<10)&(abs(dy)<8)&(key>0)&(z>0)
            assert strip.any()
            return np.median(z[strip])
        west,east=approach(-95),approach(95)
        target=west+(east-west)*(dx+95)/190
        def blend(t):
            t=np.clip(t,0,1)
            return t*t*(3-2*t)
        weight=blend((98-abs(dx))/48)*blend((225-abs(dy))/180)
        mask=(key>0)&(z>0)&(weight>0)
        data[idx[mask]]=(z+weight*(target-z))[mask]
    buf.flush()
if not island:underpasses(root/'roads.bin')

def limit_arterials(path):
    # A DEM can drop to the ravine floor beneath a long viaduct. Constrain
    # adjacent control posts across way boundaries and parallel carriageways.
    # As in the Utah cook, average upper/lower shortest-path envelopes.
    lines=[]
    for kind,*_,pts in ways:
        if kind not in ('motorway','trunk','primary','secondary'):continue
        _,x,y=pts[0]
        if original_oahu(x,y):continue
        p=(np.array([pt[1:] for pt in pts])-origin)*scale
        if np.any(p<6*cell) or np.any(p>=(np.array([side,pageRows])-2)*tile):continue
        lines.append(resample(p,4))
    if not lines:return
    line=np.vstack(lines)
    raw=np.memmap(path,'<f4','r+')
    pages=raw[:side*pageRows].view('<u4').reshape(pageRows,side)
    data=raw[pages.size:]
    keys=np.unique(np.rint(line/cell).astype(int),axis=0)
    stride=side*4
    ij=keys[:,1]*stride+keys[:,0]
    packed=np.unique(np.concatenate([ij+i+j*stride for i in range(-6,7) for j in range(-6,7)]))
    x,y=packed%stride,packed//stride
    page=pages[y//4,x//4]
    addr=page*4+4+x%4+4*(y%4)
    q=np.c_[x,y]*cell
    dist=cKDTree(line).query(q,workers=6)[0]
    keep=(page!=0)&(data[addr]>0)&(dist<=35)
    packed,addr,q,dist=packed[keep],addr[keep],q[keep],dist[keep]
    core=np.flatnonzero(dist<=13)
    nodes=packed[core]
    n=len(nodes)
    if n<6:raise ValueError('Missing arterial control posts')
    edges=[]
    for dx,dy in [(1,0),(0,1),(1,1),(-1,1)]:
        other=nodes+dx+dy*stride
        j=np.minimum(n-1,np.searchsorted(nodes,other))
        i=np.flatnonzero(nodes[j]==other)
        edges.append((i,j[i],np.full(len(i),.088*np.linalg.norm(cell*[dx,dy]))))
    a,b,w=map(np.concatenate,zip(*edges))
    def envelope(h):
        graph=csr_matrix((np.r_[w,w,h],(np.r_[a,b,np.full(n,n)],np.r_[b,a,np.arange(n)])),shape=(n+1,n+1))
        return dijkstra(graph,indices=n)[:n]
    z=data[addr[core]].astype(float)
    delta=(envelope(z)-envelope(5000-z)+5000)*.5-z
    # Extend the correction across the shoulder, protecting the existing
    # through-route grades and leaving ocean samples untouched.
    gap,near=cKDTree(q[core]).query(q,k=6,workers=6)
    kernel=1/np.maximum(.001,gap)**2
    shift=(delta[near]*kernel).sum(axis=1)/kernel.sum(axis=1)
    shift[core]=delta
    weight=np.clip((35-dist)/22,0,1)*np.clip((tree.query(q,workers=6)[0]-50)/40,0,1)
    data[addr]=np.maximum(np.minimum(data[addr],1.25),data[addr]+shift*(weight*weight*(3-2*weight)))
    raw.flush()
    # Exercise the tire-contact spline after rounding to the actual file
    # precision. A bad change at either end of a mapped way must fail the cook.
    uv=line/cell
    x,y=np.floor(uv).astype(int).T
    def weights(t):
        return ((1-t)**3/6,2/3-t*t+t**3/2,2/3-(1-t)**2+(1-t)**3/2,t**3/6)
    spline=np.zeros(len(line))
    for i,wx in enumerate(weights(uv[:,0]-x),-1):
        for j,wy in enumerate(weights(uv[:,1]-y),-1):
            key=pages[(y+j)//4,(x+i)//4]
            if not key.all():raise ValueError('Incomplete arterial grade page')
            spline+=wx*wy*data[key*4+4+(x+i)%4+4*((y+j)%4)]
    run=np.linalg.norm(np.diff(line,axis=0),axis=1)
    run[np.cumsum(list(map(len,lines)))[:-1]-1]=0
    valid=run>.5
    grade=np.max(abs(np.diff(spline)[valid])/run[valid])
    print('arterial grade check',len(line),'samples, max slope',grade)
    if not (np.min(spline)>0 and grade<.15):raise ValueError('Wet or steep arterial')

if oahu:limit_arterials(root/'roads.bin')
