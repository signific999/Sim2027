# Boulder fields and walking contact

Moon and Mars use `World::rocks` for the boulders drawn by `PlanetSite` in the simulator and World Editor. Vehicle contact, parking and recovery queries, and the ground walker sample the same distribution. The graphics quality and population density settings leave these physical obstacles in place.

## Coordinates and precedence

The existing Copernicus and Jezero distributions retain their original tangent charts, random seeds, loose sand mask and clearances. The charts cover 3,000 m either side of each station and 7,900 m either side of the western delta centre. A boulder's centre determines which field owns it. A query straddling the boundary visits both fields. The station exclusion extends 495 m east and west and 430 m north and south.

Elsewhere, `planet::boulderField` samples jittered points in a body-fixed Cartesian grid with 38 m cells. The X axis intersects 0° east on the equator, Y intersects 90° east and Z points north. The generator retains a sparse subset of points within 19 m of the reference sphere and projects them radially onto it. The lattice is continuous across the date line and poles. The projected position provides longitude and latitude in degrees and a local east/north offset in metres. The reported angle is in radians from local east toward north.

`World::ground` supplies the base elevation in metres above the simulator reference sphere. Optional relief and survey layers follow the existing terrain precedence. Boulders are illustrative objects independent of the elevation data. They never displace the DEM. Bootstrap installations without a local site grid retain the terrain-only fallback for this physical field.

## Contact and detail

The visual query extends to 225 m. Each boulder sinks into the terrain over the last 30 m of its size-dependent visibility range. The walker and wheels use the rounded shoulder at 0.78 times the nominal radius, and the crown at 0.93 times radius times aspect. The walker adds 0.22 m of horizontal clearance and can step over small stones. Physical steps sweep to first contact, slide along the surface and stop at a second obstacle. An actor already overlapping a stone can move outward. The sweep leaves teleports, deck walking and interior movement alone.

The smaller GPU gravel, fragments, blocks and native outer-world scree are decorative. Their material and illumination may differ from the physical boulders. Non-Earth mineral samples use material IDs in the surface population definitions. Mineral colour and fine grain alter appearance only. Neither the shader nor a material selection moves a physical obstacle.

## Checks

Run from the repository root.

```powershell
cmake --build build --config Release --target BoulderFieldTests GeologyProbe
ctest --test-dir build -C Release -R '^(BoulderFieldTests|GeologyProbe)$' --output-on-failure
```

`BoulderFieldTests` covers polar and seam placement, local contact queries, the Tranquility entry, tunnelling, sliding, overlapping starts and recovery. `GeologyProbe` runs the production mesh generator in a Direct3D 11 compute shader on hardware and checks normals, bounds, seams and buried skirts across 480 instances. See [Surface detail GPU budget](Surface-GPU-Budget.md) for timing and rendered scene checks.
