"""Create a local gallery from unretouched simulator captures after the Swiss tests."""
from html import escape
from pathlib import Path
from PIL import Image

root=Path('build/swiss')
tour=Path('build-earth/swiss/ultra/shared')
views=[
    ('matterhorn','Matterhorn','The northeast face',None),
    ('zurichfield','Zürich Airport','The terminal and crossing runways',1),
    ('kloten','Runway 16','Night approach',3),
    ('zurich','Lake Zürich','Old Town and the Limmat',4),
    ('zurich','Zürich after dark','Along the waterfront',6),
    ('lucerne','Lake Lucerne','The skyline of Pilatus',7),
    ('lauterbrunnen','Lauterbrunnen','South through the valley',8),
    ('eiger','The Eiger','North face',None),
    ('aletsch','Aletsch Glacier','The ice stream',None),
    ('gotthard','Gotthard Pass','The Tremola hairpins',None),
    ('tremola','Old Tremola road','At road level',None),
    ('furkaroad','Furka Pass','At road level',None),
    ('matterhorn','Across the Italian frontier','Looking south above the Matterhorn',18),
    ('zurichfield','Back to Kloten','Sunset arrival',15),
]
cards=[]
for i,(entry,title,subtitle,frame) in enumerate(views):
    path=root/(entry+'.rgba') if frame is None else tour/(str(30*frame)+'.rgba')
    image=Image.frombytes('RGBA',(1440,900) if frame is None else (1280,720),path.read_bytes()).convert('RGB')
    file=entry+'.png' if frame is None else 'tour-'+str(frame)+'.png'
    image.save(root/file)
    cards.append(f'<article><a href="{file}"><img alt="{escape(title)}" src="{file}"></a>'
                 f'<section><small>{i+1:02d} &nbsp;/&nbsp; {escape(subtitle)}</small><h2>{escape(title)}</h2>'
                 f'<code>--entry {entry}</code></section></article>')
(root/'index.html').write_text("""<!doctype html><html lang=en><meta charset=utf-8>
<meta name=viewport content="width=device-width, initial-scale=1"><title>Zürich and the Swiss Alps · Sim2027</title>
<style>
body{background:#0d1922;color:#eff5f6;font:16px/1.5 system-ui;margin:4vw auto;max-width:1500px;padding:0 4vw}
small{color:#a7c5cf;letter-spacing:.13em;text-transform:uppercase;font-size:.74rem}
header small{border-left:12px solid #e45448;padding-left:12px}
h1,h2{letter-spacing:-.04em;line-height:1.1;margin:.2em 0 .4em}
h1{font-size:clamp(2.25rem,5vw,5rem)}h2{font-size:clamp(1.5rem,2.4vw,2.1rem)}
p,footer{color:#bad0da}main{display:grid;grid-template-columns:1fr 1fr;gap:2vw;margin:3vw 0}
article{background:#162832;min-width:0}img{display:block;width:100%;height:auto}
section{padding:1.3rem}code{color:#ade8d7;font-size:.92rem}a{color:inherit}footer{font-size:.9rem}
@media(max-width:760px){main{grid-template-columns:1fr;gap:1rem}}
</style><header><small>Sim2027 &nbsp; / &nbsp; Shared Earth</small><h1>Zürich and the Swiss Alps</h1>
<p>Open any capture at full resolution. Use the entry IDs to visit these places in the simulator. Tour cameras and lighting vary.</p></header>
<main>"""+''.join(cards)+"""</main><footer>Simulator captures · SWISSIMAGE © Federal Office of Topography swisstopo · Contains modified Copernicus Sentinel data (2023) · Copernicus WorldDEM-30 · © OpenStreetMap contributors · HydroLAKES
<br><a href="../../manuals/user/Switzerland.md">Coverage and source credits</a></footer></html>""", encoding='utf8')
