"""F-16 hands-off response tests. Run from the simulator root after building FlightLab."""
from pathlib import Path
label='after'
import subprocess, csv,io,os
from concurrent.futures import ThreadPoolExecutor
folder=Path('build/f16-hands')
folder.mkdir(exist_ok=True)
cases=[('throttle-step',350,0,15),('throttle-step',350,.05,15),('throttle-step',350,-.05,15),('doublet',400,.15,1),('throttle-step',550,-.08,20)]
def test(case):
 mode,v,change,hold=case
 name=f'{mode}-{v}-{change}'
 cmd=['build/Release/FlightLab.exe','--vehicle','F16','--test',mode,'--speed',str(v),'--altitude','10000','--input',str(change),'--hold',str(hold),'--duration','90','--trace']
 env=os.environ.copy()
 env.pop('SIM2027_F16_DIRECT',None)
 res=subprocess.run(cmd,capture_output=True,text=True,env=env)
 lines=res.stdout.splitlines()
 if len(lines)!=21602:raise RuntimeError(res.stderr)
 rows=list(csv.DictReader([lines[0]]+lines[1::24]))
 (folder/(label+'-'+name+'.csv')).write_text('\n'.join([lines[0]]+lines[1::24])+'\n')
 def val(k):return float(rows[-1][k])
 assert all(float(row['Valid'])==1 and float(row['FBW'])==1 for row in rows)
 assert all(float(row['StickPitch'])==0 for row in rows if float(row['Time_s'])>=hold)
 return [name,round(val('Altitude_ft')-10000),round(val('G'),5),round(val('Path_deg'),3),round(val('Bank_deg'),2),round(val('TAS_mps')),round(val('PitchServo'),4),round(max(abs(float(x['G'])-1) for x in rows[-100:]),4)]
with ThreadPoolExecutor(4) as pool:
 results=list(pool.map(test,cases))
with (folder/'summary.csv').open('w',newline='') as f:
 w=csv.writer(f)
 w.writerow(['Case','Altitude_change_ft','Final_G','Path_deg','Bank_deg','TAS_mps','PitchServo','Final_10s_max_G_error'])
 w.writerows(results)
for row in results:
 print(row)
 assert row[-1]<.01 and abs(row[4])<1,row
 if row[0].startswith('throttle'):
  assert abs(row[1])<30 and abs(row[3])<.05,row
 else:
  # A maneuver may establish a new climb. Auto trim must not hold the old altitude.
  assert .15<row[3]<1,row
print('F16 hands-off tests passed')
