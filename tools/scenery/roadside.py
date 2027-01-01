"""Bake OSM roadside details along the directed driving routes."""
import sys,json
from pathlib import Path
sys.path[:0]=['build/taxi-tools','deps/python']
import osmium
import numpy as np
from scipy.spatial import cKDTree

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
size=2560 if pair or kauai else 4608 if big else 3328 if island else 2816
origin=np.array([-157.34375,20.625] if pair else [-159.875,21.75] if kauai else [-156.0625,19.5] if big else [-158.375,21.125] if oahu else [-156.75,20.4375] if island else [-112.03125,40.1875])
scale=np.array([103200.,110800.] if kauai else [104850.,110800.] if big else [103700.,110800.] if oahu else [104100.,110800.] if island else [84900.,111060.])
def inside(x,y):
    if pair:return -157.34<x< -156.723 and 20.69<y<21.24
    if kauai:return -159.84<x< -159.28 and 21.84<y<22.25
    if big:return -156.055<x< -154.96 and 19.53<y<20.04
    if oahu:return origin[0]<=x<origin[0]+size/4096 and origin[1]<=y<origin[1]+size/4096
    return (-156.72<x< -155.95 and 20.55<y<21.06) if island else (-112.02<x< -111.39 and 40.19<y<40.867)
# Split shared freeway prefixes once. Keep curvature and sign placement
# local to each branch rather than differentiating through a geographic jump.
routes=[]
for name in (('eastmolokai','maunaloa','lanaicity','manele') if pair else ('hanalei','poipu','waimea') if kauai else ('saddle','maunakea') if big else ('pali','waikiki','honolulu') if oahu else ('hana','summit','kihei') if island else ('provo','parleys','bigwood','littlewood','northbound','southbound','i15north','i15south','belt','beltreturn','alpine')):
    line=(np.fromfile(root/(name+'-route.bin'),'<f8').reshape(-1,2)-origin)*scale
    if island and routes:
        line=line[np.flatnonzero(cKDTree(np.vstack(routes)).query(line)[0]>12)[0]:]
    if name in ('bigwood','littlewood'):
        start=np.flatnonzero(cKDTree(routes[-1] if name=='bigwood' else bigwood).query(line)[0]>12)[0]
        if name=='bigwood':bigwood=line
        line=line[start:]
    routes.append(line)
track=np.vstack(routes)
tree=cKDTree(track)
starts=np.cumsum([0]+list(map(len,routes)))
mountain=np.concatenate([np.arange(len(r))>8000 if i==0 else r[:,0]>(-111.79-origin[0])*scale[0] for i,r in enumerate(routes)])
if pair:mountain=(track[:,0]>48000)|(track[:,1]<21000)
elif kauai:mountain=(track[:,1]>31000)|(track[:,0]<26000)
elif big:mountain=(track[:,0]>12000)&(track[:,0]<98300)
elif oahu:mountain=(track[:,1]>24000)&(track[:,0]>55000)&(track[:,0]<64000)
elif island:mountain=np.concatenate([np.arange(len(r))>3000 if i<2 else np.zeros(len(r),bool) for i,r in enumerate(routes)])
if not island:
    # Keep suburban freeway curves clear of inferred canyon rails.
    mountain[starts[4]:]=False
    mountain[starts[-2]:]=track[starts[-2]:,0]>(-111.747-origin[0])*scale[0]
for k in starts:mountain[max(0,k-70):k+70]=False
cache=Path('build/'+('molokai-lanai' if pair else 'kauai' if kauai else 'big' if big else 'oahu-full' if oahu else region)+'-roadside.json')
features=[]
class Detail(osmium.SimpleHandler):
    def node(self,n):
        if n.tags.get('highway') in ('stop','traffic_signals','crossing') and inside(n.lon,n.lat):
            features.append([dict(n.tags),[[n.lon,n.lat]]])
    def way(self,w):
        if not w.nodes:return
        if w.tags.get('barrier')!='guard_rail' and (not w.tags.get('highway') or not ('bridge' in w.tags or 'maxspeed' in w.tags or 'tunnel' in w.tags)):return
        p=w.nodes[0]
        if inside(p.lon,p.lat):
            features.append([dict(w.tags),[[n.lon,n.lat] for n in w.nodes]])
