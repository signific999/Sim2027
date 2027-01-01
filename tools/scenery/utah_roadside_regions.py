"""Cook roadside triangles after the supplemental Utah grade pages.

From the repository root, use --extract build/utah.osm.pbf to refresh the
mapped rails and mph limits. Sign positions are estimated along the right
shoulder. The RDS1 vertices use the parent Utah metre origin and the local
terrain's triangle diagonal. No bridge, tunnel, cut or walk edits.
"""
from pathlib import Path
import sys, json, math, re, struct, argparse
from collections import defaultdict
sys.path[:0] = ['build/taxi-tools','deps/python']
import numpy as np
from utah_road_regions import OUT, ORIGIN, SCALE, SIDE, TILE

CACHE = Path("build/utah-roadside-regions.json")
SIZE = TILE*SIDE


def extract(source,cache):
    import osmium
    lines = []
    class Features(osmium.SimpleHandler):
        def way(self,w):
            tags=w.tags
            if len(w.nodes)<2 or tags.get('layer','0') not in ('','0') or tags.get('tunnel','no')!='no' or tags.get('bridge','no')!='no':
                return
            if tags.get('barrier')=='guard_rail':
                speed=0
            elif tags.get('highway') in ('motorway','trunk','primary','secondary','tertiary'):
                mph=re.fullmatch(r'(\d+)\s*mph',tags.get('maxspeed',''))
                if not mph or not 15<=int(mph[1])<=85:return
                speed=int(mph[1])
            else:return
            pts=[(n.lon,n.lat) for n in w.nodes]
            if not any(-114.2<=x<=-111.05 and 39.5<=y<=42.1 for x,y in pts):return
            if tags.get('oneway')=='-1':pts.reverse()
            lines.append((speed,pts))
    Features().apply_file(str(source),locations=True,idx='flex_mem')
    cache.write_text(json.dumps(lines))
    return lines


