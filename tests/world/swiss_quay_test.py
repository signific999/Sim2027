"""Check both connected driving surfaces at the Bahnhofstrasse river bank."""
import argparse
import sys
import unittest
from pathlib import Path

from swiss_bridges_test import fixtures, flyover
from swiss_quay import Survey, River, layouts, alignment, sample_line, profile, np


ROOT=Path('data')


class QuayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        layout=next(l for l in layouts() if Path(l[-1]).name=='oberland')
        cls.s=Survey(layout,ROOT,Path('data/surveys/switzerland.dem'))
        cls.river=River(Path('data/surveys/interlaken.riv'),cls.s)
        cls.path=alignment(cls.s)
        mesh=np.vstack(list(fixtures(ROOT/layout[-1]/'roadside.bin')))
        mesh=mesh[np.linalg.norm(mesh[:,0,:2]-cls.path[-1],axis=1)<55]
        cls.deck=mesh[mesh[:,0,3]==20]
        cls.wall=mesh[mesh[:,0,3]==24]

    def check_lane(self,xy,limit):
        valid,wet,water,depth=self.river.sample(xy)
        self.assertTrue(valid.all())
        h=profile(self.s,xy)[0]
        # The dry probe is valid only on the unblended road surface.
        self.assertTrue((depth[~wet]>=-.001).all())
        for i,pt in enumerate(xy):
            z=flyover(self.deck,pt,580.)
            if wet[i]:
                self.assertIsNotNone(z)
                self.assertGreater(z,water[i]+.8)
                self.assertIsNone(flyover(self.deck,pt,water[i]))
            if z is not None:h[i]=z
        self.assertLess(np.max(abs(np.diff(h))/np.linalg.norm(np.diff(xy,axis=0),axis=1)),limit)
        return int(wet.sum())

    def test_service_wheel_paths(self):
        for offset in [-1.6,-1.2,0,1.2,1.6]:
            wet=0
            for a,b in zip(self.path,self.path[1:]):
                d=b-a
                xy=sample_line(np.array([a,b]),.1)+offset*d[::-1]*[1,-1]/np.linalg.norm(d)
                wet+=self.check_lane(xy,.15)
            if offset==-1.6:self.assertGreater(wet,150)

    def test_secondary_opening(self):
        # Across the opening west of the service entrance, all wheel paths
        # must remain supported over the real river. Keep both banks dry.
        d=self.path[-1]-self.path[-2]
        d/=np.linalg.norm(d)
        for lateral in (-1.6,0,1.6):
            line=self.path[-1]+np.arange(-18.5,7.51,.1)[:,None]*d[::-1]*[1,-1]-d*lateral
            self.assertGreater(self.check_lane(line,.15 if lateral==0 else .21),60)

    def test_wall(self):
        # Exposed quay tops are sealed to the deck above the channel.
        vertical=self.wall[np.linalg.norm(self.wall[:,0,:2]-self.path[0],axis=1)<42]
        vertical=vertical[vertical[:,2,2]-vertical[:,1,2]>3]
        self.assertGreater(len(vertical),20)
        abutments={tuple(v) for v in self.deck[:,:,:3].reshape(-1,3)}
        for a,b,c in vertical:
            np.testing.assert_equal(b[:2],c[:2])
            self.assertIn(tuple(c[:3]),abutments)


if __name__=='__main__':
    p=argparse.ArgumentParser(add_help=False)
    p.add_argument('--root',type=Path,default=ROOT)
    args,rest=p.parse_known_args()
    ROOT=args.root
    unittest.main(argv=[sys.argv[0],*rest])
