"""Run from Sim2027 root. Full-stick steps from level trim, 2 s held, 3 s recovery."""
import csv,io,subprocess,os
def measure(axis,v,stick=1,direct=False,alt=10000,gear=0):
 env=os.environ.copy()
 if direct:env['SIM2027_F16_DIRECT']='1'
 else:env.pop('SIM2027_F16_DIRECT',None)
 r=subprocess.run(['build/Release/FlightLab.exe','--vehicle','F16','--test',axis+'-rate','--speed',str(v),'--input',str(stick),'--hold','2','--duration','5','--altitude',str(alt),'--gear',str(gear),'--trace'],env=env,capture_output=True,text=True)
 rows=list(csv.DictReader(io.StringIO(r.stdout)))
 if len(rows)!=1201 or not all(float(r['Valid']) for r in rows):
  raise RuntimeError(r.stderr or 'Invalid history')
 a=[float(x[axis.title()+'_dps'])*(1 if stick>0 else -1) for x in rows]
 return [round(z,2) for z in [max(a),sum(a[360:480])/120,min(a[480:]),a[-1],max(abs(float(x['Beta_deg'])) for x in rows),max(float(x['G']) for x in rows),min(float(x['G']) for x in rows)]]

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from itertools import product
cases=list(product(['roll','pitch'],[250,400,550,700,825],[-1,1],[0,10000,30000],[0]))
cases.extend(product(['roll'],[180,220,250],[-1,1],[0],[1]))
cases.extend(product(['roll','pitch'],[900,1050,1200],[-1,1],[30000],[0]))
def one(case):
 axis,v,sign,alt,gear=case
 return [*case,*measure(axis,v,sign,False,alt,gear)]
with ThreadPoolExecutor(4) as pool:
 results=list(pool.map(one,cases))
out=Path("build/f16-rates")
out.mkdir(exist_ok=True)
with (out/'steps.csv').open('w',newline='') as f:
 w=csv.writer(f)
 w.writerow(['Axis','TAS_mph','Input','Altitude_ft','Gear','Peak_dps','Late_dps','Release_min_dps','End_dps','Peak_abs_beta_deg','Max_G','Min_G'])
 w.writerows(results)
for row in results:
 axis,v,sign,alt,gear,peak,late,rebound,end,beta,gmax,gmin=row
 if alt==10000 and sign==1: print(row)
 assert peak>0 and abs(end)<4 and -3<=gmin<=gmax<=9,row
 if axis=='roll':
  assert peak<=(182 if gear else 365) and beta<10,row
  if alt==10000 and v in [550,700]:assert late>320,row
 elif alt==10000 and v>=400:assert peak<33,row
print(len(results),'rate cases passed')
