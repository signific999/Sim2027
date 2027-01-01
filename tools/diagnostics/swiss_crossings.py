"""Audit Swiss graded OSM road centrelines against mapped water and RDS1 decks.

Run after swiss_water.py and Swiss city/bridge extraction and cooking:
    python tools/diagnostics/swiss_crossings.py --root data
Reports are per clipped way, not counts of unique physical structures. A deck
footprint is only a horizontal test. An uncovered overlap is a review candidate,
not proof of a missing bridge. The DEM1 observations describe the coarse source
mask, not any higher resolution overlays, contact solver or ford classification.
"""
import argparse
from collections import Counter
import gzip
import json
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scenery'))
from swiss_cities import CACHE, MAJOR, layouts
from swiss_bridges import TAGS, Survey
import numpy as np
import shapely as sh

# Brienzstrasse, underneath the Beau-Rivage-Brücke. WGS84 longitude, latitude.
PROBE = np.array([7.86514482586, 46.6901843174])


def deck_footprint(path):
    """Project only actual RDS1 deck contact triangles onto the local metre grid."""
    parts = []
    with path.open('rb') as f:
        magic, _, _, count = struct.unpack('<4sIII', f.read(16))
        if magic != b'RDS1' or count > 4096:
            raise ValueError(f'Bad RDS1 header in {path}')
        for _ in range(count):
            _, _, n = struct.unpack('<iiI', f.read(12))
            if n > 65536:
                raise ValueError(f'Invalid block in {path}')
            mesh = np.fromfile(f, '<f4', n*12).reshape(n,3,4)
            if not np.isfinite(mesh).all():
                raise ValueError(f'Invalid coordinates in {path}')
            parts.extend(sh.polygons(mesh[mesh[:,0,3] == 20, :, :2]))
        if f.read(1):
            raise ValueError(f'Trailing data in {path}')
    return sh.union_all(parts)


def roads(city, survey, tags):
    bounds = sh.box(60, 60, *(survey.bound-60))
    with gzip.open(CACHE/(city+'.gz'), 'rt', encoding='utf8') as stream:
        for row in map(json.loads,stream):
            if row[0] != 'street':
                continue
            _, kind, _, name, ref, _, _, layer, nodes, _ = row
            if layer.startswith('-') or kind.removesuffix('_link') not in MAJOR | {'unclassified'}:
                continue
            key = tuple(sorted((nodes[0][0],nodes[-1][0])))
            bridge = tags.get(key)
            xy = (np.asarray(nodes)[:,1:]-survey.origin)*survey.scale
            line = sh.LineString(xy).intersection(bounds)
            if line.length > .1:
                yield line, dict(road=name or ref, kind=kind, nodes=key, layer=layer,
                                 bridge_way=bridge[1] if bridge else None,
                                 bridge_name=bridge[0].get('bridge:name','') if bridge else '')


def classify(wet, deck, tagged):
    missing = wet.difference(deck)
    if missing.length <= .05:
        return 'deck_footprint', missing
    if missing.length < 2:
        return 'short_overlap', missing
    if wet.length - missing.length > .05:
        return 'partial_deck', missing
    return ('tagged_review' if tagged else 'untagged_review'), missing


def audit(layout, root, polygons, tags):
    survey = Survey(layout, root)
    # Bound work to polygons intersecting the pack. Preserve inner islands.
    region = sh.box(*survey.origin, *(survey.origin+survey.bound/survey.scale))
    local = polygons.geometries.take(polygons.query(region))
    local = sh.transform(local, lambda xy: (xy-survey.origin)*survey.scale)
    local = sh.make_valid(local)
    water = sh.STRtree(local)
    deck = deck_footprint(root/layout[-1]/'roadside.bin')
    lines, info = zip(*roads(survey.city,survey,tags))
    indices = np.unique(water.query(lines,predicate='intersects')[0])
    results = []
    for idx in indices:
        line = lines[idx]
        areas = local[water.query(line,predicate='intersects')]
        # Union only the intersections. Touching a bank at one point is fine.
        wet = sh.union_all(sh.intersection(areas,line))
        if wet.length <= .05:
            continue
        record = info[idx]
        status, missing = classify(wet,deck,record['bridge_way'] is not None)
        target = wet if status == 'deck_footprint' else missing
        # Report one location on the longest continuous piece for inspection.
        segment = max(sh.get_parts(target), key=lambda p:p.length)
        point = np.array(segment.interpolate(.5,normalized=True).coords)
        lon, lat = (survey.origin+point[0]/survey.scale).round(8)
        flag, level = survey.water(point)
        grade = survey.grade(point)[0]
        results.append(dict(**record,status=status,lon=lon,lat=lat,
                            wet_m=round(wet.length,2), uncovered_m=round(missing.length,2),
                            dem1_water=bool(flag[0]),level_m=round(level[0],2) if flag[0] else None,
                            road_grade_m=round(grade,2) if np.isfinite(grade) else None))
    probe = None
    point = (PROBE-survey.origin)*survey.scale
    if (point>=0).all() and (point<survey.bound).all():
        p = sh.Point(point)
        nearest = sh.STRtree(lines).nearest(p)
        flag, level = survey.water(point[None])
        banks = sh.union_all(local[water.query(p,predicate='intersects')])
        probe = dict(lon=PROBE[0], lat=PROBE[1], **info[nearest],
                     centreline_m=round(lines[nearest].distance(p),3),
                     deck_footprint=deck.covers(p), mapped_water=banks.contains(p),
                     bank_m=round(banks.boundary.distance(p),3) if not banks.is_empty else None,
                     dem1_water=bool(flag[0]), level_m=round(level[0],3) if flag[0] else None)
    return dict(ways=len(lines),counts=dict(Counter(r['status'] for r in results)),probe=probe,
                overlaps=sorted(results,key=lambda r:-r['uncovered_m']))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path('data'))
    parser.add_argument('--water', type=Path, default=Path('build/swiss-dem/water.geojson'))
    parser.add_argument('--output', type=Path, default=Path('build/swiss-crossings/audit.json'))
    args = parser.parse_args()
    water = sh.get_parts(sh.from_geojson(args.water.read_text(encoding='utf8')))
    if not len(water) or not np.isin(sh.get_type_id(water),[3,6]).all():
        raise ValueError('Expected a nonempty collection of water polygons')
    tree = sh.STRtree(water)
    with TAGS.open(encoding='utf8') as stream:
        tags = {tuple(sorted((a,b))):(tag,way) for a,b,tag,way in map(json.loads,stream)}
    report = {}
    for layout in layouts():
        city = Path(layout[-1]).name
        report[city] = result = audit(layout,args.root,tree,tags)
        print(city,result['ways'],result['counts'],flush=True)
        if result['probe']:
            print(result['probe'])
    args.output.parent.mkdir(exist_ok=True,parents=True)
    args.output.write_text(json.dumps(report,indent=2,allow_nan=False)+'\n',encoding='utf8')


if __name__ == '__main__':
    main()
