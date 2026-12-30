"""Run from the repository root after building FlightLab Release."""
from pathlib import Path
import csv,subprocess
import argparse

parser = argparse.ArgumentParser(description="Run fighter ground-handling regression cases")
parser.add_argument("vehicles", nargs="*", default=["F16"])
parser.add_argument("--label", default="final")
options = parser.parse_args()
cases={'center':'--input 0','early':'--hold 3','mid':'--hold 4','fast':'','opposite':'--input -.1','large':'--input .5','reject':'--brake-at 6 --left-toe .7 --right-toe .66 --duration 28','landing':'--speed 140 --throttle 0 --hold .5 --brake-at 1 --left-toe .6 --right-toe .56 --duration 22','taxi':'--speed 6 --throttle 0 --input 0 --hold 1 --left-toe .6 --duration 3','turn':'--speed 5 --throttle 0 --input 1 --hold .2 --duration 3'}
for s in [80,110,140]:
 for l,r in [(1,1),(.8,.8),(.6,.56),(.5,.5)]:
  cases[f'roll{s}-{l}']=f'--speed {s} --throttle 0 --hold .5 --brake-at 1 --left-toe {l} --right-toe {r} --duration 24'
cases['right']='--speed 6 --throttle 0 --input 0 --hold 1 --right-toe .6 --duration 3'

failures = []
for vehicle in options.vehicles:
    out = Path('build/gear-roll') / (options.label if vehicle=='F16' else vehicle+'-'+options.label)
    out.mkdir(parents=True, exist_ok=True)
    print(vehicle)
    for name,args in cases.items():
        f = out / (name+'.csv')
        subprocess.run(['build/Release/FlightLab.exe','--vehicle',vehicle,'--test','gear-roll',
                        '--unit','kt','--trace','--output',str(f),*args.split()], capture_output=True, check=True)
        with f.open() as trace:
            a = [{k:float(v) for k,v in r.items()} for r in csv.DictReader(trace)]
        t = next((r['Time_s'] for r in a if r['Pedal']),0)
        def at(dt):
            return a[min(len(a)-1,round((t+dt)*20))]
        peak = max(abs(r['Offset_m']) for r in a)
        end = a[-1]
        release, later = at(.5)['Yaw_dps'], at(2)['Yaw_dps']
        passed = not end['Strike']
        if name.startswith('roll') or name in ('landing','reject'):
            passed &= end['Ground_kt']<.1 and peak<6 and end['PeakYaw_dps']<7
        elif name in ('early','mid','fast','opposite','large'):
            passed &= abs(later)<.4*abs(release) and abs(release)>.7
        elif name=='center':
            passed &= peak<2
        elif name=='turn':
            passed &= end['Heading_deg']>12
        elif name in ('taxi','right'):
            passed &= end['Heading_deg']*(1 if name=='taxi' else -1)>7
        if not passed:
            failures.append((vehicle,name))
        if not name.startswith('roll') or not passed:
            print(f"{name:12} {peak:6.2f} {release:6.2f} {later:6.2f} {end['PeakYaw_dps']:6.2f} {end['Heading_deg']:6.2f} {end['Ground_kt']:5.1f}", "OK" if passed else "FAIL")
print(f"{len(failures)} failures in {len(cases)*len(options.vehicles)} tests")
if failures:
    raise SystemExit(1)
