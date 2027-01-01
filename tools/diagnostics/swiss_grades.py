"""Audit Swiss road atlas grades independently of the offline smoothing pass.

Run from repository root, e.g. python tools/diagnostics/swiss_grades.py --root data
or use --root build/swiss-refined for a staged cook. Pass --original on both
to compare just those ways entirely inside the 60 m inset. The default
includes clipped portions of crossing ways. This samples the underlying
graded atlas, excluding changes from airport grading, wet masks and elevated
bridge overlays. It does not certify routed travel between disconnected ways.
"""
import argparse
import gzip
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scenery'))
from swiss_cities import layouts

CLASSES = {'motorway', 'trunk', 'primary', 'secondary', 'tertiary', 'unclassified'}
ROADS = {'Furkastrasse', 'Tremola', 'Tremolastrasse', 'Gotthardstrasse',
         'Grimselstrasse', 'Nuova strada del Passo del San Gottardo', 'Seestrasse'}


def segments(city, origin, scale, shape, original):
    """Use public OSM ways rather than deriving the test path from rendered pages."""
    start, end, names, clipped = [], [], [], []
    upper = shape * scale / 4096 - 60
    with gzip.open(Path('build/swiss-cities') / (city + '.gz'), 'rt') as src:
        for line in src:
            record = json.loads(line)
            if record[0] != 'street':
                continue
            _, kind, _, name, _, _, _, layer, nodes, _ = record
            if kind.removesuffix('_link') not in CLASSES or layer.startswith('-'):
                continue
            pts = (np.asarray(nodes)[:, 1:] - origin) * scale
            crossing = (pts < 60).any() or (pts > upper).any()
            if original and crossing:
                continue
            start.extend(pts[:-1])
            end.extend(pts[1:])
            names.extend([name] * (len(pts) - 1))
            clipped.extend([crossing] * (len(pts) - 1))
    a = np.array(start)
    delta = np.array(end) - a
    # Intersect each directed line segment with both slabs independently.
    # Disjoint interior sections are never joined across the exterior.
    lo, hi = np.zeros(len(a)), np.ones(len(a))
    for axis in (0, 1):
        p, d = a[:, axis], delta[:, axis]
        parallel = d == 0
        hi[parallel & ((p < 60) | (p > upper[axis]))] = -1
        div = np.where(parallel, 1, d)
        t0, t1 = (60-p)/div, (upper[axis]-p)/div
        lo = np.maximum(lo, np.where(parallel, 0, np.minimum(t0, t1)))
        hi = np.minimum(hi, np.where(parallel, 1, np.maximum(t0, t1)))
    a += delta * lo[:, None]
    delta *= np.maximum(0, hi-lo)[:, None]
    distance = np.linalg.norm(delta, axis=1)
    keep = distance >= .1
    return a[keep], delta[keep], distance[keep], np.asarray(names, dtype=object)[keep], np.asarray(clipped)[keep]


def basis(t):
    return ((1-t)**3/6, 2/3-t*t+.5*t**3, 2/3-(1-t)**2+.5*(1-t)**3, t**3/6)


