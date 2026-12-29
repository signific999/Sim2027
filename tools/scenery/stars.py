"""Cook David Nash's HYG v4.1 for Sim2027. See catalog/NOTICE.md."""
import csv
import hashlib
import math
from pathlib import Path
import struct
from urllib.request import urlretrieve

source=Path('build/hyg.csv')
if not source.exists():
    source.parent.mkdir(exist_ok=True)
    urlretrieve('https://raw.githubusercontent.com/astronexus/HYG-Database/main/hyg/CURRENT/hygdata_v41.csv',source)
if hashlib.sha256(source.read_bytes()).hexdigest()!='d9f69fd86bbf90a4e4d52b4c5c53eacfa6dfc0bfdef85bfd94f095e0bebe4ebd':
    raise ValueError('Unexpected HYG release')
stars=[]
with source.open(encoding='utf8',newline='') as f:
    for r in csv.DictReader(f):
        if r['id']=='0':continue
        ra,dec=float(r['rarad']),float(r['decrad'])
        a,b=math.sin(ra),math.cos(ra)
        c,d=math.sin(dec),math.cos(dec)
        # pmRA is already scaled by cos(dec). Use tangent vectors at the poles.
        u,v=float(r['pmrarad'] or 0),float(r['pmdecrad'] or 0)
        bv=float(r['ci']) if r['ci'] else dict(O=-.3,B=-.16,A=.1,F=.4,G=.65,K=1.1,M=1.55).get(r['spect'][:1],.45)
        stars.append((b*d,a*d,c,float(r['mag']),-a*u-b*c*v,b*u-a*c*v,d*v,bv))
stars.sort(key=lambda row:row[3])
dest=Path('catalog/hyg.bin')
dest.parent.mkdir(exist_ok=True)
with dest.open('wb') as output:
    for row in stars:
        output.write(struct.pack('<8f',*row))
print(len(stars), 'stars, brightest',stars[0][3])
