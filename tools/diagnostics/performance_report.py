"""Summarize a Sim2027 --profile-bench or SIM2027_PROFILE=1 capture."""
from pathlib import Path
import argparse, csv, math, statistics
from collections import defaultdict

def quantile(values, q):
    return sorted(values)[math.ceil(q*len(values))-1]

def report(folder):
    def rows(filename):
        with (folder/filename).open(newline='',encoding='utf-8-sig') as f:
            yield from csv.DictReader(f)
    frames={int(r['frame']):r for r in rows('frames.csv') if r['measured']=='1' and int(r['views'])}
    if not frames:
        raise ValueError('No completed measured frames')
    counts=defaultdict(int)
    phases=defaultdict(lambda:defaultdict(float))
    for r in rows('passes.csv'):
        i=int(r['frame'])
        if i not in frames: continue
        counts[i]+=1
        times={k:float(v) for k,v in r.items() if k.endswith('_ms') and k!='gpu_ms'}
        if any(not math.isfinite(v) or v<0 for v in times.values()) or abs(sum(times.values())-float(r['gpu_ms']))>.001:
            raise ValueError(f'GPU pass mismatch at frame {i}')
        for k,v in times.items():phases[i][k]+=v
    groups=defaultdict(list)
    for i,r in frames.items():
        if counts[i]!=int(r['views']) or abs(sum(phases[i].values())-float(r['gpu_ms']))>.002:
            raise ValueError(f'GPU total mismatch at frame {i}')
        groups[r['case']].append({**{k:float(v) for k,v in r.items() if k.endswith('_ms')},**phases[i]})
    print(folder)
    print('case             frames  wall p50  wall p95  GPU p50  GPU p99  largest median GPU phase (ms)')
    with (folder/'summary.csv').open('w',newline='') as f:
        writer=csv.writer(f)
        writer.writerow(['case','frames','metric','median_ms','p95_ms','p99_ms','max_ms'])
        for name,items in groups.items():
            stats={}
            for key in items[0]:
                values=[r[key] for r in items]
                stats[key]=statistics.median(values),quantile(values,.95),quantile(values,.99),max(values)
                writer.writerow([name,len(values),key,*[round(x,5) for x in stats[key]]])
            top=max(next(iter(phases.values())),key=lambda k: stats[k][0])
            print(f"{name:16} {len(items):6} {stats['wall_ms'][0]:9.2f} {stats['wall_ms'][1]:9.2f} "
                  f"{stats['gpu_ms'][0]:8.2f} {stats['gpu_ms'][2]:8.2f}  {top[:-3]} {stats[top][0]:.2f}")
    memory=list(rows('memory.csv'))
    # Cumulative CPU counters include all threads or just the main thread.
    # Report equivalent busy cores over the render interval, excluding loading.
    regular=[r for r in memory if int(r['frame'])>0]
    if len(regular)>1:
        a,b=regular[0],regular[-1]
        elapsed=float(b['elapsed_ms'])-float(a['elapsed_ms'])
        for key in ('process_cpu_ms','main_thread_cpu_ms'):
            if elapsed>0 and a.get(key) and b.get(key):
                print(f"{key} / wall_ms: {(float(b[key])-float(a[key]))/elapsed:.3f} busy cores")
    for key in ('peak_working_mib','private_mib','local_mib','nonlocal_mib'):
        samples=[float(r[key]) for r in memory if r[key]]
        if samples: print(f'Max {key}: {max(samples):.1f}')
    uploads=sorted(rows('uploads.csv'),key=lambda r:float(r['allocation_mib']),reverse=True)
    print('Largest texture uploads (slot, MiB):',[(r['slot'],round(float(r['allocation_mib']),1)) for r in uploads[:8]])

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',nargs='?',type=Path)
    args=cli.parse_args()
    folder=args.folder or max((p.parent for p in Path('build/profiles').glob('*/frames.csv')),
                              key=lambda p:(p/'frames.csv').stat().st_mtime,default=None)
    if not folder:cli.error('No profiles found. Specify a capture folder.')
    report(folder)
