"""Check Northern Utah imagery extents without calling USGS."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import sys
import unittest
from unittest.mock import patch
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/terrain"))
import northern_utah_imagery as imagery


class AirportInsets(unittest.TestCase):
    def test_insets_cover_ground_maps(self):
        for code in imagery.FIELDS:
            with self.subTest(code=code):
                w, h, x, y, dx, dy = imagery.frame(code, False)
                width, height, (west, north, east, south) = imagery.layout(code, False)
                self.assertEqual((width % 512, height % 512), (0, 0))
                self.assertAlmostEqual((east - west) * dx, width)
                self.assertAlmostEqual((north - south) * dy, height)
                self.assertGreaterEqual(min((x - west) * dx, (north - y) * dy,
                                            (east - x) * dx - w, (y - south) * dy - h), 127.999)
                if code in imagery.APPROACHES:
                    _, _, (left, top, right, bottom) = imagery.layout(code, True)
                    self.assertTrue(left < west < east < right and bottom < south < north < top)

    def test_installed_layers_match_cook(self):
        # The imagery itself is optional. If present, its placement must
        # still agree with the bundled ground geometry after a recook.
        for code in imagery.FIELDS:
            for approach in (False, True) if code in imagery.APPROACHES else (False,):
                name = code.lower() + ("-approach" if approach else "")
                layer = imagery.ROOT / (name + ".etile")
                if layer.is_file():
                    with self.subTest(layer=name):
                        meta = json.loads(layer.with_suffix(".json").read_text())
                        self.assertEqual(meta["priority"], 5 if approach else 10)
                        for real, expected in zip(meta["bounds"], imagery.layout(code, approach)[2], strict=True):
                            self.assertAlmostEqual(real, expected, places=9)

    def test_bad_extent_rejected_before_download(self):
        with patch.object(imagery, "frame", return_value=(512, 512, 179.999, 40, 84000, 111000)):
            with self.assertRaisesRegex(ValueError, "extent"):
                imagery.layout("test", False)

    def test_gateway_retry_preserves_pixel_edges(self):
        def fetch(w, h, west, north, east, south):
            if w == 512:
                raise imagery.requests.Timeout()
            self.assertEqual((w, h, east-west, north-south), (256, 256, 1, 1))
            return Image.new("RGB", (w,h), (int(west), int(north), 10)), "source"

        with TemporaryDirectory() as tmp, patch.object(imagery, "ROOT", Path(tmp)), \
                patch.object(imagery, "layout", return_value=(512, 512, (2, 8, 4, 6))), \
                patch.object(imagery, "download", side_effect=fetch), \
                patch.object(imagery, "STAGING", Path(tmp)):
            imagery.build("test")
            with Image.open(Path(tmp) / "USGS-NAIPPlus-TEST.png") as picture:
                for x in (255, 256):
                    for y in (255, 256):
                        self.assertEqual(picture.getpixel((x,y)), (2+x//256,8-y//256,10,255))
                self.assertEqual(picture.getpixel((0,0))[3], 0)


if __name__ == "__main__":
    unittest.main()
