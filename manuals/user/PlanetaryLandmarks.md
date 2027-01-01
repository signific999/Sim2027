# Raceta planetary landmarks

The World Editor lists **Landmark** rows under each world's entries. Selecting one centres a map without adding a saved destination. The editor, Raceta and terrain generator use [one catalog](../../src/world/planetary/landmarks.h). Herschel and Odysseus use the same coordinates for navigation and terrain. Their crater profiles are artistic interpretations.

## Adding a local region

Create `PlanetaryContent/Landmarks.xml` in the installation and restart the simulator and editor. This optional file adds to the built-in catalog. Local additions are excluded from installer builds. The following example is fictional.

```xml
<Landmarks version="1">
  <Target body="Titan" name="SURVEY POINT" lat="7.1" lon="161.2"/>
  <Crater body="Rhea" name="TEST BASIN" lat="12" lon="179.99"
          radiusM="5000" rimM="90" depthM="350" peakM="140"
          peakOffset="0" peakWidth="0.25"/>
</Landmarks>
```

Use spherical degrees north (−90 to 90) and east (−180 to 180). A Target only marks a point on a surface-capable body. Crater also adds a radial height offset to synthetic terrain on Ganymede, Callisto, Mimas, Tethys, Dione or Rhea. It reaches zero at 1.4 radii. Overlapping offsets add in declaration order. The prepared starting pad still takes precedence. The same body-fixed profile feeds near and far rolling elevation pages and physical contact. It does not modify orbital imagery or surveyed elevation products.

Radius is 100 m to half the body radius. Rim height, floor depth and peak height are nonnegative metres up to 10,000. Peak offset (0–1) and width (0.001–1) are fractions of crater radius. A nonzero offset produces a ring. All shown attributes are required. Use unique names per body, up to 48 bytes, at most 256 additional entries, and at most eight craters per body including stock basins. Malformed files produce an error. Remove the local file to restore stock behavior. Run `build\Release\Sim2027.exe --landmark-test` to verify the catalog and profile seams.

Use **Ctrl + 5** for Transfer. Select a target body and press **Ctrl + [** for the next surface destination. **Ctrl + Shift + [** cycles through the current body's locations. Named landmarks follow the standard launch locations and precede custom entries in `RacetaSites.txt`.

Choose **GUIDANCE** for a reconnaissance pass. These targets mark the centres of named features. They confer no landing clearance. Use local terrain information to select a suitable touchdown point. Some features span hundreds of kilometres, and the simulated terrain can be synthetic or differ from the nomenclature map.

## Source coordinates

Each link opens an IAU Gazetteer of Planetary Nomenclature record hosted by USGS. The source uses planetographic latitude and west-positive longitude. The simulator uses the listed latitude on its spherical surface and converts longitude to signed east-positive degrees by negating west longitude and wrapping to ±180°. These records identify catalogue centres. Actual elevation coverage varies by body.

| Body | Gazetteer entry | Latitude °N | Source °W | Simulator °E |
|---|---|---:|---:|---:|
| Mimas | [Herschel](https://planetarynames.wr.usgs.gov/Feature/2478) | -1.38 | 111.76 | -111.76 |
| Tethys | [Odysseus](https://planetarynames.wr.usgs.gov/Feature/4406) | 32.82 | 128.89 | -128.89 |
| Io | [Loki Patera](https://planetarynames.wr.usgs.gov/Feature/3459) | 12.97 | 308.80 | 51.20 |
| Europa | [Conamara Chaos](https://planetarynames.wr.usgs.gov/Feature/1282) | 9.70 | 272.70 | 87.30 |
| Titan | [Selk](https://planetarynames.wr.usgs.gov/Feature/14334) | 7.00 | 199.00 | 161.00 |
| Titan | [Vid Flumina](https://planetarynames.wr.usgs.gov/Feature/15088) | 72.90 | 242.25 | 117.75 |
| Titan | [Ligeia Mare](https://planetarynames.wr.usgs.gov/Feature/14400) | 79.70 | 247.90 | 112.10 |
| Ganymede | [Galileo Regio](https://planetarynames.wr.usgs.gov/Feature/2076) | 45.00 | 127.00 | -127.00 |
| Callisto | [Valhalla](https://planetarynames.wr.usgs.gov/Feature/6284) | 14.70 | 56.00 | -56.00 |
| Enceladus | [Baghdad Sulcus](https://planetarynames.wr.usgs.gov/Feature/14248) | -86.91 | 230.54 | 129.46 |
| Dione | [Dido](https://planetarynames.wr.usgs.gov/Feature/1531) | -23.97 | 18.82 | -18.82 |
| Rhea | [Tirawa](https://planetarynames.wr.usgs.gov/Feature/6026) | 34.20 | 151.70 | -151.70 |
