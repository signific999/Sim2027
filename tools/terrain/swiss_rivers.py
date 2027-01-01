"""Cook a local RIV1 shoreline from the Swiss OSM and DEM caches.

Run from the repository root after swiss_water.py, swiss_dem.py --cook,
swiss_cities.py --extract and swiss_bridges.py. Use the same Geofabrik PBF
for all inputs. The output is staged in build/swiss-rivers.
Heights are estimates on the Copernicus EGM2008 datum, depth is illustrative.
Neither channel bottoms nor hydraulic profiles are surveyed. The optional
flow planes encode visual drift only, in cm/s east and north. They have an
8 m pitch and their pixel centres fall midway between 4 by 4 terrain posts.
"""
import argparse
import gzip
import json
from pathlib import Path
import struct
import sys

sys.path[:0] = ['build/taxi-tools', 'deps/python', 'tools/scenery']
import numpy as np
import shapely as sh
from rasterio.features import rasterize
from rasterio.transform import from_origin
from scipy.ndimage import distance_transform_edt, gaussian_filter
from scipy.spatial import cKDTree
from swiss_cities import layouts

DEST = Path('build/swiss-rivers/interlaken.riv')
# Centre of the local east/north metre frame and regional city scales.
CENTRE = np.array([7.865144825862092, 46.69018431744305])
LAYOUT = next(row for row in layouts() if Path(row[-1]).name=='oberland')
SCALE = np.array(LAYOUT[4:6],float)
SIZE, STEP = 2048, 2.
HALF = STEP*SIZE/2
TRANSFORM = from_origin(-HALF, HALF, STEP, STEP)
EXTENT = sh.box(*([-HALF-128]*2 + [HALF+128]*2))
BANK = 40.
SITES = {
    'interlaken': ('oberland', *CENTRE),
    'thun-delta': ('oberland', *(CENTRE+[-2400,-1648]/SCALE)),
    'brienz-inlet': ('oberland', *(CENTRE+[2304,864]/SCALE)),
    'limmat': ('zurich', 8.5364,47.3783),
    'reuss': ('lucerne', 8.3017,47.0536),
}


def configure(site):
    global CENTRE,LAYOUT,SCALE,DEST
    area,x,y = SITES[site]
    CENTRE = np.array([x,y])
    LAYOUT = next(row for row in layouts() if Path(row[-1]).name==area)
    SCALE = np.array(LAYOUT[4:6],float)
    DEST = DEST.with_name(site+'.riv')
    return Path('build/swiss-cities')/(area+'-spans.json')


def water_shapes():
    """Include large connected waterways and lakes with surveyed support."""
    west, south = CENTRE-(HALF+128)/SCALE
    east, north = CENTRE+(HALF+128)/SCALE
    bounds = sh.box(west,south,east,north)
    with Path('build/swiss-dem/water.geojson').open(encoding='utf8') as src:
        data = json.load(src)
    for feature in data['features']:
        polygon = sh.geometry.shape(feature['geometry'])
        if not polygon.intersects(bounds):
            continue
        local = sh.transform(polygon, lambda p: (p-CENTRE)*SCALE)
        if not local.is_valid:
            local = sh.make_valid(local)
        clipped = local.intersection(EXTENT)
        if clipped.area >= 5000:
            yield clipped


