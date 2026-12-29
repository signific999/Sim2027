"""From . run python apps/FlightLab/f16_checks.py after a Release build."""
import csv
import io
import os
from pathlib import Path
import subprocess
import math
import struct
import re

out = Path('build/f16-checks')
out.mkdir(exist_ok=True)
def run(name, test, *args, direct=False):
    env = os.environ.copy()
    env.pop('SIM2027_F16_DIRECT', None)
    if direct:
        env['SIM2027_F16_DIRECT']='1'
    cmd=['build/Release/FlightLab.exe','--vehicle','F16','--test',test,*args]
    result=subprocess.run(cmd, env=env, capture_output=True, text=True)
    (out/(name+'.csv')).write_text(result.stdout)
    rows=list(csv.DictReader(io.StringIO(result.stdout)))
    if result.returncode or not rows or any(float(row['Valid'])!=1 for row in rows):
        raise RuntimeError(name+' '+result.stderr)
    print(name,len(rows),'valid')
    return rows

report=subprocess.check_output(['build/Release/Sim2027.exe','--check-vehicle','vehicles/F16/f-16.veh'],text=True)
cache=Path(re.search(r'cache "([^"]+)"',report).group(1))
data=(cache/'geometry.bin').read_bytes()
tags={-40:0,-43:0,-22:0,-23:0,-24:0}
for tag, in struct.iter_unpack('44xf',data):
    if tag in tags: tags[tag]+=1
assert all(tags.values()),tags
hud=re.findall(r'^1 -?\d+ 1 (\d+) (\d+) 1$',(cache/'index.txt').read_text(),re.M)
assert len(hud)==1,hud
start,count=map(int,hud[0])
for i in range(start,start+count):
    x,y,z=struct.unpack_from('fff',data,i*48)
    assert 4.8<x<5.1 and abs(y)<.09 and .64<z<.9,(x,y,z)
print('Glass and display vertices',tags)
run('clean','trim','--speed','200:800:100')
run('approach','trim','--gear','1','--flaps','1','--altitude','0','--speed','150:220:10')
for axis in ['pitch','roll','yaw']:
    for speed in [250,350,550]:
        for direct in [True,False]:
            name=f'{axis}-{speed}-'+('direct' if direct else 'fbw')
            rows=run(name,axis+'-rate','--speed',str(speed),'--input','.25','--hold','1','--duration','4','--trace',direct=direct)
            assert len(rows)==961 and float(rows[-1]['FBW'])==int(not direct)
            rates=[float(r[axis.title()+'_dps']) for r in rows]
            assert all(map(math.isfinite,rates)) and rates[30]>0,name
            if not direct:
                assert abs(rates[-1])<3 and abs(float(rows[-1]['Beta_deg']))<3,name
print('F16 regression checks passed')
