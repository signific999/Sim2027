# Titan terrain

The Titan extension adds Huygens channel, the equatorial dunes and the northern shore. Use Solar System / Surfaces in Setup. The existing Orbital Atlas supplies the base infrared map.

## Sources and modifications

- Paul Corlies et al. (2017), [Titan's Topography and Shape at the End of the Cassini Mission](https://doi.org/10.1002/2017GL075518). The terrain builder resamples interpolated Cassini elevations onto a 4096 by 2048 grid.
- Julia Miller et al. (2021), [Fluvial Features on Titan and Earth](https://doi.org/10.3847/PSJ/ac0245). Channel locations guide simulated valleys. The terrain builder rasterizes and smooths the traces, lowers elevations along them and darkens the surface texture. The simulated depths are illustrative.
- [Hayes Research Group data products](https://hayesresearchgroup.com/data-products/) and Cornell University archives for [topographic measurements](https://data.astro.cornell.edu/titan_topo_corlies/) and [channel mapping](https://data.astro.cornell.edu/titan_channels_miller/).
- Cassini ISS PIA19658, NASA/JPL-Caltech/Space Science Institute. The adapted infrared map supplies the surface appearance. See [NASA's Titan global map](https://science.nasa.gov/photojournal/titan-global-map-june-2015/) and licenses/OrbitalAtlas.md.

Sim2027 generates the local heights and materials procedurally. The global grid uses rounded elevations and simulated drainage. The surface atlas encodes elevation in its alpha channel and includes mip levels. The original research archives are not included. Source credits do not imply endorsement or a grant of rights to the underlying datasets.

See manuals/user/OrbitalAtlas.md for controls and tools/planetary/titan_relief.py in the source repository for processing details.
