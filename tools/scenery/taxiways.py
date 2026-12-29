"""Cook KSLC FAA airport mapping polygons, graded terrain and painted paths.
Local axes are metres east and south rotated onto 16L, origin (2200,200).
"""
import sys, json, struct
from pathlib import Path
sys.path[:0]=['build/taxi-tools','deps/python']
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter, map_coordinates, distance_transform_edt
from shapely.geometry import Polygon, LineString
import shapely

root=Path('airports/KSLC')
W,H=4096,4608
def project(lon,lat):
    x=(lon+111.9769321333)*84405
    y=(40.8074527167-lat)*111070
    return (x*.996123-y*.08782+2200,y*.996123+x*.08782+200)
def load(name):
    geoms=[]
    for f in json.loads((root/(name+'.geojson')).read_text())['features']:
        assert f['properties']['ICAO_ID']=='KSLC'
        rings=[[project(*pt) for pt in ring] for ring in f['geometry']['coordinates']]
        geoms.append(Polygon(rings[0],rings[1:]).buffer(0))
    return shapely.union_all(geoms)
taxi,aprons=load('Taxiways'),load('Aprons')
runways=[((324,-2),(325,3656)),((2200,200),(2200,3858)),((3366,1254),(3109.5,4168))]
# Remove hairline seams and fill the small gap between surveyed datasets.
area=taxi.union(aprons).buffer(1.2).buffer(-1.2)
def raster(geom):
    im=Image.new('L',(W,H))
    pen=ImageDraw.Draw(im)
    for poly in shapely.get_parts(geom):
        for r in [poly.exterior,*poly.interiors]:
            pen.polygon([(x,y+128) for x,y in r.coords],255 if r.is_ring and r==poly.exterior else 0)
    return np.asarray(im)>0

def ground():
    inside=raster(area)
    assert 2500000<inside.sum()<11000000
    # Signed clearance to the pavement boundary, on a one metre grid.
    dist=distance_transform_edt(inside).astype('f')
    dist-=distance_transform_edt(~inside).astype('f')
    dist-=.5*np.sign(dist)
    # Use the source curves near the boundary rather than distances to
    # quantized mask pixels. Reconstruct the contour by bilinear sampling.
    from scipy.spatial import cKDTree
    tree=cKDTree(shapely.get_coordinates(shapely.segmentize(area.boundary,.10)))
    shapely.prepare(area)
    yy,xx=np.nonzero(np.abs(dist)<5)
    coords=np.column_stack((xx+.5,yy-127.5))
    exact=tree.query(coords,workers=4)[0]
    dist[yy,xx]=np.where(shapely.contains_xy(area,*coords.T),exact,-exact)
    # Eight metre samples of a filtered regional DEM. Ignore isolated roof
    # and underpass returns before fitting the continuous apron surface.
    y,x=np.mgrid[4:H:8,4:W:8]
    dx,dy=x-2200,y-328
    lon=-111.9769321333+(.996123*dx+.08782*dy)/84405
    lat=40.8074527167+(.08782*dx-.996123*dy)/111070
    source=np.memmap('data/slc.bin',dtype='<i2',mode='r',shape=(10240,12288))
    h=map_coordinates(source,[(41-lat)*10240/.95-.5,(lon+112.5)*12288/1.25-.5],order=1,output='f')/8
    smooth=gaussian_filter(h.clip(1285,1291),7)
    z=gaussian_filter(np.clip(h,smooth-.42,smooth+.42),4)
    # Keep full blending past each edge even on the coarser vertex grid.
    t=np.clip((dist[y,x]+45)/35,0,1)
    heights=np.stack([(z-1288)*2000,t*t*(3-2*t)*32767],axis=-1).round().astype('<i2')
    pixels=np.clip(np.rint(128+16*dist),0,255).astype('<u2')
    pixels+=raster(aprons).astype('<u2')*65280
    # RLE keeps unoccupied cells cheap in the offline pack.
    starts=np.r_[0,np.flatnonzero(np.diff(pixels.ravel()))+1,pixels.size]
    runs=np.diff(starts)
    while runs.max()>65535:
        starts=np.sort(np.r_[starts,starts[:-1][runs>65535]+65535])
        runs=np.diff(starts)
    packed=np.stack([runs,pixels.ravel()[starts[:-1]]],axis=-1).astype('<u2')
    return heights.tobytes()+packed.tobytes()

