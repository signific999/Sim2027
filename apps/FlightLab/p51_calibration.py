"""Run from the Sim2027 root after building Release. See P51-Calibration.md."""
import csv
import io
import subprocess
import xml.etree.ElementTree as ET

vehicle = 'vehicles/P51/p-51d.veh'
lab = 'build/Release/FlightLab.exe'
xml = ET.parse(vehicle)
empty = float(xml.find('Properties').get('Mass_Empty'))
capacity = sum(float(node.text) for node in xml.iter('MaxFuelLbs'))
failed = []
print('test,ft,lb,target,actual,error,tolerance')


def run(test, altitude, weight, **options):
    fuel = (weight - empty) / capacity
    if not 0 < fuel <= 1:
        raise ValueError(f'Cannot load {weight} lb with fuel')
    cmd = [lab, '--vehicle', 'P51', '--test', test, '--altitude', str(altitude),
           '--fuel', str(fuel), '--unit', options.pop('unit', 'mph')]
    if options.pop('trace', False):
        cmd.append('--trace')
    for key, value in options.items():
        cmd.extend(['--' + key, str(value)])
    proc = subprocess.run(cmd, capture_output=True, text=True)
    rows = list(csv.DictReader(io.StringIO(proc.stdout)))
    if proc.returncode or not rows or any(float(r['Valid']) != 1 for r in rows):
        raise RuntimeError(f'{cmd} failed {proc.stderr}')
    if 'Mass_kg' in rows[0] and abs(float(rows[0]['Mass_kg']) / 0.45359237 - weight) > 2:
        raise RuntimeError('Check default vehicle variant and fuel loading')
    return rows


def check(test, h, w, target, actual, tolerance):
    error = actual - target
    print(f'{test},{h},{w},{target},{actual:.3f},{error:+.3f},{tolerance}')
    if not abs(error) <= tolerance:
        failed.append((test, h))


# Wright Field pressure altitude, gross weight and true mph
speeds = [(0, 9700, 375),
          (5000, 9680, 396),
          (10000, 9660, 417),
          (15000, 9640, 411),
          (20000, 9620, 421),
          (25000, 9600, 438),
          (26000, 9590, 442),
          (30000, 9570, 429),
          (35000, 9530, 407)]
for h, w, target in speeds:
    row = run('max-speed', h, w)[0]
    check('mph', h, w, target, float(row['MaxSpeed']), 8)

# Target ft/min and indicated mph
climbs = [(0, 9760, 3600, 165),
          (4800, 9735, 3600, 165),
          (10000, 9710, 2925, 165),
          (15000, 9682, 2275, 159.5),
          (16000, 9680, 3200, 158.5),
          (19000, 9664, 3200, 158),
          (20000, 9660, 3050, 158),
          (25000, 9630, 2375, 156.5),
          (30000, 9600, 1700, 151.5),
          (35000, 9560, 1000, 146.5)]
for h, w, target, mph in climbs:
    row = run('climb', h, w, unit='kias', speed=mph / 1.15077945)[0]
    check('fpm', h, w, target, float(row['Climb_fpm']), 125)

for landing, target in [(0, 103), (1, 96)]:
    row = run('stall', 0, 9500, gear=landing, flaps=landing)[0]
    check('landing' if landing else 'clean', 0, 9500, target, float(row['StallSpeed']), 3)

for sign, target in [(1, 4.8), (-1, 5.1)]:
    trace = run('roll-rate', 10000, 9760, unit='kias', speed=200, input=sign,
                hold=6, duration=6, trace=True)
    seconds = next((float(r['Time_s']) for r in trace if abs(float(r['Travel_deg'])) >= 360), 0)
    check(f'roll{sign:+}', 10000, 9760, target, seconds, 0.6)

if failed:
    raise SystemExit(f'Outside calibration tolerances {failed}')
