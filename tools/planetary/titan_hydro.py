"""Cook Titan's southern Ligeia shoreline and lower Vid drainage reconstruction.

Plate carree, true scale 74.9 N. Texel (1152,1152) = 116 E, 74.9 N;
128 m spacing, north up. Signed horizontal distance to water in metres.
"""
from pathlib import Path
import struct
import zipfile
import numpy as np

N = 2304
scale = np.pi * 2574730 / 180
metres = scale * np.array([np.cos(np.radians(74.9)), -1])
origin = np.array([116, 74.9])
limit = 30000
distance = np.full((N, N), limit, dtype='f')
axis = (np.arange(N) - N//2) * 128


def reach(points, radius, island=False, blend=0):
    """Union rounded segments in projected metres. Islands remove liquid."""
    path = (np.asarray(points)-origin)*metres
    for a, b in zip(path, path[1:]):
        pad = limit + radius
        i, j = np.searchsorted(axis, np.minimum(a, b)-pad)
        k, l = np.searchsorted(axis, np.maximum(a, b)+pad)
        x, y = axis[None, i:k]-a[0], axis[j:l, None]-a[1]
        dx, dy = b-a
        f = np.clip((x*dx+y*dy)/max(1, dx*dx+dy*dy), 0, 1)
        d = np.sqrt((x-dx*f)**2+(y-dy*f)**2)-radius
        block = distance[j:l, i:k]
        if island:
            np.maximum(block, -d, out=block)
        elif blend:
            # Smooth union at reconstructed embayments. Keep distances
            # intact outside the blend band and away from the coastline.
            overlap = np.maximum(0, blend-np.abs(block-d))
            weight = np.clip(2-np.abs(np.minimum(block,d))/blend, 0, 1)
            block[:] = np.minimum(block,d) - weight*overlap**2/(4*blend)
        else:
            np.minimum(block, d, out=block)


def miller():
    with zipfile.ZipFile('build/titan-channels.zip') as source:
        raw = source.read('global_channels.shp')
    offset = 100
    while offset < len(raw):
        size = struct.unpack_from('>i', raw, offset+4)[0]*2
        offset += 8
        if struct.unpack_from('<i', raw, offset)[0] == 3:
            parts, n = struct.unpack_from('<ii', raw, offset+36)
            indices = list(struct.unpack_from(f'<{parts}i', raw, offset+44))+[n]
            pts = np.frombuffer(raw, '<f8', 2*n, offset+44+4*parts).reshape(n, 2)
            for a, b in zip(indices, indices[1:]):
                if b-a > 1:
                    yield pts[a:b] * (180/(np.pi*2575000)) + [180, 0]
        offset += size


# Identify the mapped stream by connected endpoint coordinates, independent
# of the ordering of records in the source shapefile. Widths are illustrative.
trunk = [(114.41286,74.26044), (114.66054,74.20546), (115.15509,74.10341),
         (116.20342,73.92125), (116.25073,73.88046), (117.13379,73.48728),
         (117.50553,73.20350), (117.61819,73.12408), (117.81106,73.09204),
         (117.91174,73.06455)]
forks = [(115.34123,73.95211), (115.51721,73.91297), (116.59335,73.86840),
         (114.57125,73.88785)]
traces = {}
for line in miller():
    a, b = tuple(line[0].round(5)), tuple(line[-1].round(5))
    if a in trunk[:-1] and b in trunk:
        reach(line, 315)
        traces[a] = line
    elif a in trunk[:-1]+forks:
        reach(line, 165)
assert len(traces) == len(trunk)-1, 'unexpected Miller Vid geometry'

# Illustrative flooded inlet, embayments, headlands and islands seaward
# of the mapped terminus. No measured shoreline or depth is implied.
reach([(114.41286,74.26044),(114.20,74.32),(114.25,74.37)], 460)
reach([(114.25,74.37),(114.11,74.43),(113.67,74.47)], 1050)
reach([(113.67,74.47),(113.16,74.51),(112.83,74.70)], 2120)
reach([(112.83,74.70),(113.05,74.82),(112.36,75.1)], 4500)
reach([(111.78,75.28),(114.5,75.52)], 11000)
reach([(111.1,75.7),(115.6,75.92)], 24500)
reach([(110.8,76.39),(120.5,76.43)], 37100)
reach([(118.2,75.83),(120.1,75.38)], 8900)
reach([(112.62,74.80),(111.53,74.65)], 1560, blend=3200)
reach([(111.53,74.65),(111.25,74.5)], 900)
reach([(114.11,74.43),(114.73,74.47)], 410)
reach([(113.27,74.60),(113.64,74.7)], 880)
# Break up straight illustrative banks before subtracting the islands.
# Leave the Miller reaches and the narrow river mouth untouched.
x = axis[None,:]
for j in range(0, N, 64):
    y = axis[j:j+64,None]
    wet = distance[j:j+64]
    weight = np.clip((.35*scale-y)/6200, 0, 1)*np.clip(2-np.abs(wet)/1100, 0, 1)
    wet += weight*(135*np.sin(x/1370+y/770)*np.cos(y/1420-x/880)
                   + 53*np.sin(x/370-y/290) + 24*np.cos(x/155+y/196))

reach([(112.8,74.75),(112.71,74.78)], 590, True)
reach([(112.42,75.12),(112.07,75.2)], 1860, True)
reach([(116.0,76.32),(116.96,76.23)], 4900, True)

# Guard band keeps dry global depressions out of the liquid datum.
assert min(distance[[0,-1],:].min(), distance[:,[0,-1]].min()) > 24000
# Verify an uninterrupted route with clearance for sub-grid bank variation,
# through the mapped channel and around both illustrative islands.
outlet = [trunk[0], (114.20,74.32), (114.25,74.37), (114.11,74.43),
          (113.67,74.47), (113.16,74.51), (112.83,74.70), (113.05,74.82),
          (112.41,74.99), (112.01,75.09), (111.84,75.20), (111.78,75.28),
          (111.10,75.70)]
route = np.vstack([traces[a][::-1] for a in reversed(trunk[:-1])] + [outlet])
for a, b in zip(route, route[1:]):
    count = 2+int(np.linalg.norm((a-b)*metres)/32)
    pixels = (np.linspace(a,b,count)-origin)*metres/128 + N//2
    x, y = pixels.T.round().astype(int)
    assert distance[y,x].max() < -200, f'interrupted channel at {a}'
output = Path('data/orbit/TitanHydro.bin')
with output.open('wb') as f:
    f.write(struct.pack('<8sII', b'THYDRO01', N, 128))
    np.rint(distance.clip(-limit, limit)).astype('<i2').tofile(f)
print(output, 'Miller trunk reaches', len(traces))
