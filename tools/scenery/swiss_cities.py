"""Cook Swiss cities and Alpine roads from Geofabrik and GLO-30.

Run from the repository root. Coordinates are WGS84 longitude and latitude.
The render atlas uses a local linear metre frame and EGM2008 heights.
swiss_approaches.json selects surveyed paths by OSM end nodes. Half width
and flat landing length are metres. Elevation is estimated from the existing
graded deck controls and the GLO-30 height at the terminal junction.
"""
import argparse
from collections import defaultdict
from contextlib import ExitStack
import gzip
import json
import math
from pathlib import Path
import struct
import sys

sys.path[:0] = ['build/taxi-tools', 'deps/python']
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter1d, map_coordinates
from scipy.spatial import cKDTree
import street_pages
import streetlights

CACHE = Path('build/swiss-cities')
CATALOG = Path('src/world/scenery/city_layouts.inl')
HIGHWAYS = {'motorway','trunk','primary','secondary','tertiary','residential',
            'living_street','unclassified','service'}
ROUGH = {'dirt','gravel','unpaved','ground','grass','sand','fine_gravel'}
MAJOR = {'motorway','trunk','primary','secondary','tertiary'}
APPROACH_SHOULDER = 15. # metres beyond pavement, including 10 m of cut/fill taper


def layouts():
    for nx, ny, west, south, ex, sy, name in street_pages.LAYOUT.findall(CATALOG.read_text().replace(",Divider::White", "")):
        if name.startswith('swiss/'):
            yield int(nx), int(ny), float(west), float(south), int(ex), int(sy), name


def public(tags):
    return (tags.get('highway','').removesuffix('_link') in HIGHWAYS
            and tags.get('area') != 'yes' and tags.get('tunnel','no') == 'no'
            and tags.get('service') not in ('parking_aisle','driveway','emergency_access','drive-through')
            and tags.get('surface') not in ROUGH
            and all(tags.get(k) not in ('private','no','customers','permit','delivery')
                    for k in ('access','vehicle','motor_vehicle','motorcar')))


def extract():
    import osmium
    CACHE.mkdir(exist_ok=True, parents=True)
    with ExitStack() as stack:
        outputs = []
        for nx,ny,w,s,ex,sy,name in layouts():
            handle = stack.enter_context(gzip.open(CACHE/(Path(name).name+'.gz'),'wt',compresslevel=1))
            outputs.append((w,s,w+nx/4096,s+ny/4096,handle))
        ways = (osmium.FileProcessor('build/switzerland.osm.pbf').with_locations('flex_mem')
                .with_filter(osmium.filter.EntityFilter(osmium.osm.WAY))
                .with_filter(osmium.filter.KeyFilter('highway','building','aeroway')))
        count = 0
        for way in ways:
            if len(way.nodes)<2 or not way.nodes[0].location.valid():
                continue
            lon,lat = way.nodes[0].lon,way.nodes[0].lat
            for west,south,east,north,handle in outputs:
                if not (west-.01<lon<east+.01 and south-.01<lat<north+.01):
                    continue
                tags = way.tags
                if public(tags):
                    kind = tags['highway']
                    direction = tags.get('oneway','yes' if kind=='motorway' or tags.get('junction')=='roundabout' else 'no')
                    points = [[n.ref,n.lon,n.lat] for n in way.nodes]
                    if direction=='-1':
                        points.reverse()
                    record = ['street',kind,direction in ('yes','true','1','-1'),tags.get('name',''),
                              tags.get('ref',''),tags.get('lanes',''),tags.get('surface',''),
                              tags.get('layer','0'),points,tags.get('lit','')]
                elif way.is_closed() and (tags.get('aeroway')=='aerodrome' or tags.get('building') not in
                        (None,'no','construction','roof','carport','shed','garage','garages','greenhouse')):
                    record = ['field' if tags.get('aeroway')=='aerodrome' else 'roof',
                              tags.get('height',''),tags.get('building:levels',''),
                              [[n.lon,n.lat] for n in way.nodes]]
                else:
                    continue
                handle.write(json.dumps(record,separators=(',',':'))+'\n')
                count += 1
        print('Extracted',count,'features',flush=True)


