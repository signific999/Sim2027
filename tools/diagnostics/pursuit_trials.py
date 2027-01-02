"""Record matched Mustang tag trials with the current Release build."""
from pathlib import Path
import random
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
# Blue east/north offsets from Gold (m), MSL (m), TAS (m/s), heading (degrees).
STARTS = dict(Standard=(-50,-350,3500,120,0), Gap=(0,-780,3500,120,0),
              Left=(-360,-340,3500,120,30), Right=(360,-340,3500,120,330),
              Low=(-80,-430,3350,110,0), High=(80,-430,3650,130,0),
              Closing=(0,-325,3500,145,0))

def run(label, seed=None):
    if not re.fullmatch(r'[a-zA-Z0-9_-]+', label):
        raise ValueError(label)
    folder = ROOT/'recordings/Competitions'/label
    folder.mkdir()
    rng = random.Random(seed) if seed is not None else None
    rows = ['Start,Commitment,Blue seconds,Gold seconds,Nearest metres,Too close seconds']
    for name, (x,y,z,v,h) in STARTS.items():
        tree = ET.parse(ROOT/'scenarios/PilotPursuit.xml')
        blue,gold = tree.findall('vehicle')
        if rng:
            # Pick a trailing preference once per pilot, never jitter the stick.
            blue.find('expertPilot').set('commitment', f'{rng.uniform(.2, 1):.3f}')
        blue.attrib.update(east=str(int(gold.get('east'))+x),north=str(int(gold.get('north'))+y),
                           altitude=str(z),speed=str(v),heading=str(h))
        case = folder/(name+'.xml')
        tree.write(case)
        result = subprocess.run([ROOT/'build/Release/Sim2027.exe','--pilot-competition',case],
                                cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        log = result.stdout
        case.with_suffix('.log').write_text(log)
        if result.returncode or 'Verified ' not in log:
            raise RuntimeError(log)
        tape = re.search(r'Recording .*?(Match-[\w-]+\.simrec)',log)[1]
        (folder.parent/tape).rename(case.with_suffix('.simrec'))
        case.with_suffix('.cmd').write_text(
            '@echo off\ncd /d "%~dp0..\\..\\.."\nstart "" "build\\Release\\WorldEditor.exe" '
            f'--playback "%~dp0{name}.simrec"\n')
        print(name, *log.splitlines()[-2:], flush=True)
        scores = re.search(r'Verified .*Blue ([\d.]+) s\s+/\s+Gold ([\d.]+) s', log)
        spacing = re.search(r'Nearest ([\d.]+) m, neutral ([\d.]+) s', log)
        rows.append(','.join([name, blue.find('expertPilot').get('commitment'),
                              *scores.groups(), *spacing.groups()]))
    (folder/'Scores.csv').write_text('\n'.join(rows)+'\n')

if __name__ == '__main__':
    run(sys.argv[1], int(sys.argv[2]) if len(sys.argv)>2 else None)
