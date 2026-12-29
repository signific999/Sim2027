"""Check image motion in the scanlines recorded by --runway-sweep."""
from pathlib import Path
import numpy as np


def motion(path):
    # Average 16 scanlines and RGB channels. A one-pixel leftward shift
    # should produce a temporal difference equal to the spatial gradient.
    frames = np.memmap(path, dtype='uint8', mode='r', shape=(161, 16, 640, 4))
    profiles = frames[:, :, :, :3].mean(axis=(1, 3))
    gradients = np.gradient(profiles, axis=1)[:-1]
    energy = (gradients**2).sum(axis=1)
    if energy.min() <= 1e-8:
        raise ValueError(f'No trackable detail in {path}')
    return (np.diff(profiles, axis=0) * gradients).sum(axis=1) / energy


if __name__ == '__main__':
    failed = False
    for route in [233, 3389, 5215, 3435, -3435, 9001]:
        shifts = motion(Path('build') / f'runway{route}.rgba')
        print(f'{route:5}   px/frame   min {shifts.min():.3f}   '
              f'median {np.median(shifts):.3f}   max {shifts.max():.3f}')
        if not np.all((shifts > .70) & (shifts < 1.30)):
            failed = True
    raise SystemExit(int(failed))
