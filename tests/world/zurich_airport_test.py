"""Offline checks for Zürich's supplied airport and the cooked TXY2 pages."""
from pathlib import Path
import json
import math
import struct
import sys
import unittest
from xml.etree import ElementTree as ET

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/"tools/scenery"))
from zurich_airport import ROOT, profile


def ends(strip):
    return np.array([[float(strip.find(tag).get(key)) for key in ("Lon", "Lat")]
                     for tag in ("Start", "End")])


def levels(strip):
    controls = strip.find("Profile")
    return [float(strip.find("Start").get("Elevation")),
            *(float(controls.get(k)) for k in ("Quarter", "Mid", "ThreeQuarter")),
            float(strip.find("End").get("Elevation"))]


class ZurichAirport(unittest.TestCase):
    def test_runway_dimensions_and_approaches(self):
        strips = ET.parse(ROOT/"Airport.xml").findall("Runway")
        self.assertEqual(len(strips), 3)
        approaches = {}
        for runway in strips:
            start, end = runway.get("Start"), runway.get("End")
            self.assertEqual((int(start)-int(end))%36, 18)
            length = {"16": 3700, "14": 3300, "10": 2500}[start]
            a, b = ends(runway)
            phi = math.radians((a[1]+b[1])/2)
            q = math.sqrt(1-.00669437999*math.sin(phi)**2)
            scale = [math.radians(6378137)*math.cos(phi)/q, math.radians(6335439.327)/q**3]
            self.assertAlmostEqual(np.linalg.norm((b-a)*scale), length, places=2)
            grade = profile(levels(runway), np.linspace(0, 1, length+1))
            self.assertLess(np.max(abs(np.diff(grade))), .015)
            for tag in ("Start","End"):
                node = runway.find(tag)
                if node.get("Approach"):
                    approaches[runway.get(tag)] = float(node.get("Slope"))
        self.assertEqual(approaches, {"14": 3., "16": 3., "28": 3.3, "34": 3.3})

    def test_crossing(self):
        first, _, second = ET.parse(ROOT/"Airport.xml").findall("Runway")
        a, b = ends(first)
        c, d = ends(second)
        u, v = np.linalg.solve(np.column_stack((b-a,c-d)), c-a)
        self.assertAlmostEqual(profile(levels(first),u), profile(levels(second),v), places=1)
        # Cross the 16/34 crown on 10/28 in metre steps, including both
        # 43 m verge blends where the lower-priority profile takes over.
        phase = np.linspace(0, 1, 2501)
        delta = (c+phase[:,None]*(d-c)-a)*[75400,111180]
        axis = (b-a)*[75400,111180]
        axis /= np.linalg.norm(axis)
        across = abs(delta @ [-axis[1],axis[0]])
        half = float(first.get("Width"))/2
        crown = float(first.get("Crown"))
        edge = half+float(first.get("Shoulder"))
        t = np.clip((across-edge-7)/43, 0, 1)
        weight = t*t*(3-2*t)
        drop = crown*(np.minimum(across,half)**2/half+2*np.maximum(across-half,0))
        priority = profile(levels(first),delta @ axis/3700)-drop
        road = priority*(1-weight)+profile(levels(second),phase)*weight
        self.assertLess(np.max(abs(np.diff(road))), .025)

    def test_pavement(self):
        data = (ROOT/"Ground.bin").read_bytes()
        header = struct.Struct("<4sIII2d3f")
        magic, line_bytes, w, h, x, y, east, north, datum = header.unpack_from(data)
        self.assertEqual(magic,b"TXY2")
        self.assertTrue(0 < w <= 8192 and 0 < h <= 8192 and w%32 == h%32 == 0)
        lines = np.frombuffer(data, "<f4", count=line_bytes//4, offset=header.size).reshape(-1,4)
        pages = lines[:w*h//1024]
        self.assertLessEqual(np.max(pages[:,1]),1024)
        self.assertLessEqual(np.max(pages[:,0]+pages[:,1]),len(lines))
        self.assertTrue(np.any(lines[:,0] < 0), "No hold markings")
        at = header.size+line_bytes
        heights = np.frombuffer(data,"<i2",count=w*h//32,offset=at).reshape(-1,2)
        self.assertTrue(np.all(abs(datum+heights[:,0]/200-425) < 15))
        runs = np.frombuffer(data,"<u2",offset=at+heights.nbytes).reshape(-1,2)
        self.assertEqual(int(runs[:,0].sum()),w*h)
        mask = np.repeat(runs[:,1],runs[:,0]).reshape(h,w)
        self.assertGreater(np.count_nonzero(mask >> 8), 100000)
        coords = [pt for kind,width,name,area,pts in json.loads((ROOT/"Layout.json").read_text())
                  if kind=="taxiway" and area!="yes" for pt in pts]
        self.assertGreater(len(coords), 500)
        ix, iy = ((np.array(coords)-[x,y])*[east,-north]).astype(int).T
        self.assertTrue(np.all((mask[iy,ix]&255)>=128))
        self.assertIn("\n6 ",(ROOT/"Scenery.txt").read_text())


if __name__ == "__main__":
    unittest.main()