class Terrain:
    def __init__(self, origin, scale, extent):
        import rasterio
        self.origin, self.scale = origin, scale
        x,y = np.floor(origin).astype(int)
        u,v = np.floor(origin+extent).astype(int)
        self.corner = np.array([x,v+1])
        self.grid = np.empty(((v-y+1)*3600,(u-x+1)*3600),np.float32)
        for i in range(x,u+1):
            for j in range(y,v+1):
                with rasterio.open(f'build/swiss-dem/N{j:02d}E{i:03d}.tif') as ds:
                    a,b=(v-j)*3600,(i-x)*3600
                    assert ds.shape==(3600,3600)
                    self.grid[a:a+3600,b:b+3600]=ds.read(1)

    def __call__(self,p):
        x,y = ((p/self.scale+self.origin-self.corner)*[3600,-3600]).T
        return map_coordinates(self.grid,[y,x],order=1,mode='nearest')


def sample_line(p,step):
    d=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]
    s=np.linspace(0,d[-1],max(2,1+math.ceil(d[-1]/step)))
    return np.column_stack([np.interp(s,d,x) for x in p.T])


def interior_lines(ways,origin,scale,size):
    """Clip crossing ways without dropping the in-pack part or joining gaps."""
    from shapely import LineString, box, get_parts
    upper=size*scale/4096-60
    bounds=box(60,60,*upper)
    for kind,one,name,ref,lanes,surface,layer,pts in ways:
        major=kind.removesuffix('_link') in MAJOR
        if not major and kind!='unclassified':
            continue
        count=max(1,min(6,int(lanes))) if lanes.isdigit() else (1 if one else 2)
        width=max(2.3 if one else 3.1,count*1.75+(.7 if major else .2))
        p=(np.array([q[1:] for q in pts])-origin)*scale
        if (p<60).any() or (p>upper).any():
            for part in get_parts(LineString(p).intersection(bounds)):
                if part.geom_type=='LineString' and part.length>.1:
                    yield np.array(part.coords),width,count,one,surface
        else:
            yield p,width,count,one,surface


