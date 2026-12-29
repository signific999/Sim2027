# R44 rotor dynamics assessment

Use the legacy HeliSharp rotor equations as the R44 reference. Preserve Sim2027's 240 Hz rigid body, atmosphere, terrain contact and renderer. Select the rotor solver per vehicle and retain the existing simplified disk for the generic helicopter. Validate heavy helicopter models independently.

## What drives the legacy aircraft

- In vehicles/R44/r44.veh, line 350 selects HeliSharp. PCFS90/Modules/RigidBodyObject.cs around line 2121 reads bladeCount, radius, chord, twist, flapInertia and designRPM. The main rotor uses 4, 5.486 m, 0.3353 m, 0.105 rad, 287.43 and 385 RPM respectively. The other set (Nb 2, rotorRadius 5.23 m and functionalRPM 408) belongs to a different solver. Preserve the selected values as a handling preset. They are not a verified physical specification.
- The active RpmGovernor in PCFS90/Functions/Actions.cs around line 1071 uses the second throttle and engages at 0.9. The file supplies 1632, 250 and 200. Multiplying 1632 by the two rotor link ratios gives 384.99 and 2080.80 RPM. PCFS90/Modules/JetEngine.cs around line 1426 feeds rotor shaft torque back through the gear ratios. Preserve the piston torque curve. A generic rated-power calculation would produce zero with the supplied power and fuel fields.
- PCFS90/Modules/InputController.cs around line 1476 sends angles in degrees. First throttle drives collective (4.4 to 18.1 degrees), second drives the engine, cyclic drives roll and pitch, and pedals change tail collective. Do not normalize these angles twice.
- Library3D64/Rotorv2/Rotorv2.cs around line 214 calculates hub velocity including body angular rate crossed with hub position. It provides density, AGL, shaft speed and controls to each rotor. It applies force at the hub and adds a separate torque. Test the legacy tail torque frame explicitly. The adapter rotates the force back and adds the converted torque directly. Avoid double counting the hub moment.
- HeliSharpLib/Models/Rotor.cs includes dynamic inflow, quasi-steady flapping, ground effect, shaft loading and validity guards. The local version omits blade lead-lag dynamics. Its flap envelope checks include absolute advance ratio 0.75 and a minimum of 15 percent design rotor speed. Log fallback activity during validation.

## Isolated legacy solver measurements

The local probe in build/rotor-study/Probe.cs used the PCFS90 runtime DLL with the active XML parameters, density 1.225 kg/m3, zero body rates, rotor-local coordinates, and five seconds at 240 Hz. Main collective was 10 degrees. Each row starts from a fresh rotor. Lift is negative rotor-local Fz. This is a prescribed-speed rotor test, not a trimmed flight.

| RPM | Height input (m) | Forward speed (m/s) | Lift (N) | Shaft torque (Nm) |
|---:|---:|---:|---:|---:|
| 385 | 100 | 0 | 15207 | 6118 |
| 385 | 3 | 0 | 17468 | 6039 |
| 385 | 100 | 25 | 24848 | 5340 |
| 346.5 | 100 | 0 | 12318 | 4956 |

At 385 RPM, 100 m and zero speed, a 2 degree longitudinal cyclic input produced Fx -817 N and My +1417 Nm. Lateral cyclic produced Fy -817 N and Mx -1417 Nm. The isolated tail rotor produced 534 N at 2080 RPM and 5 degrees collective. These are useful sign and magnitude checks before mounting the rotors.

Sim2027's src/simulation/dynamics/dynamics.h Kind::Rotor branch uses disk power, density, disk area, efficiency and climb velocity. It tilts thrust and supplies control and damping moments directly. At constant power, density and zero climb its lift magnitude is unchanged by height or forward speed. There is no independent tail disk, inflow history or shaft-speed feedback. The differences above cannot be matched by a single efficiency adjustment.

## Native implementation and verification

Sim2027 ports the PCFS variant of [HeliSharp](https://github.com/minsulander/helisharp) to C++ under the Apache 2.0 license. Each hub evolves its own inflow. The solver converts local forces and moments into the simulator body frame and couples both shaft loads to the piston torque curve and governor. No C# runtime is required.

Run `build/Release/Sim2027.exe --r44-test` with the R44 folder installed. The test compares individual rotor loads with the legacy DLL at seven operating points and checks the transient following a 10 to 12 degree collective step. It also exercises hover trim, pilot inputs, governor operation, skid contact and takeoff.

The supplied file has zero fuel capacity and no modeled fuel consumption. Two legacy skid indices do not resolve in the FBX. The loader derives fore and aft contact locations from the bottom of each skid. Full-aircraft handling in forward flight, flare and recovery still needs pilot comparison. Heavy helicopters require independent validation.
