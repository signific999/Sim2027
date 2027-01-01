"""Read Swiss RDS1 tiles as Atlas::flyover does, using the road grade at the ends."""
from pathlib import Path
import argparse
import json
import struct
import sys
import unittest

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools/scenery'))
from swiss_bridges import CACHE, River, Survey, layouts, clearance

SOURCE=DEST=Path('data')
REPORTS=CACHE
RIVER=ONLY=None


def selected():
    for layout in layouts():
        if ONLY is None or ONLY==Path(layout[-1]).name:yield layout


def fixtures(path):
    with path.open('rb') as f:
        tag,cuts,walks,count=struct.unpack('<4sIII',f.read(16))
        if (tag,cuts,walks)!=(b'RDS1',0,0) or not 0<=count<=4096:
            raise ValueError('Not a Swiss deck file')
        for _ in range(count):
            x,y,n=struct.unpack('<iiI',f.read(12))
            if n>65536:raise ValueError('Deck tile overflow')
            arr=np.frombuffer(f.read(n*48),'<f4').reshape(n,3,4)
            yield arr.astype(float)
        if f.read():raise ValueError('Trailing data')


def flyover(faces,p,alt):
    a,b,c=faces.transpose(1,0,2)
    bx,by=(b-a)[:,:2].T
    cx,cy=(c-a)[:,:2].T
    dx,dy=(p-a[:,:2]).T
    det=bx*cy-by*cx
    u,v=(dx*cy-dy*cx)/det,(bx*dy-by*dx)/det
    height=a[:,2]+u*(b[:,2]-a[:,2])+v*(c[:,2]-a[:,2])
    hit=height[(u>=-.00001)&(v>=-.00001)&(u+v<=1.00001)&(alt>=height-1.1)]
    return hit[0] if len(hit) else None


