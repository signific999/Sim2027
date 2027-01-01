"""Check RIV1 staging or a supplied .riv against the cooked Oberland decks.

    python tests/world/swiss_rivers_test.py build/swiss-rivers/interlaken.riv
"""
from pathlib import Path
import struct
import sys
import unittest

import numpy as np

from swiss_bridges_test import fixtures, layouts, flyover


PATCH = Path('build/swiss-rivers/interlaken.riv')
BRIENZSTRASSE = np.array([7.865144825862092, 46.69018431744305])


class RiverTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with PATCH.open('rb') as f:
            header = struct.unpack('<4siii4d',f.read(48))
        offset = 48+2048**2*6
        flags = header[3]
        if (header[:3] != (b'RIV1',2048,2048) or flags not in (0,1)
                or PATCH.stat().st_size!=offset+flags*512**2*4):
            raise ValueError('Bad RIV1 header or size')
        cls.origin = np.array(header[4:6])
        cls.scale = np.array([header[6],-header[7]])
        cls.grid = np.memmap(PATCH,dtype='<i2',mode='r',offset=48,shape=(3,2048,2048))
        cls.flow = np.memmap(PATCH,dtype='<i2',mode='r',offset=offset,shape=(2,512,512)) if flags else None

    def test_flow(self):
        if self.flow is None:
            self.skipTest('No optional drift planes')
        speed = np.hypot(*self.flow.astype(float))
        self.assertLess(speed.max(),126)
        self.assertGreater((speed>0).sum(),1000)
        # A drift post belongs to the centre of its 4x4 source footprint.
        # No spray over dry ground and no current on the perched lake.
        wet = self.grid[1].reshape(512,4,512,4)>0
        self.assertFalse(np.any((speed>0)&~wet.any(axis=(1,3))))
        perched = self.grid[0].reshape(512,4,512,4).max(axis=(1,3))>600*16
        self.assertTrue(perched.any())
        self.assertFalse(np.any(speed[perched]))
        # OSM way 81292140 carries the Aare westward below Brienzstrasse.
        # The crossing is at the intersection of four drift samples.
        vector = self.flow[:,255:257,255:257].mean(axis=(1,2))
        self.assertLess(vector[0],-35)
        self.assertLess(abs(vector[1]),35)

    def sample(self,xy):
        uv = (np.atleast_2d(xy)-self.origin)*self.scale
        i,j = np.floor(uv).astype(int).T
        u,v = uv.T-[i,j]
        valid = (i>=0)&(j>=0)&(i<2047)&(j<2047)
        i,j = i.clip(0,2046),j.clip(0,2046)
        values = np.zeros((3,len(i)))
        wet_distance,wet_depth,bank_weight=np.zeros_like(values)
        for y,by in enumerate([1-v,v]):
            for x,bx in enumerate([1-u,u]):
                post = self.grid[:,j+y,i+x]
                valid &= post[0]>0
                values += post*bx*by
                wet=post[1]>0
                wet_distance+=np.maximum(post[1],0)*bx*by
                wet_depth+=post[2]*wet*bx*by
                bank_weight+=(~wet)*bx*by
        values[2]=np.where(values[1]>0,
            np.maximum(2,wet_depth*values[1]/np.maximum(.001,wet_distance)),
            (values[2]-wet_depth)/np.maximum(.0001,bank_weight))
        values[:,~valid] = np.nan
        return values/np.array([[16],[10],[100]])

    def test_mixed_bank_taps(self):
        # The saved car is just inside the north bank, on the raised deck.
        xy=np.array([7.865049958414527,46.69052175203184])
        _,distance,depth=self.sample(xy)
        self.assertTrue(0<distance[0]<.2 and .02<=depth[0]<.05)
        # Compare every mixed cell centre with the offline pier sampler.
        from swiss_bridges import River,Survey
        layout=next(l for l in layouts() if Path(l[-1]).name=='oberland')
        survey=Survey(layout,Path('data'))
        wet=self.grid[1]>0
        cells=np.lib.stride_tricks.sliding_window_view(wet,(2,2))
        y,x=np.nonzero(cells.any(axis=(2,3)) & ~cells.all(axis=(2,3)))
        points=self.origin+(np.c_[x,y]+[.37,.53])/self.scale
        valid,_,_,actual=River(PATCH,survey).sample((points-survey.origin)*survey.scale)
        self.assertGreater(valid.sum(),10000)
        np.testing.assert_allclose(actual[valid],self.sample(points)[2,valid],atol=1e-6)

    def test_planes(self):
        z,d,bed = self.grid
        absent = z==0
        wet = d>0
        self.assertTrue(absent.any() and wet.any() and (bed==-100).any())
        self.assertTrue(np.all((d[absent]==-32000)&(bed[absent]==0)))
        self.assertTrue(np.all((bed[wet]>0)&(bed[wet]<=1200)))
        self.assertTrue(np.all((bed[~wet]<=0)&(bed[~wet]>=-100)))
        self.assertTrue(np.all((z[wet]>550*16)&(z[wet]<620*16)))
        for a,b in ((0,1),(1,0)):
            adjacent = wet[:2048-a,:2048-b]&wet[a:,b:]
            step = z[:2048-a,:2048-b]-z[a:,b:]
            self.assertLessEqual(np.abs(step[adjacent]).max(),2)

    def test_banks(self):
        # Dry approach, southern bank, canal, northern bank, dry approach.
        offsets = np.array([-20,-14,-5,0,10,20,35,45,60])
        z,d,bed = self.sample(BRIENZSTRASSE+np.c_[np.zeros(len(offsets)),offsets/111160])
        np.testing.assert_allclose(z,561.25,atol=.4)
        np.testing.assert_array_equal(d>0,(offsets>=-5)&(offsets<=35))
        self.assertAlmostEqual(d[3],10.58,delta=.35)
        self.assertTrue(.1<bed[2]<bed[3]<bed[4]<6)
        self.assertEqual(bed[0],0)  # protected pavement
        self.assertEqual(bed[-1],0)

    def test_wooden_bridge_clearance(self):
        nx,ny,west,south,_,_,name = next(l for l in layouts() if Path(l[-1]).name=='oberland')
        # The mapped enclosure on Aegertenstrasse must not become a solid
        # building across the driving surface.
        x,y=((np.array([7.8830431,46.6729919])-[west,south])*16384).astype(int)
        mask=np.memmap(Path('data')/name/'building-mask.bin','u1','r',shape=(4*ny,nx//2))
        self.assertFalse(mask[y,x//8] & (128>>(x%8)))

    def test_cooked_decks(self):
        _,_,west,south,sx,sy,name = next(l for l in layouts() if Path(l[-1]).name=='oberland')
        tiles = np.concatenate(list(fixtures(Path('data')/name/'roadside.bin')))
        spans = tiles[tiles[:,0,3]==20]
        vertices = spans.reshape(-1,4)
        samples = np.vstack([vertices,spans.mean(axis=1)])
        z,d,_ = self.sample(samples[:,:2]/[sx,sy]+[west,south])
        over = d>0
        self.assertGreater(over.sum(),100)
        self.assertGreater(np.min(samples[over,2]-z[over]),.25)
        saved = (BRIENZSTRASSE-[west,south])*[sx,sy]
        self.assertGreater(flyover(spans,saved,600),self.sample(BRIENZSTRASSE)[0,0]+1)


if __name__ == '__main__':
    if len(sys.argv)>1 and sys.argv[1].endswith('.riv'):
        PATCH = Path(sys.argv.pop(1))
    unittest.main()
