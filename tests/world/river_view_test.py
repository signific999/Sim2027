r"""Check the Brienzstrasse saved-view replay against the mapped waterline.

    .\build\Release\Sim2027.exe --earth-renderer shared --earth-route tests/world/river-view.txt ultra
    python tests/world/river_view_test.py build-earth/phase5/ultra/shared

The colour checks are specific to this daytime replay. They complement
the bank-height, depth and bridge contact checks in swiss_rivers_test.py.
"""
import csv
from pathlib import Path
import struct
import sys

import numpy as np


def shore_distance(x, y, camera):
    """Back-project the pixels to the survey's water elevation, in metres."""
    lon, lat, altitude, yaw, pitch, zoom = camera
    yaw, pitch, latitude = np.radians([yaw, pitch, lat])
    q = np.sqrt(1 - .00669437999 * np.sin(latitude)**2)
    east_scale = np.pi / 180 * 6378137 * np.cos(latitude) / q
    north_scale = np.pi / 180 * 6335439.327 / q**3
    right = (x + .5 - 640) * .62 / (360 * zoom)
    up = (360 - y - .5) * .62 / (360 * zoom)
    forward = np.cos(pitch) - up * np.sin(pitch)
    down = -np.sin(pitch) - up * np.cos(pitch)
    east = (forward * np.sin(yaw) + right * np.cos(yaw)) / east_scale
    north = (forward * np.cos(yaw) - right * np.sin(yaw)) / north_scale

    path = Path('data/surveys/interlaken.riv')
    with path.open('rb') as src:
        tag, w, h, _, west, top, sx, sy = struct.unpack('<4siii4d', src.read(48))
    assert (tag,w,h) == (b'RIV1',2048,2048)
    grid = np.memmap(path, '<i2', 'r', offset=48, shape=(3,h,w))
    # This short reach is nearly level. Iterate from the level under
    # the bridge, allowing for the slight fall in the downstream channel.
    level = 561.25
    for _ in range(3):
        t = (altitude - level) / down
        u = (lon - west + east*t) * sx
        v = (top - lat - north*t) * sy
        i, j = u.astype(int), v.astype(int)
        assert ((i>=0) & (j>=0) & (i<w-1) & (j<h-1)).all()
        a, b = u-i, v-j
        z, d = ((1-b)*((1-a)*grid[:2,j,i] + a*grid[:2,j,i+1]) +
                b*((1-a)*grid[:2,j+1,i] + a*grid[:2,j+1,i+1]))
        valid = abs(z/16 - 561.25) < 1
        level = np.where(valid, z/16, 561.25)
    return np.where(valid, d/10, np.nan)


def check_view(root):
    route = Path(__file__).with_name('river-view.txt')
    fields = next(line.split() for line in route.read_text().splitlines()
                  if line and not line.startswith('#'))
    camera = np.array([float(fields[i]) for i in (1,2,3,4,5,7)])
    # The masks below exclude trees, piers, the parapet and distant sky.
    np.testing.assert_allclose(camera,[7.865702615,46.690448164,574.4916573,
                                       -80.6652362,-7.8483655,1],rtol=0,atol=1e-6)
    with (root/'frames.csv').open(newline='') as source:
        row = next(csv.DictReader(source))
    assert row['case']==fields[0] and row['capture']=='2' and row['wet']=='1'
    np.testing.assert_allclose([float(row[k]) for k in ('lon','lat','alt','zoom')],
                               camera[[0,1,2,5]], rtol=0, atol=1e-6)
    rgb = np.fromfile(root/'0.rgba','u1').reshape(720,1280,4)[:,:,:3].astype(np.int16)
    r,g,b = rgb.transpose(2,0,1)
    blue = (b-r>12) & (g-r>7) & (b>=g-4)
    # Reflected trees shift the water toward teal. Require both green
    # and blue above red, excluding green foliage and neutral bank gravel.
    teal = (b-r>12) & (g-r>12) & (g>b+4) & (g<=b+15)
    water_colour = blue | teal
    y,x = np.ogrid[:720,:1280]
    banks = {
        'south': (x>70) & (x<350) & (y>323) & (y<409-.102*x),
        'north downstream': (x>457) & (x<565) & (y>301) & (y<348),
        'north near bridge': (x>567) & (x<733) & (y>401) & (y<467),
    }
    failed = []
    for name, mask in banks.items():
        rows, cols = np.nonzero(mask)
        shore = shore_distance(cols, rows, camera)
        # Ignore a cell of uncertainty at the interpolated boundary.
        dry, wet = shore < -2, shore > 3
        assert min(dry.sum(),wet.sum())>1000, 'Insufficient shoreline samples'
        outside = water_colour[mask][dry].mean()
        inside = water_colour[mask][wet].mean()
        print(f'{name}: water-like pixels on land {outside:.1%}, in channel {inside:.1%}')
        if outside>.08 or inside<.70:
            failed.append(name)
    # Keep the road visible along the deck and through the near abutment.
    neutral = (np.ptp(rgb,axis=2)<12) & (g>45)
    # The forest casts a blue-grey shadow across the far landing. Keep
    # its low green excess distinct from either water colour above.
    shade = (r>=32)&(r<65)&(g-r>=3)&(g-r<=6)&(b-g>=5)&(b-g<=10)
    for name,lo,hi in [('deck',10,590),('approach',590,725)]:
        strip = (x>lo) & (x<hi) & (abs(y-430+.104*x)<2)
        pavement = neutral if name=='deck' else neutral | shade
        visible = pavement[strip].mean()
        print(f'{name}: visible pavement {visible:.1%}')
        if visible<.95:
            failed.append(name)
    assert not failed, 'Inspect Brienzstrasse replay: ' + ', '.join(failed)


if __name__ == '__main__':
    check_view(Path(sys.argv[1]))
