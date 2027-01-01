"""Regression checks for installed 2 m water grids and their actual overlaps."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

sys.path.insert(0,'tools/terrain')
from swiss_rivers import SITES, layouts, limit_steps, np, support_below_decks
from swiss_bridges import River
from swiss_road_audit import deck_faces


class Profiles(unittest.TestCase):
    def test_disconnected_basin(self):
        levels=np.array([[557.5,560.,560.,0.,600.],[0.,0.,560.,0.,600.]])
        limit_steps(levels,levels>0)
        np.testing.assert_allclose(levels[0,:3],[557.5,557.625,557.75])
        self.assertEqual(levels[1,2],557.875)
        np.testing.assert_allclose(levels[:,4],600.)

    def test_bridge_return(self):
        points=np.array([[0,0],[1,1],[100,100]])
        deck=np.array([[0,0,412.]])
        z=support_below_decks(points,np.array([414.,410.,415.]),[(deck,5)])
        np.testing.assert_allclose(z,[411.4,410.,415.])


class Waterways(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.grids={}
        for name,(area,*_) in SITES.items():
            _,_,x,y,sx,sy,_=next(l for l in layouts() if Path(l[-1]).name==area)
            ref=SimpleNamespace(origin=np.array([x,y]),scale=np.array([sx,sy]))
            cls.grids[name]=River(Path('data/surveys')/(name+'.riv'),ref)

    def test_saved_delta(self):
        r=self.grids['thun-delta']
        p=([7.834949,46.670801]-r.survey.origin)*r.survey.scale
        valid,wet,h,depth=r.sample(p+np.array([[0,0],[0,-65],[0,-140]]))
        np.testing.assert_array_equal(wet,[True,False,True])
        self.assertTrue(valid[0] and valid[2])
        np.testing.assert_allclose(h[wet],557.5,atol=.25)
        self.assertTrue((depth[wet]>.25).all())

    def test_overlap(self):
        a=self.grids['interlaken']
        for key in ('thun-delta','brienz-inlet'):
            b=self.grids[key]
            delta=(b.origin-a.origin)*a.spacing
            np.testing.assert_allclose(delta,np.rint(delta),atol=1e-6)
            x,y=np.rint(delta).astype(int)
            j,i=np.ogrid[max(y,0):min(2048,2048+y),max(x,0):min(2048,2048+x)]
            def margin(i,j):
                return np.minimum(np.minimum(i,2047-i)/a.spacing[0],
                                  np.minimum(j,2047-j)/-a.spacing[1])
            near=np.abs(margin(i,j)-margin(i-x,j-y))<.0042
            u=a.data[:,j,i][:,near]
            v=b.data[:,j-y,i-x][:,near]
            np.testing.assert_array_equal(u[1]>0,v[1]>0)
            wet=u[1]>0
            self.assertGreater(wet.sum(),1000)
            self.assertLessEqual(np.max(abs(u[0,wet]-v[0,wet])),2)

    def test_decks(self):
        for key,r in self.grids.items():
            faces=deck_faces(Path('data/swiss')/SITES[key][0]/'roadside.bin')
            p=np.vstack([faces.reshape(-1,3),faces.mean(axis=1)])
            valid,wet,h,_=r.sample(p[:,:2])
            self.assertGreater(np.min((p[:,2]-h)[valid&wet]),.25,key)

    def test_delta_join(self):
        from swiss_bridges_test import flyover
        r=self.grids['thun-delta']
        p,q=(np.array([[7.8381905,46.6715816],[7.8385568,46.6713847]])-
             r.survey.origin)*r.survey.scale
        axis=(q-p)/np.linalg.norm(q-p)
        deck=deck_faces(Path('data/swiss/oberland/roadside.bin'))
        deck=deck[np.linalg.norm(deck[:,0,:2]-p,axis=1)<55]
        for offset in range(-4,5):
            xy=p+np.arange(-2.,43.,.25)[:,None]*axis+offset*axis[::-1]*[1,-1]
            valid,wet,level,_=r.sample(xy)
            heights=np.array([flyover(deck,x,1000) for x in xy],float)
            self.assertTrue(np.isfinite(heights).all())
            self.assertGreater(np.min((heights-level)[valid&wet]),1.)
            self.assertLess(np.max(abs(np.diff(heights)))/.25,.15)


if __name__=='__main__':
    unittest.main()
