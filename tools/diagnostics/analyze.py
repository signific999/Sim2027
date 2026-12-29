"""Summarize completed desktop traces with the first five seconds reported separately."""
import csv, sys
from statistics import median
from math import ceil

for trace in sys.argv[1:] or ['build/route.csv']:
    with open(trace) as f:
        data = list(csv.DictReader(f))
    print(trace, data[-1]['seconds'], 's', data[-1]['width'], 'x', data[-1]['height'])
    for label, segment in [('all',data[1:]), ('first 5 s',data[1:]), ('after 5 s',data[1:])]:
        if label!='all':
            segment=[r for r in segment if (float(r['seconds'])<5)==(label=='first 5 s')]
        if not segment: continue
        print(label, len(segment),'frames')
        for field in ['frame_ms','gpu_ms']:
            times=sorted(float(r[field]) for r in segment)
            print(field,'median, p95, p99, max', median(times),
                times[ceil(.95*len(times))-1],times[ceil(.99*len(times))-1],times[-1],
                'over 8.333 ms:',sum(t>1000/120 for t in times))
