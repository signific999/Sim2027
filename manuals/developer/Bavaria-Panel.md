# Bavaria instrument cluster

The native simulator uses the existing Bavaria instrument meshes. The dashboard tests run without a GPU.

## Driver controls

Hold S to start. All ten lamps illuminate for 1.5 seconds on the rising edge. Shift+B toggles the seat belt. P toggles the existing parking brake demand. The warning follows the brake latch, separate from the service brake. Shift with Minus or Equals dims or brightens the gauge faces and needles. Warnings retain their own brightness.

J selects headlamps. K selects high beams with headlamps on. Shift+K switches fog lamps. Semicolon and apostrophe switch the left and right indicators on a US keyboard. Backslash switches hazards. The two arrows and hazard triangle share exterior blink timing.

## Definition and simulation

An optional Avionics/CarCluster element in XMLObject .veh selects Model="Coolant" on the primary combustion wheel drive. Absence leaves prior behavior intact. Compact vehicle.xml is unchanged. LowFuelPercent is tank percentage in (0,100], default 15. The lamp illuminates strictly below the threshold during cranking or running. Belt warns while unbuckled under the same power conditions. Low, High, Fog, Left, Right, Hazard, Belt, Park, Fuel and Engine must each name a distinct existing mesh-zero node. Required ToggleAccessory targets are Headlamps, HighBeam, Fog and Belt. Configure P using ToggleControlGroup with ParkBrake. See vehicles/Bavaria/Bavaria.veh for the complete definition.

The native loader resolves names before simulation. Rig::evaluate updates a first-order coolant estimate from ambient temperature, engine running state, fractional RPM, accelerator and airflow. The thermostat starts opening at 87 C. EngineTemp with Celsius on the primary motor drives the 50/90/130 C marks. The fuel section maps 0–100 percent to 0 through -91 degrees. Engine warning follows four seconds of unsuccessful continuous cranking until a successful start, or coolant at or above 115 C. This is an estimated thermal response, with no damage, diagnostic codes or physical restraint simulation. The seat belt switch is per car. Rig::refreshCluster also runs on draw for parked signals.

## Integration and verification

Include Bavaria_Sport.blend in the editable source and ship Bavaria_Sport.fbx with textures/ClusterSymbols.png and textures/ClusterRed.png. Keep the existing wheel and texture files. Rebuild Sim2027, VehicleEditor and FlightLab, restart and reload the car. The changed FBX, emissive inputs and animated bindings change the vehicle cache key. Re-cook before distributing. To regenerate the dashboard assets, run tools/bavaria_cluster.py in background Blender on the editable exterior-upgraded Bavaria_Sport.blend in place after the exterior cook. The originals supply the icon alpha masks.

From the repository root run the Release executable with --bavaria-panel-test and --bavaria-test. Run python tools/cluster_bindings_test.py for invalid and renamed cases. Pass the Bavaria cache folder printed by --check-vehicle to tools/panel_visibility.py and tools/panel_preview.py. The previews are orthographic CPU projections of selected cooked geometry at prescribed needle and lamp states. They exclude the steering wheel, glass, lighting and headset optics. The visibility check tests the centers against the opaque mesh at the neutral seat and lateral offsets of 32 mm.
