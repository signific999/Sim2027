"""Extract Provo airfield and downtown footprints from Geofabrik utah-latest.osm.pbf."""
from pathlib import Path
import sys,json,re
sys.path[:0]=['build/taxi-tools','deps/python']
import osmium
from collections import Counter

folder=Path('airports/KPVU')
folder.mkdir(exist_ok=True)
layouts=[]
sets={k:[] for k in ('Buildings','Provo','SaltLake')}
class Utah(osmium.SimpleHandler):
    def way(self,w):
        air=w.tags.get('aeroway')
        building=w.tags.get('building')
        if not building and air not in ('taxiway','taxilane','apron'):return
        if not w.nodes or not w.nodes[0].location.valid():return
        x,y=w.nodes[0].lon,w.nodes[0].lat
        site='SaltLake' if -111.91<x< -111.87 and 40.74<y<40.785 else 'Provo' if -111.756<x< -111.62 and 40.188<y<40.268 else None
        if not site:return
        pts=[[p.lon,p.lat] for p in w.nodes if p.location.valid()]
        if site=='Provo' and x< -111.705 and 40.201<y<40.235:
            site='Buildings'
            if air in ('taxiway','taxilane','apron'):
                width=w.tags.get('width','')
                if not re.fullmatch(r'\d+(\.\d+)?',width):width=''
                layouts.append([air,width,w.tags.get('ref',''),w.tags.get('area',''),pts])
        if building and building!='no' and len(pts)>3 and pts[0]==pts[-1]:
            props={'kind':building,'height':w.tags.get('height'),'levels':w.tags.get('building:levels')}
            sets[site].append(dict(type='Feature',properties=props,geometry=dict(type='Polygon',coordinates=[pts])))
Utah().apply_file('build/utah.osm.pbf',locations=True,idx='flex_mem')
print(Counter(x[0] for x in layouts))
(folder/'Layout.json').write_text(json.dumps(layouts,separators=(',',':')))
for key,features in sets.items():
    print(key,len(features))
    dest=folder if key=='Buildings' else Path('build')
    (dest/(key+'.geojson')).write_text(json.dumps(dict(type='FeatureCollection',features=features),separators=(',',':')))