def limit_posts(path,size,cell,tree,widths):
    """Reconcile adjoining OSM ways on the exact control grid used by tires.

    An edge between adjacent pavement posts limits the change in elevation
    per metre. Midway between the lower and upper shortest path envelopes
    gives a feasible surface without favouring either cut or fill. Unrelated
    roads across a valley have no edge through unpaved terrain.
    """
    from scipy.sparse import csr_matrix
    from scipy.sparse.csgraph import dijkstra
    nx,ny=size
    stride=int(nx*4)
    raw=np.memmap(path,'<f4','r+')
    pages=raw[:nx*ny].view('<u4').reshape(ny,nx)
    data=raw[nx*ny:]
    y,x=np.nonzero(pages)
    offsets=pages[y,x,None]*4+4+np.arange(16)
    points=(x[:,None]*4+np.arange(16)%4)+(y[:,None]*4+np.arange(16)//4)*stride
    active=data[offsets]>0
    points,offsets=points[active],offsets[active]
    coords=np.c_[points%stride,points//stride]*cell
    distance,nearest=tree.query(coords,workers=3)
    edge=distance-widths[nearest]
    core=np.flatnonzero(edge<=7)
    core=core[np.argsort(points[core])]
    nodes=points[core]
    n=len(nodes)
    if n<2:
        raise ValueError('No grade controls')
    edges=[]
    for dx,dy in [(1,0),(0,1),(1,1),(-1,1)]:
        other=nodes+dx+dy*stride
        j=np.minimum(n-1,np.searchsorted(nodes,other))
        i=np.flatnonzero(nodes[j]==other)
        # Do not force close switchbacks onto one level by connecting
        # their outer shoulders with the same slope as the centreline.
        outer=np.minimum(distance[core[i]],distance[core[j[i]]])
        rate=.118+.16*np.clip((outer-4.8)/3,0,1)
        edges.append((i,j[i],rate*math.hypot(*(cell*[dx,dy]))))
    a,b,w=map(np.concatenate,zip(*edges))
    rows=np.r_[a,b,np.full(n,n)]
    cols=np.r_[b,a,np.arange(n)]
    def envelope(v):
        graph=csr_matrix((np.r_[w,w,v],(rows,cols)),shape=(n+1,n+1))
        return dijkstra(graph,indices=n)[:n]
    z=data[offsets[core]].astype(float)
    ceiling=z.max()+1
    adjusted=(envelope(z)+ceiling-envelope(ceiling-z))*.5
    # Soften changes in gradient. Verify the final surface with swiss_grades.py.
    neighbors=np.r_[a,b]
    counts=np.bincount(neighbors,minlength=n)
    for _ in range(2):
        sums=np.bincount(neighbors,adjusted[np.r_[b,a]],minlength=n)
        adjusted=(sums+adjusted*(16-counts))/16
    delta=adjusted-z
    data[offsets[core]]=adjusted
    # Propagate corrections across the existing shoulder with a smooth
    # falloff. Leave the surveyed outer posts and zero no-data values alone.
    shoulder=np.flatnonzero((edge>7)&(edge<30))
    fitted=cKDTree(coords[core])
    for group in np.array_split(shoulder,len(shoulder)//65536+1):
        d,k=fitted.query(coords[group],k=min(n,5),workers=3)
        weight=1/np.maximum(.01,d)**2
        correction=(weight*delta[k]).sum(axis=1)/weight.sum(axis=1)
        t=np.clip((30-edge[group])/23,0,1)
        data[offsets[group]]+=correction*t*t*(3-2*t)
    raw.flush()
    print(path,n,'posts, absolute correction p95/max',np.percentile(abs(delta),[95,100]),flush=True)


def bridge_approaches(ways,origin,scale,size,controls=None):
    """Resolve reviewed OSM endpoint pairs across changes of street class."""
    if controls is None:
        with Path(__file__).with_name('swiss_approaches.json').open() as source:
            controls=json.load(source)
    by_nodes={tuple(sorted((a['abutment'],a['junction']))):a for a in controls}
    if len(by_nodes)!=len(controls):
        raise ValueError('Duplicate bridge approach')
    for kind,one,name,ref,lanes,surface,layer,pts in ways:
        ends=pts[0][0],pts[-1][0]
        spec=by_nodes.get(tuple(sorted(ends)))
        if not spec:continue
        p=(np.array([q[1:] for q in pts])-origin)*scale
        if (p<60).any() or (p>size*scale/4096-60).any():continue
        if ends[0]!=spec['abutment']:p=p[::-1]
        width,landing=spec['half_width_m'],spec['landing_m']
        if not (kind=='residential' and ends[0]!=ends[1] and 2<=width<=8 and 0<landing<30
                and np.isfinite(p).all()):
            raise ValueError(f'Check bridge approach {ends}')
        yield p,width,landing,surface


def fit_approach(path,size,cell,terrain,p,width,landing):
    """Insert two parabolic vertical curves between the deck and the next junction.

    Keep the original abutment controls. The approach ends level, so the
    DEM retains control of adjoining streets beyond the shoulder falloff.
    """
    raw=np.memmap(path,'<f4','r+')
    pages=raw[:size.prod()].view('<u4').reshape(tuple(size[::-1]))
    data=raw[size.prod():]
    line=sample_line(p,.1)
    length=np.linalg.norm(np.diff(p,axis=0),axis=1).sum()
    run=length-landing
    if run<20:raise ValueError('Approach needs a longer vertical transition')
    extent=width+APPROACH_SHOULDER
    lower=np.floor((p.min(axis=0)-extent)/cell).astype(int)
    upper=np.ceil((p.max(axis=0)+extent)/cell).astype(int)
    x,y=np.mgrid[lower[0]:upper[0],lower[1]:upper[1]].reshape(2,-1)
    key=pages[y//4,x//4]
    q=np.c_[x,y]*cell
    slots=4*key+4+x%4+4*(y%4)
    h=data[slots].astype(float)
    d,k=cKDTree(line).query(q)
    station=k*(length/(len(line)-1))
    # Match the level shelf under the apron before taking up the climb.
    anchor=(key!=0)&(h>0)&(d<width+1)&(station<=landing)
    if not anchor.any():raise ValueError('Missing approach grade at bridge')
    z0=np.median(h[anchor])
    z1=float(terrain(p[-1:])[0])
    curve=min(16.,run*.3)
    rate=(z1-z0)/(run-curve)
    if not math.isfinite(rate) or abs(rate)>.12:
        raise ValueError('Check terrain or extend approach beyond first junction')
    t=np.clip(station-landing,0,run)
    rise=t-curve*.5+np.maximum(curve-t,0)**2/(2*curve)-np.maximum(t+curve-run,0)**2/(2*curve)
    # Give the cubic tire surface a full-width, level cross section even
    # on oblique roads. Keep the taper short to protect parallel streets.
    w=np.clip((extent-d)/10,0,1)
    write=(station>landing)&(w>0)
    if np.any(key[write]==0):raise ValueError('Missing approach page')
    base=np.where(h>0,h,terrain(q))
    data[slots[write]]=(base+(z0+rate*rise-base)*w*w*(3-2*w))[write]
    raw.flush()
    print(path,'approach metres, landing elevation, exit elevation, slope',
          np.round([length,z0,z1,rate],4),flush=True)


def roads(ways,origin,scale,size,terrain,root):
    # Baked centreline geometry and grade control posts share the existing
    # cubic spline lattice. Tunnels never contribute surface geometry.
    bins=defaultdict(list)
    samples=[]
    kilometres=0.
    cell=scale/16384
    approaches=list(bridge_approaches(ways,origin,scale,size))
    def add_segments(p,width,count,one,surface,pad):
        distance=0.
        for a,b in zip(p,p[1:]):
            d=b-a
            length=math.hypot(*d)
            if length<.1:
                continue
            seg=(*a,*d,width,count if one else -count,distance,int(surface=='concrete'))
            distance+=length
            x0,y0=np.floor((np.minimum(a,b)-width-pad)/(4*cell)).astype(int)
            x1,y1=np.floor((np.maximum(a,b)+width+pad)/(4*cell)).astype(int)
            for y in range(y0,y1+1):
                for x in range(x0,x1+1):
                    bins[x,y].append(seg)
        return distance/1000
    for p,width,count,one,surface in interior_lines(ways,origin,scale,size):
        line=sample_line(p,3)
        z=gaussian_filter1d(terrain(line),5)
        # Bound the longitudinal grade of long passes before blending road
        # junctions. The two envelopes treat both travel directions equally.
        run=np.r_[0,np.cumsum(np.linalg.norm(np.diff(line,axis=0),axis=1))]*.12
        def envelope(profile):
            left=np.minimum.accumulate(profile-run)+run
            right=np.minimum.accumulate((profile+run)[::-1])[::-1]-run
            return np.minimum(left,right)
        z=(envelope(z)-envelope(-z))*.5
        samples.append(np.c_[line,z,np.full(len(z),width)])
        kilometres+=add_segments(p,width,count,one,surface,4)
    # Reserve the shoulder pages before solving the original deck controls.
    # Zero lane count denotes plain pavement. The overlap lets the marked
    # deck terminate its stripes before reaching the round stroke cap.
    reserved=set()
    for p,width,_,surface in approaches:
        kilometres+=add_segments(p,width,0,False,surface,6)
        extent=width+APPROACH_SHOULDER
        x0,y0=np.floor((p.min(axis=0)-extent)/(4*cell)).astype(int)
        x1,y1=np.floor((p.max(axis=0)+extent)/(4*cell)).astype(int)
        reserved.update((x,y) for y in range(y0,y1+1) for x in range(x0,x1+1))
    if not samples:
        raise ValueError('No mapped roads')
    cloud=np.vstack(samples)
    tree=cKDTree(cloud[:,:2])
    keys=np.array(sorted(reserved|{(x+i,y+j) for x,y in bins for i in range(-2,3) for j in range(-2,3)
                          if 0<=x+i<size[0] and 0<=y+j<size[1]}))
    offsets=np.array([(x,y) for y in range(4) for x in range(4)])
    directory=np.zeros(tuple(size[::-1]),'<u4')
    with (root/'roads.bin').open('wb') as out:
        directory.tofile(out)
        out.write(bytes(16))
        for group in np.array_split(keys,len(keys)//4096+1):
            q=((group[:,None,:]*4+offsets)*cell).reshape(-1,2)
            d,k=tree.query(q,k=6,workers=3)
            weights=np.exp(-(d/7)**2)
            grade=(weights*cloud[k,2]).sum(axis=1)/np.maximum(weights.sum(axis=1),1e-30)
            edge=(d-cloud[k,3]).min(axis=1)
            raw=terrain(q)
            t=np.clip((30-edge)/22,0,1)
            z=np.where(edge<31,raw+(grade-raw)*t*t*(3-2*t),0)
            for (x,y),heights in zip(group,z.reshape(-1,16)):
                segs=bins.get((x,y),())
                if not segs and not heights.any() and (x,y) not in reserved:
                    continue
                directory[y,x]=(out.tell()-directory.nbytes)//16
                out.write(np.asarray([len(segs),0,0,0,*heights],'<f4').tobytes())
                out.write(np.asarray(segs,'<f4').tobytes())
        out.write(bytes(-out.tell()%65536))
        out.seek(0)
        directory.tofile(out)
    limit_posts(root/'roads.bin',size,cell,tree,cloud[:,3])
    for p,width,landing,_ in approaches:
        fit_approach(root/'roads.bin',size,cell,terrain,p,width,landing)
    # The bridge cook runs after all grades are final.
    (root/'roadside.bin').write_bytes(struct.pack('<4sIII',b'RDS1',0,0,0))
    print(root,round(kilometres,2),'km graded',np.count_nonzero(directory),'pages',flush=True)


def height_metres(height,levels,area):
    for value,factor in [(height,1),(levels,3.15)]:
        try:
            h=float(value.removesuffix('m').strip())*factor
            if 2<=h<=200:
                return h,True
        except ValueError:
            pass
    return min(17,3+math.sqrt(area)*.38),False


def buildings(features,fields,origin,scale,size,root,covered=()):
    from shapely import LineString, Polygon, STRtree, constrained_delaunay_triangles
    from shapely.geometry import shape as geometry
    from shapely.geometry.polygon import orient
    # Single-ring mapped footprints only. Skip aerodrome overlays already
    # supplied by the airport pack. Preserve mapped heights before estimating.
    excluded=[Polygon(ring) for ring in fields]
    # A mapped footprint over a raised wooden road can be the bridge
    # enclosure. A solid extruded building would seal both entrances.
    excluded.extend(LineString(line) for line in covered)
    mapped=Path('airports/LSZH/Buildings.geojson')
    excluded.extend(geometry(f['geometry']) for f in json.loads(mapped.read_bytes())['features'])
    airport=STRtree(excluded)
    mask=Image.new('1',tuple(size*4))
    draw=ImageDraw.Draw(mask)
    tiles=defaultdict(list)
    count=measured=faces_total=0
    # Keep the larger silhouettes first when a dense region reaches its
    # geometry allowance. The renderer also needs space for airfield meshes.
    def priority(feature):
        height,levels,p=feature
        area=abs(sum((x-u)*(y+v-2*p[0][1]) for (x,y),(u,v) in zip(p,p[1:]))) * .5*scale[0]*scale[1]
        return area*height_metres(height,levels,area)[0]
    for height,levels,points in sorted(features,key=priority,reverse=True):
        if len(points)<4:
            continue
        p=(np.array(points)-origin)*scale
        if np.any(p<0) or np.any(p>=scale*size/4096):
            continue
        if airport.query(Polygon(points),predicate='intersects').size:
            continue
        shape=Polygon(p)
        if not shape.is_valid or not 45<=shape.area<=85000:
            continue
        h,known=height_metres(height,levels,shape.area)
        if shape.area<85 and not known:
            continue
        xy=np.array(shape.centroid.coords[0])
        x,y=xy/scale+origin
        outline=shape.simplify(.8)
        local=orient(Polygon(np.array(outline.exterior.coords)-xy))
        if len(local.exterior.coords)>130:
            continue
        faces=[(14,*a,*b,0,0) for a,b in zip(local.exterior.coords,local.exterior.coords[1:])]
        for tri in constrained_delaunay_triangles(local).geoms:
            a,b,c=list(tri.exterior.coords)[:3]
            faces.append((13,*a,*b,*c))
        if faces_total+len(faces)>620000:
            break
        draw.polygon([tuple(q) for q in p/scale*16384],fill=1)
        tiles[math.floor(x*100),math.floor(y*100)].append((shape.area*h,x,y,h,np.asarray(faces,'<f4').tobytes()))
        faces_total+=len(faces)
        measured+=known
        count+=1
    with (root/'buildings.bin').open('wb') as out:
        out.write(b'UTB1')
        for (x,y),items in sorted(tiles.items()):
            out.write(struct.pack('<iiI',x,y,len(items)))
            for _,lon,lat,h,faces in sorted(items,reverse=True):
                out.write(struct.pack('<ddfI',lon,lat,h,len(faces)//28))
                out.write(faces)
    (root/'building-mask.bin').write_bytes(mask.tobytes())
    print(root,count,'buildings',measured,'mapped heights or levels',faces_total,'faces',flush=True)


class Lighting:
    def __init__(self):
        self.values={}

    def lighting(self,pts):
        return self.values.get((pts[0][0],pts[-1][0]))

    def nearby(self,lon,lat):
        return False


def cook(layout,dest,roads_only=False,buildings_only=False):
    nx,ny,w,s,ex,sy,name=layout
    root=dest/name
    root.mkdir(exist_ok=True,parents=True)
    origin=np.array([w,s])
    scale=np.array([ex,sy])
    size=np.array([nx,ny])
    hints=Lighting()
    ways,features,fields=[],[],[]
    covered=[]
    with gzip.open(CACHE/(Path(name).name+'.gz'),'rt') as source:
        for line in source:
            tag,*row=json.loads(line)
            if tag=='roof':
                features.append(row)
            elif tag=='field':
                fields.append(row[-1])
            else:
                lighting=row.pop()
                pts=row[-1]
                if lighting in ('no','yes','24/7'):
                    hints.values[pts[0][0],pts[-1][0]]=lighting!='no'
                # Bridges are shown at grade. Never draw below-ground links.
                if row[-2].startswith('-'):
                    continue
                if row[-3]=='wood' and row[-2].isdigit() and int(row[-2])>0:
                    covered.append([pt[1:] for pt in pts])
                row[-2]='0'
                if row[0]=='service' and row[5] in ('asphalt','concrete','paved'):
                    row[0]='residential'
                ways.append(row)
    print(name,len(ways),'ways',len(features),'footprints',len(fields),'airport polygons',flush=True)
    if not roads_only and not buildings_only:
        street_pages.cook(layout,ways,output=dest)
        streetlights.cook((name,w,s,ex,sy,nx,ny),ways,output=dest,hints=hints)
    if not buildings_only:
        terrain=Terrain(origin,scale,size/4096)
        roads(ways,origin,scale,size,terrain,root)
    if not roads_only:
        buildings(features,fields,origin,scale,size,root,covered)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--extract',action='store_true')
    parser.add_argument('--only')
    subset=parser.add_mutually_exclusive_group()
    subset.add_argument('--roads-only',action='store_true')
    subset.add_argument('--buildings-only',action='store_true')
    parser.add_argument('--output',type=Path,default=Path('data'))
    args=parser.parse_args()
    if args.roads_only and args.output.resolve()==Path("data").resolve():
        parser.error("Stage road grades with --output before rebuilding matching bridge and guardrail geometry")
    if args.extract:
        extract()
    else:
        for layout in layouts():
            if not args.only or Path(layout[-1]).name==args.only:
                cook(layout,args.output,args.roads_only,args.buildings_only)
