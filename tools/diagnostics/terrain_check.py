"""Run after Sim2027.exe --terrain-sweep. These thresholds apply to the fixed test routes only."""
import sys
from pathlib import Path
import numpy as np

def measure(folder):
    def load(route, i):
        return np.memmap(folder / f'{route}{i}.rgba', dtype=np.uint8, mode='r', shape=(720,1280,4))
    print(folder)
    ok=True
    for route in ('climb','strafe'):
        # Segment the illuminated ridge from the clear blue sky.
        rows=[]
        for i in range(49):
            band=load(route,i)[250:410,:,:3].astype(np.int16)
            terrain=(band[:,:,2]-band[:,:,0])<85
            if not terrain.any(axis=0).all():
                raise ValueError('Skyline outside test band')
            rows.append(terrain.argmax(axis=0))
        steps=np.diff(rows,axis=0)
        reversals=np.sum(steps<0)
        jumps=np.sum(abs(steps)>1)
        print(route,'upward steps',reversals,'jumps >1 px',jumps,'max px',abs(steps).max())
        if route=='climb': ok &= reversals<50
        ok &= jumps<50
    # The taxi route looks down at a smooth light apron. Count thin,
    # high-contrast discontinuities between adjacent horizontal pixels.
    edges=[]
    for i in range(49):
        red=load('taxi',i)[:,:,0].astype(np.int16)
        edges.append(np.sum(abs(np.diff(red,axis=1))>8))
    print('taxi abrupt edges',sum(edges),'worst frame',max(edges))
    return ok and max(edges)<50

if __name__=='__main__':
    sys.exit(0 if measure(Path(sys.argv[1] if len(sys.argv)>1 else 'build/sweep')) else 1)
