"""Use Maui County or Hawaiian OSM footprint geometry and build spatially grouped scenery."""
from pathlib import Path
import sys,json
sys.path[:0]=['build/taxi-tools','deps/python']
url='https://services3.arcgis.com/fsrDo0QMPlK9CkZD/arcgis/rest/services/BuildingFootprints2023_gdb/FeatureServer/0'
folder=Path('build/maui-county')
folder.mkdir(exist_ok=True)
if '--metadata' in sys.argv:
    import requests
    info=requests.get(url[:-2],params={'f':'json'},timeout=30).json()
    item=info['serviceItemId']
    metadata=requests.get('https://www.arcgis.com/sharing/rest/content/items/'+item,params={'f':'json'},timeout=30).json()
    print(item,metadata.get('licenseInfo'),metadata.get('accessInformation'),metadata.get('snippet'))
    (folder/'metadata.json').write_text(json.dumps(metadata))
    print(requests.get(url,params={'f':'json'},timeout=30).json()['objectIdField'])
    sys.exit()
if '--fetch' in sys.argv:
    import requests
    from requests.adapters import HTTPAdapter
    from urllib3.util.retry import Retry
    session=requests.Session()
    session.mount('https://',HTTPAdapter(max_retries=Retry(total=4,backoff_factor=1,status_forcelist=(429,500,502,503,504))))
    query=dict(geometry='-156.72,20.55,-155.95,21.06',geometryType='esriGeometryEnvelope',inSR=4326,spatialRel='esriSpatialRelIntersects',where='1=1')
    ids=session.get(url+'/query',params=dict(query,returnIdsOnly='true',f='json'),timeout=60).json()['objectIds']
    ids=sorted(ids)
    print('Expected',len(ids),flush=True)
    for i in range(0,len(ids),1000):
        path=folder/f'{i}.geojson'
        batch=ids[i:i+1000]
        if path.exists() and [int(f['properties']['OBJECTID']) for f in json.loads(path.read_bytes())['features']]==batch:continue
        params=dict(query,where=f'OBJECTID BETWEEN {batch[0]} AND {batch[-1]}',outFields='OBJECTID',orderByFields='OBJECTID',outSR=4326,geometryPrecision=7,f='geojson')
        response=session.get(url+'/query',params=params,timeout=90)
        response.raise_for_status()
        features=response.json()['features']
        assert [int(f['properties']['OBJECTID']) for f in features]==batch
        path.write_bytes(response.content)
    (folder/'ids.json').write_text(json.dumps(ids))
    print('Downloaded',len(ids))
    sys.exit()
import math,struct,gzip,re
from collections import Counter,defaultdict
import shapely as sh
from shapely.geometry import Polygon,LineString,shape
from shapely.ops import orient
import numpy as np
from PIL import Image,ImageDraw
import osmium
pair='--molokai-lanai' in sys.argv
kauai='--kauai' in sys.argv
big='--big' in sys.argv
oahu='--oahu' in sys.argv
root=Path('data/hawaii/molokai-lanai' if pair else 'data/hawaii/kauai' if kauai else 'data/hawaii/big' if big else 'data/hawaii/oahu' if oahu else 'data/hawaii')
def inside(x,y):
    if pair:return -157.34<x< -156.723 and 20.69<y<21.24
    if kauai:return -159.84<x< -159.28 and 21.84<y<22.25
    if big:return -156.055<x< -154.96 and 19.53<y<20.04
    if oahu:return -157.974<x< -157.71 and 21.246<y<21.45
    return -156.72<x< -155.95 and 20.55<y<21.06
origin=np.array([-157.34375,20.625] if pair else [-159.875,21.75] if kauai else [-156.0625,19.5] if big else [-158.375,21.125] if oahu else [-156.75,20.4375])
scale=np.array([103200.,110800.] if kauai else [104850.,110800.] if big else [103700,110800] if oahu else [104100.,110800.])
def project(g):return sh.transform(g,lambda p:(p-origin)*scale)
airports=['PHMK','PHNY'] if pair else ['PHLI'] if kauai else ['PHKO','PHTO'] if big else ['PHNL' if oahu else 'PHOG']
airport=sh.STRtree([project(shape(f['geometry'])).buffer(3) for code in airports
    for f in json.loads(Path(f'airports/{code}/Buildings.geojson').read_text())['features']])
streets=[]
with gzip.open('build/hawaii-roads.json.gz','rt') as src:
    for row in src:
        kind,one,name,ref,lanes,surf,layer,pts=json.loads(row)
        x,y=pts[0][1:]
        if inside(x,y) and (surf not in ('unpaved','dirt','gravel','ground') or (pair and name=='Airport Loop')):
            streets.append(LineString((np.array(pts)[:,1:]-origin)*scale))