def protection(channels):
    """Avoid grading under transport, airport surfaces or buildings."""
    with gzip.open(Path('build/swiss-cities')/(Path(LAYOUT[-1]).name+'.gz'),'rt') as src:
        for record in map(json.loads,src):
            street = record[0] == 'street'
            pts = np.asarray(record[8] if street else record[3])[:,-2:]
            p = (pts-CENTRE)*SCALE
            if np.any(p.min(axis=0)>HALF+32) or np.any(p.max(axis=0)<-HALF-32):
                continue
            if street:
                _,kind,one,_,_,lanes,*_ = record
                count = min(6,int(lanes)) if lanes.isdigit() else (1 if one else 2)
                width = max(2.3 if one else 3.1, count*1.75+.7)
                yield sh.LineString(p).buffer(width+2)
            elif len(p)>=4:
                yield sh.Polygon(p).buffer(2)
    import osmium as osm
    keys = ['railway','aeroway']
    if channels is not None:
        keys.append('waterway')
    ways = (osm.FileProcessor('build/switzerland.osm.pbf').with_locations('flex_mem')
            .with_filter(osm.filter.EntityFilter(osm.osm.WAY))
            .with_filter(osm.filter.KeyFilter(*keys)))
    for w in ways:
        if len(w.nodes)<2 or w.tags.get('tunnel','no')!='no':
            continue
        rail = w.tags.get('railway') in ('rail','light_rail','tram','narrow_gauge','funicular')
        airport = w.tags.get('aeroway') in ('runway','taxiway','apron')
        kind = w.tags.get('waterway')
        channel = (channels is not None and kind in ('canal','river') and
                   not w.is_closed() and w.tags.get('covered')!='yes' and
                   w.tags.get('intermittent')!='yes' and w.tags.get('area')!='yes')
        if not (rail or airport or channel):
            continue
        if not any(abs(n.lon-CENTRE[0])<.03 and abs(n.lat-CENTRE[1])<.022 for n in w.nodes):
            continue
        p = (np.array([(n.lon,n.lat) for n in w.nodes])-CENTRE)*SCALE
        line = sh.LineString(p)
        if rail or airport:
            yield line.buffer(5 if rail else 36)
        if channel:
            channels.append((line,kind))


def flow_field(shapes,channels):
    """Smooth directed way tangents within their own water polygons."""
    side = SIZE//4
    pitch = STEP*4
    result = np.zeros((2,side,side),'<i2')
    points,velocity = [],[]
    for line,kind in channels:
        if line.length<4:
            continue
        # Sample in OSM node order. Do not merge or reverse ways by
        # endpoint matching, especially where two channels converge.
        count = int(np.ceil(line.length/4))
        p = sh.get_coordinates(sh.line_interpolate_point(line,np.linspace(0,line.length,count+1)))
        delta = np.diff(p,axis=0)
        points.append((p[:-1]+p[1:])*.5)
        speed = 125 if kind=='river' else 75
        velocity.append(delta*speed/np.maximum(.01,np.linalg.norm(delta,axis=1)[:,None]))
    if not points:
        return result
    points,velocity = np.vstack(points),np.vstack(velocity)
    for polygon in shapes:
        selected = sh.contains_xy(polygon,*points.T)
        # Lakes, disconnected basins and insignificant endpoint overlaps
        # stay still, even if a nearby river runs along the shore.
        if selected.sum()<8:
            continue
        axis = np.arange(side)*pitch+pitch*.5-HALF
        y,x = np.nonzero(sh.contains_xy(polygon,axis[None,:],-axis[:,None]))
        query = np.c_[axis[x],-axis[y]]
        d,index = cKDTree(points[selected]).query(query,k=8)
        weight = np.exp(-(d*d-d[:,:1]**2)/200)
        avg = np.average(velocity[selected][index],weights=weight[:,:,None].repeat(2,axis=2),axis=1)
        # Fade in backwaters and at the shoreline. Keep the interior
        # velocity coherent on both sides of a crossing.
        edge = sh.distance(polygon.boundary,sh.points(query))
        t = np.clip(edge/12,0,1)*np.clip((64-d[:,0])/32,0,1)
        result[:,y,x] = np.rint(avg.T*(t*t*(3-2*t)))
    return result


def survey():
    """Read actual water posts in the padded extent, preserving the datum."""
    path = Path('data/surveys/switzerland.dem')
    with path.open('rb') as f:
        magic,w,h,ppd,west,north = struct.unpack('<4siiidd', f.read(32))
    if magic!=b'DEM1' or ppd<=0:
        raise ValueError('Invalid survey')
    grid = np.memmap(path,'<i2','r',offset=32,shape=(h,w))
    origin = np.array([west,north])
    spacing = np.array([ppd,-ppd])
    lo,hi = np.array(EXTENT.bounds).reshape(2,2)
    x0,y1 = np.floor((CENTRE+lo/SCALE-origin)*spacing).astype(int)
    x1,y0 = np.ceil((CENTRE+hi/SCALE-origin)*spacing).astype(int)
    if not (0<=x0<x1<w and 0<=y0<y1<h):
        raise ValueError('Outside survey')
    j,i = np.nonzero(grid[y0:y1,x0:x1]&1)
    x,y = i+x0,j+y0
    return (np.c_[x,y]/spacing+origin-CENTRE)*SCALE,grid[y,x]/6.


