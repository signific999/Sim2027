"""Screen the Swiss road packs for abrupt approaches and tilted local streets.

Run from the repository root with the cached swiss_cities and swiss_bridges
extractions. For a local replay use --only oberland --near 7.865233 46.690016 100.
Report WGS84 lon/lat and absolute percent grade over intervals up to 5 m,
crossfall over 3 m and adjacent grade change in percentage points. Review
thresholds are diagnostic, not design limits or proof of a defect.
Sample the CPU contact spline over DEM1 before airport, bridge and water
overrides. Exclude tagged spans and layers above/below ground. Source ways
remain separate, so slope changes exactly between ways may be missed.
CSV locations refer to the largest threshold ratio in each flagged run.
Profile refers to centreline endpoint support (all, some or no spline taps).
Nearest deck distance uses the bridge cook report, independent of direction
or road connectivity. Run maxima can occur away from the reported location.
"""
import argparse
import csv
import gzip
import json
import struct
from pathlib import Path

import numpy as np
from swiss_bridges import CACHE, TAGS, MAJOR, Survey, basis, layouts, sample_line
import shapely as sh
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree

LIMITS = np.array([15., 10., 8.])
METRICS = ('grade_pct', 'cross_pct', 'change_pp')


def deck_faces(path):
    """Read RDS1 driving triangles, including approach extensions."""
    tiles = []
    with path.open('rb') as f:
        tag, cuts, walks, n = struct.unpack('<4sIII', f.read(16))
        if (tag,cuts,walks)!=(b'RDS1',0,0) or n>4096:
            raise ValueError(f'Invalid Swiss fixture file {path}')
        for _ in range(n):
            _, _, count = struct.unpack('<iiI', f.read(12))
            if count>65536:
                raise ValueError('Invalid RDS1 triangle count')
            tile = np.frombuffer(f.read(48*count), '<f4').reshape(count,3,4)
            if not np.isfinite(tile).all():
                raise ValueError('Invalid RDS1 coordinates')
            tiles.append(tile[tile[:,0,3]==20,:,:3])
        if f.read():
            raise ValueError('Trailing RDS1 data')
    return np.vstack(tiles).astype(float) if tiles else np.empty((0,3,3))


def decks(path):
    faces = deck_faces(path)
    return sh.STRtree(sh.polygons(faces[:,:,:2])) if len(faces) else None


def deck_contact(xy, heights, faces):
    """Interpolate the added quay surface at covered samples."""
    for a,b,c in faces:
        u,v = b-a,c-a
        det = u[0]*v[1]-u[1]*v[0]
        if abs(det)<1e-6:
            continue
        x,y = (xy-a[:2]).T
        i,j = (x*v[1]-y*v[0])/det,(u[0]*y-u[1]*x)/det
        hit = (i>=-1e-5)&(j>=-1e-5)&(i+j<=1.00001)
        heights[hit] = a[2]+i[hit]*u[2]+j[hit]*v[2]


