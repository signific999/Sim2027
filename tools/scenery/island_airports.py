"""Build the local airport maps from bundled OpenStreetMap / FAA vectors.
Run from the simulator root with the Hawaiian terrain pack installed.
See manuals/user/Airports.md and airports/NOTICE.md for attribution and licensing.
"""
from pathlib import Path
import json, math, struct, sys
from functools import lru_cache
import xml.etree.ElementTree as ET
sys.path[:0]=['build/taxi-tools','deps/python']
import numpy as np
from scipy.ndimage import gaussian_filter, distance_transform_edt
from scipy.spatial import cKDTree
from PIL import Image,ImageDraw
import shapely as sh
from shapely.geometry import LineString, Polygon

@lru_cache(maxsize=1)
def hawaii_dem():
    index=np.fromfile('data/hawaii/index.bin','<i2').reshape(144,312)
    elev=np.memmap('data/hawaii/terrain.bin','<i2',mode='r').reshape(-1,904,904)
    return index,elev

def altitude(lon,lat):
    index,elev=hawaii_dem()
    x,y=(lon+180)*12,(30-lat)*12
    page=index[y.astype(int),x.astype(int)]
    return np.where(page>0,elev[page-1,(y%1*900+2).astype(int),(x%1*900+2).astype(int)]/6.,-1.)

