"""Check generated guides against the native body list and vehicle inventory."""
from pathlib import Path
from content import guide, setup, label, release, data as snapshot
import sys
import re
from html.parser import HTMLParser
from urllib.parse import urlsplit, unquote
from worlds import systems, giants
from technology import topics, labs

root = Path(__file__).resolve().parents[1]
docs = root / 'docs'
index = (docs / 'index.html').read_text('utf8')
atlas = (docs / 'worlds.html').read_text('utf8')
registry = (root / 'src/world/session.h').read_text('utf8').split('#define SIM_WORLDS(X)',1)[1].split('#define SIM_ID',1)[0]
bodies = set(re.findall(r'X\((\w+),',registry))
entries = [name for _, group in systems for name, _, _ in group]
assert bodies and bodies == set(entries) and len(entries) == len(bodies), bodies.symmetric_difference(entries)
assert 'worlds.html' in index
seen = set()
for name in entries:
    block = atlas.split(f'<article class="world" id="{name.lower()}">',1)[1].split('</article>',1)[0]
    pair = re.findall(r'<img [^>]*src="([^"]+)"',block)
    assert len(pair) == 2 and 'From orbit' in block, name
    assert ('Closer orbit' if name in giants else 'Low altitude') in block, name
    for path in pair:
        data = (docs / path).read_bytes()
        assert data and data not in seen, path
        seen.add(data)

# IDs here are coverage fixtures, not simulator selection rules.
required = {'Sidewinder':'sidewinder','Sparrow':'sparrow','VesperGT':'vesper','AH64':'ah64','Bavaria':'bavaria','Corvette':'corvette','ArmoredCar':'armored',
            'F14B':'f14b','F15D':'f15d','F16':'f16','P38':'p38','P51':'p51','R44':'r44',
            'Truman':'truman','Kestrel':'kestrel','Scout':'scout','Raceta':'raceta'}
# The compact F-15D shares its guide with the native definition.
variants = {'F15D/vehicle.xml':'f15d','ArmoredCar/ArmoredCarEV.veh':'ev','Raceta/ScoutCarrier.veh':'scout-carrier'}
# Optionally compare with a local content tree when preparing a release.
if len(sys.argv) > 1:
    folder = Path(sys.argv[1])
    assert folder.is_dir(), folder
    excluded = set('Explorer Roadster Trainer Helicopter Jet Fanjet Pontoon'.casefold().split())
    for family in folder.iterdir():
        if not family.is_dir() or family.name.casefold() in excluded:
            continue
        selections = [p for p in family.iterdir() if p.is_file() and
                      (p.suffix.lower() == '.veh' or p.name.lower() == 'vehicle.xml')]
        if not selections:
            continue
        assert family.name in required, f'Add a vehicle guide for {family.name}'
        bases = [p for p in selections if p.relative_to(folder).as_posix() not in variants]
        assert len(bases) == 1 or (not bases and len(selections) == 1 and family.name == "F15D"), f'Check variant coverage for {family.name}: {bases}'

cards = re.findall(r'<a class="card" [^>]*href="([^"]+)\.html">(<img [^>]+>)',index)
slugs = {slug for slug, _ in cards}
assert len(slugs) == len(cards) and set(required.values()) | set(variants.values()) | {'truman-bridge'} <= slugs
for slug, image in cards:
    page = (docs / (slug+'.html')).read_text('utf8')
    assert '<article>' in page and '<p class="intro">' in page and 'class="picture"' in page, slug
    assert re.search(r'src="([^"]+)"',image)[1] in page, slug

vesper = (docs / 'vesper.html').read_text('utf8')
assert 'Cars and Trucks / Vesper GT' in vesper and 'Preview only' not in vesper
assert 'Drive the Vesper GT' in index and 'awaiting publication' not in index

class References(HTMLParser):
    def handle_starttag(self, tag, attrs):
        for key, value in attrs:
            if key not in ('src','href') or not value:
                continue
            ref = urlsplit(value)
            if ref.scheme or ref.netloc:
                continue
            target = page.parent / unquote(ref.path) if ref.path else page
            assert target.is_file() and target.stat().st_size, (page, value)
            if ref.fragment and target.suffix == '.html':
                assert 'id="'+ref.fragment+'"' in target.read_text('utf8'), (page, value)

overview = (docs / 'index.html').read_text('utf8')
readme = (root / 'README.md').read_text('utf8')
assert setup in readme and snapshot['setup'] in readme, 'Review the installer link and hash against README.md'
assert guide('https://github.com/signific999/Sim2027') in overview, 'Rebuild the release guide'
assert release in overview and overview.count('What comes with '+label+'?') == 1
for section in ('hardware', 'technology', 'switzerland', 'content', label.lower()):
    assert f'href="#{section}"' in overview and f'id="{section}"' in overview, section

anchors = {row[0] for row in topics}
assert len(anchors) == len(topics) == 15
assert overview.count('<summary>Under the hood</summary>') == len(topics)
assert overview.count('<small>Try it yourself</small>') == len(topics)
for anchor, _, shot, *_ in topics:
    assert overview.count(f'id="{anchor}"') == 1 and f'href="#{anchor}"' in overview
    assert f'views/{shot}.webp' in overview
assert set(labs) == {'motion', 'orbits', 'streaming'}
for key in labs:
    assert f'data-lab="{key}"' in overview and f'id="{key}-result"' in overview
assert 'src="technology.js"' in overview

gallery = (docs / 'gallery.html').read_text('utf8')
for view in ('ch-kloten', 'ch-eiger', 'ch-aletsch'):
    assert f'views/{view}.webp' in overview and f'views/{view}.webp' in gallery, view
for aircraft, scenario in [('f14b','F14B'), ('f15d','F15D'), ('f16','F16'), ('p38','Lightning'), ('p51','Mustang')]:
    assert scenario+'Range.xml' in (docs / (aircraft+'.html')).read_text('utf8'), aircraft

for page in docs.glob('*.html'):
    html = page.read_text('utf8')
    if page.name != 'tour.html':  # The standalone tour has no site header.
        assert setup in html, f'Check download link on {page}'
    References().feed(html)
print(f'Checked {len(slugs)} vehicle guides and {len(entries)} worlds with {len(seen)} distinct images.')
