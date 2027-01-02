"""Refresh the website inventory from a verified Content Manager release folder."""
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

SNAPSHOT = Path(__file__).with_name('release.json')


def inventory(folder):
    raw = (folder / 'catalog.xml').read_bytes()
    catalog = ET.fromstring(raw)
    base = 'https://github.com/signific999/Sim2027-Content/releases/download/'
    source = catalog.attrib['source'].rstrip('/')
    if not source.startswith(base) or '/' in source[len(base):]:
        raise ValueError('Expected the public Sim2027-Content download URL')
    options = {}
    for item in catalog.findall('option'):
        key = item.attrib['id']
        if item.get('category') == 'Demo Vehicles':
            continue
        deps = item.get('requires', '').split(',') if item.get('requires') else []
        # Additional rules in Setup.SelectParts.
        if key in ('mercury', 'venus'):
            deps.append('solar-terrain')
        if key == 'solar-terrain':
            deps.append('orbit')
        options[key] = dict(name=item.attrib['title'] if key != 'core' else 'Earth Starter',
                            requires=sorted(set(deps)))
    groups = defaultdict(lambda: [0, 0])
    for part in catalog.findall('part'):
        group = part.attrib['group']
        keys = group.removeprefix('auto:').split(',')
        if not all(k in options for k in keys):
            continue
        groups[group][0] += int(part.attrib['bytes'])
        groups[group][1] += sum(int(f.attrib['bytes']) for f in part.findall('file'))
    for key, option in options.items():
        if key not in groups or not set(option['requires']) <= options.keys():
            raise ValueError(f'Incomplete option {key}')
    return dict(tag=source[len(base):], catalog=sha256(raw).hexdigest(),
                setup=sha256((folder / 'Sim2027-Setup.exe').read_bytes()).hexdigest(),
                options=options, groups=dict(groups))


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    data = inventory(args.folder)
    if args.check:
        if data != json.loads(SNAPSHOT.read_text('utf8')):
            sys.exit('Release snapshot differs from the installer. Refresh website/release.json.')
    else:
        SNAPSHOT.write_bytes((json.dumps(data, indent=2, sort_keys=True)+'\n').encode())
    print('Verified' if args.check else 'Imported', data['tag'])