def profile(points,z,query):
    # Lower quartile of nearby water samples rejects elevated bridge,
    # canopy and steep-bank returns. A second pass softens steps in DEM1.
    k = min(9,len(z))
    tree = cKDTree(points)
    filtered = np.percentile(z[tree.query(points,k=k)[1]],25,axis=1)
    for start in range(0,len(query),32768):
        d,index = tree.query(query[start:start+32768],k=k)
        weights = np.exp(-(d*d-d[:,:1]**2)/55**2)
        yield np.average(filtered[index],weights=weights,axis=1)


def support_below_decks(points, elev, decks):
    """Reject bridge returns before fitting a channel through urban DEM posts."""
    filtered = elev.copy()
    tree = cKDTree(points)
    for path,width in decks:
        # A viaduct well above the river has no effect. Limit the correction
        # to posts within one DEM cell and leave unrelated water alone.
        for point in path:
            ids = tree.query_ball_point(point[:2],width+15)
            if ids:
                filtered[ids] = np.minimum(filtered[ids],point[2]-.6)
    return filtered


def deck_clearance(levels,wet,report):
    # GLO-30 can include the bridge in its water samples. Limit a local
    # overestimate below each existing deck with a gentle 1.5% envelope.
    origin = np.array(LAYOUT[2:4])
    j,i = np.nonzero(wet)
    xy = np.c_[i*STEP+1-HALF, HALF-1-j*STEP]
    for name,width,line in json.loads(report.read_text(encoding='utf8')):
        deck = np.array(line)
        path = (origin-CENTRE)*SCALE+deck[:,:2]
        if not sh.LineString(path).intersects(EXTENT):
            continue
        # Keep the constraint local to the crossed waterway. Other levels
        # nearby can be independent raised basins or perched lakes.
        ii,jj = np.floor((path*[1,-1]+HALF)/STEP).astype(int).T
        ok = (ii>=0)&(ii<SIZE)&(jj>=0)&(jj<SIZE)
        ids = wet[jj[ok],ii[ok]]
        for k in np.unique(ids[ids!=0]):
            on_water = ids==k
            ceiling = deck[ok,2][on_water].min()-.6
            use = wet[j,i]==k
            d = cKDTree(path[ok][on_water]).query(xy[use])[0]
            limit = ceiling+.015*np.maximum(0,d-width-6)
            old = levels[j[use],i[use]]
            if np.any((old-limit>4)&(d<=width+20)):
                raise ValueError(f'Check deck clearance on {name}')
            levels[j[use],i[use]] = np.minimum(old,limit)


def limit_steps(levels,wet):
    height,width = levels.shape
    # Limit abrupt rises at connected channel mouths and sparse DEM steps.
    # Only propagate across wet neighbours, never through a dry island.
    from scipy.ndimage import minimum_filter
    levels[wet==0] = np.inf
    ceiling = minimum_filter(levels,footprint=[[0,1,0],[1,1,1],[0,1,0]])+.125
    j,i = np.nonzero((levels>ceiling)&(wet!=0))
    levels[j,i] = ceiling[j,i]
    while len(j):
        y = np.clip(j[:,None]+[-1,1,0,0],0,height-1)
        x = np.clip(i[:,None]+[0,0,-1,1],0,width-1)
        cap = levels[j,i,None]+.125
        lower = (levels[y,x]>cap)&(wet[y,x]!=0)
        j,i = y[lower],x[lower]
        np.minimum.at(levels,(j,i),np.broadcast_to(cap,lower.shape)[lower])
        j,i = np.divmod(np.unique(j*width+i),width)


