"""Cook deterministic simulated roadside lights from tools/scenery/roads.py's OSM caches."""
from pathlib import Path
import math,json,gzip,struct,sys
from collections import Counter
dest=Path(sys.argv[1] if len(sys.argv)>1 else 'data')
layouts=[('',-112.03125,40.1875,84900,111060,2816,2816),
 ('hawaii',-156.75,20.4375,104100,110800,3328,3328),
 ('hawaii/oahu',-158.375,21.125,103700,110800,3328,3328),
 ('hawaii/big',-156.0625,19.5,104850,110800,4608,2304),
 ('hawaii/kauai',-159.875,21.75,103200,110800,2560,2560),
 ('hawaii/molokai-lanai',-157.34375,20.625,104100,110800,2560,2560)]
def cook(layout,ways):
 name,w,s,ex,ny,nx,sy=layout
 width,height=ex*nx/4096,ny*sy/4096
 density=Counter()
 nodes=Counter()
 lines=[]
 for kind,one,_,ref,lanes,surf,layer,pts in ways:
  if kind in ('service','road') or layer not in ('','0') or surf in ('dirt','gravel','unpaved','compacted','ground'):continue
  if not any(w<=lon<w+nx/4096 and s<=lat<s+sy/4096 for _,lon,lat in pts):continue
  line=[(node,(lon-w)*ex,(lat-s)*ny) for node,lon,lat in pts]
  for j,(node,x,y) in enumerate(line):
   nodes[node]+=1 if j in (0,len(line)-1) else 2
   if kind in ('residential','living_street'):density[int(x//400),int(y//400)]+=1
  major=kind.split('_')[0] in ('motorway','trunk','primary','secondary','tertiary')
  count=min(6,max(1,int(lanes))) if lanes.isdigit() else (1 if one else 2)
  offset=max(3.25,count*1.8+(.95 if major else .28))+.85
  lines.append((line,major,offset,one))
 cells={}
 for line,major,offset,one in lines:
  spacing=43 if major else 78
  skip=(line[0][0]*2654435761%1009)/1009*spacing
  ordinal=0
  for (node,x,y),(_,tx,ty) in zip(line,line[1:]):
   dx,dy=tx-x,ty-y
   length=math.hypot(dx,dy)
   if length<.01:continue
   junction=nodes[node]>=3 and length>7
   candidates=[min(10,length*.65)] if junction else []
   while skip<length:
    if not junction or skip>30:candidates.append(skip)
    skip+=spacing
   skip-=length
   for t in candidates:
    ordinal+=1
    side=1 if one or ordinal%2 else -1
    a=x+(t*dx+side*offset*dy)/length
    b=y+(t*dy-side*offset*dx)/length
    if not (0<=a<width and 0<=b<height):continue
    ix,iy=int(a//400),int(b//400)
    urban=sum(density[ix+i,iy+j] for i in (-1,0,1) for j in (-1,0,1))
    if urban<24 and not (major and (urban>=6 or junction)):continue
    typ=3 if major and junction else 2 if major else 1 if junction else 0
    key=int(a//40),int(b//40)
    if key in cells and cells[key][0]>=typ:continue
    cells[key]=(typ,a,b,round(math.atan2(side*dx,-side*dy)*8/math.pi)%16)
 lamps=[]
 taken={}
 for typ,a,b,orientation in sorted(cells.values(),reverse=True):
  i,j=int(a//20),int(b//20)
  if any((u-a)**2+(v-b)**2<18**2 for x in range(i-1,i+2) for y in range(j-1,j+2) for u,v in taken.get((x,y),())):continue
  taken.setdefault((i,j),[]).append((a,b))
  lamps.append((a,b,typ,orientation))
 path=dest/name/'streetlights.bin'
 path.parent.mkdir(exist_ok=True,parents=True)
 with path.open('wb') as f:
  for a,b,t,n in lamps:f.write(struct.pack('<II',int(a*3.2),int(b*3.2)|(t<<24)|(n<<26)))
 pages=len({(int(x//320),int(y//320)) for x,y,_,_ in lamps})
 print(name,len(lamps),pages,1+pages/4096,'MiB',flush=True)
for area,regions in [('utah',layouts[:1]),('hawaii',layouts[1:])]:
 with gzip.open('build/'+area+'-roads.json.gz','rt') as f:
  ways=(json.loads(l) for l in f)
  if area=='hawaii':ways=list(ways)
  for region in regions:cook(region,ways)
