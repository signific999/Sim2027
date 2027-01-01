"""Measure the colour step on mountain faces along the geometric horizon.

Run Sim2027.exe --earth-renderer shared --earth-route tests/world/eiger-horizon.txt ultra
then python tests/world/eiger_horizon_test.py build-earth/phase5/ultra/shared
"""
from pathlib import Path
import sys
import numpy as np


def horizon_step(image, altitude, pitch):
    # Match the replay camera's vertical tangent and sea-level sphere.
    rows, cols = image.shape[:2]
    y, x = np.ogrid[:rows, :cols]
    v = (1 - (2*y+1)/rows)*.62
    u = (2*x+1-cols)*.62/rows
    p = np.radians(pitch)
    elevation = (np.sin(p)+v*np.cos(p))/np.sqrt(1+u*u+v*v)
    horizon = -np.sqrt(altitude*(2*6378137+altitude))/(6378137+altitude)
    line = (elevation < horizon).argmax(axis=0)
    assert line.min() > 4 and line.max() < rows-5
    # Suppress the natural gradient of terrain and count coherent changes
    # across the curved line, allowing for subpixel projection differences.
    strip = image[line+np.arange(-4,4)[:,None],np.arange(cols),:3].astype(float)
    differences = np.diff(strip,axis=0).mean(axis=1)
    return differences[2:5].sum(axis=0) - .75*(differences[:2]+differences[-2:]).sum(axis=0)


if __name__ == '__main__':
    route = Path(__file__).with_name('eiger-horizon.txt')
    steps = []
    for i, row in enumerate(route.read_text().splitlines()):
        name, _, _, altitude, _, pitch, *_ = row.split()
        frame = np.fromfile(Path(sys.argv[1])/f'{i}.rgba','u1').reshape(720,1280,4)
        assert frame[:,:,:3].std() > 5, 'Empty capture'
        step = horizon_step(frame,float(altitude),float(pitch))
        print(name,step.round(2))
        steps.append(abs(step).max())
    assert max(steps)<4, 'Coherent horizon seam across foreground terrain'
