"""Build footprint faces and taxi direction candidates from bundled geographic data."""
import sys, json, math, re
from pathlib import Path
from collections import defaultdict
sys.path[:0]=['build/taxi-tools','deps/python']
from shapely import constrained_delaunay_triangles
from shapely.geometry import shape, Polygon
from shapely.ops import transform, orient

def signs(folder):
    if folder.name=='KSLC':
        # Named intersections on the two pairs of parallel taxiways, in apron grid metres.
        for x,name in [(508,'A'),(588,'B'),(1936,'G'),(2017,'H')]:
            for y,turn in [(1818,'F'),(1895,'E'),(2317,'A5' if x<900 else 'G7'),(2672,'A4' if x<900 else 'G5')]:
                for d in [-1,1]:
                    if (y==1818 and d==-1) or (y==1895 and d==1):continue
                    # Only show directions which lead to the named branch.
                    branch=1 if x in (508,1936) else -1
                    yield (-111.9769321333+(.996123*(x-2200)+.08782*(y-200))/84405,
                           40.8074527167+(.08782*(x-2200)-.996123*(y-200))/111070,
                           .08782*d,-.996123*d,turn,-branch*d)
        return
    nodes=defaultdict(list)
    for kind,width,name,area,pts in json.loads((folder/'Layout.json').read_text()):
        if kind!='taxiway' or area=='yes':continue
        for a,b in zip(pts,pts[1:]):
            for p,q in [(a,b),(b,a)]:
                x=(q[0]-p[0])*math.cos(math.radians(p[1]))
                y=q[1]-p[1]
                d=math.hypot(x,y)
                if d:nodes[tuple(p)].append((name,x/d,y/d))
    for (lon,lat),roads in nodes.items():
        if len(roads)<3:continue
        for source,e,n in roads:
            for name,u,v in roads:
                if not name or name==source or not re.fullmatch('[A-Z][A-Z0-9]{0,2}',name):continue
                cross=e*v-n*u
                if abs(cross)>.86:
                    yield lon,lat,-e,-n,name,1 if cross>0 else -1
                    break

for folder in sorted(Path('airports').glob('*/Buildings.geojson')):
    folder=folder.parent
    if len(sys.argv)>1 and folder.name not in sys.argv[1:]:continue
    records=[]
    def emit(*args):
        records.append(' '.join(str(round(x,9)) if isinstance(x,float) else str(x) for x in args))
    count=0
    for item in json.loads((folder/'Buildings.geojson').read_text())['features']:
        g=shape(item['geometry'])
        lon,lat=g.centroid.coords[0]
        east=111320*math.cos(math.radians(lat))
        local=transform(lambda x,y:((x-lon)*east,(y-lat)*110700),g).buffer(0).simplify(1.5)
        if local.area<110 or not isinstance(local,Polygon):continue
        terminal=item['properties'].get('kind') in ('transportation','terminal') or local.area>18000
        height=round(min(22 if terminal else 16,5+.093*math.sqrt(local.area)),2)
        count+=1
        for ring in [orient(local).exterior,*orient(local).interiors]:
            for a,b in zip(ring.coords,ring.coords[1:]):
                emit(11 if terminal else 12,lon,lat,height,*a,*b,0,0)
        for tri in constrained_delaunay_triangles(local).geoms:
            a,b,c=list(tri.exterior.coords)[:3]
            emit(10,lon,lat,height,*a,*b,*c)
    faces=len(records)
    for lon,lat,e,n,label,d in signs(folder):
        code=sum((' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'.index(c))<<(6*j) for j,c in enumerate(label))
        emit(6,lon,lat,0,e,n,code,d,0,0)
    print(folder,count,faces,len(records)-faces)
    (folder/'Scenery.txt').write_text('\n'.join(records)+'\n')
