"""Run from the Sim2027 root. These are simulation regression checks, not flight-test limits."""
import csv
import io
import subprocess
import tempfile
import shutil
from pathlib import Path


def run(test, vehicle='F15D', **args):
    cmd = ['build/Release/FlightLab.exe', '--vehicle', str(vehicle), '--test', test]
    for key, value in args.items():
        cmd.extend(['--' + key, str(value)])
    result = subprocess.run(cmd, capture_output=True, text=True)
    rows = list(csv.DictReader(io.StringIO(result.stdout)))
    if result.returncode or not rows or any(float(row['Valid']) != 1 for row in rows):
        raise RuntimeError(f'{cmd} failed {result.stderr}')
    return rows


def check(condition, label):
    if not condition:
        raise RuntimeError(label)
    print(label, 'OK')


trim = run('trim', speed='200:900:50')
check(len(trim) == 15, 'Level trim at 10000 ft')
landing = run('trim', gear=1, flaps=1, altitude=0, speed='140:220:10')
check(len(landing) == 9, 'Landing configuration')
maximum = run('max-speed', altitude='0:50000:2500')
peak = max(float(r['Mach']) for r in maximum)
check(2.35 < peak < 2.7, f'Peak Mach {peak:.3f}')
curve = run('polar', alpha='0:45:1')
top = max(curve, key=lambda r:float(r['CL']))
check(25 <= float(top['Alpha_deg']) <= 40 and float(top['CL']) > float(curve[-1]['CL']),
      'High angle of attack lift peak')
rolls = run('roll-rate', speed=440, input='-1:1:2')
left, right = (float(r['Peak_dps']) for r in rolls)
check(left < -130 and right > 130 and abs(left + right) < 10, f'Roll {left:.1f}, {right:.1f} deg/s')
for axis in ('pitch', 'yaw'):
    responses = run(axis + '-rate', speed=440, input='-1:1:2', hold=.25, duration=.25)
    check(float(responses[0]['Peak_dps']) < 0 < float(responses[1]['Peak_dps']), axis + ' response')

clean, dirty = [float(r['KIAS']) for r in run('stall', altitude=0, flaps='0:1:1')]
check(90 < dirty < clean - 6 and 105 < clean < 125, f'Stall {clean:.1f}, {dirty:.1f} KIAS')

# Isolate all changes to a temporary physics-only copy.
with tempfile.TemporaryDirectory(dir='build') as folder:
    src = Path('vehicles/F15D')
    tmp = Path(folder)
    for path in [*src.glob('*.fbx'), src / 'f15c_all.veh']:
        shutil.copy(path, tmp)
    shutil.copytree(src / 'Airfoils', tmp / 'Airfoils')
    wing = tmp / 'Airfoils/Wing.afl'
    lines = wing.read_text().splitlines()
    for i in range(lines.index('alpha cl cd cm:') + 1, len(lines)):
        fields = lines[i].split()
        if len(fields) != 4:
            break
        fields[1] = str(float(fields[1]) * .8)
        lines[i] = ' '.join(fields)
    wing.write_text('\n'.join(lines))
    changed = float(run('stall', tmp / 'f15c_all.veh', altitude=0)[0]['KIAS'])
    check(changed > clean + 4, f'Wing CL reduction raised stall to {changed:.1f} KIAS')
