# Earth temperature atlas

Sim2027 uses the [NOAA Physical Sciences Laboratory NCEP/NCAR Reanalysis 1](https://psl.noaa.gov/data/gridded/data.ncep.reanalysis.html) as an offline climate baseline. NCEP Reanalysis data provided by NOAA PSL, Boulder, Colorado, USA, from [their website](https://psl.noaa.gov/).

The primary fields are the 1991–2020 monthly climatologies of daily [minimum](https://downloads.psl.noaa.gov/Datasets/ncep.reanalysis.derived/surface_gauss/tmin.2m.mon.ltm.1991-2020.nc) and [maximum](https://downloads.psl.noaa.gov/Datasets/ncep.reanalysis.derived/surface_gauss/tmax.2m.mon.ltm.1991-2020.nc) air temperature at two metres above the model terrain. [Model surface heights](https://downloads.psl.noaa.gov/Datasets/ncep.reanalysis/surface_gauss/hgt.sfc.gauss.nc) give the reference elevation for each pair. A monthly low is an average of daily lows. These values describe a historical climate and cannot predict the weather on an individual day.

## Where the data apply

- Global coverage uses the native T62 Gaussian grid of 192 by 94 points, including oceans. The longitude spacing is 1.875 degrees and latitude spacing varies slightly. A single grid interval can span multiple cities and mountain ranges.
- Elevation is model geopotential height in metres, treated as approximate metres above mean sea level. Some surface heights are negative, including where the smoothed model topography falls below sea level. The atlas preserves these reference heights. The weather model can apply a lapse rate to the difference between the query altitude and the reference height. Subtracting the entire query altitude instead would count the atlas elevation twice.
- Local terrain, valley inversions, weather fronts, solar exposure and pavement temperature depend on separate simulation inputs. The source grid alone cannot resolve canyon shade, small islands, urban heating or individual lake breezes.
- Longitude increases eastward and wraps at 360 degrees. Spatial interpolation is bilinear across adjacent longitude and actual Gaussian latitude coordinates. Beyond the nearest polar row the latitude is clamped. The clock is UTC hours from 2026-06-21 00:00. The loader interpolates between calendar month midpoints, including December–January and leap years.

## Rebuilding and validating

Run these commands from the repository root with Python 3.12, NumPy, h5py and curl available.

```powershell
python tools/terrain/temperature_data.py
python tools/packaging/manifest.py --create
```

The cook caches the three NOAA downloads in `build/weather` and verifies each SHA-256 digest. If the upstream edition changes, review the source fields before updating the digests. The cooker rejects missing, misaligned and out-of-range values. It produces the 902,784-byte `data/temperature.bin` file. The manifest command also hashes the rest of the installed offline pack. Restart the application after updating the atlas. The runtime performs no downloads.

The file starts with ASCII `SIMTMP01`, followed by 94 ascending little-endian float32 latitudes. Rows run south to north, columns start at 0 degrees east and increase eastward. Each cell stores a signed little-endian int16 surface height in metres followed by 12 signed int16 pairs of low and high temperatures in hundredths of a degree Celsius, January first. There are no missing-value sentinels. A missing file, unsupported header, incorrect length or invalid cell disables the atlas and returns an invalid sample so the caller can use its fallback.

To exercise the loader separately, compile `tests/simulation/temperature_atlas_test.cpp` as C++20 and run the resulting program from the repository root. It checks January reference values, opposite seasons, model elevation, cyclic dates and longitudes, polar sampling, invalid queries and unavailable data.