class Ground:
    def __init__(self,root):
        self.maps = {}
        for row in (root/'index.txt').read_text().splitlines():
            if not row.strip() or row.startswith('#'):continue
            i,j=map(int,row.split())
            src=np.memmap(root/f'{i}_{j}'/'roads.bin','<u4','r')
            self.maps[i,j]=src[:SIDE*SIDE],src[SIDE*SIDE:].view('<f4')

    def page(self,x,y):
        if 0<=x<2816 and 0<=y<2816:return None
        entry=self.maps.get((x//SIDE,y//SIDE))
        if entry is None:return None
        directory,records=entry
        at=4*int(directory[(y%SIDE)*SIDE+x%SIDE])
        return records[at:] if at else None

    def height(self,p):
        # Same cell diagonal and float32 grade samples as roadGround in roads.hlsli.
        u,v=p*4/TILE
        x,y=math.floor(u),math.floor(v)
        u-=x
        v-=y
        def vertex(i,j):
            block=self.page(i//4,j//4)
            return float(block[4+i%4+4*(j%4)]) if block is not None else 0
        a,b=vertex(x+1,y),vertex(x,y+1)
        c=vertex(x+1,y+1) if u+v>1 else vertex(x,y)
        if min(a,b,c)<=0:return None
        return c+(a-c)*(1-v if u+v>1 else u)+(b-c)*(1-u if u+v>1 else v)

    def edge(self,p):
        # Chord records include a 4 m margin, enough to test pole clearance.
        x,y=np.floor(p/TILE).astype(int)
        block=self.page(x,y)
        if block is None or not block[0]:return math.inf
        count=int(block[0])
        seg=block[20:20+8*count].reshape(-1,8)
        d=p-seg[:,:2]
        v=seg[:,2:4]
        t=np.clip((d*v).sum(1)/(v*v).sum(1),0,1)
        q=d-t[:,None]*v
        return (np.hypot(q[:,0],q[:,1])-seg[:,4]).min()


def wall(tris,kind,a,b,bottom,top,value=0):
    x,y,z=a
    s,t,h=b
    tris.append((x,y,z+bottom,kind,s,t,h+bottom,value,s,t,h+top,0))
    tris.append((x,y,z+bottom,kind,s,t,h+top,value,x,y,z+top,1))


def post(tris,p,width,top):
    for offset in ((width,0,0),(0,width,0)):
        wall(tris,21,p-offset,p+offset,-.34,top)


def cook(root,features):
    ground=Ground(root)
    blocks=defaultdict(lambda:defaultdict(list))
    signs=set()
    def block(p):
        return blocks[tuple(np.floor(p/SIZE).astype(int))][tuple(np.floor(p/512).astype(int))]
    rails=0
    # Process all rails first so the native draw can split a block at
    # its first kind-25 face, including the sign's supporting posts.
    for speed,points in sorted(features,key=lambda entry:entry[0]):
        line=(np.array(points)-ORIGIN)*SCALE
        lengths=np.hypot(*np.diff(line,axis=0).T)
        distances=np.r_[0,lengths.cumsum()]
        if distances[-1]<1:continue
        if speed:
            # Speed limits are mapped. Physical sign locations are illustrative.
            # Choose the right shoulder and thin to one face per 600 m square.
            if distances[-1]<35:continue
            stations=np.arange(20.,distances[-1],1000.)
            for station in stations:
                i=np.searchsorted(distances,station,side='right')-1
                v=(line[i+1]-line[i])/lengths[i]
                p=line[i]+(station-distances[i])*v
                key=tuple(np.floor(p/600).astype(int))
                if key in signs:continue
                clearance=ground.edge(p)
                if not -20<clearance<-.5:continue
                h=ground.height(p)
                if h is None:continue
                right=v[::-1]*[1,-1]
                for shift in (1.8,2.6,3.4):
                    q=p+right*(shift-clearance)
                    gap=ground.edge(q)
                    if not 1.25<gap<4:continue
                    z=ground.height(q)
                    if z is None or abs(h-z)>1.6:continue
                    tris=block(q)
                    wall(tris,25,[*(q-right*.61),z],[*(q+right*.61),z],1.66,3.22,speed)
                    post(tris,np.r_[q,z],.05,2.2)
                    signs.add(key)
                    break
        else:
            # Follow mapped guardrail polylines. Reject unfitted terrain,
            # segments intruding onto a paved lane and large grade discontinuities.
            for i,length in enumerate(lengths):
                if length<.4:continue
                prev=None
                for q in np.linspace(line[i],line[i+1],math.ceil(length/4)+1):
                    z=ground.height(q)
                    if z is None or not .55<ground.edge(q)<4:
                        prev=None
                        continue
                    point=np.r_[q,z]
                    if prev is not None and abs(prev[2]-z)<.8 and ground.edge((prev[:2]+q)*.5)>.55:
                        tris=block(prev[:2])
                        wall(tris,22,prev,point,.51,.84)
                        post(tris,prev,.069,.8)
                        rails+=1
                    prev=point
    print(rails,'rail segments',len(signs),'signs')
    sizes=[]
    for (x,y),tiles in sorted(blocks.items()):
        dst=root/f'{x}_{y}'/'fixtures.bin'
        if (x,y) not in ground.maps:raise ValueError('Fixture without road tile')
        with dst.with_suffix('.building').open('wb') as stream:
            stream.write(struct.pack('<4sIII',b'RDS1',0,0,len(tiles)))
            for (a,b),tris in sorted(tiles.items()):
                stream.write(struct.pack('<iiI',a,b,len(tris)))
                stream.write(np.asarray(tris,'<f4').tobytes())
        dst.with_suffix('.building').replace(dst)
        sizes.append((dst.stat().st_size,sum(map(len,tiles.values())),len(tiles),dst.parent.name))
    print(len(sizes),'files',sum(v[0] for v in sizes),'bytes',max(sizes,default=None),'peak')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=OUT)
    parser.add_argument('--extract',type=Path)
    args=parser.parse_args()
    if args.extract or not CACHE.exists():
        features=extract(args.extract or Path("build/utah.osm.pbf"),CACHE)
    else:
        features=json.loads(CACHE.read_text())
    cook(args.output,features)
