# Raceta exterior fixtures

## Review

The installed Raceta definition in this snapshot contains 62 lighting records. Six records retain the wing cover shader (two position lamps and two strobe pulses per side). The remaining 56 records drive 55 physical groups. The rear strobe uses two timed pulses on a single cover. Switching, aiming and presets remain under the cruiser controller.

Open build/review.html for CPU geometry checks with simplified shading. The original body and glass FBX files are unchanged. The native cook repositions the two concealed forward clusters, including their six smaller lenses, on exposed cheek panels. The aft lamps, turbine faces and six threshold channels use the original faces in place. In total, 166 original triangles are newly bound and 126 wingtip triangles retain their existing treatment. The accessory FBX adds 5,728 triangles, in five opaque batches and no new texture slots. The search head follows its pivot. The wing and door assemblies inherit the owning nodes, including the nested extending ramp. Formation guides avoid the wing lettering.

The accessory mesh has a 4,900 ft draw range (1,493.52 m at unit zoom). The shader fades glare out as a lens resolves between 1.5 and 5.5 pixels per eye. Formation and threshold guides use the mesh alone. Point lamps retain the existing sector, optics and beam spill. The first eight visible equipped rigs get independent 64-entry surface banks per frame. Overflow keeps unlit housings and beams. The pre-existing wingtip uniforms remain shared. No headset, GPU frame timing or interactive scene test was run in this isolation pass.

## Native fields

Use XMLObject with FlightSystem="Raceta". Compact vehicle.xml is unchanged. These optional Lights/AircraftLight fields are absent by default. Without them, the original optical path still works.

* CoverDiameter is the physical aperture diameter in metres from .001 through 5. The light must specify either Emitter children or ShareEmitter. Position, End and Axis use forward, left, up coordinates in metres and unitless directions respectively. Mesh and Node select the animated owner for both the optical source and beam.
* Each Emitter selects a zero-based Mesh and exact Material. Bounds optionally limits triangle centroids in bind space with six metre values (min XYZ then max XYZ, default ±200). Tint is linear RGB in [0,1] for the unlit surface. Shift and Pivot are metre triples. Rotate is an axis-angle vector in radians about Pivot. The three transform defaults are zero. Maximum lengths are 10 m, 200 m and 3.142 radians respectively. Bake selection occurs before rotation and translation. Empty, overlapping, glass and combiner selections fail the cook.
* Mount names an accessory FBX object on a later mesh that must follow the lamp's earlier animated owner. RestAxis is a nonzero bind-space direction on the single movable Search head. Its FBX pivot is the aiming origin.
* ShareEmitter is a zero-based earlier AircraftLight ordinal. The circuit, point location (within 1 mm) and owner must agree. Revalidate after reordering.
* The loader records the geometry selection in the cache key. The vertex cook tags opaque surfaces, and drawAircraftLights passes switching and intensity to the mesh shader. A fresh vehicle load is required. Re-cook packaged assets after definition or mesh changes. Rebuild after code, shader or hull field changes.

## Reproduce and verify

Keep the pristine pre-fixture definition in baseline/vehicles/Raceta/Raceta.veh and the original native geometry.bin and index.txt in reference/. Run from the snapshot root with Python, NumPy and Blender 5.2. The generator replaces only the working definition and companion optics assets. Use the cache directory printed by --check-vehicle for CACHE. The original material codes are checked by the offline surveys. Runtime selection uses the authored material names.

```
python tools/raceta_reuse.py reference/geometry.bin
python tools/raceta_hardware.py reference/geometry.bin
python tools/raceta_strips.py reference
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P tools/raceta_fixture_cook.py -- baseline/vehicles/Raceta/Raceta.veh
build/Release/Sim2027.exe --check-vehicle vehicles/Raceta/Raceta.veh
python tools/check_raceta_optics.py CACHE
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 1 -P tools/bake_raceta_hull.py -- CACHE/geometry.bin src/vehicles/raceta/hull_bake.h
cmake --build build --config Release --target Sim2027 VehicleEditor FlightLab
build/Release/Sim2027.exe --raceta-fixtures-test
python tools/test_raceta_bindings.py
```

The isolated tree contains only the dependencies for the focused checks. For integration review the patch against current sources, install both companion assets at their relative paths, rebuild and run --exterior-test on a complete installation when GPU testing is clear. Inspect both eyes with lamps off and on, check the whole ramp travel, head tracking, side angles and the distance transition.