roads=sh.STRtree(streets)
# Use only tagged heights from geometrically matching OSM outlines.
footprints=[]
tagged=[]
heights=[]
class Heights(osmium.SimpleHandler):
    def way(self,w):
        if not w.tags.get('building') or not w.is_closed() or len(w.nodes)<4:return
        n=w.nodes[0]
        if not inside(n.lon,n.lat):return
        if (pair or kauai or big or oahu) and w.tags.get('building') not in ('no','roof','construction'):
            footprints.append(Polygon([(pt.lon,pt.lat) for pt in w.nodes]))
        value=w.tags.get('height','')
        match=re.fullmatch(r'([0-9.]+) *(ft|m)?',value)
        try:h=float(match[1])*(.3048 if match[2]=='ft' else 1) if match else float(w.tags.get('building:levels','0'))*3.25
        except ValueError:return
        if 2<h<150:
            tagged.append(project(Polygon([(n.lon,n.lat) for n in w.nodes])).buffer(0))
            heights.append(h)
Heights().apply_file('build/hawaii.osm.pbf',locations=True,idx='flex_mem')
matches=sh.STRtree(tagged)
index=np.fromfile(Path('data/hawaii/index.bin'),'<i2').reshape(144,312)
dem=np.memmap(Path('data/hawaii/terrain.bin'),'<i2','r').reshape(-1,904,904)
mask=Image.new('1',(10240,10240) if pair or kauai else (18432,9216) if big else (13312,13312))
draw=ImageDraw.Draw(mask)
counts=Counter()
tiles=defaultdict(list)
seen=set()
def primary():
    if pair or kauai or big or oahu:
        yield from footprints
        return
    ids=json.loads((folder/'ids.json').read_text())
    for i in range(0,len(ids),1000):
        features=json.loads((folder/f'{i}.geojson').read_bytes())['features']
        assert [int(f['properties']['OBJECTID']) for f in features]==ids[i:i+1000]
        for f in features:
            if f['geometry']:yield shape(f['geometry'])
def outlines():
    import zipfile
    preferred=[]
    for g in primary():
        preferred.append(project(g).buffer(1.5))
        yield g
    mapped=sh.STRtree(preferred)
    counts['primary']=counts['buildings']
    # Keep existing footprints authoritative, including multipart county roofs.
    with zipfile.ZipFile('build/Hawaii.geojson.zip') as archive:
        for feature in json.loads(archive.read('Hawaii.geojson'))['features']:
            g=feature['geometry']
            if not g or g['type']!='Polygon' or not inside(*g['coordinates'][0][0]):continue
            poly=shape(g)
            if mapped.query(project(poly),predicate='intersects').size:
                counts['overlap']+=1
                continue
            yield poly
for outline in outlines():
    for geom in sh.get_parts(project(outline).buffer(0)):
        if geom.area<27:counts['small']+=1;continue
        if airport.query(geom,predicate='intersects').size:counts['airport']+=1;continue
        if roads.query(geom,predicate='intersects').size:counts['street']+=1;continue
        center=geom.centroid
        loc=np.array(center.coords[0])
        key=tuple(np.round(loc,1))
        if key in seen:counts['duplicate']+=1;continue
        seen.add(key)
        x,y=loc/scale+origin
        u,v=(x+180)*12,(30-y)*12
        page=index[int(v),int(u)]
        if page<=0 or dem[page-1,int(v%1*900+2),int(u%1*900+2)]<=0:counts['sea']+=1;continue
        h=0
        for j in matches.query(geom,predicate='intersects'):
            overlap=geom.intersection(tagged[j]).area
            if overlap>.6*max(geom.area,tagged[j].area):
                h=heights[j];counts['tagged']+=1;break
        if not h:h=3.2 if geom.area<75 else 4.6 if geom.area<310 else min(16,4+math.sqrt(geom.area)*.13)
        # Coordinates retained in metres about the actual roof centroid.
        ratio=np.array([111320*math.cos(math.radians(y)),110700])/scale
        p=orient(sh.transform(geom.simplify(.65),lambda q:(q-loc)*ratio))
        faces=[]
        for ring in [p.exterior,*p.interiors]:
            for a,b in zip(ring.coords,ring.coords[1:]):faces.append((14,*a,*b,0,0))
        for tri in sh.constrained_delaunay_triangles(p).geoms:
            a,b,c=list(tri.exterior.coords)[:3]
            faces.append((13,*a,*b,*c))
        draw.polygon([tuple(q) for q in np.asarray(geom.exterior.coords)/scale*16384],fill=1)
        counts['buildings']+=1;counts['faces']+=len(faces)
        tiles[math.floor(x*100),math.floor(y*100)].append((p.area*h,x,y,h,faces))
with open(root/'buildings.bin','wb') as out:
    out.write(b'UTB1')
    for (i,j),items in sorted(tiles.items()):
        out.write(struct.pack('<iiI',i,j,len(items)))
        for _,x,y,h,faces in sorted(items,reverse=True):
            out.write(struct.pack('<ddfI',x,y,h,len(faces)))
            out.write(np.asarray(faces,'<f4').tobytes())
(root/'building-mask.bin').write_bytes(mask.tobytes())
print(counts,len(tiles))
