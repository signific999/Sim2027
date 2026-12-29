# Armored Car EV | Planetary driving

## Driving

Open scripts/launch/Run-Rover-Moon.cmd for the Copernicus hangar approach or scripts/launch/Run-Rover-Mars.cmd for Jezero Base from .. The launcher also lists Armored Car EV - Planetary under Cars and Trucks. The diesel remains the default ArmoredCar.

Press S to enable the motor. Ready at zero RPM is normal. Press P to release the parking brake, select 1 for forward and use A to accelerate. Use the space bar to brake, 0 for neutral and R for reverse. Stop before changing direction. The original fuel gauge indicates remaining battery charge. Lifting off recovers energy when the pack has room. Begin slowly on the Moon because braking and steering compete for the same limited traction.

The EV uses the existing mesh and cockpit. The electric motor tone follows shaft speed and load. The Moon has no external EV sound. Cabin sound approximates vibration through the chassis. External sound on Mars is attenuated.

## Lab comparison

Open Run-Rover-Lab.cmd. Choose a test and select earth, moon or mars beside Time history. Changing planets reloads maneuver presets and selects pavement on Earth or regolith on the Moon and Mars. Set the surface after selecting the planet. Use regolith for all three to isolate the environmental differences. Pin one result and repeat with the same starting speed and duration on another body. Earth is the default environment for existing tests.

For a repeatable run from the simulator directory use the following PowerShell commands.

```powershell
$ev = 'ArmoredCar/ArmoredCarEV.veh'
foreach ($planet in 'earth','mars','moon') {
    .\build\Release\FlightLab.exe -v $ev --planet $planet --surface regolith --test braking --speed 15 --trace --output "$planet-stop.csv"
}
.\build\Release\FlightLab.exe -v $ev --planet moon --test coast --fuel 0.5 --trace --output lunar-regen.csv
```

For the EV, --fuel is initial charge fraction. Use 0.5 to test regeneration. Positive Battery_kW draws power and negative values charge the pack. Battery_kWh measures remaining energy. LocalLateral_g and LocalLongitudinal_g use the local acceleration of gravity. Existing _g fields retain Earth standard gravity for comparison. PlanetID values 0, 1 and 2 denote Earth, Moon and Mars. SurfaceID 5 denotes regolith. Altitude is relative to the planetary reference radius in feet. The lab uses the atmosphere and altitude-dependent gravity at this height. Terrain elevation in the live simulator can change results.

## Measured baseline

All three use a flat, uniform regolith surface at datum height with the same 11,340 kg mass. Each acceleration test starts from rest. The stopping test starts at 15 mph. All three runs use the same powertrain and contact model.

| World | Gravity, m/s² | 0–15 mph, s | 15–0 mph, ft | Static load per tire, N |
|---|---:|---:|---:|---:|
| Earth | 9.81 | 3.79 | 23.1 | 27,801 |
| Mars | 3.71 | 6.97 | 54.4 | 10,518 |
| Moon | 1.62 | 14.21 | 119.8 | 4,593 |

The comparison archive includes all nine maneuvers per planet. Acceleration, braking, coast and bump include 240 Hz time histories. The tire rig reports a slip-angle sweep. Coast uses 50% initial charge, all other tests start full. Unreached speed thresholds read -1.

## Assumptions

The fictional conversion assumes a 300 kW peak drive, 2,100 Nm maximum motor torque, a 3,000 RPM motor limit, 13 to 1 reduction, four driven wheels, slip limiting, 380 Nm maximum regeneration and 240 kWh usable energy. Battery mass is included in the assumed chassis mass, with no separate battery geometry. Capacity and motor ratings are estimates. The lab does not evaluate cooling, battery temperature, pressure integrity or life support.

Off-Earth road vehicles use a single loose-ground approximation with a base friction coefficient of 0.46 and an additional 0.055 rolling resistance coefficient. Terrain slopes and wheel contact still come from the live terrain. Regolith properties are held equal between worlds for comparison. The model omits sinkage, soil displacement, rutting and site-specific material variation. Planet selection changes the environment, not the oxygen requirements modeled by an existing combustion powertrain. Use the EV for extraterrestrial propulsion tests.

## Moon and Mars expeditions

Use scripts/launch/Run-Copernicus.cmd or scripts/launch/Run-Copernicus-VR.cmd and board the EV with Tab or the left stick click. scripts/launch/Run-Rover-Dunes.cmd starts a Martian drive.

| Action | Keyboard | VR |
| --- | --- | --- |
| Show or hide survey display | Ctrl+M | Y |
| Cycle 128, 512 and 2048 m map widths | Ctrl+J | X with display open |
| Mark current location, replacing previous mark | Ctrl+B | Keyboard |
| Target start, base or mark | Ctrl+N | A with display open |
| Select normal, counter-steer crawl or crab while stopped | Ctrl+K | B with display open |
| Recover a stationary overturned EV | Hold Ctrl+U for two seconds | Hold both grips for two seconds |

The north-up trail and mark last for this session. Amber above 10 degrees and red above 17 degrees flag sampled slopes. Small rocks can fall between samples. Direct energy cost uses average consumption after 50 m and excludes detours. Battery heating, cabin load and Mars gusts and dust are estimates for simulation. Low-speed steering is a simulated planetary conversion. Recovery searches nearby for clear ground and places the EV upright in park with its remaining charge.

## Kestrel 6x6

Run from .. Append --vr to any of these scripts to start in OpenXR.

| Start | Approach |
| --- | --- |
| scripts/launch/Run-Kestrel-Rille.cmd | Drive north toward the broken lip of the lunar trough. Survey the grade before descending. |
| scripts/launch/Run-Kestrel-Mesa.cmd | Head east to the foot of the Martian terraces and follow the scarp to find a ramp. |
| scripts/launch/Run-Kestrel-Channel.cmd | Head west to the branching dry channel, then follow the bed north. |

Use S to energize the 300 kW electric drive and lamps, P to release park, 1 for forward, A for power and Space for brake. R selects reverse. Use Ctrl+M or Y for the center survey display. Ctrl+I in Normal view cycles driver, forward mast and rear mast. The survey display is mounted in the cabin and hidden on mast views.

The unpressurized open Kestrel has a 4.64 m wheelbase and 3.36 m track. Six independently sprung wheels share a single transmission and 360 kWh pack. Normal and crawl steer the rear axle opposite the front, with the middle axle straight. Crab keeps all six wheels parallel. The crew use fixed seats and the existing vehicle entry and exit controls.

scripts/launch/Run-Kestrel-Hangar.cmd starts facing the west hangar doors. Use Ctrl+H or, in VR with the map hidden, hold the left grip and tap X within 55 m on the approach. Wait for the B1 shutter and both bay doors to finish moving before entering. Drive completely clear before closing. scripts/launch/Run-Copernicus.cmd and scripts/launch/Run-Copernicus-VR.cmd also include a parked Kestrel in Bay 04.

Rebuild the separate FBXs, Blender assembly and vehicle definition from the project root with Blender 5.2 in background mode using --factory-startup --python kestrel.py. The generator reads ArmoredCarEV.veh for its powertrain and control schema.
