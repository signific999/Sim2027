"""Cook Swiss river crossings and roadside guardrails into RDS1.

Run after swiss_cities.py and swiss_dem.py. From the project root use
python tools/scenery/swiss_bridges.py --extract --dest data
to refresh all five Swiss regions. Without --dest the files go to
build/swiss-bridges. Heights are estimated in metres EGM2008. Water stays
under each span. OSM provides alignments, not structural profiles.
Supplement mapped guardrails only on exposed high mountain roads.

For a staged RIV1 expansion after the base cook, add --only oberland
--river build/swiss-rivers/interlaken.riv --dest build/swiss-rivers/bridges
--reports build/swiss-rivers/bridges. Only supplement mapped bridge ways.
"""
from collections import defaultdict
import argparse
import gzip
import json
from pathlib import Path
import struct

import numpy as np
from swiss_cities import CACHE, layouts, MAJOR, sample_line
import shapely as sh

TAGS = CACHE/'bridge-tags.jsonl'
RAILS = CACHE/'guard-rails.jsonl'


def extract():
    import osmium as osm
    source = (osm.FileProcessor('build/switzerland.osm.pbf').with_locations('flex_mem')
              .with_filter(osm.filter.EntityFilter(osm.osm.WAY))
              .with_filter(osm.filter.KeyFilter('bridge','barrier')))
    with TAGS.open('w',encoding='utf8') as out, RAILS.open('w',encoding='utf8') as rails:
        for w in source:
            if len(w.nodes)<2:continue
            if w.tags.get('highway') and w.tags.get('bridge','no') not in ('no','culvert'):
                out.write(json.dumps([w.nodes[0].ref,w.nodes[-1].ref,dict(w.tags),w.id])+'\n')
            if (w.tags.get('barrier')=='guard_rail' and w.tags.get('tunnel','no')=='no'
                    and w.tags.get('layer','0')=='0'):
                rails.write(json.dumps([(n.lon,n.lat) for n in w.nodes])+'\n')


def basis(t):
    return (1-t)**3/6, 2/3-t*t+t**3/2, 2/3-(1-t)**2+(1-t)**3/2, t**3/6