def cook(folder, *, sample_height=None, small=None):
    airport=ET.parse(folder/'Airport.xml')
    strips=airport.findall('Runway')
    features=json.loads((folder/'Layout.json').read_text())
    runway=[[(float(r.find(k).get('Lon')),float(r.find(k).get('Lat'))) for k in ['Start','End']] for r in strips]
    coords=[pt for pair in runway for pt in pair]+[pt for f in features for pt in f[-1]]
    faa=[]
    for kind in ['Taxiways','Aprons']:
        src=folder/(kind+'.geojson')
        if src.exists():
            for f in json.loads(src.read_text())['features']:
                rings=f['geometry']['coordinates']
                faa.append((kind,rings))
                coords.extend(rings[0])
    lo,hi=np.min(coords,axis=0),np.max(coords,axis=0)
    ang=math.radians((hi[1]+lo[1])/2)
    q=math.sqrt(1-.00669438*math.sin(ang)**2)
    east,north=math.radians(6378137)*math.cos(ang)/q,math.radians(6335439.327)/q**3
    lon0,lat0=lo[0]-128/east,hi[1]+128/north
    W,H=map(int,np.ceil(((hi-lo)*[east,north]+256)/32)*32)
    def project(pts):return (np.array(pts)-[lon0,lat0])*[east,-north]
    roads,aprons,paths,holds=[],[],[],[]
    for kind,rings in faa:
        poly=Polygon(project(rings[0]),[project(r) for r in rings[1:]]).buffer(0)
        (aprons if kind=='Aprons' else roads).append(poly)
    if small is None:small=folder.name in ('PHMK','PHNY')
    for tag,width,ref,area,points in features:
        pts=project(points)
        if tag=='apron' or area=='yes':
            if len(pts)>=3:(aprons if tag=='apron' else roads).append(Polygon(pts).buffer(0))
            continue
        if len(pts)<2:continue
        line=LineString(pts).simplify(.085)
        size=(15 if small else 23) if tag=='taxiway' else 13 if tag=='taxilane' else 7
        if width:size=float(width)
        roads.append(line.buffer(size/2 if not faa else min(8,size/2)))
        paths.append((line,tag))
    apron=sh.union_all(aprons)
    surface=sh.union_all([*roads,apron]).buffer(3).buffer(-3)
    # Intersect the runway protection envelope with each centreline.
    # Orient the dashed side toward the strip. Ignore parallel routes.
    for pair,r in zip(runway,strips):
        axis=LineString(project(pair))
        envelope=axis.buffer(59 if small else 82,cap_style='flat').boundary
        for path,tag in paths:
            if tag!='taxiway':continue
            for pt in sh.get_parts(path.intersection(envelope)):
                if pt.geom_type!='Point':continue
                s=path.project(pt)
                a,b=[np.array(path.interpolate(max(0,min(path.length,s+k))).coords[0]) for k in (-3,3)]
                v=(b-a)/max(.001,np.linalg.norm(b-a))
                p=np.array(pt.coords[0])
                offset=np.array(axis.interpolate(axis.project(pt)).coords[0])-p
                if abs(v@offset)<40 or any(np.linalg.norm(h[0]-p)<13 for h in holds):continue
                if v@offset<0:v=-v
                cross=np.array([v[1],-v[0]])*(7 if small else 11)
                holds.append((p,cross))
    # Filter the 3DEP surface before blending it with the runway profiles.
    yy,xx=np.mgrid[4:H:8,4:W:8]
    if sample_height is not None:
        z=sample_height(lon0+xx/east,lat0-yy/north)
    elif folder.name=='KPVU':
        dem=np.memmap('data/slc.bin','<i2','r',shape=(10240,12288))
        z=dem[((41-lat0+yy/north)*10240/.95).astype(int),((lon0+112.5+xx/east)*12288/1.25).astype(int)]/8.
    else:
        z=altitude(lon0+xx/east,lat0-yy/north)
    land=z>0
    z=z[tuple(distance_transform_edt(~land,return_indices=True,return_distances=False))]
    sm=gaussian_filter(z,6)
    z=gaussian_filter(np.clip(z,sm-.75,sm+.75),3)
    datum=round(np.median(z))
    def mask(geo):
        im=Image.new('L',(W,H))
        draw=ImageDraw.Draw(im)
        for poly in sh.get_parts(geo):
            if poly.is_empty:continue
            draw.polygon(list(poly.exterior.coords),255)
            for ring in poly.interiors:draw.polygon(list(ring.coords),0)
        return np.asarray(im)>0
    inside=mask(surface)
    dist=distance_transform_edt(inside).astype('f')
    dist-=distance_transform_edt(~inside).astype('f')
    # Sub-pixel edge coverage using the vector boundary.
    y,x=np.nonzero(np.abs(dist)<6)
    tree=cKDTree(sh.get_coordinates(sh.segmentize(surface.boundary,.1)))
    pts=np.column_stack((x+.5,y+.5))
    exact=tree.query(pts,workers=4)[0]
    sh.prepare(surface)
    dist[y,x]=np.where(sh.contains_xy(surface,*pts.T),exact,-exact)
    t=np.clip((dist[yy,xx]+40)/30,0,1)
    # Retain the surveyed road grade through the outer apron feather.
    # A paved taxiway always keeps full weight at its actual boundary.
    path=folder/'GradeExclusion.geojson'
    if path.exists():
        feature=json.loads(path.read_text())
        geom=feature["geometry"]
        props=feature["properties"]
        clear,fade=props["clearanceMetres"],props["fadeMetres"]
        if geom["type"]!="LineString" or not (0<=clear<100 and 0<fade<=100):
            raise ValueError(f"Invalid grade exclusion in {path}")
        line=LineString(project(geom["coordinates"]))
        if not line.is_valid or line.length<=0:
            raise ValueError(f"Invalid road centreline in {path}")
        gap=sh.distance(sh.points(xx+.5,yy+.5),line)
        limit=np.maximum((gap-clear)/fade,1+dist[yy,xx]/10)
        t=np.minimum(t,np.clip(limit,0,1))
    heights=np.stack([np.clip(z-datum,-160,160)*200,t*t*(3-2*t)*32767],axis=-1).round().astype('<i2')
    pixels=np.clip(np.rint(128+16*dist),0,255).astype('<u2')
    pixels+=mask(apron).astype('<u2')*65280
    starts=np.unique(np.r_[0,np.flatnonzero(np.diff(pixels.ravel()))+1,np.arange(0,pixels.size,65535),pixels.size])
    packed=np.stack([np.diff(starts),pixels.ravel()[starts[:-1]]],axis=-1).astype('<u2')
    tiles=[[] for _ in range(W//32*(H//32))]
    def segment(a,b,hold=False):
        if np.linalg.norm(a-b)<.01:return
        x,y=(np.minimum(a,b)-4).astype(int)//32
        u,v=(np.maximum(a,b)+4).astype(int)//32
        for j in range(y,v+1):
            for i in range(x,u+1):
                tiles[j*(W//32)+i].append((-a[0] if hold else a[0],a[1],*b))
    for line,tag in paths:
        pts=sh.get_coordinates(sh.segmentize(line,45))
        for a,b in zip(pts,pts[1:]):segment(a,b)
    for p,cross in holds:segment(p-cross,p+cross,True)
    records=[None]*len(tiles)
    for i,items in enumerate(tiles):
        records[i]=(len(records),len(items),0,0)
        records.extend(items)
    lines=np.array(records,dtype='<f4').tobytes()
    data=struct.pack('<4sIII2d3f',b'TXY2',len(lines),W,H,lon0,lat0,east,north,datum)
    (folder/'Ground.bin').write_bytes(data+lines+heights.tobytes()+packed.tobytes())
    print(folder.name,W,H,len(paths),len(holds),round(surface.area),flush=True)

if __name__=='__main__':
    for folder in sorted(Path('airports').glob('PH??')):cook(folder)
    cook(Path('airports/KPVU'))
