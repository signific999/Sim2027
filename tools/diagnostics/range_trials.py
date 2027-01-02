"""Run the 48-case range matrix, optionally sampling pilot traits per flight."""
import argparse
import csv
import math
from concurrent.futures import ThreadPoolExecutor
import random
import re
import subprocess
import xml.etree.ElementTree as ET
from pursuit_trials import ROOT

BASE = ROOT/'recordings/Competitions'
RANGES = [100,200,350,500,750,1000,1500,2000,3000,5000,6000,8000]
# Speed, vertical offset cap, bearing to Gold, Blue heading, commitment, caution.
PROFILES = dict(Level=(120,0,0,0,.9,.7), Low=(105,-150,0,0,.65,.85),
                Crossing=(140,150,35,75,.95,.55), Away=(120,0,-25,35,.8,.7))

# Commitment and caution bounds. Sample once before launch, never mid-flight.
PERSONALITIES = {
    'Cautious': ((.25,.45), (.80,.95)),
    'Balanced': ((.50,.70), (.50,.75)),
    'Assertive': ((.75,.95), (.25,.45)),
}

def personality(seed, d, profile, pilot):
    # Shuffle each block of three ranges separately for each role and geometry.
    # Local streams keep the matrix balanced and independent of worker timing.
    block, slot = divmod(RANGES.index(d), len(PERSONALITIES))
    key = f'{seed}/{profile}/{pilot}'
    names = list(PERSONALITIES)
    random.Random(f'{key}/block/{block}').shuffle(names)
    name = names[slot]
    rng = random.Random(f'{key}/range/{d}')
    commitment, caution = PERSONALITIES[name]
    return name, f'{rng.uniform(*commitment):.3f}', f'{rng.uniform(*caution):.3f}'

def scenario(d, profile, seed=None):
    tree = ET.parse(ROOT/'scenarios/PilotPursuit.xml')
    blue,gold = tree.findall('vehicle')
    v,z,b,h,c,a = PROFILES[profile]
    z = max(-d*.3,min(d*.3,z))
    radius = math.sqrt(d*d-z*z)
    blue.attrib.update(east=str(float(gold.get('east'))-radius*math.sin(math.radians(b))),
                       north=str(float(gold.get('north'))-radius*math.cos(math.radians(b))),
                       altitude=str(3500+z), speed=str(v), heading=str(h))
    blue.find('expertPilot').attrib.update(commitment=str(c),caution=str(a))
    traits = {}
    if seed is not None:
        traits['seed'] = seed
        decisions = random.Random(f'{seed}/{profile}/{d}/decisions').sample(range(1,2**31),2)
        for pilot, vehicle in (('blue',blue), ('gold',gold)):
            name, commitment, caution = personality(seed,d,profile,pilot)
            decision = decisions[0 if pilot=='blue' else 1]
            vehicle.find('expertPilot').attrib.update(commitment=commitment,caution=caution,
                                                     decisionSeed=str(decision))
            traits[pilot+'_personality'] = name
            traits[pilot+'_commitment'] = commitment
            traits[pilot+'_caution'] = caution
            traits[pilot+'_decision_seed'] = decision
    return tree, traits

def trial(folder, d, profile, executable, seed=None, pairing=None):
    tree, traits = scenario(d, profile, seed)
    stem = f'{d:04}-{profile}'
    if pairing:
        # Keep geometry and decision streams fixed across all nine pairings.
        stem += '-'+'-'.join(pairing)
        for role,pilot,name in zip(('blue','gold'),tree.iter('expertPilot'),pairing):
            traits[role+'_personality'] = name
            for field,bounds in zip(('commitment','caution'),PERSONALITIES[name]):
                value = f'{sum(bounds)/2:.3f}'
                traits[role+'_'+field] = value
                pilot.set(field,value)
    case = folder/(stem+'.xml')
    return record(case,tree,d,profile,executable,traits)

def record(case,tree,d,profile,executable,traits):
    folder = case.parent
    tree.write(case)
    parts = 3 if d>=3000 else 1
    cmd = [executable,'--pilot-competition',case]
    if parts==3:
        cmd.append('--six-minutes')
    result = subprocess.run(cmd,cwd=ROOT,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    log = result.stdout
    case.with_suffix('.log').write_text(log)
    tapes = re.findall(r'Recording .*?(Match-[\w-]+\.simrec)',log)
    if result.returncode or len(tapes)!=parts or log.count('Verified ')!=parts:
        raise RuntimeError(str(case)+log[-500:])
    for i,tape in enumerate(tapes,1):
        out = folder/f'{case.stem}-{i}.simrec'
        (BASE/tape).rename(out)
        out.with_suffix('.cmd').write_text('@echo off\ncd /d "%~dp0..\\..\\.."\n'
            f'start "" "build\\Release\\WorldEditor.exe" --playback "%~dp0{out.name}"\n')
    trials = [list(map(float,line.split())) for line in re.findall(r'^Trial (.*)$',log,re.M)]
    nearest,neutral = zip(*[(float(x),float(y)) for x,y in re.findall(r'Nearest (\S+) m, neutral (\S+) s',log)])
    seen,first,losses,low,high,bottom,top,points,end = zip(*trials)
    def onset(times):
        return next((round(i*120+t,2) for i,t in enumerate(times) if t>=0),None)
    t = onset(first)
    return dict(range_m=d,profile=profile,duration=parts*120,seen_s=onset(seen),first_s=t,
                blue_s=round(sum(points),2),first120_s=points[0],nearest_m=min(nearest),
                close_s=round(sum(neutral),2),exits=int(sum(losses)),final_m=end[-1],
                retention_pct=None if t is None else round(100*sum(points)/(parts*120-t+.016667),1),
                min_tas=min(low),max_tas=max(high),min_msl=min(bottom),max_msl=max(top),**traits)

def run(label, executable=ROOT/'build/Release/Sim2027.exe', seed=None, pairings=False):
    if pairings and seed is None:
        raise ValueError('--pairings requires --seed')
    if not re.fullmatch(r'[\w-]+',label):
        raise ValueError(label)
    folder = BASE/label
    folder.mkdir()
    with ThreadPoolExecutor(4) as pool:
        if pairings:
            jobs = [pool.submit(trial,folder,200,'Level',executable,seed,(b,g))
                    for b in PERSONALITIES for g in PERSONALITIES]
        else:
            jobs = [pool.submit(trial,folder,d,p,executable,seed) for d in RANGES for p in PROFILES]
        rows = [job.result() for job in jobs]
    with (folder/'Scores.csv').open('w',newline='') as f:
        writer = csv.DictWriter(f,fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('label',help='new directory under recordings/Competitions')
    parser.add_argument('executable',nargs='?',default=ROOT/'build/Release/Sim2027.exe')
    parser.add_argument('--seed',type=int,help='sample both pilots once per flight')
    parser.add_argument('--pairings',action='store_true',help='compare nine pairings at 200 m level')
    run(**vars(parser.parse_args()))