if not cache.exists() or '--extract' in sys.argv:
    Detail().apply_file('build/'+region+'.osm.pbf',locations=True,idx='flex_mem')
    cache.write_text(json.dumps(features))
else:features=json.loads(cache.read_text())
# Reuse the road control lattice for deck elevations and terrain triangles
# for posts. Coordinates remain local metres until the vertex shader.
import struct
from collections import defaultdict
from scipy.ndimage import gaussian_filter1d
from scipy.interpolate import CubicSpline
raw=np.fromfile(root/'roads.bin','<f4')
rows=2304 if big else size
pages=raw[:size*rows].view('<u4').reshape(rows,size)
data=raw[pages.size:]
cell=scale/16384
def height(p,deck=False):
    uv=np.asarray(p)/cell
    x,y=np.floor(uv).astype(int).T
    u,v=(uv-np.floor(uv)).T
    def z(i,j):
        a=x+i;b=y+j
        return data[4*pages[b//4,a//4]+4+(a%4)+4*(b%4)]
    if deck:
        def w(t):return [(1-t)**3/6,2/3-t*t+t**3/2,2/3-(1-t)**2+(1-t)**3/2,t**3/6]
        return sum(i*j*z(a,b) for a,i in enumerate(w(u),-1) for b,j in enumerate(w(v),-1))
    return np.where(u+v>1,z(1,1)*(u+v-1)+(1-u)*z(0,1)+(1-v)*z(1,0),z(0,0)*(1-u-v)+u*z(1,0)+v*z(0,1))
def unit(v):return v/np.linalg.norm(v,axis=-1,keepdims=True)
def right(v):return v[...,::-1]*[1,-1]
tangent=np.vstack([unit(gaussian_filter1d(np.gradient(line,axis=0),3,axis=0)) for line in routes])
tiles=defaultdict(list)
cuts=defaultdict(lambda:np.zeros(16))
walks={}
def quad(kind,a,b,c,d,param=0):
    key=tuple(np.floor(np.asarray(a[:2])/512).astype(int))
    for x,y,z,uv in ((a,b,c,0),(a,c,d,1)):
        tiles[key].append([*x,kind,*y,param,*z,uv])
def wall(kind,a,b,h,depth,param=0):
    quad(kind,[*a[:2],a[2]-depth],[*b[:2],b[2]-depth],[*b[:2],b[2]+h],[*a[:2],a[2]+h],param)
def post(p,w,h,depth,kind=21):
    for axis in ([w,0,0],[0,w,0]):
        wall(kind,p-axis,p+axis,h,depth)
def rail(line):
    for a,b in zip(line,line[1:]):
        wall(22,a,b,.84,-.51)
        post(a,.069,.8,.34)
def samples(p,length=3.8):
    s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    return CubicSpline(s,p,bc_type='natural')(np.linspace(0,s[-1],int(s[-1]/length)+2))
bridges=[]
freewayDecks=set()
candidates=[]
# Center, through routes and half length of the flat part of each flyover.
# Approach grades follow the fitted road lattice with a smooth vertical offset.
flyovers=[]
if not island:
    for lon,lat,r1,r2,flat in [
        (-111.89995,40.56969,6,7,49), # Sego Lily Drive
        (-111.90038,40.58801,6,7,49), # 9000 South
        (-111.905,40.60594,6,7,49), # Wasatch Street
        (-111.90596,40.61090,6,7,49), # Center Street
        (-111.9041,40.62077,6,7,49), # 7200 South
        (-111.9049,40.6355,6,7,127), # I-15 over both legs of I-215
        (-111.9506,40.7655,8,9,115), # I-215 over I-80 and airport connector
        (-111.9017,40.65475,6,7,49), # 5300 South
        (-111.9015,40.67443,6,7,49), # 4500 South
        (-111.9494,40.74044,8,9,49)]: # California Avenue
        center=([lon,lat]-origin)*scale
        paths=[(r1,r2),(r2,r1)]
        # The airport routes follow parallel collector lanes here.
        if lat in (40.58801,40.62077):paths.append((4,6))
        if lat==40.62077:paths.append((5,7))
        for r,other in paths:
            distance,j=cKDTree(routes[r]).query(center)
            assert distance<(90 if r in (4,5) else 30)
            n=(flat+200)//2
            line=routes[r][j-n:j+n+1]
            separation=cKDTree(routes[other]).query(line)[0]
            widths=[]
            for q in line:
                x,y=(q/cell/4).astype(int)
                start=4*int(pages[y,x])
                seg=data[start+20:start+20+8*int(data[start])].reshape(-1,8)
                d=q-seg[:,:2];v=seg[:,2:4]
                t=np.clip((v*d).sum(1)/(v*v).sum(1),0,1)
                widths.append(seg[np.argmin(np.linalg.norm(d-v*t[:,None],axis=1)),4])
            width=np.minimum(gaussian_filter1d(widths,6)+.35,separation*.49)
            if (r==6 and lat in (40.60594,40.61090)) or (r==7 and lat==40.61090):
                # Contiguous lanes share a deck at the collector merge.
                outer=cKDTree(routes[4 if r==6 else 5]).query(line)[0]
                extra=gaussian_filter1d(np.maximum(0,outer+7-width),5)
                line=line+right(unit(np.gradient(line,axis=0)))*extra[:,None]*.5
                width=width+extra*.5
            flyovers.append((line,width,flat))
    # At 10600 South the divided approaches share one bridge over I-15.
    center=([-111.89827,40.5589718]-origin)*scale
    line=center+np.arange(-248,249,2)[:,None]*[1.,0.]
    flyovers.append((line,np.interp(abs(line[:,0]-center[0]),[0,34,170],[15.7,15.7,20.5]),49))
raised=cKDTree(np.vstack([f[0] for f in flyovers])) if flyovers else None
speeds=[]
rails=[]
localSpeeds=[]
for tags,pts in features:
    p=(np.array(pts)-origin)*scale
    distance,station=tree.query(p)
    if oahu and distance.min()>40:
        # The island network has no through-route stations outside Honolulu.
        # Use mapped surface features only and leave stacked ways alone.
        if (len(p)<2 or tags.get('layer','0')!='0' or 'bridge' in tags or 'tunnel' in tags
                or np.any(p<20) or np.any(p>(size/4096)*scale-20)):continue
        p=p[np.r_[True,np.linalg.norm(np.diff(p,axis=0),axis=1)>.1]]
        if len(p)<2:continue
        if tags.get('barrier')=='guard_rail':
            rails.append(p)
        speed=tags.get('maxspeed','').split()
        if (tags.get('highway') in ('motorway','trunk','primary','secondary','tertiary')
                and len(speed)==2 and speed[1]=='mph' and speed[0].isdigit()
                and 5<=int(speed[0])<=75):
            localSpeeds.append((p[::-1] if tags.get('oneway')=='-1' else p,int(speed[0])))
        continue
    if not island and tags.get('highway')=='motorway' and tags.get('bridge')=='yes' and tags.get('ref','').split(';')[0] in ('I 15','I 215'):
        # Match the two directions before applying length and proximity limits.
        if distance.max()<145 and 12<np.linalg.norm(p[-1]-p[0])<260 and raised.query(p)[0].min()>15:
            count=tags.get('lanes','3')
            lanes=min(6,int(count)) if count.isdigit() else 3
            axis=unit(p[-1]-p[0])
            mid=(p[0]+p[-1])*.5
            # At the downtown split the route follows the express lanes.
            # Accept the adjacent mainline only if the pavement was baked.
            if distance.max()>=4:
                if not (40.715<mid[1]/scale[1]+origin[1]<40.75 and 'I 15' in tags['ref']):continue
                if not np.all(pages[tuple((samples(p,4)/cell/4).astype(int).T[::-1])]):continue
            # A crossing through route requires its own elevated mesh.
            # A recessed-only bridge here would block that route with walls.
            nearby=tree.query_ball_point(mid,np.linalg.norm(p[-1]-p[0])*.5+10)
            if nearby and np.min(abs(tangent[nearby]@axis))<.82:continue
            candidates.append((p,lanes,station[0],mid,axis,tags['ref'].split(';')[0]))
        continue
    if distance.min()>25 or np.searchsorted(starts,station.min(),side='right')!=np.searchsorted(starts,station.max(),side='right'):continue
    lo,hi=station.min(),station.max()
    if len(p)==1:
        if distance[0]<3 and tags['highway']=='crossing' and tags.get('crossing')!='unmarked':
            for y in range(-1,2):
                for x in range(-1,2):
                    a,b=(p[0]/cell/4).astype(int)+[x,y]
                    if pages[b,a] and np.linalg.norm(((np.array([a,b])+.5)*4*cell)-p[0])<36:
                        key=int(pages[b,a])
                        center=(np.array([a,b])+.5)*cell*4
                        if key not in walks or np.linalg.norm(center-p[0])<np.linalg.norm(center-walks[key][:2]):
                            walks[key]=np.r_[p[0],tangent[lo]]
        continue
    if tags.get('barrier')=='guard_rail':
        rails.append(p)
    lanes=tags.get('lanes','2')
    lanes=min(6,int(lanes)) if lanes.isdigit() else 2
    legacy=lo<starts[1]
    eligible=tags.get('highway') in ('trunk','primary') if legacy else mountain[lo] and tags.get('highway') in ('motorway','secondary')
    if island:
        legacy=False
        eligible=tags.get('highway') in ('trunk','primary','secondary','tertiary') and mountain[lo]
    if tags.get('bridge')=='yes' and eligible and distance.max()<(21 if legacy else 4) and hi-lo>=8:
        bridges.append((p,lanes,lo,hi))
    if distance.max()<3 and 'mph' in tags.get('maxspeed','') and hi-lo>6:
        speed=tags['maxspeed'].split()[0]
        if speed.isdigit():speeds.append((lo,hi,int(speed),lanes,tags.get('oneway')=='yes'))
# Require overlapping opposing spans, including short or split OSM ways.
paired=set()
for i,(p,lanes,k,mid,axis,ref) in enumerate(candidates):
    for j,(q,_,_,other,v,road) in enumerate(candidates[:i]):
        if ref!=road or axis@v>-.93:continue
        across=abs((mid-other)@right(axis))
        if not 6<across<68:continue
        along=abs((mid-other)@axis)
        if along<.5*(np.linalg.norm(p[-1]-p[0])+np.linalg.norm(q[-1]-q[0]))-5:
            paired.update((i,j))
for i in sorted(paired):
    p,lanes,k,*_=candidates[i]
    freewayDecks.add(len(bridges))
    bridges.append((p,lanes,k,k))
print('raised decks',len(flyovers),'unpaired ways',len(candidates)-len(paired))
print('freeway decks' ,len(freewayDecks),'bridges',len(bridges),'mapped rails',len(rails),'speed sections',len(speeds))
# Retain the original smooth grade on the decks. Open a recessed channel
# underneath, sharing the cut between neighboring carriageways.
blocked=np.zeros(len(track),bool)
for index,(p,lanes,lo,hi) in enumerate(bridges):
    blocked[max(0,lo-9):hi+10]=True
    line=samples(p,2)
    if index in freewayDecks:
        for group in tree.query_ball_point(line[::4],28):blocked[group]=True
    axis=unit(np.gradient(line,axis=0))
    w=1.8*lanes+1.35
    cross=line[:,None,:]+right(axis)[:,None,:]*np.linspace(-w,w,7)[None,:,None]
    z=height(cross.reshape(-1,2),True).reshape(len(line),7)
    assert z.min()>(0 if island else 1279)
    grid=np.concatenate([cross,(z+.035)[:,:,None]],axis=2)
    openings=set()
    if index in freewayDecks:
        for edge in (0,-1):
            for m,dist in enumerate(tree.query(grid[:,edge,:2])[0]):
                if dist<2.4:openings.update((k,edge) for k in range(m-4,m+4))
    for m,(a,b) in enumerate(zip(grid,grid[1:])):
        for k in range(6):quad(20,a[k],a[k+1],b[k+1],b[k])
        for k in [0,-1]:
            if (m,k) in openings:continue
            wall(23,a[k],b[k],.87,1.05)
            inner=1 if k==0 else -2
            u=a[k]+.16*(a[inner]-a[k])
            v=b[k]+.16*(b[inner]-b[k])
            wall(23,u,v,.87,.05)
            top=np.array([0,0,.87])
            quad(23,u+top,v+top,b[k]+top,a[k]+top)
        quad(24,a[0]-[0,0,1],a[-1]-[0,0,1],b[-1]-[0,0,1],b[0]-[0,0,1])
    for i in range(8,len(line)-6,13):
        for k in (1,5):post(grid[i,k],.75,-.8,8,24)
    for i in (0,-1):wall(24,grid[i,0],grid[i,-1],0,6)
    for x in range(int(line[:,0].min()/cell[0])-5,int(line[:,0].max()/cell[0])+6):
        for y in range(int(line[:,1].min()/cell[1])-4,int(line[:,1].max()/cell[1])+5):
            q=[x,y]*cell
            k=np.argmin(np.linalg.norm(line-q,axis=1))
            along=np.dot(q-line[k],axis[k])
            edge=min(k*2+along,(len(line)-1-k)*2-along)
            depth=6.5*np.clip((edge-5)/10,0,1)*np.clip((w+10-np.linalg.norm(q-line[k]))/8,0,1)
            key=int(pages[y//4,x//4])
            if key and depth>0:
                slot=y%4*4+x%4
                cuts[key][slot]=max(cuts[key][slot],depth)
# Adjacent carriageways have staggered abutments. Protect every terrain
# triangle touched by an approach so its neighbor cannot carve a hole in it.
from shapely import polygons,union_all,contains_xy
deck=union_all(polygons([[t[:2],t[4:6],t[8:10]] for group in tiles.values() for t in group if t[3]==20])) if bridges else union_all([])
approaches=[]
for p,lanes,lo,hi in bridges:
    for end,adj in ((p[0],p[1]),(p[-1],p[-2])):
        axis=unit(end-adj)
        for distance in range(26):
            for lateral in np.arange(-lanes*1.8-1,lanes*1.8+1,.5):
                approaches.append(end+distance*axis+lateral*right(axis))
for offset in np.arange(-4,4.1,.5):
    approaches.extend((track+right(tangent)*offset)[blocked])
points=np.asarray(approaches).reshape(-1,2)
if freewayDecks:
    # Protect all adjacent through lanes, including the opposite carriageway
    # when its deck starts later. Use the actual baked segment widths.
    from shapely import prepare
    deck=deck.buffer(-.02)
    prepare(deck)
    spans=np.vstack([samples(bridges[i][0],4) for i in freewayDecks])
    # Use nearby atlas pages even past the reference route endpoints.
    # Include adjacent ramps, but leave transverse underpasses open.
    offsets=np.mgrid[-2:3,-2:3].reshape(2,-1).T
    xy=np.unique(((spans/(4*cell)).astype(int)[:,None,:]+offsets).reshape(-1,2),axis=0)
    segments=set()
    for x,y in xy:
        start=int(pages[y,x])*4
        if start:
            for seg in data[start+20:start+20+8*int(data[start])].reshape(-1,8):
                segments.add(tuple(seg[:5]))
    strips=[]
    nearby=cKDTree(spans)
    # Keep a continuous shoulder envelope even at split and merge tapers.
    ids=np.flatnonzero(nearby.query(track)[0]<48)
    ids=ids[~np.isin(ids,starts)]
    normal=right(unit(track[ids]-track[ids-1]))
    strips.extend(track[ids]+normal*d for d in np.arange(-9,9.1,.5))
    for x,y,dx,dy,w in segments:
        v=np.array([dx,dy],float)
        length=np.linalg.norm(v)
        if length<.01:continue
        axis=v/length
        mid=np.array([x,y])+v*.5
        if nearby.query(mid)[0]>38+length*.5:continue
        if abs(axis@tangent[tree.query(mid)[1]])<.8:continue
        line=mid+np.linspace(-.5,.5,int(length)+2)[:,None]*v
        lateral=np.linspace(-w-.25,w+.25,int(2*w)+3)
        strips.append((line[:,None,:]+lateral[None,:,None]*right(axis)).reshape(-1,2))
    points=np.vstack([points,*strips])
for q in points[~contains_xy(deck,*points.T)]:
    x,y=np.floor(q/cell).astype(int)
    for a,b in ((x,y),(x+1,y),(x,y+1),(x+1,y+1)):
        key=int(pages[b//4,a//4])
        if key in cuts:cuts[key][b%4*4+a%4]=0
# Independent elevated pavements. The terrain and its spline remain intact
# for transverse traffic. The second vertex stores the deck heading plus 10.
for line,width,flat in flyovers:
    axis=unit(np.gradient(line,axis=0))
    length=np.r_[0,np.cumsum(np.linalg.norm(np.diff(line,axis=0),axis=1))]
    t=np.clip(np.minimum(length,length[-1]-length)/200,0,1)
    lift=7.4*t*t*(3-2*t)
    cross=line[:,None,:]+right(axis)[:,None,:]*(width[:,None]*np.linspace(-1,1,7))[...,None]
    z=height(cross.reshape(-1,2),True).reshape(len(line),7)
    if flat==49 and abs(axis[len(axis)//2,0])>.95:
        # 10600 South has existing high approaches on both sides of the
        # sunken freeway. Carry those over the trench without a second hill.
        s=length-length[-1]*.5
        crest=z[len(z)//2,3]+7.45
        left,rightEnd=z[0],z[-1]
        mid=np.full(7,crest)
        upper=CubicSpline([s[0],-175,-55,0,55,175,s[-1]],
            [left,left+3.9,mid-.35,mid,mid-.35,rightEnd+2.55,rightEnd],
            bc_type='natural')(s)
        z=upper-lift[:,None]
    elif flat==49:
        # Smooth the upper grade independently of the lower cross street.
        upper=gaussian_filter1d(z+lift[:,None],10,axis=0)
        if line[:,1].mean()<(40.625-origin[1])*scale[1]:
            # Avoid transferring the cross street's longitudinal grade to
            # the full width of a freeway deck.
            upper+=(upper[:,3:4]-upper)*(.68*t[:,None])
        z+=(upper-z-lift[:,None])*np.minimum(1,t[:,None]*4)
    grid=np.concatenate([cross,(z+lift[:,None]+.035*np.minimum(1,t[:,None]*10))[:,:,None]],axis=2)
    for i,(a,b) in enumerate(zip(grid,grid[1:])):
        direction=10+np.arctan2(axis[i,1],axis[i,0])
        for k in range(6):quad(20,a[k],a[k+1],b[k+1],b[k],direction)
        for k in (0,-1):wall(23,a[k],b[k],.88,1)
        quad(24,a[0]-[0,0,1],a[-1]-[0,0,1],b[-1]-[0,0,1],b[0]-[0,0,1])
    for i in range(50,len(line)-45,16):
        for k in (1,5):
            q=grid[i,k]
            # Place piers only where no lower road crosses the span.
            x,y=(q[:2]/cell/4).astype(int)
            j=4*int(pages[y,x])
            seg=data[j+20:j+20+8*int(data[j])].reshape(-1,8)
            d=q[:2]-seg[:,:2];v=seg[:,2:4]
            t=np.clip((v*d).sum(1)/(v*v).sum(1),0,1)
            transverse=abs(unit(v)@axis[i])<.93
            if np.all(np.linalg.norm(d-v*t[:,None],axis=1)[transverse]>seg[transverse,4]+2):
                post(q,1.15,-.8,9,24)
    for group in tree.query_ball_point(line[::4],25):blocked[group]=True
# Use actual rail alignments outside the pavement, augment tight highway bends.
def clearance(p):
    x,y=(p/cell/4).astype(int)
    j=4*int(pages[y,x])
    if not j:return -np.inf
    s=data[j+20:j+20+8*int(data[j])].reshape(-1,8)
    d=p-s[:,:2];v=s[:,2:4]
    t=np.clip((v*d).sum(1)/(v*v).sum(1),0,1)
    return np.min(np.linalg.norm(d-v*t[:,None],axis=1)-s[:,4],initial=np.inf)
def clear(p):
    return clearance(p)>.3
railpoints=[]
def addrail(line):
    z=height(line)
    good=[clear(q) and h>(0 if island else 1279) for q,h in zip(line,z)]
    for a,b,ok in zip(np.c_[line,z],np.c_[line,z][1:],np.logical_and(good[1:],good[:-1])):
        distance,j=tree.query(a[:2])
        if ok and abs(a[2]-b[2])<.8 and (not blocked[j] or (oahu and distance>40)):
            rail([a,b])
            railpoints.append(a[:2])
for p in rails:addrail(samples(p))
mapped=cKDTree(railpoints) if railpoints else None
signs=[]
def sign(j,kind,value=0):
    v=tangent[j]
    for offset in np.arange(5.4,16,1):
        q=track[j]+right(v)*offset
        h=height(q)
        if h<(1 if island else 1279) or not clear(q):continue
        if abs(h-height(track[j]))>1.6 or blocked[j]:return
        a=np.r_[q-right(v)*.61,h];b=np.r_[q+right(v)*.61,h]
        post(np.r_[q,h],.05,2.2,.6)
        wall(kind,a,b,3.22,-1.66,value)
        signs.append(j)
        return
last=0
for lo,hi,speed,lanes,one in sorted(speeds):
    if speed!=last and (not signs or lo-signs[-1]>65):
        sign(min(hi,lo+18),25,speed)
        last=speed
curve=np.gradient(np.unwrap(np.arctan2(tangent[:,0],tangent[:,1])))/2
bend=gaussian_filter1d(curve,14)
for side in (-1,1):
    mask=(bend*side<-.002)&~blocked&mountain
    changes=np.flatnonzero(np.diff(np.r_[False,mask,False])).reshape(-1,2)
    for a,b in changes:
        if b-a<20:continue
        if all(abs(a-40-j)>35 for j in signs):sign(a-40,26,-side)
        j=np.arange(a,b,2)
        line=track[j]+right(tangent[j])*side*5.4
        if mapped is None or mapped.query(line)[0].min()>5:addrail(line)
print('rail segments',len(railpoints),'signs',len(signs),'crosswalk pages',len(walks),'cuts',len(cuts))
if localSpeeds:
    # Estimate a speed sign just beyond the beginning of long mapped sections.
    # Skip junctions, unsupported posts and roads omitted by the grade cook.
    placed=[]
    for p,speed in localSpeeds:
        s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
        if s[-1]<100:continue
        a,c,b=np.column_stack([np.interp([31,36,41],s,axis) for axis in p.T])
        if np.linalg.norm(b-a)<9.8 or tree.query(c)[0]<40:continue
        if placed and np.min(np.linalg.norm(np.asarray(placed)-c,axis=1))<240:continue
        if not -16<clearance(c)<-1:continue
        r=right(unit(b-a))
        for offset in np.arange(5.,17):
            q=c+r*offset
            if not 1<clearance(q)<3:continue
            h=height(q)
            if h<1 or abs(h-height(c))>1.6:continue
            if mapped is not None and mapped.query(q)[0]<1:continue
            post(np.r_[q,h],.05,2.2,.6)
            wall(25,np.r_[q-r*.61,h],np.r_[q+r*.61,h],3.22,-1.66,speed)
            placed.append(q)
            break
    print('off-route speed signs',len(placed))
with open(root/'roadside.bin','wb') as out:
    out.write(struct.pack('<4sIII',b'RDS1',len(cuts),len(walks),len(tiles)))
    for table in (cuts,walks):
        for key,v in sorted(table.items()):
            out.write(struct.pack('<I',key))
            out.write(np.asarray(v,'<f4').tobytes())
    for (x,y),tris in sorted(tiles.items()):
        out.write(struct.pack('<iiI',x,y,len(tris)))
        out.write(np.asarray(tris,'<f4').tobytes())
print('triangles',sum(map(len,tiles.values())))
