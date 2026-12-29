"""Download public late-summer base imagery and the airport/downtown NAIP pair."""
import sys
sys.path.insert(0,'deps/python')
import requests
from pathlib import Path

def fetch(url,name):
    dest=Path('data')/name
    if dest.exists(): return
    if name.endswith('.tif'):
        from concurrent.futures import ThreadPoolExecutor
        size=int(requests.head(url,timeout=40).headers['Content-Length'])
        print(name,size,flush=True)
        tmp=dest.with_suffix('.ranges')
        blocksize=8*1024**2
        with tmp.open('wb') as f:
            f.truncate(size)
        def part(start):
            end=min(size,start+blocksize)-1
            for retry in range(4):
                try:
                    r=requests.get(url,headers={'Range':f'bytes={start}-{end}'},timeout=90)
                    if r.status_code!=206 or len(r.content)!=end-start+1:
                        raise RuntimeError((name,r.status_code))
                    with tmp.open('r+b') as f:
                        f.seek(start)
                        f.write(r.content)
                    return
                except (requests.RequestException,RuntimeError):
                    if retry==3: raise RuntimeError(f'{name}: range {start} failed') from None
        with ThreadPoolExecutor(8) as pool:
            list(pool.map(part,range(0,size,blocksize)))
        tmp.replace(dest)
        return
    with requests.get(url,stream=True,timeout=120) as r:
        if r.status_code!=200: raise RuntimeError((name,r.status_code))
        tmp=dest.with_suffix('.part')
        with tmp.open('wb') as f:
            for block in r.iter_content(1024*1024):
                f.write(block)
        tmp.replace(dest)
        print(name,dest.stat().st_size,flush=True)

if __name__=='__main__':
    fetch('https://assets.science.nasa.gov/content/dam/science/esd/eo/images/bmng/bmng-base/august/world.200408.3x21600x10800.jpg','august.jpg')
    fetch('https://assets.science.nasa.gov/content/dam/science/esd/eo/images/bmng/bmng-base/august/world.200408.3x21600x21600.A1.jpg','america.jpg')
    for side in ['se','sw']:
        if Path('data/'+side+'.tif').exists():continue
        item='ut_m_4011109_'+side+'_12_060_20240707'
        url='https://planetarycomputer.microsoft.com/api/stac/v1/collections/naip/items/'+item
        response=requests.get(url,params={'collection':'naip'},timeout=45)
        response.raise_for_status()
        asset=response.json()['assets']['image']['href']
        signed=requests.get('https://planetarycomputer.microsoft.com/api/sas/v1/sign',params={'href':asset},timeout=45)
        signed.raise_for_status()
        fetch(signed.json()['href'],side+'.tif')
