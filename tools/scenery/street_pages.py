"""Cook sparse visual road pages from the same OSM extracts as streetlights.py.
Coordinates are quantized once on a region-wide 1/8 m lattice, then expressed
relative to each 64 m page. No edits to grade samples, barriers or routes.
Run from the Sim2027 root with an optional destination directory.
Use --hawaii to rebuild the islands alone with the matching Hawaii PBF.
"""
import gzip, json, math, re, struct, sys
from collections import defaultdict
from pathlib import Path

DEST = Path(next((arg for arg in sys.argv[1:] if not arg.startswith('--')), 'data'))
# Read the renderer's layouts to keep the origin, scale and extent identical.
LAYOUT = re.compile(r'\{(\d+),(\d+),([-\d.]+),([-\d.]+),(\d+),(\d+),"data/([^"]*)"}')
PACK = struct.Struct('<II')
MAJOR = {'motorway','trunk','primary','secondary','tertiary'}

def simplify(p, eps=.45):
    # Keep at most 45 cm of lateral deviation on curved sections.
    keep={0,len(p)-1}
    todo=[(0,len(p)-1)]
    while todo:
        a,b=todo.pop()
        if b<=a+1:continue
        x,y=p[a]
        dx,dy=p[b][0]-x,p[b][1]-y
        den=max(.0001,dx*dx+dy*dy)
        worst=eps*eps
        pivot=None
        for i in range(a+1,b):
            u,v=p[i][0]-x,p[i][1]-y
            t=min(1,max(0,(u*dx+v*dy)/den))
            d=(u-t*dx)**2+(v-t*dy)**2
            if d>worst:worst,pivot=d,i
        if pivot is not None:
            keep.add(pivot)
            todo.extend([(a,pivot),(pivot,b)])
    return [p[i] for i in sorted(keep)]

def cook(layout, ways, *, output=None, prefiltered=False, exclude=None):
    nx,ny,west,south,ex,nyScale,name=layout
    west,south,ex,nyScale=map(float,(west,south,ex,nyScale))
    width,height=int(nx)*ex/4096,int(ny)*nyScale/4096
    pages=defaultdict(list)
    km=0
    for kind,one,_,ref,lanes,surface,layer,pts in ways:
        if kind in ('service','road') or layer not in ('','0') or surface in ('dirt','gravel','unpaved','compacted','ground','sand','grass'):continue
        if not prefiltered and not any(west<=x<west+int(nx)/4096 and south<=y<south+int(ny)/4096 for _,x,y in pts):continue
        line=simplify([((x-west)*ex,(y-south)*nyScale) for _,x,y in pts])
        category=kind.split('_')[0]
        major=category in MAJOR
        pavement=2 if category in ('residential','living_street') else 3 if category in ('motorway','trunk') else int(major)
        count=max(1,min(6,int(lanes))) if lanes.isdigit() else (1 if one else 2)
        half=max(2.25 if one else 3.25,count*1.8+(.95 if major else .28))
        # Width in 1/4 m units, lane count, direction and road class.
        style=round(half*4)|(count<<6)|(int(one)<<9)|(pavement<<10)
        phase=0.
        for (x,y),(u,v) in zip(line,line[1:]):
            length=math.hypot(u-x,v-y)
            steps=max(1,math.ceil(length/72))
            for i in range(steps):
                a,b=round(8*(x+(u-x)*i/steps)),round(8*(y+(v-y)*i/steps))
                c,d=round(8*(x+(u-x)*(i+1)/steps)),round(8*(y+(v-y)*(i+1)/steps))
                if (a,b)==(c,d):continue
                pad=math.ceil(8*(half+5))
                start=((round(phase*16)%192)<<12)|style
                phase+=math.hypot(c-a,d-b)/8
                # The exclusion is convex. Retain crossing segments on both sides
                # so the stroke and dash phase agree at the coverage boundary.
                if exclude and exclude(a/8,b/8) and exclude(c/8,d/8):continue
                for j in range(max(0,(min(b,d)-pad)//512),min(math.ceil(height/64),(max(b,d)+pad)//512+1)):
                    for k in range(max(0,(min(a,c)-pad)//512),min(math.ceil(width/64),(max(a,c)+pad)//512+1)):
                        # Reject diagonal bounding-box corners outside the expanded page.
                        det=abs((k*512+256-a)*(d-b)-(j*512+256-b)*(c-a))
                        if det>(256+pad)*(abs(d-b)+abs(c-a)):continue
                        r=768-k*512
                        t=768-j*512
                        assert min(a+r,c+r,b+t,d+t)>=0 and max(a+r,c+r,b+t,d+t)<2048
                        pages[k,j].append((a+r|((b+t)<<11)|((start&1023)<<22),c+r|((d+t)<<11)|((start>>10)<<22)))
        km+=phase/1000
    # 256x256 directory. Each occupied 512 m square has 64 packed page headers.
    data=bytearray(256*256*8)
    for (x,y),items in sorted(pages.items()):
        directory=((y>>3)*256+(x>>3))*8
        block=struct.unpack_from('<I',data,directory)[0]
        if not block:
            block=len(data)//8
            PACK.pack_into(data,directory,block,0)
            data.extend(bytes(256))
        assert len(items)<256
        index=(y%8)*8+x%8
        struct.pack_into('<I',data,block*8+index*4,(len(data)//8)|(len(items)<<24))
        for item in items:data.extend(PACK.pack(*item))
    data.extend(bytes(-len(data)%8192))
    print(name or 'Utah',round(km),'km',len(pages),'pages',max(map(len,pages.values()),default=0),'max',len(data)/1048576,'MiB',flush=True)
    if len(data)>16*1048576:raise ValueError('Visual street budget exceeded')
    folder=(DEST if output is None else output)/name
    path=folder/'street-pages.bin'
    if pages or not prefiltered or path.exists():
        folder.mkdir(exist_ok=True,parents=True)
        path.write_bytes(data)

if __name__=='__main__':
    regions=LAYOUT.findall(Path('src/world/scenery/roads.h').read_text())
    assert len(regions)==6
    for pack,subset in [('utah',regions[:1]),('hawaii',regions[1:])]:
        if '--hawaii' in sys.argv and pack!='hawaii':continue
        with gzip.open('build/'+pack+'-roads.json.gz','rt') as source:
            ways=(json.loads(line) for line in source)
            if pack=='hawaii':
                from hawaii_streets import read_hints
                ways=list(read_hints().select(ways))
            for region in subset:cook(region,ways)
