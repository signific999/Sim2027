# FlightLab

For the Corvette, Bavaria and ArmoredCar, see the [Vehicle Lab guide](VehicleLab.md).

Run **Run-FlightLab.cmd** or select **FlightLab** in the Sim2027 launcher or Vehicle Editor. The editor passes its saved file. Save external edits and click **Reload .veh** to refresh the definition and mesh dimensions. Choose a native fixed-wing turbo-piston or turbofan aircraft, or open a [helicopter](HelicopterLab.md) for rotor, trim and stability tests. If the launching selection is unsupported, check which aircraft is selected in FlightLab.

## First experiment

1. Select the P51 and **roll-rate**. The default speed range is 150 through 350 mph at 10,000 ft, with half the configured fuel. Press **F5** or **Run** after editing a field.
2. Hover over the plot to inspect a sample. Scroll to zoom around that sample. Use **Fit plot** to reset the view. Pick another metric from the dropdown above the graph.
3. Click **Pin baseline**, choose **RollAuthority**, enter **0.60** and click **Apply + run**. The gold curve is the previous run. The selected sample shows the difference. This is a demonstration value, not a recommended calibration.
4. Check **Time history**, set speed to 250, hold to 2 and duration to 6, and run again. Select Roll_dps, Bank_deg, Yaw_dps, G or Altitude_ft. A history uses a single condition and records every 1/240 second.
5. **Reset tuning** removes the in-memory overrides. **Export CSV** writes the last completed run. **Load CSV** overlays numeric data with the same horizontal and vertical column names. Use matching speed units and test conditions.
6. **Save new .veh variant** writes a complete copy with the current aerodynamic settings next to its source, preserving relative assets. Existing files are protected. Choose a name that sorts after the original if the folder lacks a DefaultVariant. Restart the launcher to refresh its catalog. Fuel fraction, atmospheric conditions and maneuver inputs belong to the test and are not saved in the vehicle.

## Tests

| Selection | Interpretation |
|---|---|
| polar | Prescribed angle-of-attack sweep. Select CL, CD, L_over_D, Lift_N, Drag_N or AirframePitch_Nm. |
| tunnel | Constrained airframe at specified angles, rates, controls and power. Sweep one variable or leave the range blank for a point. |
| propeller | Same constrained balance with shaft settling. Inspect blade angle, RPM, torque, shaft power, tip Mach and efficiency. |
| trim | Solve straight level flight for angle of attack, sideslip, throttle, aileron, elevator, rudder and governed shaft equilibrium. |
| roll-rate, pitch-rate, yaw-rate | Hold the requested input increment relative to trim, then release it. Pilot inputs saturate at ±1. Peak_dps is signed at the largest magnitude over the whole maneuver. LateRate_dps averages the final quarter of the held input. |
| doublet | Opposite elevator pulses of half the specified hold time each, followed by release. Start with a small input such as 0.1. |
| max-speed | Solve full-throttle level flight with speed free. Sweep altitude. The solver seeks the high-speed root and cannot guarantee a global maximum. |
| stall | Estimate 1 g stall speed from the peak of a power-off, wings-level airframe CL sweep at 80 m/s, 0 to 36 degrees. This is a quasi-static estimate. |
| climb | Solve steady full-throttle flight at the chosen speed with flight-path angle free. Negative rates mean descent. Sweep speed and inspect Climb_fpm. |
| envelope | Solve level trim first. At that pose, settle full power and report available thrust and specific excess power. ClimbEstimate_fpm is an energy estimate. Other telemetry describes the level trim point. |
| map | Grid of envelope tests. Set the altitude field and speed range to start:end:increment. Hover a cell to read values. Grey cells failed trim. |
| sensitivity | Vary the selected coefficient in percent. Pitch and yaw coefficients use their corresponding step test. The other coefficients use roll. |

The speed menu includes true mph, true knots, m/s, Mach, equivalent knots and ideal indicated knots (calibrated pitot model without instrument or installation errors). Altitude is in feet. ISA offset shifts air temperature in °C at the specified pressure altitude. Pressure follows the standard atmosphere. Density and sound speed respond to temperature. The current engine model does not calculate viscosity or Reynolds effects.

