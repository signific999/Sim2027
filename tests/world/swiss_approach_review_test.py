"""Small tests for the bridge-near review, independent of OSM assets."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools/diagnostics'))
from swiss_approach_review import nearby, np, relation, route_lengths, sh


class ApproachReview(unittest.TestCase):
    def test_screen_uses_run_maximum_and_reported_distance(self):
        def make(d,g):
            return dict(nearest_deck_end_m=d,run_max_grade_pct=g)
        accept=make('75','15.01')
        rows=[make('','20'),make('75.1','20'),make('1','15'),accept]
        self.assertEqual(nearby(rows),[accept])

    def test_distance_minimum_and_bound(self):
        graph={1:[(2,100),(3,10)],3:[(2,5)],2:[(4,136)]}
        self.assertEqual(route_lengths(graph,{1}),{1:0,2:15,3:10})

    def test_overpass_is_not_a_shared_junction(self):
        reports=[('Bridge',3,[[0,0,20],[100,0,20]])]
        tagged=[('Bridge',[1,2],sh.LineString([[5,0],[95,0]]),({},10))]
        deck=sh.STRtree([sh.box(0,-3,100,3)])
        def check(nodes,x,edges):
            xy=np.array([[x,-10],[x,10]])
            return relation(np.array([x,5]),nodes,xy,np.array([0,20]),
                            reports,tagged,edges,deck)
        self.assertEqual(check([3,4],10,{})['connection'],'overlap')
        self.assertEqual(check([3,4],120,{})['connection'],'nearby')
        self.assertEqual(check([1,3],5,{})['connection'],'direct')
        via=check([3,4],120,{2:[(4,28)]})
        self.assertEqual((via['connection'],via['network_m']),('linked',33.))


if __name__=='__main__':
    unittest.main()