class BridgeTests(unittest.TestCase):
    def test_guardrails(self):
        total=0
        for layout in selected():
            survey=Survey(layout,SOURCE)
            for tile in fixtures(DEST/layout[-1]/'roadside.bin'):
                rails=tile[(tile[:,0,3]==22)&(tile[:,2,3]==0)]
                if not len(rails):continue
                total+=len(rails)
                xy=rails[:,:2,:2].reshape(-1,2)
                self.assertFalse(survey.water(xy)[0].any())
                np.testing.assert_allclose(survey.grade(xy)+.51,rails[:,:2,2].ravel(),atol=.003)
                self.assertTrue((rails[:,2,2]-rails[:,1,2]>.25).all())
                self.assertTrue((abs(rails[:,0,:2]-rails[:,1,:2]).sum(axis=1)<12).all())
                for a,b,_ in rails:
                    edge=clearance(survey,a[:2],b[:2])
                    self.assertGreaterEqual(edge,.245)
                    self.assertLessEqual(edge,3.505)
        if ONLY!='zermatt':self.assertGreater(total,0)

    def test_surface(self):
        for layout in selected():
            city=Path(layout[-1]).name
            survey=Survey(layout,SOURCE)
            tiles=list(fixtures(DEST/layout[-1]/'roadside.bin'))
            if city=='zermatt' and not tiles:continue
            mesh=np.concatenate(tiles)
            deck=mesh[mesh[:,0,3]==20]
            if city=='zermatt' and not len(deck):continue
            self.assertLess(np.max(abs(deck[:,0:1,:2]-deck[:,1:,:2]).sum(axis=(1,2))),32)
            self.assertTrue((deck[:,1,3]>6).all())
            self.assertTrue(np.isfinite(deck).all())
            stations=json.loads((REPORTS/(city+'-spans.json')).read_text())
            self.assertTrue(stations)
            if city in ('zurich','lucerne'):
                self.assertIn('Quaibrücke' if city=='zurich' else 'Seebrücke', {r[0] for r in stations})
            for name,width,rows in stations:
                p=np.array(rows)
                ends=p[[0,-1]]
                np.testing.assert_allclose(survey.grade(ends[:,:2]),ends[:,2],atol=.001)
                direction=np.diff(p,axis=0)
                self.assertLess(np.max(abs(direction[:,2])/np.linalg.norm(direction[:,:2],axis=1)),.156)
                # Midpoints avoid numerical ambiguity exactly on the final
                # boundary, which uses float32 vertices on both CPU and GPU.
                sample=(p[:-1]+p[1:])/2
                near=deck[(abs(deck[:,0,:2]-p[:, :2].mean(axis=0))<np.ptp(p[:,:2],axis=0)+20).all(axis=1)]
                for x,y,z in sample:
                    h=flyover(near,[x,y],1e6)
                    self.assertIsNotNone(h,(name,x,y))
                    self.assertAlmostEqual(h,z,delta=.003,msg=name)
                    self.assertIsNone(flyover(near,[x,y],h-2),name)

    def test_river_decks(self):
        if RIVER is None or ONLY not in (None,'oberland'):
            self.skipTest('Supply --river for refined Oberland crossing checks')
        layout=next(row for row in selected() if Path(row[-1]).name=='oberland')
        survey=Survey(layout,SOURCE)
        river=River(RIVER,survey)
        saved=np.array([[7.86514482586,46.6901843174]])
        valid,wet,level,depth=river.sample((saved-survey.origin)*survey.scale)
        self.assertTrue(valid[0] and wet[0] and depth[0]>0)
        wrapped=river.sample((saved+[360,0]-survey.origin)*survey.scale)
        np.testing.assert_allclose(wrapped,(valid,wet,level,depth),atol=.0001)
        outside=np.array([[70.,70.]])
        np.testing.assert_allclose(river.water(outside),survey.water(outside))
        mesh=np.concatenate(list(fixtures(DEST/layout[-1]/'roadside.bin')))
        if SOURCE!=DEST:
            from collections import Counter
            original=np.concatenate(list(fixtures(SOURCE/layout[-1]/'roadside.bin')))
            self.assertFalse(Counter(t.tobytes() for t in original)-Counter(t.tobytes() for t in mesh))
        deck=mesh[mesh[:,0,3]==20]
        stations=json.loads((REPORTS/'oberland-spans.json').read_text())
        required={'Aegertenstrasse','Mattenstrasse','Goldswil-Viadukt'}
        for name,width,rows in stations:
            if name not in required:continue
            path=np.array(rows)[:,:2]
            valid,wet,z,_=river.sample(path)
            self.assertGreaterEqual(np.count_nonzero(valid&wet),3)
            for xy,level in zip(path[valid&wet],z[valid&wet]):
                top=flyover(deck,xy,1e6)
                self.assertIsNotNone(top,name)
                self.assertGreaterEqual(top-level,.8,name)
                self.assertIsNone(flyover(deck,xy,top-2),name)
            required.remove(name)
        self.assertFalse(required)

    def test_south_approach_to_hoheweg(self):
        if RIVER is None or ONLY not in (None,'oberland'):
            self.skipTest('Requires refined Oberland crossing')
        from swiss_cities import sample_line
        layout=next(row for row in selected() if Path(row[-1]).name=='oberland')
        survey=Survey(layout,SOURCE)
        car=(np.array([7.865233311406289,46.69001584584221])-survey.origin)*survey.scale
        mesh=np.concatenate(list(fixtures(DEST/layout[-1]/'roadside.bin')))
        deck=mesh[(mesh[:,0,3]==20)&(np.linalg.norm(mesh[:,0,:2]-car,axis=1)<25)]
        self.assertAlmostEqual(flyover(deck,car,563.77),563.20135,delta=.05)
        # Independent map stations through the entire residential continuation.
        path=np.array([[7.865181,46.6900579],[7.8652116,46.6899319],
            [7.8652243,46.6898201],[7.8652239,46.6897275],[7.8652252,46.6896775],
            [7.865229,46.6896497],[7.8652379,46.6896262],[7.8652624,46.6895844],
            [7.8652853,46.689554],[7.8653126,46.6895272],[7.86536,46.6894842]])
        track=sample_line((path-survey.origin)*survey.scale,.25)
        tangent=np.gradient(track,axis=0)
        normal=tangent[:,::-1]*[1,-1]/np.linalg.norm(tangent,axis=1)[:,None]
        tracks=[]
        for offset in (-2,0,2):
            xy=track+normal*offset
            z=survey.grade(xy)
            self.assertTrue(np.isfinite(z).all())
            for i,pt in enumerate(xy):
                h=flyover(deck,pt,580.)
                if h is not None:z[i]=h
            slope=np.diff(z)/np.linalg.norm(np.diff(xy,axis=0),axis=1)
            self.assertLess(abs(slope).max(),.16)
            tracks.append(z)
        self.assertLess(abs(tracks[0]-tracks[2]).max()/4,.06)

    def test_brienzstrasse_approach(self):
        if RIVER is None or ONLY not in (None,'oberland'):
            self.skipTest('Supply --river for refined Oberland crossing checks')
        from collections import Counter
        layout=next(row for row in selected() if Path(row[-1]).name=='oberland')
        survey=Survey(layout,SOURCE)
        river=River(RIVER,survey)
        car=(np.array([7.865049958414527,46.69052175203184])-survey.origin)*survey.scale
        stations=json.loads((REPORTS/'oberland-spans.json').read_text())
        path=next(np.array(rows) for name,_,rows in stations if name=='Brienzstrasse'
                  and np.min(np.linalg.norm(np.array(rows)[:,:2]-car,axis=1))<10)
        if path[0,1]>path[-1,1]:path=path[::-1]
        mesh=np.concatenate(list(fixtures(DEST/layout[-1]/'roadside.bin')))
        mesh=mesh[np.linalg.norm(mesh[:,0,:2]-car,axis=1)<75]
        deck=mesh[mesh[:,0,3]==20]
        self.assertAlmostEqual(flyover(deck,car,567.5373),566.9907,delta=.01)
        # Follow the approach across the waterline, deck end and dry road.
        axis=path[-1,:2]-path[-2,:2]
        axis/=np.linalg.norm(axis)
        for lateral in (-2.,0.,2.):
            start=path[-1,:2]+lateral*axis[::-1]*[1,-1]
            offsets=np.arange(-15.,5.01,.25)
            points=start+axis*offsets[:,None]
            valid,wet,z,_=river.sample(points)
            self.assertTrue(valid.all() and wet[0] and not wet[-1])
            support=survey.grade(points)
            for i,pt in enumerate(points):
                contact=flyover(deck,pt,568.)
                if wet[i]:
                    self.assertIsNotNone(contact)
                    self.assertGreater(contact-z[i],1.2)
                if contact is not None:support[i]=contact
            self.assertLess(np.max(abs(np.diff(support))),.04)
        # Each outer edge must have a parapet or a solid vertical fascia.
        def edge(a,b):
            return tuple(sorted((tuple(a[:2]),tuple(b[:2]))))
        edges=Counter(edge(tri[k],tri[k-1]) for tri in deck for k in range(3))
        sides={edge(a,b) for a,b,c in mesh if a[3] in (23,24) and c[3]==0
               and np.array_equal(b[:2],c[:2]) and c[2]-b[2]>.7}
        self.assertFalse({e for e,n in edges.items() if n==1}-sides)


if __name__=='__main__':
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--source',type=Path,default=SOURCE)
    parser.add_argument('--dest',type=Path,default=DEST)
    parser.add_argument('--reports',type=Path,default=REPORTS)
    parser.add_argument('--river',type=Path)
    parser.add_argument('--only',choices=[Path(row[-1]).name for row in layouts()])
    args,rest=parser.parse_known_args()
    SOURCE,DEST=args.source,args.dest
    REPORTS,RIVER,ONLY=args.reports,args.river,args.only
    unittest.main(argv=[sys.argv[0],*rest])