def cook(report,flow):
    posts,z = survey()
    wet = np.zeros((SIZE,SIZE),np.uint8)
    levels = np.zeros((SIZE,SIZE),np.float32)
    shapes = []
    records = []
    for shape in water_shapes():
        sh.prepare(shape)
        inside = sh.contains_xy(shape,*posts.T)
        if inside.sum()<8:
            continue
        shapes.append(shape)
        records.append((posts[inside],z[inside]))
    if not shapes:
        raise ValueError('No supported mapped water')
    decks = []
    for _,width,line in json.loads(report.read_text(encoding='utf8')):
        path = np.array(line,dtype=float)
        path[:,:2] += (np.array(LAYOUT[2:4])-CENTRE)*SCALE
        if sh.LineString(path[:,:2]).intersects(EXTENT):
            decks.append((path,width))
    rasterize([(shape,i+1) for i,shape in enumerate(shapes)],transform=TRANSFORM,out=wet)
    for number,(p,elev) in enumerate(records,1):
        j,i = np.nonzero(wet==number)
        if not len(i):
            continue
        query = np.c_[i*STEP+1-HALF,HALF-1-j*STEP]
        # Flat lakes and basins use a single robust level. Keep the
        # elevation gradient for flowing channels connected to the lakes.
        a,b = np.linalg.eigvalsh(np.cov(p.T))
        if b<6*a or np.ptp(elev)<.5:
            levels[j,i] = np.median(elev)
        else:
            elev = support_below_decks(p,elev,decks)
            levels[j,i] = np.concatenate(list(profile(p,elev,query)))
    deck_clearance(levels,wet,report)
    limit_steps(levels,wet)
    land = wet==0
    distance,nearest = distance_transform_edt(land,return_indices=True)
    levels = gaussian_filter(levels[tuple(nearest)],2.)
    # Use the original polygon rings, including islands. Densify the
    # merged boundary so adjacent polygons do not create false shallows.
    shore = sh.union_all(shapes).boundary
    samples = sh.get_coordinates(sh.segmentize(shore,.2))
    j,i = np.nonzero(distance<=BANK/STEP+1)
    query = np.c_[i*STEP+1-HALF,HALF-1-j*STEP]
    d = cKDTree(samples).query(query)[0]
    d[land[j,i]] *= -1
    mask = d>=-BANK
    j,i,d = j[mask],i[mask],d[mask]
    signed = np.sign(d)*np.maximum(1,np.rint(10*np.abs(d)))
    channels = [] if flow else None
    blocked = rasterize(protection(channels),out_shape=wet.shape,transform=TRANSFORM,
                        dtype='uint8',all_touched=True)
    t = np.clip(distance_transform_edt(blocked==0)[j,i]*STEP/6,0,1)
    bank = -np.rint(100*t*t*(3-2*t))
    # Smooth, shallow at shore, deeper across wide lake interiors.
    depth = np.maximum(1,np.rint(1200*np.tanh(np.maximum(d,0)/52)))
    planes = np.zeros((3,SIZE,SIZE),'<i2')
    planes[1].fill(-32000)
    if not np.all((levels[j,i]>=1)&(levels[j,i]<=2047)):
        raise ValueError('Water level out of RIV1 range')
    planes[0,j,i] = np.rint(levels[j,i]*16)
    planes[1,j,i] = np.clip(signed,-32000,32000)
    planes[2,j,i] = np.where(d>0,depth,bank)
    first = CENTRE+np.array([1-HALF,HALF-1])/SCALE
    DEST.parent.mkdir(parents=True,exist_ok=True)
    tmp = DEST.with_suffix('.tmp')
    with tmp.open('wb') as out:
        out.write(struct.pack('<4siii4d',b'RIV1',SIZE,SIZE,int(flow),*first,*(SCALE/STEP)))
        planes.tofile(out)
        if flow:
            flow_field(shapes,channels).tofile(out)
    tmp.replace(DEST)
    print(DEST,len(shapes),'features',np.count_nonzero(wet),'water posts',
          'level range',levels[j,i].min(),levels[j,i].max())


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--site',choices=SITES,default='interlaken')
    parser.add_argument('--spans',type=Path,
                        help='deck report from the original regional bridge cook')
    parser.add_argument('--no-flow',action='store_true',help='emit the original three planes only')
    options = parser.parse_args()
    report = configure(options.site)
    cook(options.spans or report,not options.no_flow)
