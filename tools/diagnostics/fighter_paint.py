"""Verify the default fighter paints and each F-14 livery from the native cache.

Run from the project root after a Release build and the three exterior cooks.
"""
from pathlib import Path
import re
import subprocess

from PIL import Image


def inspect(definition, slots, livery=None, *, normal=False):
    command = ['build/Release/Sim2027.exe', '--check-vehicle', 'vehicles/' + definition]
    if livery:
        command.extend(['--livery', livery])
    result = subprocess.run(command, check=True, text=True, capture_output=True)
    cache = Path(re.search(r'cache "([^"]+)"', result.stdout)[1])
    index = (cache / 'index.txt').read_text().splitlines()
    count = int(index[0].split()[2])
    if normal:
        assert int(index[count + 1]) >= 1, (definition, 'missing airframe normal')
        assert tuple(map(int, index[count + 2].split())) == (4096, 4096, 10)
        # The BC5 stream has 16 bytes per 4x4 block at every stored level.
        assert (cache / 'normal0.rg').stat().st_size == sum((4096 >> i)**2 for i in range(10))
    for slot, (w, h) in slots.items():
        assert slot < count
        actual = tuple(map(int, index[slot + 1].split()))
        assert actual == (w, h, 10), (definition, slot, actual)
        size = sum(4 * (w >> level) * (h >> level) for level in range(10))
        assert (cache / f'paint{slot}.rgba').stat().st_size == size
    total = sum(p.stat().st_size for pattern in ('paint*.rgba', 'normal*.rg') for p in cache.glob(pattern))
    print(definition, livery or 'default', f'{total / 2**20:.1f} MiB of cooked textures')
    return cache


def main():
    large, medium = (4096, 4096), (2048, 2048)
    inspect('F16/f-16.veh', {0: large, 5: medium}, normal=True)
    inspect('F15D/f15c_all.veh', {11: large, 12: medium, 13: medium}, normal=True)
    sheets = {8: 'topbottom2', 9: 'side2', 10: 'side1', 12: 'topbottom1'}
    slots = {slot: large for slot in sheets}
    slots[7] = (2048, 1024)
    for choice in (None, 'redrippers', 'swordmen'):
        folder = Path('vehicles/F14B/liveries') / (choice or 'checkmates')
        cache = inspect('F14B/F14Bv6.veh', slots, choice)
        for slot, name in sheets.items():
            # All three folders use the same historical filenames.
            with Image.open(folder / f'{name}.checkmates.png') as image:
                with (cache / f'paint{slot}.rgba').open('rb') as cooked:
                    assert cooked.read(4096 * 4096 * 4) == image.convert('RGBA').tobytes(), (choice, name)


if __name__ == '__main__':
    main()
