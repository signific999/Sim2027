# Views used to compare resident memory, post-arrival GPU time and transitions.
from pathlib import Path
import math
views = [
    ('final16',8.5197,47.4992,593,155,-5,11),
    ('runways',8.5718,47.4316,1090,329,-22,14),
    ('apron',8.542,47.440,755,31,-19,11),
    ('approach',8.523,47.4944,550,155,-5,22),
    ('city',8.545,47.359,695,352,-14,10),
    ('shore',8.5465,47.35055,924,354,-18,14),
    ('night',8.545,47.359,695,352,-14,21),
    ('lucerne',8.331,47.052,1194,215,-12,13),
    ('valley',7.911,46.6105,1666,185,-9,11),
    ('eiger',7.981,46.615,2970,156,-2,15),
    ('glacier',8.037,46.501,3747,137,-19,11),
    ('horn',7.718,45.996,3430,244,0,9),
    ('horn2',7.704,45.999,3710,235,-4,14),
    ('pass',8.36,46.561,2393,301,-17,11),
    ('gotthard',8.581,46.532,2232,326,-22,11),
    ('return',8.5718,47.4316,1090,329,-22,18),
    ('frontier',7.649,45.978,5600,195,-55,11),
    ('frontierWest',7.586,45.957,5000,85,-43,11),
    ('frontierSouth',7.665,45.965,4930,178,-65,10),
    ('frontierEast',7.690,45.940,4700,90,-60,10),
]
with Path('build/swiss-tour.txt').open('w') as out:
    for name,x,y,z,heading,pitch,hour in views:
        for frame in range(-3,27):
            phase='arrival' if frame==-3 else 'warm' if frame<0 else 'fly'
            t=max(0,frame)/60
            u=x+60*t*math.sin(math.radians(heading))/(111320*math.cos(math.radians(y)))
            v=y+60*t*math.cos(math.radians(heading))/111160
            print(phase+'_'+name,u,v,z,heading,pitch,hour,1,t,2 if frame==-3 else 0,file=out)
import csv
import json
import sys

if '--report' in sys.argv:
    for tier in ('balanced','ultra'):
        root=Path('build-earth/swiss')/tier/'shared'
        with (root/'frames.csv').open(newline='') as stream:
            rows=list(csv.DictReader(stream))
        arrivals=[r for r in rows if r['capture']=='2']
        flying=[r for r in rows if r['case'].startswith('fly_')]
        if len(rows)!=30*len(views) or [r['case'] for r in arrivals]!=['arrival_'+v[0] for v in views]:
            raise ValueError('Incomplete Swiss replay')
        if any(not int(r['windows']) or int(r['regional_job']) or int(r['dem_job']) for r in arrivals):
            raise ValueError('Missing imagery or unsettled regional worker')
        def percentile(records,key):
            return sorted(float(r[key]) for r in records)[math.ceil(.95*len(records))-1]
        summary={key:max(float(r[key]) for r in rows) for key in ('local_mib','private_mib','pressure')}
        summary.update(gpu_p95_ms=percentile(flying,'gpu_ms'),frame_p95_ms=percentile(flying,'frame_ms'),
                       arrival_p95_ms=percentile(arrivals,'settle_ms'),frames=len(rows))
        (root/'swiss-summary.json').write_text(json.dumps(summary,indent=2)+'\n')
        print(tier,summary)
