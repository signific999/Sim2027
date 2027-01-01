"""Screen Alpine road profiles for the Swiss local road cook.

The policy uses mapped geometry and DEM1 relief, independent of the currently
installed spline. Elevation is metres EGM2008. Horizontal distances are metres
in the same local WGS84 tangent approximation as the road atlas.
"""
import argparse
import csv
import json
from pathlib import Path

import numpy as np
from swiss_road_audit import LIMITS, TAGS, Survey, decks, layouts, measure, ways, map_coordinates, profile


def hairpin_mask(xy,run):
    """Hold the apex and 30 m of each leg without locking a multi-km way.

    Compare entering and exiting chords up to 25 m on either side. A reversal
    of at least 110 degrees can put two very different elevations within one
    shoulder. Retain both instead of flattening one leg into the other.
    """
    if len(xy) < 2 or not np.isfinite(xy).all() or not np.isfinite(run) or run <= 0:
        raise ValueError('Invalid mountain road samples')
    hold = np.zeros(len(xy)+1,dtype=int)
    reach = min(round(25/run), (len(xy)-1)//2)
    if reach >= 2:
        chords = xy[reach:]-xy[:-reach]
        a,b = chords[:-reach], chords[reach:]
        length = np.linalg.norm(chords,axis=1)
        scale = length[:-reach]*length[reach:]
        at = reach+np.flatnonzero(np.sum(a*b,axis=1) < np.cos(np.deg2rad(110))*scale)
        width = int(np.ceil(30/run))
        np.add.at(hold,np.maximum(0,at-width),1)
        np.add.at(hold,np.minimum(len(xy),at+width+1),-1)
    return hold.cumsum()[:-1]>0


def category(xy,z,run):
    """Return a conservative review decision for a uniformly spaced way."""
    if len(z)!=len(xy) or not np.isfinite(z).all():
        raise ValueError('Invalid mountain road samples')
    if hairpin_mask(xy,run).any():
        return 'hairpin'
    # A steady ascent over more than a DEM cell can be genuine. A short
    # spike or an abrupt change instead warrants a local surface fit.
    if (len(xy)-1)*run >= 40:
        slope = np.diff(z)/run
        if (abs(slope.mean()) >= .12 and np.max(abs(slope)) <= .22 and
                np.max(abs(np.diff(slope)),initial=0) <= .08 and
                np.min(slope*np.sign(slope.mean())) >= -.01):
            return 'steady climb'
    return 'review'


def mountain_batch(survey, batch):
    """High passes or foothills with at least 45 m relief across 100 m."""
    points = np.vstack([p for _,_,p in batch])
    grid = (points/survey.scale+survey.origin-survey.corner)*survey.spacing
    z = map_coordinates(survey.grid,grid[:,::-1].T,order=1,output=float)/6
    lo,hi = z.copy(),z.copy()
    for axis in (0,1):
        for sign in (-1,1):
            sample = grid.copy()
            sample[:,axis] += sign*50*survey.spacing[axis]/survey.scale[axis]
            h = map_coordinates(survey.grid,sample[:,::-1].T,order=1,output=float)/6
            lo,hi = np.minimum(lo,h),np.maximum(hi,h)
    mountain = (z>=1200) | (hi-lo>=45)
    ends = np.cumsum([len(p) for _,_,p in batch])
    for i in np.flatnonzero(np.logical_or.reduceat(mountain, np.r_[0,ends[:-1]])):
        row = batch[i]
        _, length, xy = row
        part = slice(ends[i]-len(xy),ends[i])
        yield row, category(xy,z[part],length/(len(xy)-1))


def mountain_ways(survey):
    with TAGS.open(encoding='utf-8') as f:
        spans = {tuple(sorted((a,b))) for a,b,_,_ in map(json.loads,f)}
    batch = []
    count = 0
    for entry in ways(survey,spans,None):
        batch.append(entry)
        count += len(entry[-1])
        if count >= 65536:
            yield from mountain_batch(survey,batch)
            batch,count = [],0
    if batch:
        yield from mountain_batch(survey,batch)


def protected(survey):
    """Separate whole-way locks from local turn locks by OSM endpoint IDs."""
    climbs,turns = set(),set()
    for (meta,_,_),kind in mountain_ways(survey):
        if meta[-1]!='local':
            continue
        if kind=='steady climb':
            climbs.add(meta[2:4])
        if kind=='hairpin':
            turns.add(meta[2:4])
    return climbs,turns


def compare(before, after, deck_index):
    """Use the original screening stations and deck footprint for both passes."""
    selected = list(mountain_ways(before))
    if not selected:
        return
    batch = [row for row,_ in selected]
    ids, _, run, old, _, valid = measure(before,batch,deck_index)
    _, centres, _, new, _, _ = measure(after,batch,deck_index)
    points = np.vstack([p for _,_,p in batch])
    diff = np.abs(profile(after,points)[0]-profile(before,points)[0])
    indices = np.arange(len(ids))+ids
    movement = np.maximum(diff[indices],diff[indices+1])
    flags = np.stack([np.any(v>LIMITS,axis=1) for v in (old,new)])
    stop = 0
    for (meta,_,p),kind in selected:
        start = stop
        stop = start+len(p)-1
        j = start + np.flatnonzero(valid[start:stop])
        if not len(j):
            continue
        name,road,a,b,group = meta
        if kind=='hairpin':
            apex = hairpin_mask(p,run[j[0]])
            locked = j[(apex[1:]|apex[:-1])[j-start]]
        elif kind=='steady climb':
            locked = j
        else:
            locked = j[:0]
        k = j[np.argmax((new[j]/LIMITS).max(axis=1))]
        lon,lat = before.origin+centres[k]/before.scale
        result = dict(pack=before.city,name=name,road_class=road,node_a=a,node_b=b,
                      group=group,category=kind,lon=round(lon,7),lat=round(lat,7),
                      metres=run[j].sum(),max_height_change_m=movement[j].max(),
                      protected_m=run[locked].sum(),lock_drift_m=movement[locked].max(initial=0))
        for state, values, bad in zip(('before','after'),(old,new),flags):
            result[state+'_flagged_m'] = run[j[bad[j]]].sum()
            for label, score in zip(('grade_pct','cross_pct','change_pp'),values[j].max(axis=0)):
                result[state+'_'+label] = score
        result['new_flags_m'] = run[j[~flags[0,j]&flags[1,j]]].sum()
        yield result


def report(rows, dest):
    dest.mkdir(parents=True,exist_ok=True)
    with (dest/'mountain.csv').open('w',encoding='utf-8',newline='') as f:
        writer = csv.DictWriter(f,fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    lines = [
        '# Swiss mountain road review', '',
        'The screen includes whole mapped surface ways reaching 1,200 m EGM2008 '
        'or 45 m of local relief across a 100 m DEM1 neighbourhood. A mapped turn '
        'of at least 110° between chords up to 25 m each marks a possible hairpin. '
        'On those local ways, the turn and 30 m of each leg are held. The rest '
        'remains eligible for grading. All main roads are retained by the cook. '
        'A steady climb has at least 40 m of sustained slope averaging 12% or more, '
        'peaking at 22% or less, without a sharp grade break. These are conservative '
        'reasons to preserve a profile until reviewed. Switchbacks split over '
        'separate OSM ways can be missed. DEM estimates cannot establish real grades.',
        '',
        'Review candidates include both smooth ways and anomalies. A station is '
        'flagged above 15% grade, 10% crossfall or an 8 percentage point change '
        'over successive intervals up to 5 m. Both passes use identical stations '
        'and exclude the same original deck footprints. The CSV coordinates mark '
        'the largest remaining threshold ratio on each way. Peak values can occur '
        'at different stations. Height drift compares sampled centreline contact.',
        '',
        '| Roads | Terrain profile | Pieces | Screened km | Flagged km before | Flagged km after | Newly flagged km | Peak height change m | Turn or climb km | Peak drift there m |',
        '|---|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for group in ('main','local'):
        for kind in ('hairpin','steady climb','review'):
            sub = [r for r in rows if r['category']==kind and r['group']==group]
            if not sub:
                continue
            totals = [sum(r[n] for r in sub)/1000 for n in
                      ('metres','before_flagged_m','after_flagged_m','new_flags_m')]
            drift = max(r['max_height_change_m'] for r in sub)
            locks = sum(r['protected_m'] for r in sub)/1000
            delta = max(r['lock_drift_m'] for r in sub)
            lines.append(f'| {group} | {kind} | {len(sub)} | '+
                         ' | '.join(f'{x:.3f}' for x in [*totals,drift,locks,delta])+' |')
    print('\n'.join(lines[-6:]))
    for title,field in (('Remaining flagged distance','after_flagged_m'),
                        ('Newly flagged intervals','new_flags_m')):
        lines.extend(['', f'## {title}', '',
            'Longest affected local pieces ordered by metres. A new flag may '
            'occur on a way whose overall peak grade has improved.', '',
            '| Pack | Street or OSM endpoints | Latitude | Longitude | Flagged m before | Flagged m after | New flags m | Peak grade % before | Peak grade % after |',
            '|---|---|---:|---:|---:|---:|---:|---:|---:|'])
        candidates = [r for r in rows if r['group']=='local' and r[field]>0]
        for row in sorted(candidates,key=lambda r:-r[field])[:10]:
            name = row['name'].replace('|','&#124;') or f"{row['node_a']}–{row['node_b']}"
            values = [row[k] for k in ('before_flagged_m','after_flagged_m','new_flags_m',
                                       'before_grade_pct','after_grade_pct')]
            lines.append(f"| {row['pack']} | {name} | {row['lat']} | {row['lon']} | "+
                         ' | '.join(f'{v:.1f}' for v in values)+' |')
    (dest/'mountain.md').write_text('\n'.join(lines)+'\n',encoding='utf-8')


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',type=Path,required=True)
    parser.add_argument('--after',type=Path,default=Path('data'))
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--dest',type=Path,default=Path('build/network-grade'))
    parser.add_argument('--only',choices=[Path(row[-1]).name for row in layouts()])
    args = parser.parse_args()
    rows = []
    for layout in layouts():
        if args.only and args.only!=Path(layout[-1]).name:
            continue
        rows.extend(compare(Survey(layout,args.before,args.dem),Survey(layout,args.after,args.dem),
                            decks(args.before/layout[-1]/'roadside.bin')))
    if not rows:
        parser.error('No mountain stations in selected area')
    report(rows,args.dest)
