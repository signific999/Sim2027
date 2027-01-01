"""Protect reviewed dry shore roads from DEM1's coarse water footprint.

Apply after local road grading. The WGS84 road grid is 16384 posts per
degree. Heights are metres EGM2008. Each existing page header's fourth
float stores one exact numeric 16-bit mask, x fastest from the SW post.
Water post centres inside the mapped OSM polygon remain water. The road
lattice quantizes the edge at half a post, about 2.3 m E/W, 3.4 m N/S.
"""
import argparse
import gzip
import json
from pathlib import Path

from swiss_road_audit import CACHE, TAGS, Survey, layouts, profile, sample_line
import numpy as np
import shapely as sh
from scipy.ndimage import gaussian_filter1d, maximum_filter1d
from scipy.spatial import cKDTree


# Endpoint IDs identify ground-level ways, never their adjoining bridges.
ROADS = ((560719392,1423740107), (1423740094,1423740107), (370616222,370616223))
HALF_WIDTH = 7.


def roads(s):
    seen=set()
    with TAGS.open(encoding='utf8') as f:
        bridges={tuple(sorted((a,b))) for a,b,_,_ in map(json.loads,f)}
    with gzip.open(CACHE/(s.city+'.gz'),'rt') as f:
        for line in f:
            if not line.startswith('["street"'): continue
            _,_,_,_,_,_,_,layer,pts,_=json.loads(line)
            key=tuple(sorted((pts[0][0],pts[-1][0])))
            if key not in ROADS: continue
            if layer not in ('0','') or key in bridges or key in seen:
                raise ValueError(f'Invalid ground-level way {key}')
            seen.add(key)
            yield key,(np.asarray(pts)[:,1:]-s.origin)*s.scale
    if seen!=set(ROADS): raise ValueError('Missing reviewed OSM bank way')


def water_polygons(s, paths):
    with Path('build/swiss-dem/water.geojson').open(encoding='utf8') as f:
        features=json.load(f)['features']
    bounds=sh.union_all([sh.box(*(s.origin+(p.min(axis=0)-40)/s.scale),
                                *(s.origin+(p.max(axis=0)+40)/s.scale)) for p in paths])
    polygons=[]
    for feature in features:
        geom=sh.geometry.shape(feature['geometry'])
        if geom.intersects(bounds):
            local=sh.transform(geom,lambda p:(p-s.origin)*s.scale)
            polygons.append(sh.make_valid(local) if not local.is_valid else local)
    return sh.union_all(polygons)


def dry_posts(s, xy, water):
    road=sh.LineString(xy)
    if not 0 < road.distance(water) < 30:
        raise ValueError('Check road crossing or missing bank geometry')
    cell=s.scale/16384
    lo=np.floor((xy.min(axis=0)-HALF_WIDTH)/cell).astype(int)
    hi=np.ceil((xy.max(axis=0)+HALF_WIDTH)/cell).astype(int)
    if (lo<0).any() or (hi>=np.array(s.pages.shape[::-1])*4).any():
        raise ValueError('Bank road outside atlas')
    ij=np.mgrid[lo[0]:hi[0]+1,lo[1]:hi[1]+1].reshape(2,-1).T
    q=ij*cell
    # A nearest-post CPU query can use a dry post just across a DEM
    # boundary. Check its Voronoi cell, including corners, for wet codes.
    loc=sh.points(q)
    bank_distance=sh.distance(loc,water)
    dry=(sh.distance(loc,road)<=HALF_WIDTH)&(bank_distance>0.)
    wet=np.zeros(len(q),bool)
    for corner in ((-1,-1),(-1,1),(1,-1),(1,1)):
        wet |= s.water(q+.5*cell*corner)[0].astype(bool)
    return ij[dry],(wet&(bank_distance>1.))[dry]


def encode(data, page, i, j):
    if np.any(page==0): raise ValueError('Missing shoreline grade page')
    keys,inv=np.unique(page*4+3,return_inverse=True)
    value=data[keys]
    if not ((value>=0)&(value<=65535)&(value==np.floor(value))).all():
        raise ValueError('Invalid bank mask header')
    bits=value.astype(np.uint16)
    np.bitwise_or.at(bits,inv,1<<((i&3)+4*(j&3)))
    data[keys]=bits


def mark(s, pages, data, xy, water):
    ij,mask=dry_posts(s,xy,water)
    i,j=ij.T
    # Append height-only pages in the existing padded tail. Swiss packs
    # have five float4 records plus two per stroke, no cut or walk arrays.
    for a,b in np.unique(ij[mask]//4,axis=0):
        if pages[b,a]: continue
        last=int(pages.max())
        key=last+5+2*int(data[4*last])
        if 4*key+20>len(data) or data[4*key:4*key+20].any():
            raise ValueError('Insufficient Swiss road padding for shore page')
        pages[b,a]=key
    page=pages[j//4,i//4]
    encode(data,page[mask],i[mask],j[mask])
    slot=page*4+4+i%4+4*(j%4)
    # Frozen wet posts in the street fit can lack heights. Complete the
    # bank from the adjacent longitudinal profile, retaining existing
    # controls including deck support. Keep level above local wet posts.
    p=sample_line(xy,.5)
    q=ij*(s.scale/16384)
    _,k=cKDTree(p).query(q)
    z=gaussian_filter1d(profile(s,p)[0],sigma=5.,mode='nearest')
    wet,level=s.water(q)
    # A cubic contact sample averages nearby posts. Carry the high-water
    # floor a few metres inland past a coarse cell boundary and ease back
    # to the fitted road over a maximum 12% down-ramp.
    stage=np.zeros(len(p))
    edge=mask&wet.astype(bool)
    np.maximum.at(stage,k[edge],level[edge]+.75)
    stage=maximum_filter1d(stage,size=25)
    run=np.arange(len(p))*.5*.12
    floor=np.maximum(np.maximum.accumulate(stage+run)-run,
                     np.maximum.accumulate((stage-run)[::-1])[::-1]+run)
    floor=gaussian_filter1d(floor,5.)
    h=np.where(data[slot]>0,data[slot],z[k])
    # Do not perturb an already fitted dry landing for sub-decimetre
    # differences in the outer part of the taper.
    h=np.where(floor[k]>h+.1,floor[k],h)
    h=np.where(wet,np.maximum(level+.20,h),h)
    if not (np.isfinite(h)&(h>0)).all(): raise ValueError('Invalid road elevation')
    write=mask | (floor[k]>z[k])
    if np.any(page[write]==0): raise ValueError('Missing road grade page')
    data[slot[write]]=h[write]
    return int(mask.sum())


def cook(source,dest,dem):
    layout=next(row for row in layouts() if Path(row[-1]).name=='lucerne')
    if source.resolve()==dest.resolve(): raise ValueError('Stage bank masks separately')
    s=Survey(layout,source,dem)
    paths=dict(roads(s))
    water=water_polygons(s,paths.values())
    data=s.data.copy()
    pages=s.pages.copy()
    # Join the two segments of the same quay before smoothing. Separate
    # fits would assign incompatible controls at their common node.
    lines=sh.line_merge(sh.MultiLineString(list(paths.values())))
    for line in sh.get_parts(lines):
        print(round(line.length,1),'m',mark(s,pages,data,np.array(line.coords),water),'dry posts')
    path=dest/layout[-1]/'roads.bin'
    path.parent.mkdir(exist_ok=True,parents=True)
    with path.open('wb') as f:
        pages.tofile(f)
        data.tofile(f)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,required=True)
    parser.add_argument('--dest',type=Path,required=True)
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    args=parser.parse_args()
    cook(args.source,args.dest,args.dem)
