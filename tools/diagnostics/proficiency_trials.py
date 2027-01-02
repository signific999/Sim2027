"""Controlled two-minute sport flights. Keep craft, role and personality separate."""
import argparse
import csv
import itertools
import re
from concurrent.futures import ThreadPoolExecutor
from range_trials import BASE, ROOT, PERSONALITIES, scenario, record

SETS = [(('P51','P38'),120,3500),(('F16','F15D'),205,4500)]
STARTS = [(350,'Level'),(750,'Crossing'),(1500,'Low')]
PAIRS = [('Balanced','Balanced'),('Assertive','Cautious'),('Cautious','Assertive')]

def flight(folder,exe,craft,speed,height,start,pair):
    d,profile = start
    tree,_ = scenario(d,profile)
    tree.getroot().set('description','Two-minute aircraft proficiency exercise. Blue follows Gold at 180 to 500 m.')
    stem = '-'.join((*craft,profile,*pair))
    case = folder/(stem+'.xml')
    for unit,model,name in zip(tree.findall('vehicle'),craft,pair):
        unit.attrib.update(type=model, altitude=str(height+float(unit.get('altitude'))-3500),
                           speed=str(speed+float(unit.get('speed'))-120))
        pilot = unit.find('expertPilot')
        pilot.set('airspeed',str(speed))
        for key,bounds in zip(('commitment','caution'),PERSONALITIES[name]):
            pilot.set(key,f'{sum(bounds)/2:.3f}')
    row = record(case,tree,d,profile,exe,dict(case=stem,blue=craft[0],gold=craft[1],
                 blue_traits=pair[0],gold_traits=pair[1],start_msl=height,nominal=speed))
    lines = re.findall(r'^Flight (.+)$',case.with_suffix('.log').read_text(),re.M)
    if len(lines)!=2:
        raise ValueError('Rebuild simulator with proficiency telemetry')
    for color,line in zip(('blue','gold'),lines):
        for key,value in zip(('min_tas','max_tas','min_msl','max_msl','full_s','bank_deg'),line.split(),strict=True):
            row[color+'_'+key] = float(value)
    return row

def run(label,exe):
    if not re.fullmatch(r'[\w-]+',label):
        raise ValueError(label)
    folder = BASE/label
    folder.mkdir()
    with ThreadPoolExecutor(4) as pool:
        jobs = [pool.submit(flight,folder,exe,craft,v,h,start,pair)
                for models,v,h in SETS for craft in itertools.product(models,repeat=2)
                for start in STARTS for pair in PAIRS]
        rows = [job.result() for job in jobs]
    with (folder/'Scores.csv').open('w',newline='') as f:
        writer = csv.DictWriter(f,fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('label')
    parser.add_argument('exe',nargs='?',default=ROOT/'build/Release/Sim2027.exe')
    run(**vars(parser.parse_args()))