def profile(s, points):
    """Atlas::surface, including raw height for missing/zero spline taps."""
    grid = (points/s.scale+s.origin-s.corner)*s.spacing
    if np.any(grid < 160) or np.any(grid > np.array(s.grid.shape[::-1])-161):
        raise ValueError('DEM1 feather needs parent elevation')
    raw = map_coordinates(s.grid, grid[:, ::-1].T, order=1, output=float)/6
    uv = points*16384/s.scale
    x, y = np.floor(uv).astype(int).T
    z = raw.copy()
    coverage = np.zeros(len(z), np.uint8)
    for i, a in enumerate(basis(uv[:, 0]-x), -1):
        for j, b in enumerate(basis(uv[:, 1]-y), -1):
            key = s.pages[(y+j)//4, (x+i)//4]
            post = s.data[key*4+4+(x+i)%4+4*((y+j)%4)]
            valid = (key != 0) & (post != 0)
            coverage += valid
            z += a*b*np.where(valid, post-raw, 0)
    if not np.isfinite(z).all():
        raise ValueError('Non-finite road or DEM height')
    return z, coverage


def ways(s, bridges, near):
    """Clip to the same inset as the grade cook. Never join separate pieces."""
    low, high = np.full(2, 60.), s.bound-60
    if near:
        centre = (np.array(near[:2])-s.origin)*s.scale
        low, high = np.maximum(low, centre-near[2]), np.minimum(high, centre+near[2])
        if np.any(low >= high):
            return
    bounds = sh.box(*low, *high)
    with gzip.open(CACHE/(s.city+'.gz'), 'rt') as f:
        for line in f:
            if not line.startswith('["street"'):
                continue
            _, kind, _, name, ref, _, surf, layer, pts, _ = json.loads(line)
            if layer not in ('0', '') or len(pts)<2:
                continue
            key = tuple(sorted((pts[0][0], pts[-1][0])))
            if key in bridges:
                continue
            main = kind.removesuffix('_link') in MAJOR or kind=='unclassified'
            if not main and (surf=='compacted' or
                    (kind=='service' and surf not in ('asphalt','concrete','paved'))):
                continue
            p = (np.asarray(pts)[:, 1:]-s.origin)*s.scale
            if (p < low).any() or (p > high).any():
                if (p < low).all(axis=0).any() or (p > high).all(axis=0).any():
                    continue
                parts = sh.get_parts(sh.LineString(p).intersection(bounds))
                lines = (np.array(q.coords) for q in parts if q.geom_type=='LineString')
            else:
                lines = (p,)
            for coords in lines:
                length = np.linalg.norm(np.diff(coords, axis=0), axis=1).sum()
                if length >= .1:
                    yield (name or ref, kind, *key, 'main' if main else 'local'), length, sample_line(coords, 5.)


def measure(s, batch, deck_index, added_faces=None):
    """Centreline runs at most 5 m long, crossfall over a 3 m baseline."""
    count = np.array([len(p)-1 for _, _, p in batch])
    ids = np.repeat(np.arange(len(count)), count)
    run = (np.array([length for _, length, _ in batch])/count)[ids]
    points = np.vstack([p for _, _, p in batch])
    k = np.arange(len(ids))+ids
    delta = points[k+1]-points[k]
    norm = np.linalg.norm(delta, axis=1)
    across = 1.5*delta[:, ::-1]*[1,-1]/np.maximum(norm, 1e-8)[:, None]
    centre = points[k]+delta*.5
    z, taps = profile(s, points)
    left, _ = profile(s, centre-across)
    right, _ = profile(s, centre+across)
    if added_faces is not None and len(added_faces):
        minimum, maximum = points.min(axis=0)-1.5, points.max(axis=0)+1.5
        corners = added_faces[:,:,:2]
        nearby = added_faces[((corners.min(axis=1)<=maximum)&(corners.max(axis=1)>=minimum)).all(axis=1)]
        deck_contact(points,z,nearby)
        deck_contact(centre-across,left,nearby)
        deck_contact(centre+across,right,nearby)
    grade = (z[k+1]-z[k])*100/run
    cross = (right-left)*100/3
    valid = np.ones(len(ids), bool)
    if deck_index is not None:
        # Conservative exclusion covers the entire interval and both edges,
        # including brief crossings between the samples of the centreline.
        extent = np.maximum(abs(delta)*.5, abs(across))
        boxes = sh.box(*(centre-extent).T, *(centre+extent).T)
        hits, _ = deck_index.query(boxes, predicate='intersects')
        valid[hits] = False
    adjacent = (np.diff(ids)==0) & valid[:-1] & valid[1:]
    change = np.r_[0, np.where(adjacent, np.diff(grade), 0)]
    values = abs(np.column_stack([grade, cross, change]))
    source = np.where(np.minimum(taps[k],taps[k+1])==16, 'spline',
                      np.where(np.maximum(taps[k],taps[k+1])==0,'terrain','mixed'))
    return ids, centre, run, values, source, valid


def audit(s, bridges, near, tree, deck_index):
    totals = {}
    findings = []
    def process(batch):
        ids, centres, run, values, source, valid = measure(s, batch, deck_index)
        score = (values/LIMITS).max(axis=1)
        group = np.array([meta[-1] for meta, _, _ in batch])[ids]
        for road_type in ('main','local'):
            mask = (group==road_type) & valid
            if not mask.any():
                continue
            totals.setdefault(road_type, np.zeros(8))[:] += [
                run[mask].sum(), run[mask & (source!='spline')].sum(),
                run[mask & (score>1)].sum(),
                run[mask & (score>1) & (source=='spline')].sum(),
                run[mask & (score>1) & (source=='terrain')].sum(),
                *[run[mask & (col>limit)].sum() for col, limit in zip(values.T, LIMITS)]]
        # Keep the worst location per contiguous run of flagged intervals.
        bad = np.flatnonzero(valid & (score>1))
        if not len(bad):
            return
        breaks = np.flatnonzero((np.diff(bad)>1) | (np.diff(ids[bad])!=0))+1
        for block in np.split(bad, breaks):
            i = block[score[block].argmax()]
            meta = batch[ids[i]][0]
            lon, lat = s.origin+centres[i]/s.scale
            distance = round(tree.query(centres[i])[0], 1) if tree else ''
            findings.append([round(score[i], 4), s.city, *meta, round(lon,7), round(lat,7),
                             *values[i].round(2), round(run[block].sum(), 1), source[i], distance,
                             *values[block].max(axis=0).round(2)])
    batch = []
    n = 0
    for entry in ways(s, bridges, near):
        batch.append(entry)
        n += len(entry[-1])
        if n>=65536:
            process(batch)
            batch, n = [], 0
    if batch:
        process(batch)
    labels = ['km','partial_or_dem_km','flagged_km','flagged_spline_km',
              'flagged_terrain_km','grade_km','cross_km','change_km']
    summary = {key: dict(zip(labels, (counts/1000).round(3).tolist())) for key, counts in totals.items()}
    return summary, findings


def report(dest, results):
    with (dest/'flags.csv').open(encoding='utf-8') as f:
        rows = list(csv.DictReader(f))
    lines = [
        '# Swiss road profiles',
        '',
        'The audit screens the CPU contact surface beneath mapped public streets. '
        'It samples the road spline and DEM1 fallback at intervals up to 5 m, '
        'excluding tagged bridges, nonzero layers, intervals overlapping RDS1 decks '
        'and the outer 60 m of each pack. Water and airport overrides are outside the screen. '
        'The source is cached OpenStreetMap geometry. Each source way is sampled separately, '
        'so a change exactly between ways can be missed.',
        '',
        'Review intervals exceed 15% absolute grade, 10% crossfall over 3 m or an '
        '8 percentage point change in grade between adjacent intervals. Columns overlap. '
        'A flag is a location to inspect in the simulator, especially for short ways, '
        'mountain switchbacks and intersections. Extreme values can reflect unsupported '
        'local pavement following cliffs. They are not measured real-world slopes.',
        '',
        '## Distance screened in kilometres',
        '',
        'Main includes motorways through tertiary roads, their links and unclassified roads. '
        'Local covers residential, living streets and eligible service roads.',
        '',
        '| Pack | Group | Screened | Any flag | Grade | Crossfall | Abrupt change |',
        '|---|---|---:|---:|---:|---:|---:|'
    ]
    fields = ['km','flagged_km','grade_km','cross_km','change_km']
    for group in ('main','local'):
        total = np.zeros(len(fields))
        for pack, groups in results.items():
            if group in groups:
                values = [groups[group][k] for k in fields]
                total += values
                lines.append(f'| {pack} | {group} | '+ ' | '.join(f'{v:.3f}' for v in values)+' |')
        lines.append(f'| **Total** | **{group}** | '+' | '.join(f'**{v:.3f}**' for v in total)+' |')

    def sites(heading, candidates, limit):
        lines.extend(['', '## '+heading, '',
                      '| Pack | Street | Latitude | Longitude | Grade % | Crossfall % | Change pp | Surface | Deck end m |',
                      '|---|---|---:|---:|---:|---:|---:|---|---:|'])
        seen = set()
        for row in candidates:
            key = row['pack'],row['name']
            if not row['name'] or key in seen:
                continue
            seen.add(key)
            fields = ['pack','name','lat','lon','run_max_grade_pct','run_max_cross_pct',
                      'run_max_change_pp','profile','nearest_deck_end_m']
            lines.append('| '+' | '.join(row[k].replace('|',r'\|') or '—' for k in fields)+' |')
            if len(seen)>=limit:
                break
    near = [r for r in rows if float(r['nearest_deck_end_m'] or 'inf')<=75
            and float(r['run_max_grade_pct'])>LIMITS[0]]
    lines.extend(['', f'{len(near)} flagged runs exceed 15% grade and have their highest '
                  'priority point within 75 m of a reported deck end. This is straight-line '
                  'distance and does not establish a connection to that bridge.',
                  '', 'Each table ranks one run per named road and pack by the highest '
                  'ratio to any review threshold. Coordinates are WGS84 at the highest '
                  'ratio. The three maxima can occur at different points within that run. '
                  'Spline means complete road controls at both centreline endpoints, '
                  'terrain means no controls, and mixed indicates partial support. '
                  'The complete flags.csv includes unnamed streets and OSM endpoint IDs.'])
    sites('Steep runs near deck ends', near, 12)
    sites('Main road review', (r for r in rows if r['group']=='main'), 10)
    sites('Highest priority local road per pack',
          [next((r for r in rows if r['pack']==pack and r['group']=='local' and r['name']),
                {'pack':pack,'name':''}) for pack in results], len(results))
    (dest/'report.md').write_text('\n'.join(lines)+'\n', encoding='utf8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path('data'))
    parser.add_argument('--dem', type=Path, default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--reports', type=Path, default=CACHE, help='Bridge span reports directory')
    parser.add_argument('--dest', type=Path, default=Path('build/swiss-road-audit'))
    parser.add_argument('--only', choices=[Path(row[-1]).name for row in layouts()])
    parser.add_argument('--near', type=float, nargs=3, metavar=('LON','LAT','HALF_WIDTH_M'))
    args = parser.parse_args()
    if args.near and (args.near[2]<=0 or not np.isfinite(args.near).all()):
        parser.error('Invalid replay area')
    with TAGS.open(encoding='utf8') as f:
        bridges = {tuple(sorted((a,b))) for a,b,_,_ in map(json.loads,f)}
    results, rows = {}, []
    for layout in layouts():
        if args.only and Path(layout[-1]).name != args.only:
            continue
        s = Survey(layout, args.root, args.dem)
        spans = json.loads((args.reports/(s.city+'-spans.json')).read_text())
        ends = [p[:2] for _,_,path in spans for p in (path[0],path[-1])]
        summary, flags = audit(s, bridges, args.near, cKDTree(ends) if ends else None,
                               decks(args.root/layout[-1]/'roadside.bin'))
        results[s.city] = summary
        rows.extend(flags)
        print(s.city, len(flags), 'flagged runs', summary, flush=True)
    if not any(results.values()):
        parser.error('No road samples in selected area')
    args.dest.mkdir(exist_ok=True, parents=True)
    (args.dest/'summary.json').write_text(json.dumps(results, indent=2)+'\n')
    with (args.dest/'flags.csv').open('w', newline='', encoding='utf-8') as f:
        out = csv.writer(f)
        out.writerow(['limit_ratio','pack','name','class','node_a','node_b','group','lon','lat',
                      *METRICS,'run_m','profile','nearest_deck_end_m',
                      *('run_max_'+key for key in METRICS)])
        out.writerows(sorted(rows, key=lambda row: -row[0]))
    report(args.dest, results)


if __name__=='__main__':
    main()
