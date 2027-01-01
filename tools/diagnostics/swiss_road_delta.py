"""Compare identical Swiss road intervals, including newly introduced flags.

Use the original baseline, with the same OSM extraction and DEM1. Keep the
original deck exclusions fixed even if a new quay covers some terrain.
Distances are measured along the mapped ways. Reported slopes do not include
water or airport overrides. Main road movement includes layered roads but
excludes the raised deck geometry itself. Run swiss_grades.py separately for
the absolute triangle and spline grade checks.
"""
import argparse
import csv
import json
from pathlib import Path
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'scenery'))
from swiss_road_audit import TAGS, LIMITS, Survey, decks, layouts, measure, ways
from swiss_grades import heights, segments


def main_movement(layout, old, new):
    a,d,length,_,_ = segments(old.city, old.origin, old.scale, np.array(layout[:2]), False)
    steps = np.ceil(length/3).astype(int)
    k = np.repeat(np.arange(len(steps)),steps+1)
    t = (np.arange(len(k))-(np.cumsum(steps+1)-steps-1)[k])/steps[k]
    q = a[k]+d[k]*t[:,None]
    _,before,_ = heights(q, old.scale, old.pages, old.data)
    _,after,rendered = heights(q, new.scale, new.pages, new.data)
    if not np.isfinite([before,after,rendered]).all():
        raise ValueError('Incomplete main road support')
    motion = np.abs(after-before)
    return (motion.max(), *list(old.origin+q[motion.argmax()]/old.scale),
            np.max(abs(after-rendered)))


def compare(old,new,deck,batch,out):
    ids,centres,run,prior,_,valid = measure(old,batch,deck)
    current = measure(new,batch,deck)[3]
    was = (prior>LIMITS).any(axis=1)
    now = (current>LIMITS).any(axis=1)
    added = valid & ~was & now
    cleared = valid & was & ~now
    risk = (current/LIMITS).max(axis=1)
    for i in np.flatnonzero(added):
        name,kind,a,b,_ = batch[ids[i]][0]
        ll = old.origin+centres[i]/old.scale
        out.writerow([old.city,name,kind,a,b,*ll.round(7),round(run[i],2),
                      *prior[i].round(2),*current[i].round(2)])
    return np.array([run[cleared].sum(),run[added].sum(),run[added & (risk>1.7)].sum()])/1000


def check(args):
    with TAGS.open(encoding='utf8') as f:
        tags={tuple(sorted((a,b))) for a,b,_,_ in map(json.loads,f)}
    args.dest.mkdir(parents=True,exist_ok=True)
    with (args.dest/'new-flags.csv').open('w',encoding='utf8',newline='') as f:
        out=csv.writer(f)
        out.writerow(['pack','street','class','node_a','node_b','lon','lat','m',
                      'old_grade','old_cross','old_change','grade','cross','change'])
        summary={}
        for layout in layouts():
            old,new=(Survey(layout,root,args.dem) for root in (args.before,args.after))
            base=(args.before/layout[-1]/'roadside.bin').read_bytes()
            current=(args.after/layout[-1]/'roadside.bin').read_bytes()
            if current[:12]!=base[:12] or not current[16:].startswith(base[16:]):
                raise ValueError('Expected original roadside tiles before any additions')
            deck=decks(args.before/layout[-1]/'roadside.bin')
            totals=np.zeros(3)
            batch=[]
            count=0
            for row in ways(old,tags,None):
                if row[0][-1]!='local':
                    continue
                batch.append(row)
                count+=len(row[-1])
                if count>=65536:
                    totals+=compare(old,new,deck,batch,out)
                    batch.clear()
                    count=0
            if batch:
                totals+=compare(old,new,deck,batch,out)
            motion,x,y,gap=main_movement(layout,old,new)
            summary[old.city]=dict(zip(('cleared_km','new_km','new_over_1_7x_km'),totals.round(4).tolist()),
                max_main_change_m=round(float(motion),4),lon=round(float(x),7),lat=round(float(y),7),
                main_gap_m=round(float(gap),4))
            print(old.city,summary[old.city],flush=True)
    (args.dest/'changes.json').write_text(json.dumps(summary,indent=2)+'\n')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before',type=Path,required=True)
    parser.add_argument('--after',type=Path,default=Path('data'))
    parser.add_argument('--dem',type=Path,default=Path('data/surveys/switzerland.dem'))
    parser.add_argument('--dest',type=Path,default=Path('build/network-grade'))
    check(parser.parse_args())
