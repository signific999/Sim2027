"""Swiss dry-road header checks. Add --root data to run the map replay."""
import argparse
from pathlib import Path
import sys
import unittest

sys.path.insert(0,'tools/scenery')
import swiss_road_banks as banks
from swiss_road_banks import np, sh

ROOT=None


class RoadBanks(unittest.TestCase):
    def test_page_mask_and_existing_bits(self):
        page=np.zeros(32,dtype='<f4')
        page[7]=2
        banks.encode(page,np.ones(3,int),np.array([0,3,2]),np.array([0,3,1]))
        self.assertEqual(page[7],(1<<15)|(1<<6)|3)
        self.assertEqual(np.count_nonzero(page),1)
        i,j=np.mgrid[:4,:4].reshape(2,-1)
        banks.encode(page,np.ones(16,int),i,j)
        self.assertEqual(page[7],65535)

    def test_missing_and_conflicting_header(self):
        page=np.zeros(32,dtype='<f4')
        for key,value in [(0,0),(1,.5),(1,-1),(1,65536)]:
            page[7]=value
            with self.assertRaises(ValueError):
                banks.encode(page,np.array([key]),np.array([0]),np.array([1]))

    def test_dry_tracks_and_shore(self):
        if ROOT is None:self.skipTest('Supply --root with the masked Swiss pack')
        layout=next(l for l in banks.layouts() if Path(l[-1]).name=='lucerne')
        s=banks.Survey(layout,ROOT,Path('data/surveys/switzerland.dem'))
        paths=dict(banks.roads(s))
        water=banks.water_polygons(s,paths.values())
        for key,xy in paths.items():
            with self.subTest(way=key):
                ij,mask=banks.dry_posts(s,xy,water)
                cells=ij[mask]
                self.assertTrue(len(cells))
                self.assertTrue(np.all(sh.distance(sh.points(cells*s.scale/16384),water)>1))
                i,j=cells.T
                keys=s.pages[j//4,i//4]
                self.assertTrue(np.all(keys>0))
                self.assertTrue(np.all(s.data[keys*4+4+i%4+4*(j%4)]>0))
                p=banks.sample_line(xy,.1)
                t=np.gradient(p,axis=0)
                normal=t[:,::-1]*[1,-1]/np.linalg.norm(t,axis=1)[:,None]
                for offset in (0.,1.6,-1.6,3.,-3.):
                    q=p+offset*normal
                    x,y=np.floor(q*16384/s.scale+.5).astype(int).T
                    page=s.pages[y//4,x//4]
                    flags=s.data[page*4+3].astype(int)
                    dry=(page!=0)&((flags&(1<<((x&3)+4*(y&3))))!=0)
                    wet,level=s.water(q)
                    self.assertTrue(np.all((wet==0)|dry))
                    contact=banks.profile(s,q)[0]
                    self.assertTrue(np.all(contact[wet>0]>level[wet>0]))
                    if abs(offset)<=1.6:
                        self.assertLess(abs(np.diff(contact)).max(),.016)


if __name__=='__main__':
    parser=argparse.ArgumentParser(add_help=False)
    parser.add_argument('--root',type=Path)
    args,rest=parser.parse_known_args()
    ROOT=args.root
    unittest.main(argv=[sys.argv[0],*rest])