Fuel scales the loaded fuel in the definition. Prop lever, throttle, fuel, gear extension and flap settings use 0 to 1. Gear and flap settings prescribe the aggregate aerodynamic configuration without cycling hardware. Trim solves its own pilot inputs, angles and throttle. Use **Controls** and **Skip trim** for specified starting controls and rates. Controls are normalized. Positive roll is right wing down, positive pitch is nose up, positive yaw is left. Body force and moment columns use the engine axes forward, left, up. A positive body Y moment pitches the nose down. Fx_N, Fy_N and Fz_N include gravity. Airframe forces exclude propulsion and gravity. Shaft power estimates absorbed aerodynamic power. Propeller RPM, blade angle and manifold pressure describe the last prop drive in a multiple-drive configuration.

The solver uses damped Newton iterations with finite differences. Residual combines force divided by weight, moment divided by weight times span and normalized shaft acceleration. Valid=0 marks an unsuccessful equilibrium solve. This can indicate an impossible condition, a control stop, or numerical nonconvergence. Inspect the residual and nearby points. A valid result is not a certification of stability or fidelity. Constrained tests use the specified settling interval, default ten seconds. They do not require trim. Time90_s and Time180_s use unwrapped bank travel, with -1 for an unreached angle.

## Command line

Run from . in PowerShell. Numeric CSV goes to stdout unless --output is set. Diagnostics and elapsed time go to stderr.

```powershell
$lab = '.\build\Release\FlightLab.exe'
& $lab --help
& $lab --vehicle P51 --test polar --alpha -8:24:0.5 --output build\polar.csv
& $lab --vehicle P51 --test tunnel --speed 200 --unit kias --altitude 12000 --isa 15 --alpha 4 --roll 0.5 --p 30
& $lab --vehicle P51 --test propeller --speed 0:400:10 --prop 0.7 --throttle 1 --settle 15 --output build\shaft.csv
& $lab --vehicle P51 --test roll-rate --speed 150:350:10 --output build\before.csv
& $lab --vehicle P51 --test roll-rate --speed 150:350:10 --set RollAuthority=0.60 --compare build\before.csv --output build\after.csv
& $lab --vehicle P51 --test climb --speed 150:325:5 --altitude 10000 --output build\climb.csv
& $lab --vehicle P51 --test map --speed 100:450:10 --grid 0:35000:2500 --output build\envelope.csv
& $lab --vehicle F15D --test pitch-rate --speed 440 --input 0.25 --hold 1 --duration 6 --trace --output build\pitch.csv
& $lab --vehicle F14B --test max-speed --altitude 0:40000:2000 --unit mach --output build\limits.csv
& $lab --vehicle P51 --test sensitivity --parameter RollDamping --output build\sensitivity.csv
& $lab --vehicle P51 --parameters
```

Use --sweep speed 150:350:10 or --speed 150:350:10 for one inclusive sweep. Use --grid for the altitude dimension. --jobs 1 runs serially. The default uses at most 16 workers. Limits are 2,000 points per axis, 10,000 grid cells and 60 seconds per maneuver or settling period. Each condition has independent dynamics state. A window caches its last parsed model and reloads on definition timestamp changes. Explicit reload is needed for changed mesh assets.

For a repeatable regression gate, reuse the original command with --compare build\before.csv --metric Peak_dps --tolerance 0.5. The tolerance is an absolute error in the selected column's units. Comparison uses matching x samples without interpolation. Use a one-dimensional reference, no quoted fields, numeric values, a header and optional Valid column. Exit codes are 0 for a completed run with valid samples, 1 for errors, 2 for no valid samples and 3 for a failed tolerance check. Check Valid even on a successful sweep.

## Aircraft tuning and engine changes

The optional self-closing FlightDynamics element is a direct child of XMLObject. Only supplied fields override the defaults during normal loading. Saved variants capture **all** current aerodynamic settings, so later geometry changes may require removing overrides to recalculate the defaults.

```xml
<FlightDynamics RollAuthority="0.08" RollDamping="0.24" />
```

| Parameters | What to investigate |
|---|---|
| Cd0, Induced | Parasite drag and lift-dependent drag |
| CL0, LiftSlope, MaxLift | Lift at zero alpha, slope per radian, coefficient limit |
| RollAuthority, PitchAuthority, YawAuthority | Normalized control moment coefficients |
| RollDamping, PitchDamping, YawDamping | Rate damping |
| PitchStability, YawStability | Restoring moments from alpha and sideslip |