segments=[]
def path(*points,turn=38):
    """Round each intermediate corner with a tangent quadratic arc."""
    pts=np.asarray(points,dtype=float)
    curve=[pts[0]]
    for a,b,c in zip(pts,pts[1:],pts[2:]):
        u,v=a-b,c-b
        d=min(turn,np.linalg.norm(u)*(1 if np.array_equal(a,pts[0]) else .49),np.linalg.norm(v)*(1 if np.array_equal(c,pts[-1]) else .49))
        p=b+u*(d/np.linalg.norm(u))
        q=b+v*(d/np.linalg.norm(v))
        if np.linalg.norm(p+q-2*b)<.02:continue
        for t in np.linspace(0,1,max(3,int(np.sqrt(np.linalg.norm(p+q-2*b)*10)))):
            curve.append(p*(1-t)**2+2*b*t*(1-t)+q*t*t)
    curve.append(pts[-1])
    for a,b in zip(curve,curve[1:]):
        if np.linalg.norm(a-b)>.001:segments.append((*a,*b))
def hold(x,y,nx,ny,width):
    # Negative first coordinate tags a holding position. The right normal
    # of the bar points toward the runway (dashes on the runway side).
    tx,ty=ny*width/2,-nx*width/2
    cut=LineString([(x-tx,y-ty),(x+tx,y+ty)]).intersection(area)
    bar=max(shapely.get_parts(cut),key=lambda g:g.length)
    assert bar.length>=18
    a,b=bar.coords[0],bar.coords[-1]
    segments.append((-a[0],a[1],b[0],b[1]))
def cross(x,y,r=21):
    for sx in [-1,1]:
        for sy in [-1,1]:path((x+sx*r,y),(x,y),(x,y+sy*r),turn=r)

# Parallel routes west and east of the passenger terminals.
path((508,18),(508,2970),(475,3120),(475,3540),(517,3635))
path((586,18),(588,2990),(606,3100),(605,3520),(585,3636),(324,3636))
path((508,18),(324,18))
for y in (103,1856,3552):path((324,y),(508 if y!=3552 else 475,y))
for y,s in [(668,1),(1034,1),(1399,1),(2335,-1),(2655,-1),(3020,-1)]:
    path((508,y),(420,y+48*s),(360,y+116*s),(324,y+220*s),turn=55)
for x in [508,588,1936,2017]:
    path((x,1818),(x,1895))
for y in [1818,1895]:
    path((508,y),(2017,y))
    for x in [588,1936]:cross(x,y)
for x in [688,979,1261,1531,1719]:
    path((x,1818),(x,1895))

    for y,k in [(1818,1),(1895,-1)]:
        for side in [-1,1]:path((x+side*21,y),(x,y),(x,y+k*21))
# Terminal taxilanes and representative parking leads.
for y in [2053,2317,2398]:
    path((688 if y==2053 else 588,y),(1850 if y==2053 else 1936,y))
    for x in ([688,979,1261,1719] if y==2053 else [588,1936]):
        for side in ([-1,1] if y==2053 and x!=688 else [1 if x<1100 else -1]):
            for sign in ([-1] if y==2053 else [-1,1]):
                path((x+side*21,y),(x,y),(x,y+sign*21))
for y in [2053,2317,2398]:
    for x in range(790,1780,110):
        path((x-30,y),(x,y),(x,y+(65 if y!=2317 else -65)))
for x in [688,979,1261,1719]:
    path((x,1895),(x,2053))
path((588,2672),(1150,2672))
path((588,865),(871,865))
path((1936,1640),(1640,1640))
path((1820,361),(1820,720),(1370,720))
path((1719,720),(1906,720))
path((1850,2053),(1850,2018),(2017,2018))
path((1936,2317),(2017,2317))
path((1936,2398),(2017,2398))
path((1936,2634),(2017,2634))
# G and H, including the high-speed exits.
path((1909,188),(1909,582),(1936,720),(1936,3320),(1913,3430),(1913,3650),(1894,3890),(2059,3890),(2059,3330),(2017,3190),(2017,708),(2060,590),(2060,188),(1909,188))
for y in [952,1035,1370,2868,3385]:
    path((1936,y),(2017,y))
for y,end in [(198,2060),(318,2060),(836,2017),(1370,2017),(2547,2017),(3747,2059),(3870,2059)]:
    path((2200,225 if y==198 else 3820 if y==3870 else y),(2130,y),(end,y))
for y,s in [(1370,1),(1730,1),(2210,-1),(2240,1),(2855,-1),(3340,-1)]:
    path((2017,y),(2080,y+s*108),(2153,y+s*231),(2200,y+s*351),turn=52)
