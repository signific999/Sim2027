"""Offline F-14B exterior texture cook. Run from the repository with Python, Pillow and NumPy."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import re
import xml.etree.ElementTree as ET

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
VEHICLE = ROOT / 'vehicles/F14B'
DEFINITION = VEHICLE / 'F14Bv6.veh'
SOURCE = VEHICLE / 'source/exterior'
WORK = ROOT / 'build/f14-exterior'
SHEETS = ('side1', 'side2', 'topbottom1', 'topbottom2')
PAINT = [Path(s + '.checkmates.png') for s in SHEETS]
COMMON = Path('common2.png')


def liveries():
    mesh = ET.parse(DEFINITION).find("./MeshList/XMLMeshLOD[@Filename='f14_b_24_blender_x4.fbx']")
    result = {n.get('Name'): Path(n.findtext('SourcePath').replace('\\', '/'))
              for n in mesh.findall('Liveries/Liveries/XMLMeshLivery')}
    if set(result) != {'checkmates', 'redrippers', 'swordmen'}:
        raise ValueError('Review the exterior mesh livery list before cooking')
    if any(path.parent != Path('liveries') for path in result.values()):
        raise ValueError('Expected local livery directories')
    return result


def preserve(path):
    source = SOURCE / path
    expected = (1024, 512) if path == COMMON else (1024, 1024)
    current = VEHICLE / path
    with Image.open(source if source.exists() else current) as im:
        if im.size != expected or im.mode != 'RGB':
            raise ValueError(f'Restore the original RGB {expected} master at {source}')
    if not source.exists():
        source.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(current, source)


def fastener_centres(master):
    """Find existing 4-pixel countersunk fasteners in the unmarked grey panel fields."""
    red = np.asarray(master)[:, :, 0]
    y, x = np.nonzero((red[474:690, 2:-2] >= 140) & (red[474:690, 2:-2] < 174))
    y += 474
    x += 2
    j, i = np.mgrid[-2:3, -2:3]
    samples = red[y[:, None, None] + j, x[:, None, None] + i].astype(float)
    keep = (samples.min((1, 2)) >= 139) & (samples.max((1, 2)) == 197)
    w = 197 - samples[keep]
    x, y = x[keep], y[keep]
    dx = (w*i).sum((1, 2)) / w.sum((1, 2))
    dy = (w*j).sum((1, 2)) / w.sum((1, 2))
    radius = np.hypot(i-dx[:, None, None], j-dy[:, None, None])
    # Reject strokes, corners, letters and lines that don't fit the source ring and centre.
    template = 54*np.exp(-((radius-1.76)/.56)**2) + 53*np.exp(-(radius/.78)**2)
    error = np.sqrt(((w-template)**2).mean((1, 2)))
    found = []
    for k in np.argsort(error):
        if error[k] >= 9:
            break
        cx = x[k] + .5 + dx[k]
        cy = y[k] + .5 + dy[k]
        if all((px-cx)**2 + (py-cy)**2 > 6 for px, py in found):
            found.append((cx, cy))
    return found


def refine_fasteners(pixels, centres):
    # Restore the machined rim and recessed centre within the original printed footprint.
    n = 0
    for cx, cy in centres:
        x, y = round(4*cx), round(4*cy)
        tile = pixels[y-11:y+11, x-11:x+11]
        # Other liveries sometimes paint insignia or a stripe over these locations.
        if tile.min() < 110 or tile.max() > 221 or np.ptp(tile, axis=2).max() > 14:
            continue
        j, i = np.mgrid[-11:11, -11:11] + .5
        r = np.hypot(i+x-4*cx, j+y-4*cy)
        edge = np.exp(-((r-7.05)/1.04)**2)
        recess = np.exp(-(r/1.72)**2)
        sheen = np.exp(-((r-5.65)/.81)**2)
        paint = np.median(tile[r > 10], axis=0)
        head = paint + (-78*edge - 69*recess + 8*sheen - 9)[..., None]
        blend = np.clip(9.8-r, 0, 1)[..., None]
        tile[:] = np.rint(head*blend + tile*(1-blend)).clip(0,255)
        n += 1
    return n


def cook(path, centres):
    with Image.open(SOURCE/path) as master:
        scale = 2 if path == COMMON else 4
        size = (master.width*scale, master.height*scale)
        # A monotone local colour bound prevents pale / black ringing along UV boundaries.
        low = master.filter(ImageFilter.MinFilter(3)).resize(size, Image.Resampling.NEAREST)
        high = master.filter(ImageFilter.MaxFilter(3)).resize(size, Image.Resampling.NEAREST)
        base = master.resize(size, Image.Resampling.LANCZOS)
        crisp = base.filter(ImageFilter.UnsharpMask(radius=scale*.48, percent=68, threshold=1))
        data = np.array(crisp)
        np.clip(data, np.asarray(low), np.asarray(high), out=data)
        del crisp, base, low, high
        count = refine_fasteners(data, centres)
        if path != COMMON:
            # Low amplitude, neutral coating grain in light paint only. Use the same pattern
            # on each UV chart across liveries. Retain dark stencils and coloured insignia.
            idx = SHEETS.index(path.name.split('.')[0])
            rng = np.random.default_rng(1400+idx)
            grain = rng.standard_normal((1024,1024), dtype=np.float32)
            grain = np.asarray(Image.fromarray(grain).resize(size, Image.Resampling.BICUBIC))
            for y in range(0, size[1], 128):
                tile = data[y:y+128]
                coating = np.clip((tile[:,:,0].astype('f')-150)/28, 0, 1)
                coating *= np.clip((17.-np.ptp(tile,axis=2))/6, 0, 1)
                fine = rng.standard_normal(coating.shape, dtype=np.float32)
                variation = np.clip(.82*fine + 1.3*grain[y:y+128], -4, 4) * coating
                tile[:] = np.rint(tile + variation[:,:,None]).clip(0,255)
        result = Image.fromarray(data)
        reduced = result.resize(master.size, Image.Resampling.BOX)
        error = np.abs(np.asarray(reduced,dtype='f')-np.asarray(master)).mean()
        if error > 4:
            raise ValueError(f'Excessive tonal change on {path}: {error:.3f}')
        target = WORK / 'staged' / path
        target.parent.mkdir(parents=True,exist_ok=True)
        result.save(target, compress_level=3)
        print(f'{path} {size}  fasteners {count}  mean 8-bit error {error:.3f}', flush=True)


def verify():
    """Verify actual WIC-decoded base pixels and slot selection, not just file names."""
    layers = liveries()
    caches = set()
    for name, folder in layers.items():
        log = subprocess.check_output([ROOT/'build/Release/Sim2027.exe', '--check-vehicle',
                                       DEFINITION.relative_to(ROOT), '--livery', name],
                                      cwd=ROOT, text=True)
        cache = ROOT / re.search(r'cache "([^"]+)"', log)[1]
        caches.add(cache.resolve())
        rows = (cache/'index.txt').read_text().splitlines()
        slots = {}
        for i in range(int(rows[0].split()[2])):
            w, h, levels = map(int, rows[i+1].split())
            if (w,h) in ((4096,4096), (2048,1024)) and levels == 10:
                with (cache/f'paint{i}.rgba').open('rb') as stream:
                    slots[i] = hashlib.sha256(stream.read(w*h*4)).digest()
        for path in [COMMON] + [folder/f for f in PAINT]:
            with Image.open(VEHICLE/path) as image:
                if image.size != ((2048, 1024) if path == COMMON else (4096, 4096)):
                    raise ValueError(f'Incorrect installed resolution: {path}')
                raw = hashlib.sha256(image.convert('RGBA').tobytes()).digest()
            matches = [i for i,p in slots.items() if p == raw]
            if len(matches) != 1:
                raise ValueError(f'Native livery mismatch: {path} {matches}')
            print(name, path.name, 'slot', matches[0])
            del slots[matches[0]]
    if len(caches) != len(layers):
        raise ValueError('Two livery variants unexpectedly shared a cache')
    for f in PAINT:
        if (VEHICLE/f).read_bytes() != (VEHICLE/layers['checkmates']/f).read_bytes():
            raise ValueError(f'Unexpected default fallback {f}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--install', action='store_true', help='recook, install and test the selected maps')
    mode.add_argument('--verify', action='store_true', help='check installed maps only')
    args = parser.parse_args()
    if args.verify:
        return verify()
    layers = liveries()
    paths = [COMMON] + [folder/f for folder in layers.values() for f in PAINT]
    for path in paths+PAINT:
        preserve(path)
    for f in PAINT:
        if (SOURCE/f).read_bytes() != (SOURCE/layers['checkmates']/f).read_bytes():
            raise ValueError(f'Unexpected independent fallback {f}')
    locations = {}
    for f in PAINT[:2]:
        with Image.open(SOURCE/f) as image:
            locations[f.name] = fastener_centres(image)
    for path in paths:
        cook(path, locations.get(path.name, ()))
    if args.install:
        for path in paths+PAINT:
            origin = layers['checkmates']/path if path in PAINT else path
            target = VEHICLE/path
            staged = WORK/'staged'/origin
            if not target.exists() or target.read_bytes() != staged.read_bytes():
                shutil.copyfile(staged, target)
        verify()


if __name__ == '__main__':
    main()
