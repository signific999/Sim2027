"""Rebuild the Provo inset using the same nominal resolution and color transfer as KSLC."""
from cook import p,mosaic,rio
import sys
sys.path.insert(0,'build/hi-tools')
from hawaii import compress
def color(name,rgb):
    with (p/name).open('wb') as out:
        compress(rgb,out,9)
from blend import aerial
from imagery import fetch
import requests

tiles={7:'4011151_nw_12_060_20240708',3:'4011151_ne_12_060_20240709',
       8:'4011143_sw_12_060_20240708',5:'4011143_se_12_060_20240709'}
for key,tile in tiles.items():
    name=f'pvu{key}.tif'
    if (p/name).exists():continue
    href='https://naipeuwest.blob.core.windows.net/naip/v002/ut/2024/ut_060cm_2024/40111/m_'+tile+'.tif'
    signed=requests.get('https://planetarycomputer.microsoft.com/api/sas/v1/sign',params={'href':href},timeout=45)
    signed.raise_for_status()
    fetch(signed.json()['href'],name)
aerial(p,mosaic,color,rio,[f'pvu{i}' for i in tiles],(-111.746,40.196,-111.630,40.256),'provo.bc7')