class Survey:
    def __init__(self, layout, source, dem=None):
        nx,ny,w,s,ex,sy,name=layout
        self.city=Path(name).name
        self.origin=np.array([w,s])
        self.scale=np.array([ex,sy])
        self.bound=np.array([nx,ny])*self.scale/4096
        raw=np.memmap(source/name/'roads.bin','<f4','r')
        self.pages=raw[:nx*ny].view('<u4').reshape(ny,nx)
        self.data=raw[nx*ny:]
        path=dem if dem is not None else source/'surveys/switzerland.dem'
        with path.open('rb') as f:
            tag,width,height,ppd,west,north=struct.unpack('<4siiidd',f.read(32))
        if tag!=b'DEM1':raise ValueError('Missing Swiss water survey')
        self.grid=np.memmap(path,'<i2','r',offset=32,shape=(height,width))
        self.corner=np.array([west,north])
        self.spacing=np.array([ppd,-ppd])

    def water(self,p):
        x,y=np.floor((p/self.scale+self.origin-self.corner)*self.spacing+.5).astype(int).T
        sample=self.grid[y,x]
        return sample&1,sample/6.

    def grade(self,p):
        uv=p*16384/self.scale
        x,y=np.floor(uv).astype(int).T
        z=np.zeros(len(x))
        complete=np.ones(len(x),bool)
        for i,a in enumerate(basis(uv[:,0]-x),-1):
            for j,b in enumerate(basis(uv[:,1]-y),-1):
                key=self.pages[(y+j)//4,(x+i)//4]
                post=self.data[key*4+4+(x+i)%4+4*((y+j)%4)]
                complete&=(key!=0)&(post!=0)
                z+=a*b*post
        return np.where(complete,z,np.nan)

    def lines(self,tags):
        groups=defaultdict(list)
        with gzip.open(CACHE/(self.city+'.gz'),'rt') as f:
            for row in map(json.loads,f):
                if row[0]!='street':continue
                _,kind,one,name,ref,lanes,surf,layer,pts,lit=row
                if kind.removesuffix('_link') not in MAJOR and kind!='unclassified':continue
                key=tuple(sorted([pts[0][0],pts[-1][0]]))
                if key not in tags or layer.startswith('-'):continue
                p=(np.array([pt[1:] for pt in pts])-self.origin)*self.scale
                if (p<60).any() or (p>self.bound-60).any():continue
                count=max(1,min(6,int(lanes))) if lanes.isdigit() else (1 if one else 2)
                width=max(2.3 if one else 3.1,count*1.75+(.2 if kind=='unclassified' else .7))
                groups[name or ref,kind,one,width,layer].append(sh.LineString(p))
        for (name,kind,one,width,layer),parts in groups.items():
            for line in sh.get_parts(sh.line_merge(sh.MultiLineString(parts))):
                if line.length>=14 and line.is_simple:
                    yield name,width,np.array(line.coords)


def unit(v):
    return v/np.maximum(np.linalg.norm(v,axis=-1,keepdims=True),1e-9)


def crossings(survey,tags):
    # Pair parallel carriageways on one span. A second parapet down
    # the middle would otherwise obstruct the median and tram tracks.
    candidates=[]
    for name,width,line in survey.lines(tags):
        p=sample_line(line,3)
        wet,_=survey.water(p)
        if 7<=len(p)<=111 and wet.sum()>=3:
            candidates.append((name,width,p))
    used=set()
    for i,(name,width,p) in enumerate(candidates):
        if i in used:continue
        for j in range(i+1,len(candidates)):
            other,w,q=candidates[j]
            if j in used or name!=other or abs(len(q)-len(p))>6:continue
            if (q[-1]-q[0])@(p[-1]-p[0])<0:q=q[::-1]
            if np.linalg.norm(q[0]-p[0])>21:continue
            q=np.column_stack([np.interp(np.linspace(0,1,len(p)),np.linspace(0,1,len(q)),v) for v in q.T])
            cross=unit(np.gradient(p,axis=0))[:,::-1]*[1,-1]
            d=((q-p)*cross).sum(axis=1)
            if not (abs(d.mean())>3 and abs(d).max()<17 and np.ptp(d)<6 and
                    np.linalg.norm(p-q,axis=1).max()<22):continue
            used.add(j)
            p=(p+q)/2
            width=max(width,w)+abs(d).max()/2
            break
        yield name,width+.85,p


def span(survey,width,p,water=None):
    if water is None:water=survey.water
    # Continue onto dry ground where a coarse water post straddles a bank.
    ends=[]
    for a in (p,p[::-1]):
        probes=a[0]+unit(a[0]-a[1])*np.arange(6,31,2)[:,None]
        wet,_=water(probes)
        dry=np.flatnonzero(wet==0)
        if not len(dry):return
        ends.append(probes[dry[0]])
    line=sample_line(np.vstack([ends[0],p,ends[1]]),3.)
    axis=unit(np.gradient(line,axis=0))
    normal=axis[:,::-1]*[1,-1]
    sections=2*int(np.ceil(width/3))
    xy=line[:,None,:]+normal[:,None,:]*np.linspace(-width,width,sections+1)[None,:,None]
    grade=survey.grade(xy.reshape(-1,2)).reshape(xy.shape[:2])
    if not np.isfinite(grade).all():return
    wet,level=water(line)
    if not wet.any():return
    along=np.r_[0,np.cumsum(np.linalg.norm(np.diff(line,axis=0),axis=1))]
    t=along[:,None]/along[-1]
    # End rows match the simulator's tire-contact spline exactly. Smooth
    # out the DEM's water trench rather than lifting it a constant amount.
    start,finish=grade[[0,-1],sections//2]
    base=start*(1-t)+finish*t
    crest=np.maximum(base,np.median(level[wet==1])+min(3.4,along[-1]*.025))
    crest=crest+.4
    feather=np.minimum(1,np.minimum(t,1-t)*3)
    top=base+(crest-base)*feather*feather*(3-2*feather)
    edge=(grade[0]-start)*(1-t)+(grade[-1]-finish)*t
    z=np.maximum(top+edge*(1-feather),grade+.04*feather)
    slope=np.diff(z[:,sections//2])/np.diff(along)
    if np.max(abs(slope))>.155 or np.min((z[:,sections//2]-level)[wet==1])<.03:return
    grid=np.concatenate([xy,z[:,:,None]],axis=2)
    if np.max(abs(np.diff(grid[:,:,:2],axis=0)).sum(axis=2))>=11:return
    return grid,axis,along


def emit(tiles,grid,axis,along,pier_base=None,close_ends=False):
    def quad(kind,a,b,c,d,param=0):
        block=tuple(np.floor(a[:2]/512).astype(int))
        for x,y,z,uv in ((a,b,c,0),(a,c,d,1)):
            tiles[block].append([*x,kind,*y,param,*z,uv])
    for i,(a,b) in enumerate(zip(grid,grid[1:])):
        heading=10+np.arctan2(axis[i,1],axis[i,0])
        for k in range(len(a)-1):
            quad(20,a[k],a[k+1],b[k+1],b[k],heading)
        if along[i]>8 and along[-1]-along[i+1]>8:
            for k in (0,-1):
                quad(23,a[k]-[0,0,.75],b[k]-[0,0,.75],b[k]+[0,0,.78],a[k]+[0,0,.78])
        elif close_ends:
            # A low bank view exposes the gap between the soffit and the
            # deck beyond each parapet. Keep these faces below the deck.
            # Type 24 is visual concrete and never creates a barrier.
            for k in (0,-1):
                quad(24,a[k]-[0,0,.75],b[k]-[0,0,.75],b[k],a[k])
        quad(24,a[0]-[0,0,.75],a[-1]-[0,0,.75],b[-1]-[0,0,.75],b[0]-[0,0,.75])
    if close_ends:
        for row in (grid[0],grid[-1]):
            for a,b in zip(row,row[1:]):
                quad(24,a-[0,0,.75],b-[0,0,.75],b,a)
    for i in range(11,len(grid)-9,12):
        for k in (1,-2):
            p=grid[i,k]
            bottom=p[2]-8 if pier_base is None else pier_base(p[:2])
            if bottom is None or bottom>=p[2]-.75:continue
            for d in ([.8,0,0],[0,.8,0]):
                foot=np.r_[p[:2],bottom]
                quad(24,foot-d,foot+d,p+d-[0,0,.7],p-d-[0,0,.7])


def clearance(survey,a,b):
    # The packed grade data includes roadway half-widths. Test the whole
    # beam (including bends near junctions), not just its end posts.
    cell=np.floor((a+b)*2048/survey.scale).astype(int)
    x,y=cell
    best=np.inf
    beam=sh.LineString([a,b])
    for key in survey.pages[y-1:y+2,x-1:x+2].ravel():
        offset=int(key)*4
        if not offset:continue
        count=int(survey.data[offset])
        if not count:continue
        segments=survey.data[offset+20:offset+20+8*count].reshape(-1,8)
        ends=np.stack([segments[:,:2],segments[:,:2]+segments[:,2:4]],axis=1)
        best=min(best,np.min(sh.distance(sh.linestrings(ends),beam)-segments[:,4]))
    return best


def safety_index(survey):
    # Protect nearby public turnouts as well as the graded paths. This
    # deliberately includes service roads without a visual stroke.
    ways=[]
    widths=[]
    candidates=[]
    with gzip.open(CACHE/(survey.city+'.gz'),'rt') as f:
        for row in map(json.loads,f):
            if row[0]!='street':continue
            _,kind,one,name,ref,lanes,surf,layer,pts,lit=row
            p=(np.array([pt[1:] for pt in pts])-survey.origin)*survey.scale
            count=max(1,min(6,int(lanes))) if lanes.isdigit() else (1 if one else 2)
            major=kind.removesuffix('_link') in MAJOR
            width=max(2.3 if one else 3.25,count*1.8+(.95 if major else .28))
            idx=len(ways)
            ways.append(sh.LineString(p))
            widths.append(width)
            if (kind in ('primary','secondary','tertiary') and layer in ('','0') and not one
                    and (p>60).all() and (p<survey.bound-60).all() and ways[-1].length>50):
                candidates.append((idx,p,width))
    return sh.STRtree(ways),np.asarray(widths),candidates


def road_buffer(xy,index,widths,owner=None):
    edges=sh.linestrings(np.stack((xy[:-1],xy[1:]),axis=1))
    i,j=index.query(edges,predicate='dwithin',distance=18)
    margin=sh.distance(edges[i],index.geometries[j])-widths[j]
    clear=np.ones(len(edges),bool)
    limit=.2 if owner is None else np.where(j==owner,.4,5.)
    clear[i[margin<limit]]=False
    return clear


def rail_paths(survey):
    index,widths,candidates=safety_index(survey)
    mapped=[]
    with RAILS.open() as src:
        for line in map(json.loads,src):
            xy=(np.array(line)-survey.origin)*survey.scale
            if (xy<55).any() or (xy>survey.bound-55).any():continue
            mapped.append(sh.LineString(xy))
            p=sample_line(xy,3.5)
            yield p,road_buffer(p,index,widths),False
    existing=sh.STRtree(mapped)
    for owner,xy,width in candidates:
        p=sample_line(xy,3.5)
        _,height=survey.water(p)
        if height.max()<1200:continue
        normal=unit(np.gradient(p,axis=0))[:,::-1]*[1,-1]
        # A bend must turn at least 30 degrees over roughly 42 metres.
        station=np.arange(len(p))
        before=unit(p-p[np.maximum(0,station-6)])
        after=unit(p[np.minimum(station+6,len(p)-1)]-p)
        bend=np.sum(before*after,axis=1)<np.cos(np.pi/6)
        bend[[0,-1]]=False
        near=np.convolve(bend.astype(int),np.ones(13),mode='same')>0
        for sign in (1,-1):
            # Require a surveyed downhill drop beside the road. Smooth,
            # gentle verges, uphill shoulders and bridge decks stay clear.
            _,outside=survey.water(p+sign*normal*32)
            exposed=near&(height>1200)&(height-outside>=10)
            if not exposed.any():continue
            q=p+sign*normal*(width+.95)
            clear=road_buffer(q,index,widths,owner)&exposed[1:]&exposed[:-1]
            clear[:2]=clear[-2:]=False
            i,_=existing.query(sh.points(q[:-1]),predicate='dwithin',distance=10)
            clear[i]=False
            yield q,clear,True


def guardrails(survey,tiles,bridges):
    # The RDS1 first triangle is also the collision beam. Do not displace
    # it into adjacent lanes, across junctions or over a raised deck.
    def quad(kind,a,b,low,high):
        key=tuple(np.floor(a[:2]/512).astype(int))
        p,q=a+[0,0,low],b+[0,0,low]
        u,v=a+[0,0,high],b+[0,0,high]
        tiles[key].extend(([*p,kind,*q,0,*v,0],[*p,kind,*v,0,*u,1]))

    count=0
    lengths=[0.,0.]
    for p,clear,inferred in rail_paths(survey):
        if not clear.any():continue
        z=survey.grade(p)
        wet,_=survey.water(p)
        ok=np.isfinite(z)&(wet==0)
        dist=np.linalg.norm(np.diff(p,axis=0),axis=1)
        clear&=ok[:-1]&ok[1:]&(dist>.2)&(dist<=5)&(abs(np.diff(z))<.22*dist)
        for i in np.flatnonzero(clear):
            a,b=p[i:i+2]
            if len(bridges.query(sh.LineString([a,b]),predicate='intersects')):clear[i]=False
            elif not .25<=clearance(survey,a,b)<=3.5:clear[i]=False
        runs=np.flatnonzero(np.diff(np.r_[False,clear,False])).reshape(-1,2)
        for lo,hi in runs:
            length=dist[lo:hi].sum()
            if length<(18 if inferred else 5):continue
            for i in range(lo,hi+1):
                start=np.r_[p[i],z[i]]
                if i<hi:quad(22,start,np.r_[p[i+1],z[i+1]],.51,.84)
                for axis in ([.069,0,0],[0,.069,0]):
                    quad(21,start-axis,start+axis,-.34,.8)
            count+=hi-lo
            lengths[inferred]+=length
    return count,lengths


class River:
    """Sample the full-weight interior of a RIV1 grid in road-pack metres."""
    def __init__(self,path,survey):
        with path.open('rb') as f:
            magic,w,h,reserved,x,y,sx,sy=struct.unpack('<4siii4d',f.read(48))
        if ((magic,w,h)!=(b'RIV1',2048,2048) or reserved not in (0,1)
                or path.stat().st_size!=48+w*h*6+reserved*4*512*512
                or not (abs(x)<=180 and abs(y)<=90 and 4000<=sx<=250000
                        and 4000<=sy<=250000 and y-(h-1)/sy>=-90)):
            raise ValueError('Invalid RIV1 river survey')
        self.data=np.memmap(path,'<i2','r',offset=48,shape=(3,h,w))
        if (self.data[0].min()<0 or self.data[1].min()<-32000 or self.data[1].max()>32000
                or self.data[2].min()<-100 or self.data[2].max()>1200):
            raise ValueError('Invalid RIV1 sample')
        self.survey=survey
        self.origin=np.array([x,y])
        self.spacing=np.array([sx,-sy])

    def sample(self,p):
        uv=p/self.survey.scale+self.survey.origin-self.origin
        uv[:,0]=(uv[:,0]+180)%360-180
        uv*=self.spacing
        valid=((uv>=32)&(uv<=2047-32)).all(axis=1)
        x,y=np.clip(uv,0,2046).T
        i,j=x.astype(int),y.astype(int)
        a,b=x-i,y-j
        values=np.zeros((3,len(p)))
        wet_distance,wet_depth,dry_weight=np.zeros_like(values)
        for u,v,weight in ((0,0,(1-a)*(1-b)),(0,1,(1-a)*b),(1,0,a*(1-b)),(1,1,a*b)):
            post=self.data[:,j+v,i+u]
            valid&=post[0]>0
            values+=post*weight
            wet=post[1]>0
            wet_distance+=np.maximum(post[1],0)*weight
            wet_depth+=post[2]*weight*wet
            dry_weight+=weight*(~wet)
        # As in RiverPatch::refine, never mix depth with bank protection.
        signed=values[1]
        depth=np.where(signed>0,np.maximum(2.,wet_depth*signed/np.maximum(.001,wet_distance)),
                       (values[2]-wet_depth)/np.maximum(.0001,dry_weight))
        return valid,signed>0,values[0]/16.,depth/100.

    def water(self,p):
        valid,wet,z,_=self.sample(p)
        mask,level=self.survey.water(p)
        return np.where(valid,wet,mask),np.where(valid,z,level)

    def pier_base(self,point):
        # Keep extra supports in surveyed water only. Avoid placing an
        # obstruction on another road below an elevated crossing.
        valid,wet,z,depth=self.sample(point[None])
        if valid[0] and wet[0]:return z[0]-max(.02,depth[0])-.5


def river_spans(survey,tags,river):
    for name,width,line in survey.lines(tags):
        p=sample_line(line,3)
        if not 7<=len(p)<=201:continue
        valid,wet,_,_=river.sample(p)
        if np.count_nonzero(valid&wet)<3:continue
        width+=.85
        result=span(survey,width,p,river.water)
        if result is None:continue
        grid=result[0]
        # Check both edges as well as centre and keep the underside clear.
        grade=np.abs(np.diff(grid[:,:,2],axis=0))/np.linalg.norm(np.diff(grid[:,:,:2],axis=0),axis=2)
        pts=grid.reshape(-1,3)
        valid,wet,level,_=river.sample(pts[:,:2])
        if grade.max()>.155 or np.any(valid&wet&(pts[:,2]<level+.8)):continue
        yield name,width,result


def cook(layout,tags,source,dest,dem=None,river=None,reports=CACHE):
    s=Survey(layout,source,dem)
    patch=River(river,s) if river is not None else None
    tiles=defaultdict(list)
    report=[]
    occupied=[]
    for name,width,p in crossings(s,tags):
        result=span(s,width,p)
        if result is None:continue
        grid,axis,along=result
        if (grid[:,:,:2]<0).any() or (grid[:,:,:2]>=s.bound).any():
            raise ValueError('Span exceeds atlas bounds')
        line=grid[:,grid.shape[1]//2]
        # The runtime can select only one upper surface at a coordinate.
        # Do not layer conflicting estimates at stacked flyovers or merges.
        center=sh.LineString(line[:,:2])
        if any(center.distance(previous)<max(width,w)+.25 for previous,w in occupied):continue
        occupied.append((center,width))
        close_ends=False
        if patch is not None:
            valid,wet,_,_=patch.sample(line[:,:2])
            close_ends=np.any(valid&wet)
        emit(tiles,*result,close_ends=close_ends)
        report.append([name,float(width),line.tolist()])
    bridges=sh.STRtree([sh.LineString(np.asarray(line)[:,:2]).buffer(width+5)
                        for name,width,line in report])
    count,lengths=guardrails(s,tiles,bridges)
    if patch is not None:
        # Build the existing catalogue first. Never replace its decks or
        # remove guardrails in response to a higher-resolution water mask.
        rails=sh.STRtree([sh.LineString([row[:2],row[4:6]]) for tile in tiles.values()
                          for row in tile if row[3]==22 and row[11]==0])
        for name,width,result in river_spans(s,tags,patch):
            grid=result[0]
            if (grid[:,:,:2]<0).any() or (grid[:,:,:2]>=s.bound).any():continue
            line=grid[:,grid.shape[1]//2]
            center=sh.LineString(line[:,:2])
            if any(center.distance(previous)<width+w+.25 for previous,w in occupied):continue
            if len(rails.query(center,predicate='dwithin',distance=width+.25)):continue
            occupied.append((center,width))
            emit(tiles,*result,pier_base=patch.pier_base,close_ends=True)
            report.append([name,float(width),line.tolist()])
    if len(tiles)>4096:
        raise ValueError('Invalid Swiss bridge tile count')
    folder=dest/layout[-1]
    folder.mkdir(parents=True,exist_ok=True)
    with (folder/'roadside.bin').open('wb') as f:
        f.write(struct.pack('<4sIII',b'RDS1',0,0,len(tiles)))
        for (x,y),tris in sorted(tiles.items()):
            data=np.asarray(tris,'<f4').reshape(-1,3,4)
            if len(data)>65536 or not np.isfinite(data).all():
                raise ValueError('Invalid bridge tile')
            deck=data[data[:,0,3]==20]
            if (abs(deck[:,0:1,:2]-deck[:,1:,:2]).sum(axis=(1,2))>=32).any():
                raise ValueError('Invalid raised deck triangle')
            rail=data[np.isin(data[:,0,3],[22,23])&(data[:,2,3]==0)]
            if (abs(rail[:,0,:2]-rail[:,1,:2]).sum(axis=1)>=12).any():
                raise ValueError('Invalid parapet edge')
            f.write(struct.pack('<iiI',x,y,len(tris)))
            f.write(data.tobytes())
    reports.mkdir(exist_ok=True,parents=True)
    (reports/(s.city+'-spans.json')).write_text(json.dumps(report))
    print(s.city,len(report),'spans',count,'guardrail beams',round(lengths[0]),'mapped m',
          round(lengths[1]),'inferred m',
          sum(map(len,tiles.values())),'triangles',flush=True)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--extract',action='store_true')
    parser.add_argument('--source',type=Path,default=Path('data'))
    parser.add_argument('--dem',type=Path,help='Override elevation survey for staged road packs')
    parser.add_argument('--dest',type=Path,default=Path('build/swiss-bridges'))
    parser.add_argument('--river',type=Path,help='Optional RIV1 refinement')
    parser.add_argument('--reports',type=Path,default=CACHE)
    parser.add_argument('--only',choices=[Path(row[-1]).name for row in layouts()])
    args=parser.parse_args()
    if args.extract or not TAGS.exists() or not RAILS.exists():extract()
    with TAGS.open(encoding='utf8') as f:
        tags={tuple(sorted((a,b))) for a,b,t,i in map(json.loads,f)}
    for layout in layouts():
        if args.only and args.only!=Path(layout[-1]).name:continue
        cook(layout,tags,args.source,args.dest,args.dem,args.river,args.reports)
