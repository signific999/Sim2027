"""Regenerate the installed actor command and named input inventory."""
import re
from pathlib import Path
import xml.etree.ElementTree as ET
from collections import Counter

root = Path(__file__).resolve().parents[2]
source = (root / 'src/input/actor.h').read_text()
supported = set(re.findall(r'"(\w+)"', source.split('set<string> supported = {')[1].split('};')[0]))
controls = (root / 'src/input/controls.h').read_text().split('Definition actions[] = {')[1].split('};')[0]
radar = (root / 'src/input/radar_actions.inl').read_text()
rows = []
for line in controls.splitlines():
    if '#include "radar_actions.inl"' in line:
        rows.extend(('Radar / ' + n, '0') for n in re.findall(r'RADAR_ACTION\(\w+, "([^"]+)"', radar))
    elif m := re.search(r'\{"([^"]+)",\s*([^}]+)\}', line):
        rows.append(m.groups())
motion = re.findall(r'"(\w+)"',source.split('motionNames[]={')[1].split('};')[0])
labels = [name for name, _ in rows if name.startswith('Actor / ')][4:]
status = {**dict(zip(motion, ('Mapped / '+name[8:] for name in labels))),
    'ToggleRecording': 'Mapped / Toggle recording',
    'CopyLocation': 'Mapped / Add entry from current location',
    'AddWorldEntry': 'Mapped / Add entry from current location',
    'ToggleVisibleActor': 'Report only / view another actor',
    'SpawnActor': 'Report only / clone actor and switch control',
    'AggressorControl': 'Legacy only / no equivalent actor dispatch',
    'CargoToggle': 'Legacy only / generic cargo tie-down',
    'SetShift': 'Handled directly / Shift state',
    'ToggleDebugText': 'Excluded / debug',
    'ToggleBoundingBoxes': 'Excluded / debug',
    'ToggleHDR': 'Excluded / HDR',
    'IncreaseHDRExposure': 'Excluded / HDR',
    'DecreaseHDRExposure': 'Excluded / HDR',
    '': 'Inactive / empty handler'
}
out = ['# Actor command inventory', '',
       'Generated with tools/diagnostics/actor_commands.py. The XML tables include active elements only. The command column follows the held, then pressed priority of the native parser. Release hooks are listed for reference. The simulator samples held controls each frame.', '',
       'The named input list covers the Controls registry. Vehicle-local XML commands and hardcoded application shortcuts are separate. See [Actor controls](Actors.md) for context and conflicts.', '']
for file in sorted((root/'actors').glob('*.[Xx][Mm][Ll]')):
    commands = ET.parse(file).findall('Commands/Cmds/XMLCmd')
    table = []
    counts = Counter()
    for cmd in commands:
        key = cmd.get('Id')
        action = (cmd.get('Onheld') or cmd.get('Onpress') or '').strip()
        args = [s.text or '' for s in cmd.findall('Arguments/string')]
        result = status.get(action, 'Actor runtime' if action in supported else 'Unclassified')
        if action == 'ViewNextOperatorPos':
            result = 'Mapped / ' + ('Previous' if 'reverse' in args else 'Next') + ' operator position'
        if action == 'ArrowKeys':
            result = 'Mapped / eye height' if key in ('PageUp','PageDown') else 'Legacy only / head roll'
        if action in ('ViewLookPOV','ViewExternalPOV'):
            result = 'Mapped / directional POV'
        if key == 'NumPadPlus':
            result += ' / alias of Add'
        counts[result.split(' / ')[0]] += 1
        mods = (cmd.findtext('Modifiers') or '').strip().replace('Control','Ctrl').replace(' ','+')
        chord = (mods+'+' if mods else '') + key
        data = ', '.join(args) or cmd.get('Data','')
        table.append(f"| {cmd.get('Option','Any')} | {chord} | {action} | {cmd.get('Onrelease','')} | {data} | {result} |")
    out += [f'## {file.name}', '', f'{len(table)} rows. ' + ', '.join(f'{k} ({v})' for k,v in counts.items()) + '.', '',
            '| Mode | Input | Command | Release | Arguments or data | Implementation |',
            '|---|---|---|---|---|---|', *table, '']
out += ['## Controls registry', '', f'{len(rows)} named actions. The key column gives the compiled Windows key constant before XML, device defaults or personal bindings. A dash means no compiled keyboard key.', '',
        '| Action | Key |', '|---|---|']
for name, key in rows:
    if name.startswith('Actor / '):
        key = 'Actor XML'
    out.append(f"| {name} | {key if key!='0' else '—'} |")
(root/'manuals/reference/ActorCommands.md').write_text('\n'.join(out)+'\n',encoding='utf8')