def heights(points, scale, pages, data):
    """Cubic B-spline and near-field triangle, in metres, matching roads.h."""
    grid = points * (16384 / scale)
    x, y = np.floor(grid).astype(np.int32).T
    u, v = (grid - np.floor(grid)).T
    keys = pages[y//4, x//4]
    paved = np.zeros(len(points), bool)
    # A valid directory alone is insufficient. Test finite segment coverage.
    count = np.where(keys != 0, data[keys*4], 0)
    for i in range(int(count.max())):
        q = np.flatnonzero((count > i) & ~paved)
        if not len(q):
            break
        addr = keys[q]*4 + 20 + i*8
        dx, dy = data[addr+2], data[addr+3]
        a, b = points[q, 0] - data[addr], points[q, 1] - data[addr+1]
        t = np.clip((dx*a + dy*b)/(dx*dx + dy*dy), 0, 1)
        paved[q] = ((a-t*dx)**2 + (b-t*dy)**2 <= data[addr+4]**2) & (data[addr+7] != 2)

    def vertex(x, y):
        offset = pages[y//4, x//4]
        z = data[4*offset + 4 + 4*(y%4) + x%4]
        return np.where((offset != 0) & (z != 0), z, np.nan)

    z = np.zeros(len(x))
    for j, wy in enumerate(basis(v), -1):
        for i, wx in enumerate(basis(u), -1):
            z += wx*wy*vertex(x+i, y+j)
    upper = u+v > 1
    a, b, c = vertex(x+1, y), vertex(x, y+1), vertex(x+upper, y+upper)
    triangle = c + (a-c)*np.where(upper, 1-v, u) + (b-c)*np.where(upper, 1-u, v)
    return paved, z, triangle


def audit(layout, root, original=False):
    nx, ny, west, south, ex, sy, folder = layout
    city = Path(folder).name
    origin = np.array([west, south])
    scale = np.array([ex, sy])
    raw = np.memmap(root / folder / 'roads.bin', mode='r', dtype='<f4')
    pages = raw[:nx*ny].view('<u4').reshape(ny, nx)
    data = raw[nx*ny:]
    start, delta, length, names, clipped = segments(city, origin, scale, np.array([nx, ny]), original)
    # Split each original chord separately, including every turn and both ends.
    intervals = np.ceil(length / 3).astype(int)
    ids = np.repeat(np.arange(len(start)), intervals + 1)
    local = np.arange(len(ids)) - (np.cumsum(intervals + 1) - intervals - 1)[ids]
    points = start[ids] + delta[ids] * (local/intervals[ids])[:, None]
    paved, z, tri = heights(points, scale, pages, data)
    idx = np.flatnonzero(local)
    by_segment = ids[idx]
    run = (length / intervals)[by_segment]
    spline = np.abs(z[idx] - z[idx-1]) / run * 100
    visual = np.abs(tri[idx] - tri[idx-1]) / run * 100
    gap = np.maximum(np.abs(z[idx] - tri[idx]), np.abs(z[idx-1] - tri[idx-1]))
    miss = ~(paved[idx] & paved[idx-1])
    incomplete = ~(np.isfinite(spline) & np.isfinite(visual))
    tags = names[by_segment]
    km = run / 1000

    def summarize(mask):
        valid = mask & ~incomplete
        if not valid.any():
            raise ValueError(f'{city} has no complete grade samples')
        worst = np.flatnonzero(valid)[spline[valid].argmax()]
        pos = origin + points[idx[worst]] / scale
        return dict(km=round(km[mask].sum(), 3), intervals=int(mask.sum()),
                    missing=int(miss[mask].sum()), incomplete=int(incomplete[mask].sum()),
                    spline_p99=round(np.percentile(spline[valid], 99), 3),
                    spline_max=round(spline[worst], 3),
                    triangle_p99=round(np.percentile(visual[valid], 99), 3),
                    triangle_max=round(visual[valid].max(), 3),
                    gap_max_m=round(gap[valid].max(), 4),
                    spline_above_15_km=round(km[valid & (spline > 15)].sum(), 3),
                    triangle_above_15_km=round(km[valid & (visual > 15)].sum(), 3),
                    worst=[tags[worst], *pos.round(7).tolist()])

    summary = {'all': summarize(np.ones(len(idx), bool))}
    if clipped.any():
        summary['original'] = summarize(~clipped[by_segment])
        summary['added'] = summarize(clipped[by_segment])
    for name in sorted(ROADS.intersection(tags)):
        summary[name] = summarize(tags == name)
    return city, summary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path('data'))
    parser.add_argument('--only')
    parser.add_argument('--original', action='store_true', help='Exclude crossing ways for pre-refinement comparison')
    parser.add_argument('--json', type=Path)
    parser.add_argument('--max-grade', type=float, help='Fail if either sampled grade exceeds this percent')
    args = parser.parse_args()
    result = {}
    for layout in layouts():
        if args.only and Path(layout[-1]).name != args.only:
            continue
        city, summary = audit(layout, args.root, args.original)
        result[city] = summary
        for road, row in summary.items():
            print(city, road, json.dumps(row), flush=True)
    if not result:
        parser.error('No matching Swiss layout')
    if args.json:
        args.json.write_text(json.dumps(result, indent=2) + '\n')
    if any(r['all']['missing'] or r['all']['incomplete'] for r in result.values()):
        raise SystemExit('Missing centreline coverage or invalid grade controls')
    if args.max_grade is not None and any(max(r['all']['spline_max'], r['all']['triangle_max']) >
                                          args.max_grade for r in result.values()):
        raise SystemExit('Road atlas grade limit exceeded')
