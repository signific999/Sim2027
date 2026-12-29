"""Cook OSM polygons from tools/scenery/provo.py into 0.01 degree batches, largest first."""
import sys, json, math, struct
from collections import defaultdict
from pathlib import Path
sys.path[:0]=['build/taxi-tools','deps/python']
from shapely import constrained_delaunay_triangles
from shapely.geometry import Polygon
from shapely.ops import orient
tiles=defaultdict(list)
def number(value):
    try:return float(value or 0)
    except ValueError:return 0
for name in ['Provo','SaltLake']:
    count=known=0
    for f in json.loads(Path('build/'+name+'.geojson').read_text())['features']:
        pts=f['geometry']['coordinates'][0]
        x,y=Polygon(pts).centroid.coords[0]
        east=111320*math.cos(math.radians(y))
        p=Polygon([((u-x)*east,(v-y)*110700) for u,v in pts]).buffer(0).simplify(.85)
        if not isinstance(p,Polygon) or p.area<32:continue
        p=orient(p)
        props=f['properties']
        height=number(props['height']) or number(props['levels'])*3.25
        if height>0:known+=1
        else:height=4.8 if p.area<270 else min(19,5+math.sqrt(p.area)*.107)
        height=min(250,max(height,2.5))
        faces=[]
        for ring in [p.exterior,*p.interiors]:
            for a,b in zip(ring.coords,ring.coords[1:]):
                faces.append((14,*a,*b,0,0))
        for t in constrained_delaunay_triangles(p).geoms:
            a,b,c=list(t.exterior.coords)[:3]
            faces.append((13,*a,*b,*c))
        tiles[math.floor(x*100),math.floor(y*100)].append((p.area*height,x,y,height,faces))
        count+=1
    print(name,count,known,flush=True)
with open('data/utah-buildings.bin','wb') as out:
    out.write(b'UTB1')
    for (i,j),items in sorted(tiles.items()):
        out.write(struct.pack('<iiI',i,j,len(items)))
        for _,x,y,h,faces in sorted(items,reverse=True):
            out.write(struct.pack('<ddfI',x,y,h,len(faces)))
            for f in faces:out.write(struct.pack('<7f',*f))
