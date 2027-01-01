"""Screen all cooked Swiss bridge decks against staged or installed 2 m surveys."""
import argparse
import csv
import json
from pathlib import Path
import sys
import struct
from types import SimpleNamespace

sys.path.insert(0,'tools/terrain')
from swiss_rivers import SITES, layouts, np, sh
from swiss_bridges import River
from swiss_road_audit import deck_faces


def shoreline_screen(root,dest):
    """Sample mapped shores every 25 m and flag mixed land/water in one DEM cell."""
    path=Path('data/surveys/switzerland.dem')
    with path.open('rb') as f:
        magic,w,h,ppd,west,north=struct.unpack('<4siiidd',f.read(32))
    if magic!=b'DEM1':
        raise ValueError('Expected DEM1')
    dem=np.memmap(path,'<i2','r',offset=32,shape=(h,w))
    ref=SimpleNamespace(origin=np.zeros(2),scale=np.ones(2))
    grids=[River(root/(key+'.riv'),ref) for key in SITES]
    features=json.loads(Path('build/swiss-dem/water.geojson').read_text(encoding='utf8'))['features']
    # Approximate Swiss metre frame only for spacing. Use WGS84 for lookups.
    scale=np.array([76500.,111160.])
    shore=[]
    for feature in features:
        geom=sh.geometry.shape(feature['geometry'])
        if geom.area*scale.prod()<5000:
            continue
        for ring in sh.get_parts(geom.boundary):
            line=sh.transform(ring,lambda p:p*scale)
            shore.append(sh.get_coordinates(sh.line_interpolate_point(line,np.arange(0,line.length,25)))/scale)
    xy=np.vstack(shore)
    ij=np.rint((xy-[west,north])*[ppd,-ppd]).astype(int)
    ok=((ij>1)&(ij<[w-2,h-2])).all(axis=1)
    xy=xy[ok]
    i,j=ij[ok].T
    mixed=np.zeros(len(i),bool)
    for u,v in [(1,0),(-1,0),(0,1),(0,-1)]:
        mixed|=((dem[j,i]^dem[j+v,i+u])&1)!=0
    detailed=np.zeros(len(i),bool)
    for r in grids:
        use=(np.abs(xy-r.origin)<.065).all(axis=1)
        detailed[use]|=r.sample(xy[use])[0]
    cells,index=np.unique(np.floor(xy*scale/2000).astype(int),axis=0,return_inverse=True)
    total=np.bincount(index)
    exposed=np.bincount(index,weights=mixed&~detailed)
    with (dest/'shoreline.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f)
        out.writerow(['centre_lon','centre_lat','shore_samples','coarse_wet_dry_edge_samples'])
        for k in np.argsort(-exposed):
            out.writerow([*((cells[k]+.5)*2000/scale),total[k],int(exposed[k])])
    print(len(xy),'shore samples,',detailed.sum(),'in supported grids,',int(exposed.sum()),'coarse edge candidates')


def audit(root,dest):
    dest.mkdir(parents=True,exist_ok=True)
    rows=[]
    for _,_,west,south,sx,sy,folder in layouts():
        area=Path(folder).name
        ref=SimpleNamespace(origin=np.array([west,south]),scale=np.array([sx,sy]))
        faces=deck_faces(Path('data')/folder/'roadside.bin')
        samples=np.vstack([faces.reshape(-1,3),faces.mean(axis=1)])
        spans=json.loads((Path('build/swiss-cities')/(area+'-spans.json')).read_text(encoding='utf8'))
        sites={site:River(root/(site+'.riv'),ref) for site,(key,*_) in SITES.items() if area==key}
        for site,r in sites.items():
            valid,wet,h,_=r.sample(samples[:,:2])
            use=valid&wet
            gap=samples[:,2]-h
            print(site,int(use.sum()),'wet samples, min clearance',round(gap[use].min(initial=np.inf),2),
                  'm, below 25 cm',int((use&(gap<.25)).sum()))
        for name,width,deck in spans:
            p=np.array(deck)
            ll=ref.origin+p[len(p)//2,:2]/ref.scale
            active=[]
            for site,r in sites.items():
                valid,wet,h,_=r.sample(p[:,:2])
                if (valid&wet).any():
                    active.append(site)
            rows.append((area,name,*ll,' '.join(active) or 'review'))
        print(area,len(spans),'spans,',sum(a==area and s=='review' for a,*_,s in rows),'without detailed wet samples')
    with (dest/'crossings.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f)
        out.writerow(['area','name','longitude','latitude','detailed_water'])
        out.writerows(rows)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,default=Path('data/surveys'))
    parser.add_argument('--dest',type=Path,default=Path('build/river-view'))
    args=parser.parse_args()
    audit(args.root,args.dest)
    shoreline_screen(args.root,args.dest)