Native mass, inertia, engine, transmission and blade geometry still come from the existing .veh fields. Change those in Vehicle Editor and reload. Use a control step to separate initial acceleration from rate damping. Use the propulsion test before changing airframe drag to match top speed. The selected aircraft determines the aerodynamic model. These results are simulation measurements, not historical reference data.

The SimulationEngine static library contains the shared load calculations in src/simulation/dynamics/dynamics.cpp, control and power evaluation in src/simulation/systems.cpp and native preparation in Engine/loader.cpp. Both programs use the same vehicle assembly, air model and rigid-body integrator. FlightLab reads FBX geometry to resolve span and pivots, omits texture processing and visual bindings, and does not initialize the simulator, scenery, GPU or OpenXR in normal tests. The optional parity checks deliberately exercise the normal rendering asset loader too. They compare velocity, angular momentum and fuel through 480 steps. The lab simulates free flight without terrain, contact, weather, pilot assists or planetary frame transport.

```powershell
cmake --build build --config Release --target FlightLab --parallel 6
.\build\Release\FlightLab.exe --regression
ctest --test-dir build -C Release -R FlightLab --output-on-failure
```

After an engine change, rebuild Sim2027 as well to relink the static library. The simulator has no dependency on the FlightLab application or its test runner.

## Taxi and takeoff

Select P51 and **taxi** or **takeoff**. FlightLab starts at rest, gear down, full
fuel, sea level and standard temperature. Both tests use the parked startup profile,
two seconds of brake settling and a flat, dry, windless runway. The aircraft must
have a propeller, two main wheels and one tailwheel. The speed box is ignored.
Set the altitude to the runway elevation in feet. Use the time history metric list
to inspect wheel loads, bank, roll rate, propeller torque, stick and pedal positions.
Pin the first run to compare changes. Clear Time history for a parameter sweep.

- Taxi ramps the throttle to 47.5 percent over two seconds, closes it 65 percent
  through the 24-second test and ramps the brake input to 0.54. Try yaw offsets
  of -0.2 and +0.2 under Controls to compare steering. Positive yaw is left.
- Takeoff ramps to full throttle in six seconds. The test pilot samples five times
  per second. Stick and pedal corrections are limited to 45 percent per axis
  and slew at up to one normalized unit per second. The pilot eases forward as
  speed builds, then rotates and relaxes back pressure during the climb.
  Roll lead is a signed input added progressively from 60 to 95 KIAS. Try 0
  for feedback alone and +0.35 for anticipatory right aileron. The resulting
  stick position also includes feedback. These settings describe the simulated
  pilot only and have no effect in Sim2027.
- Fixed controls disables feedback and roll lead. Roll, pitch and yaw from
  Controls are then held directly. Otherwise they are biases. The throttle
  and taxi braking schedules still run. The test ends on an airframe strike.
- Valid means a numerical sample was obtained. Success separately flags a taxi
  stop after motion or a climb above 5 m relative to the starting stance after
  tail rise and liftoff. Check Strike and RunwayOffset_m separately. The runway
  has no imposed width. TailUp and Liftoff are confirmed after 0.2 s below
  10 N wheel load. Time -1 indicates an event was never confirmed. OneWheel_s
  is the longest single-main-wheel interval before liftoff. Run_m is distance
  along the centerline at confirmed liftoff. Data are sampled at 20 Hz from a
  240 Hz simulation. Positive bank is right wing down.

From the simulator root in PowerShell

```powershell
$lab = '.\build\Release\FlightLab.exe'
& $lab --vehicle P51 --test taxi --trace --output build/taxi.csv
& $lab --vehicle P51 --test takeoff --trace --output build/takeoff.csv
& $lab --vehicle P51 --test takeoff --input 0:0.35:0.05 --metric PeakBank_deg
& $lab --vehicle P51 --test takeoff --altitude 5000 --isa 20 --hold 10
& $lab --vehicle P51 --test takeoff --untrimmed --duration 15 --trace
& $lab --regression
```

The command line uses --hold for throttle ramp seconds and --input for taxi
braking or takeoff roll lead. --untrimmed selects fixed controls. Roll, pitch
and yaw are normalized fractions. Use --duration to extend a slow departure.
The runway regression includes taxi turns, stopping, full and partial fuel,
a hot elevated runway, reduced power, different ramp times and a check that
fixed controls leave the torque and asymmetric wheel loading visible.

