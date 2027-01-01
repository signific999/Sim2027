"""Offline public service selection, terminal lighting and packed output."""
import struct
import sys
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools/scenery'))
from hawaii_streets import Hints, key
import streetlights
import street_pages


class HawaiiStreets(unittest.TestCase):
    def setUp(self):
        self.hints = Hints()
        self.layout = ('', -158, 21, 103700, 110800, 3328, 3328)
        self.way = ['service', False, '', '', '', '', '0',
                    [[1, -157.99, 21.005], [2, -157.94, 21.005]]]
        self.tmp = TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)

    def lamps(self):
        streetlights.cook(self.layout, self.hints.select([self.way]),
                          hints=self.hints, output=self.root)
        return list(struct.iter_unpack('<II', (self.root/'streetlights.bin').read_bytes()))

    def test_public_connectors(self):
        self.assertEqual(list(self.hints.select([self.way])), [])
        self.way[5] = 'asphalt'
        self.assertEqual(list(self.hints.select([self.way]))[0][0], 'unclassified')
        self.hints.excluded.add(key((2,1)))
        self.assertEqual(list(self.hints.select([self.way])), [])

    def test_proximity_and_lit_override(self):
        self.hints.terminal(-157.99,21.005)
        lamps = self.lamps()
        self.assertGreater(len(lamps),10)
        self.assertLess(max(x for x,_ in lamps)*.3125, 2650)
        self.hints.lit[key((2,1))] = False
        self.assertEqual(self.lamps(), [])
        self.hints.lit[key((2,1))] = True
        self.assertGreater(len(self.lamps()),len(lamps))
        self.assertEqual(self.lamps(),self.lamps())

    def test_unpaved_connectors_not_promoted(self):
        self.hints.terminal(-157.99,21.005)
        for surface in ('grass','dirt','unpaved','rock','gravel'):
            self.way[5] = surface
            self.assertEqual(self.lamps(), [])

    def test_page_budget_and_layout(self):
        self.hints.terminal(-157.99,21.005)
        layout = (*self.layout[-2:], *self.layout[1:-2], '')
        street_pages.cook(layout,self.hints.select([self.way]),output=self.root)
        size = (self.root/'street-pages.bin').stat().st_size
        self.assertGreater(size,512*1024)
        self.assertEqual(size%8192,0)
        self.assertLessEqual(size,16*1024*1024)


if __name__ == '__main__':
    unittest.main()
