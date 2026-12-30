"""Run from the repo root after building Release FlightLab. See FlightLab.md."""
import csv
import subprocess


def check(label, actual, target, tolerance):
    if not abs(actual - target) <= tolerance:
        raise ValueError(f'{label}: {actual} outside {target} +/- {tolerance}')


def run(test, *args):
    result = subprocess.run([
        'build/Release/FlightLab.exe', '--vehicle', 'P38', '--test', test,
        '--unit', 'mph', '--fuel', '1', '--ballast', '2103', *args
    ], check=True, text=True, stdout=subprocess.PIPE)
    rows = list(csv.DictReader(result.stdout.splitlines()))
    for row in rows:
        check('trim', float(row['Valid']), 1, 0)
        if test in ('takeoff', 'taxi'):
            # Runway samples include fuel burn.
            check('lb', float(row['Mass_kg']) / .45359237, 17363, 15)
            check('completed', float(row['Success']), 1, 0)
            check('strike', float(row['Strike']), 0, 0)
            continue
        check('lb', float(row['Mass_kg']) / .45359237, 17363, 2)
        if test == 'stall':
            continue
        for index, sign in [(1, 1), (2, -1)]:
            prefix = f'Engine{index}_'
            check(prefix + 'RPM', float(row[prefix + 'RPM']), 3000, 2)
            check(prefix + 'PropRPM', float(row[prefix + 'PropRPM']), sign * 1500, 1)
            if float(row['Altitude_ft']) <= 24000:
                check(prefix + 'boost', float(row[prefix + 'Manifold_inHg']), 60, .1)
        check('thrust balance N', float(row['Engine1_Thrust_N']), float(row['Engine2_Thrust_N']), 2)
    return rows


for altitude, target in [(19800, 402.5), (24000, 413)]:
    row, = run('max-speed', '--altitude', str(altitude))
    speed = float(row['MaxSpeed'])
    print(f'{altitude} ft: {speed:.1f} mph (target {target})')
    check('mph TAS', speed, target, 5)

climb = run('climb', '--altitude', '0', '--sweep', 'speed', '120:210:5')
check('climb points', len(climb), 19, 0)
peak = max(float(row['Climb_fpm']) for row in climb)
print(f'Sea level: {peak:.0f} ft/min (target 3570)')
check('ft/min', peak, 3570, 100)

# Solver regression only. Check for jumps to the low-speed equilibrium.
curve = run('max-speed', '--sweep', 'altitude', '0:35000:2500')
check('altitude points', len(curve), 15, 0)
for a, b in zip(curve, curve[1:]):
    check('adjacent mph', float(a['MaxSpeed']), float(b['MaxSpeed']), 65)

# Wright Field section V, power off. Ideal pitot speed lacks installation errors.
for gear, clean, landing in [(0, 97.5, 86), (1, 99.5, 80.5)]:
    rows = run('stall', '--altitude', '0', '--gear', str(gear), '--flaps', '0:1:0.25')
    check('stall points', len(rows), 5, 0)
    speeds = [float(row['KIAS']) * 1.15077945 for row in rows]
    print(f'Gear {gear} stall mph IAS:', *(round(s, 1) for s in speeds))
    check('flaps up mph', speeds[0], clean, 2)
    check('flaps down mph', speeds[-1], landing, 4)
    if any(b >= a for a, b in zip(speeds, speeds[1:])):
        raise ValueError('Increasing flap extension must reduce stall speed')

taxi, = run('taxi')
rolls = run('takeoff', '--throttle', '.86', '--flaps', '0:1:0.5')
check('takeoff points', len(rolls), 3, 0)
for row in rolls:
    check('flap linkage', float(row['BoundFlaps']), float(row['flaps']), .001)
    if not 0 < float(row['NoseUp_s']) < float(row['Liftoff_s']):
        raise ValueError('Expected nosewheel lift before main wheels')
    mph = float(row['Liftoff_KIAS']) * 1.15077945
    print(f"Flaps {row['flaps']}: airborne at {mph:.1f} mph IAS, {float(row['Run_m']):.1f} m")
    if float(row['flaps']) == 0:
        check('normal liftoff mph', mph, 95, 5)
if not 0 < float(rolls[1]['Run_m']) < float(rolls[0]['Run_m']):
    raise ValueError('Expected shorter ground roll with half flaps')