## Table-driven surfaces

Set `SurfaceModel="Tables"` on the Aerodynamics element to enable the panel solver.
Omitting the attribute keeps the aggregate model. The P-51D uses the panel solver.
Each active non-prop XMLAirfoil supplies its Position in feet, Area in square feet,
Chord in feet, AR, AOI and Dihedral in degrees. Position is the force application
point relative to the body origin. Use one panel per distinct local flow region.
Spanwise twist and partial wake coverage within a panel are approximations
outside the scope of this solver.

LiftTable paths resolve relative to the vehicle. A blank path uses LiftTableFileName
on Aerodynamics when present. A surface with neither uses a symmetric finite-span
estimate. A named but missing or malformed file is an error. The supported text format
has the header `alpha cl cd cm:` followed by whitespace-separated numbers with
strictly increasing angles in degrees. Use # for comments. Curves are shared by
panels, linearly interpolated and held at their endpoints. FlightLab checks their
timestamps on each run. Reload the aircraft in the simulator after edits.

Use Parent on an incremental control panel to name its primary surface.
The increment table takes deflection in degrees and its coefficients use the
control's own area. Include any neutral profile drag only once. Bind Angle and
TrailingAppendage through the vehicle's existing control sections. The current
role mapping recognizes aileron, elevator, stabilator, rudder and tail names.
The flap model uses KFactor, CdFactor and CmFactor with commanded travel.

Panel forces include local angular velocity, axial propeller wake and the pitching
moment about the panel span. Each force contributes a moment about the body origin.
The three Authority settings scale control deflections. LiftScale adjusts primary
table lift, Downwash sets the fraction of body incidence removed at the elevator,
Cd0 adds residual body drag and Induced adds lift-dependent drag. CL0 sets the
airborne entry speed estimate. LiftSlope and MaxLift are solver guesses. None
of the three replaces the polar during flight. FlightLab hides inactive tuning
fields and preserves startup estimates on variant save.

To see the stall break, run the polar test and plot CL against alpha.

```powershell
.\build\Release\FlightLab.exe --vehicle P51 --test polar --speed 150 --alpha 0:26:0.5
```

## Variable sweep and the F-14B

Run `python apps/FlightLab/f14b_checks.py` from the project root after a Release build.
The checks use half fuel, standard air, true mph for input speeds, and indicated knots
for 1g stall estimates. The script tests both control directions, sweep across 13
trim points, approach trim, and a Mach sweep. It also reduces wing CL by 20 percent
in a temporary copy to check that the file affects flight. These regression bands
describe the current configuration. [NASA's F-14 summary](https://www.nasa.gov/wp-content/uploads/2023/04/sp-4519.pdf#page=110)
lists Mach 2.3 for the aircraft family. This is a broad check only.

The version 900 reader skips four metadata lines and consumes the coefficient
rows through +180 degrees. The geometry following the polar is unused. The Tomcat
uses the main wing, glove root, body and elevator curves. Both fins reference
the elevator curve. MirrorPolar on the right fin reverses incidence, lift and
moment signs for symmetric installation. The unreferenced glove tip, intake
and LERX files remain available for future panel definitions.

SweepTravel_deg is travel from the baseline sweep angle. The 20 degree forward
setting corresponds to zero travel and 68 degrees to 48 degrees of travel.
FlightLab initializes trimmed tests at scheduled sweep. The simulator uses the
existing rate and flap interlock. SweepPivotFt estimates the lateral hinge
distance from centerline (9 ft here). Moving panels rotate aft and inboard,
with lift scaled by the change in projected span. This is a first-order model.
Spoiler and Airbrake roles add incremental forces when deployed. Slats use
the configured lift, drag and stall-shift increments. WaveDrag on Aerodynamics
applies the vehicle's Mach schedule to residual body drag. The tables have
no Mach dimension. High-Mach behavior, post-stall motion, approach speeds
and control rates still need comparison to matched flight-test conditions.

## Aircraft calibration

See [F-15D panel calibration](../vehicles/F15-Calibration.md) for estimated surface curves, sources and checks.

See [P-51D calibration](../vehicles/P51-Calibration.md) for the repeatable performance sweep and optional power schedule.
