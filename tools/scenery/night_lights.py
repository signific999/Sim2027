"""Cook NASA Black Marble 2016 grayscale into a linear emission texture."""
from pathlib import Path
from PIL import Image
from urllib.request import urlretrieve

source = Path('build/night.jpg')
if not source.exists():
    source.parent.mkdir(exist_ok=True)
    urlretrieve('https://assets.science.nasa.gov/content/dam/science/esd/eo/images/imagerecords/144000/144897/BlackMarble_2016_3km_gray.jpg', source)
Image.MAX_IMAGE_PIXELS = 100000000
with Image.open(source) as src:
    if src.size != (13500,6750):
        raise ValueError("Unexpected Black Marble projection")
    # Remove the JPEG noise floor, retaining smaller settlements.
    im=src.convert('L').point([round(255*(max(0,v-8)/247)**1.55) for v in range(256)])
    im=im.resize((8192,4096),Image.Resampling.LANCZOS)
    with Path('data/night.r8').open('wb') as output:
        for level in range(12):
            output.write(im.tobytes())
            im=im.resize((im.width//2,im.height//2),Image.Resampling.BOX)
