import requests
def fetch(n,start,end):
 p=dict(format='text',COMMAND=str(n),CENTER="'500@699'",MAKE_EPHEM='YES',EPHEM_TYPE='VECTORS',START_TIME=start,STOP_TIME=end,STEP_SIZE="'1 h'",VEC_TABLE='2',REF_PLANE='FRAME',CSV_FORMAT='YES',OBJ_DATA='NO')
 r=requests.get("https://ssd.jpl.nasa.gov/api/horizons.api",params=p,timeout=90)
 r.raise_for_status()
 return r.text

from pathlib import Path
import numpy as np
dest=Path('data/orbit')
for n in range(601,607):
 out=dest/f'{n}.vec'
 if out.exists():continue
 s=fetch(n,'2025-01-01','2031-01-01')
 meta,_,data=s.partition('$$SOE')
 print(n,len(data),meta[280:490],flush=True)
 assert 'KM-S' in meta and 'ICRF' in meta and 'Saturn (699)' in meta
 rows=np.array([[float(x) for x in [p[0]]+p[2:8]] for p in (line.split(',') for line in data.split('$$EOE')[0].strip().splitlines())])
 assert rows.shape==(52585,7) and np.allclose(np.diff(rows[:,0]),1/24) and rows[0,0]==2460676.5
 rows[:,1:].astype('<f8').tofile(out)
 out.with_suffix('.txt').write_text(meta)