# East apron and cross-field connectors.
path((2200,1370),(2430,1370),(3210,1292),(3364,1284))
path((2937,1320),(3268,2030))
path((2200,2163),(2439,2163),(2439,1440))
path((2439,2163),(2439,2600))
path((2200,2583),(2470,2697),(2750,2661),(3249,2580))
# The former 14/32 interrupts Q in the source polygons.
area=area.union(LineString([(2440,2686),(2530,2691)]).buffer(14))
path((2200,3832),(2858,4126),(3110,4150))
path((2367,2654),(2367,3130),(2410,3450),(2560,3450))
path((2367,2822),(2544,3105),(2660,4015))
path((2660,3980),(2870,3710))
path((2920,3610),(3139,3310),(3165,3180))
path((2910,3650),(3153,3672))

path((3366,1284),(3450,1245),(3539,1249),(3343,3497),(3277,3561),(3224,4152),(3110,4142))
for x,y in [(3357,1351),(3295,2078),(3206,3080)]:
    path((x,y),(x+172,y+15))
path((3255,2570),(3340,2470),(3440,2300))
path((3251,2590),(3418,2740))
path((3396,3097),(3490,3102),(3440,3510))
path((3343,3497),(3490,3510),(3486,3550),(3760,3570))

# Bend onto the parallel taxiways and onto the runway axes.
for x,side,ys in [(324,1,[18,103,1856,3552,3636]),(2200,-1,[318,836,1370,2547,3747]),(2200,1,[1370,2163])]:
    for y in ys:
        for sign in [-1,1]:
            if (y<50 and sign<0) or (y>3600 and sign>0):continue
            path((x+side*32,y),(x,y),(x,y+sign*40),turn=32)
for x,side,ys in [(508,-1,[103,1856]),(2017,1,[836,1370,2547]),(2060,1,[318,3747])]:
    for y in ys:
        for sign in [-1,1]:path((x+side*24,y),(x,y),(x,y+sign*24))
# Holding positions are simulated, with offsets from each runway axis.
for y in [18,103,1856,3552,3636]:hold(417,y,-1,0,34)
for y in [198,318,836,1370,2547,3747,3870]:hold(2106,y,1,0,34)
for y,sign in [(1370,1),(1730,1),(2210,-1),(2240,1),(2855,-1),(3340,-1)]:
    hold(2106,y+sign*152,.51,.86*sign,28)
for y,sign in [(668,1),(1034,1),(1399,1),(2335,-1),(2655,-1),(3020,-1)]:
    hold(416,y+sign*58,-.81,.59*sign,27)
for y in [1370,2163,2623,3874]:hold(2294,y,-1,0,32)
for x,y in [(3366,1254),(3357,1351),(3295,2078),(3206,3080),(3110,4142)]:
    hold(x+88,y+8,-.996,-.088,28)

def tile_lines():
    # One header per 32 m square, then its short list of nearby segments.
    tiles=[[] for _ in range(128*144)]
    # Clip paint to the pavement union, including the lines entering a runway.
    clip=area.union(shapely.union_all([LineString(pair).buffer(24) for pair in runways]))
    for x,y,u,v in segments:
        if x>0:
            parts=shapely.get_parts(clip.intersection(LineString([(x,y),(u,v)])))
            if not len(parts):continue
            seg=max(parts,key=lambda a:a.length)
            if seg.length<.001:continue
            (x,y),(u,v)=seg.coords[0],seg.coords[-1]
        lo,hi=sorted([abs(x),u])
        for j in range(int((min(y,v)+124)//32),int((max(y,v)+132)//32)+1):
            for i in range(int((lo-4)//32),int((hi+4)//32)+1):
                if 0<=i<128 and 0<=j<144:
                    tiles[j*128+i].append((x,y+128,u,v+128))
    table=[None]*len(tiles)
    for index,items in enumerate(tiles):
        table[index]=(len(table),len(items),0,0)
        table.extend(items)
    print(len(segments),'segments, max per cell',max(map(len,tiles)))
    return np.asarray(table,dtype='<f4').tobytes()

if __name__=='__main__':
    lines=tile_lines()
    cache=Path('build/kslc-ground.bin')
    if '--lines-only' not in sys.argv:cache.write_bytes(ground())
    (root/'Ground.bin').write_bytes(struct.pack('<4sI',b'TXY1',len(lines))+lines+cache.read_bytes())
