"""F16 calibration sweeps. Run from the Sim2027 root."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import subprocess, csv, io, os, itertools
out=Path('build/f16-calibration')
out.mkdir(exist_ok=True)
env=os.environ.copy()
env.pop('SIM2027_F16_DIRECT',None)
def run(test,*args):
    cmd=['build/Release/FlightLab.exe','--vehicle','F16','--test',test,*map(str,args)]
    r=subprocess.run(cmd,capture_output=True,text=True,env=env)
    rows=list(csv.DictReader(io.StringIO(r.stdout)))
    if not rows and 'Trim failed' in r.stderr and test=='pitch-rate':return [],r.stdout
    if not rows: raise RuntimeError(r.stderr)
    return rows,r.stdout
def pull(case):
    alt,fuel,speed,stick=case
    rows,_=run('pitch-rate','--altitude',alt,'--fuel',fuel,'--speed',speed,'--input',stick,'--hold',2,'--duration',5,'--trace')
    if len(rows)!=1201 or not all(float(r['Valid']) for r in rows):
        return [*case,0,None,None,None,None]
    g=[float(r['G']) for r in rows]
    return [*case,1,min(g),max(g),g[-1],max(abs(float(r['Alpha_deg'])) for r in rows)]
if __name__=='__main__':
    for key,test,args in [('top','max-speed','--altitude 0:55000:2500'),('clean','trim','--speed 175:625:25'),('approach','trim','--gear 1 --flaps 1 --altitude 0 --speed 150:220:10'),('climb','climb','--altitude 10000 --speed 250:650:50'),('energy','envelope','--altitude 10000 --speed 250:650:50')]:
        rows,data=run(test,*args.split())
        (out/('after-'+key+'.csv')).write_text(data)
        valid=[r for r in rows if float(r['Valid'])]
        print(key,len(valid),'of',len(rows))
        if key=='top':assert 1.95<max(float(r['Mach']) for r in valid)<2.1
        if key=='clean':assert 10.5<max(float(r['L_over_D']) for r in valid)<11.6
    with ThreadPoolExecutor(4) as pool:
        results=list(pool.map(pull,itertools.product([0,10000,30000],[.2,.5,1],[250,400,550,700,825],[-1,1])))
    with (out/'pitch-load.csv').open('w',newline='') as f:
        w=csv.writer(f)
        w.writerow(['Altitude_ft','Fuel_fraction','TAS_mph','Stick','Valid','Min_G','Max_G','Release_G','Peak_abs_alpha_deg'])
        w.writerows(results)
    valid=[r for r in results if r[4]]
    print(len(valid),'valid of',len(results),min(r[5] for r in valid),max(r[6] for r in valid))
    print([r for r in valid if r[5]<-3 or r[6]>9][:4])
