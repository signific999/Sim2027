"""After Sim2027.exe --earth-renderer shared --earth-route tests/world/tremola-verge.txt ultra
run python tests/world/tremola_verge_test.py build-earth/phase5/ultra/shared
with Swiss imagery and ground scans installed.
"""
import csv
from pathlib import Path
import sys
import numpy as np

root = Path(sys.argv[1])
with (root/'frames.csv').open(newline='') as stream:
    rows = list(csv.DictReader(stream))
assert len(rows) == 13 and rows[10]['case'] == 'rail5'
assert all(int(row['windows']) and row['capture'] == '2' for row in rows)
# Left verge, excluding the guardrail and pavement. Detect isolated pixels
# with a large contrast against both neighbours in 8-bit display space.
rgb = np.fromfile(root/'10.rgba', np.uint8).reshape(720,1280,4)
value = rgb[300:680, :150, :3].mean(axis=2)
assert value.std() > 2, 'Missing verge detail'
residual = value[:,1:-1] - (value[:,:-2] + value[:,2:]) * .5
count = np.count_nonzero(abs(residual) > 18)
print('Tremola high-contrast pixels:', count)
assert count < 80, 'Check ground material transition at rail5'
