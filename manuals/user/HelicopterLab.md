# Helicopter FlightLab

Select AH64 or R44 in VehicleEditor, save any changes and open FlightLab.
Alternatively run `build/Release/FlightLab.exe --open AH64` from the Sim2027 root.
The lab reads the saved vehicle. Only Save new variant writes tuning, in a self-closing
HelicopterDynamics element. Keep experimental variants separate from the original.

## First comparison

1. Run hover. Clear the sweep range to inspect a single condition. Check Feasible, Margin_kW, Residual_N, Moment_Nm, trim positions and rotor speeds.
2. Select roll-pulse. The default input is 5% for half a second. Time history records pre-integration samples at 240 Hz. Inspect all three angular rates, drift, rotor RPM and blade angles.
3. Pin baseline. Apply RollGain 0.3, then PitchGain and YawGain 0.3. These are experimental values for comparing responses. Inspect the SAS channels and Saturated_s. Check Disable SAS and rerun to isolate feedback. Hover trim stays in effect.
4. Compare pitch-release, rate-release and 60 seconds of hover-drift. Reduced peak rates alone do not establish stability. Repeat for different fuel fractions, heights and density altitudes.
5. Select level-power, set kt and sweep speed 0:150:5. Inspect pitch input and remaining power alongside the trim residual. An invalid point is not a measured speed limit.

## Test inputs

All altitude values are feet MSL at the start. Height AGL (CLI alpha) sets the flat ground distance below the body origin in feet. The rotor model adds the hub offset. Default conditions are sea level, ISA, 100 ft AGL and half fuel. Stand and gust speeds use the selected unit. The CLI defaults to mph. Choose kt explicitly for knot-based comparisons.

| Test | Interpretation |
| --- | --- |
| hover | Production hover trim with a subsequent load check. The rotor speed is fixed during the trim search. |
| level-power | Independent six-variable equilibrium at prescribed forward speed, zero sideslip and target RPM. Solves bank, pitch and four controls with one second of rotor settling per trial. Commands are direct, without hover offsets. |
| rotor-stand, tail-stand | Constrained rig with both rotors at fixed gearing. Input commands collective 0 to 1 or pedal -1 to 1 respectively. Tail test holds collective at 0.6. Prop sets 0.2 to 1 times rated shaft RPM. Controls dialog sets settle seconds. Compare the individual rotor loads, not engine output on this externally driven rig. |
| hover-drift | Free motion after production trim. |
| roll-pulse, pitch-pulse, yaw-pulse, collective-pulse | Signed input increment from trimmed hover for hold seconds. Collective clips at 0 and 1. |
| roll-doublet, pitch-doublet, yaw-doublet | Follow the initial pulse with an equal opposite pulse, then release. |
| bank-release, pitch-release | Input times 10 degrees of initial attitude displacement relative to trim. |
| rate-release | Initial body rates p, q, r in degrees per second in the controls dialog. Default p is 10. |
| gust | Lateral wind at selected speed for hold seconds. |
| engine-out | Disable the second turboshaft after hold seconds. Requires two shafts. |

History off returns the last sample and accumulated peaks per condition. The sweep key alpha means AGL, prop means stand RPM fraction. Use p, q or r for rate-release. Time history uses one condition. PeakAfter_dps measures combined body rate after release. Settling_s is the elapsed time from release until combined rate remains within 1 degree per second through the end of the record, requiring at least one second in band. Minus one means unconfirmed. It does not measure position or attitude recovery.

Static trim requires a force residual below 0.1% of weight, a moment residual below 10 Nm, controls within travel and sufficient available power. These are lab tolerances. StopCode 0 means no stop, 1 rotor rejection, 2 body origin at ground, 3 body up projection below 0.25, 4 combined rate above 300 degrees per second, 5 nonfinite state, 6 singular trim, 7 failed equilibrium or power check. Check the final row of a history even when earlier samples are valid. Ground contact ends the usefulness of a free-flight test. A singular initial trim cannot start a trace.

## Feedback model and limits

The shared rig applies optional limited-authority body-rate feedback through cyclic and pedals after trim mixing. Gains are normalized command per radian per second. Each axis uses a first-order servo with ServoSeconds and a symmetric SasAuthority limit, capped at 0.1. Zero gains are the default. Set individual gains to zero to study channel loss. Disable SAS is a test override only and does not erase saved gains. The lab CLI reuses --untrimmed for that override.

The control principle is based on the [UH-60A flight test description](https://ntrs.nasa.gov/api/citations/20240015900/downloads/1770_Kufeld_UH60%20Catalog_121124.pdf?attachment=true#page=26). The gains, lag and common authority cap are engineering assumptions. This is not a validated Apache or Black Hawk computer. There is no torque suppression, attitude hold, CAS, automatic stabilator schedule or automatic position recovery. The lab preserves the production governor and hover trim blend. Do not infer real aircraft performance or handling standards from these calculations.

## Repeatable checks

From the Sim2027 root in PowerShell run

```powershell
.\build\Release\FlightLab.exe -v AH64 --test level-power --unit kt --speed 0:150:5
.\build\Release\FlightLab.exe -v AH64 --test roll-pulse --trace --set RollGain=.3 --output roll.csv
python apps/FlightLab/helicopter_checks.py --output helicopter-results.csv
ctest --test-dir build -C Release -R HelicopterLabUI --output-on-failure
```

The Python suite writes a combined analysis table. Use a single test CSV for plot overlays. Stopped runs are retained to diagnose limits. The checks verify two independent hover solutions, shaft isolation, R44 trim, baseline parity with feedback disabled and a roll response change. They do not require every envelope point to be feasible.

## Experimental blade-element solver

The stock aircraft still load solver 0. Select AH64 and run hover, pin a baseline, choose MainSolver in the tuning list, enter 1 and Apply + run. Compare against 0 before trying 2. TailSolver is independent. Change one rotor at a time. The vehicle variant saves these choices in HelicopterDynamics. The same implementation runs in the simulator.

| Value | Aerodynamics |
| --- | --- |
| 0 | Original analytical equations |
| 1 | Numerical radial and azimuthal integration of the small-angle linear law |
| 2 | Interpolated lift and drag tables with full flow angles |
| 3 | Full flow angles, linear lift and constant profile drag |
| 4 | Full flow angles, tabulated lift and constant profile drag |
| 5 | Full flow angles, linear lift and tabulated drag |

Modes 3 through 5 isolate changes relative to 2. Linear lift is unrealistic beyond stall and especially in reverse flow. All modes retain the production inflow, rotation convention, hub and drivetrain. The numerical solver balances mean and first-harmonic flapping against sectional hinge moments at each update. This is quasi-steady harmonic balance. It does not integrate individual blade elastic modes or dynamic stall.

### Inspecting the disc

Select rotor-disc. Set speed, collective (Maneuver input), RPM fraction and optionally cyclic in Controls. This is a fixed-pose rotor stand. The map plots azimuth left to right from aft through the advancing side (90 degrees), nose (180), and retreating side (270). Radius increases upward. Hover the pointer over a cell or export CSV. If the selected model is analytical, this diagnostic alone automatically uses numerical solver 1. Select MainSolver 2 to see the tables. CL and CD are local coefficients. dCT and dCQ include quadrature weights. They precede the production ground-effect correction and shaft projection. The linear polynomial in mode 1 avoids dividing by tangential speed when integrating, but its displayed angle and CL near zero tangential speed are not physical.

RadialStations accepts 4 through 96. AzimuthStations accepts 8 through 180. Both apply to all numerical rotors. Default 16 by 36. Rotor-stand and time histories expose main hub loads (forward, right, down frame), flap residual, iteration count, incidence extrema, percentage of grid cells in reverse flow and percentage outside the polar tables. These percentages are cell counts, not thrust fractions. StopCode 1 includes nonconverged flap solves. Monitor PolarClip_pct even on valid runs.

### Supplying airfoil and blade data

Without explicit stations, the rotor uses its existing chord and twist (positive washout in radians), with root and tip at r/R 0 and 1. useAirfoilPolars true selects mode 2 unless a HelicopterDynamics override is present. The code reads paths relative to the vehicle file. Only table modes require polar files. The supplied Unity .asset reader interpolates liftCurve and dragCurve keys linearly, ignoring Unity tangents. A native CSV can instead contain the exact header `Alpha_deg,CL,CD` with finite numeric rows in increasing incidence order, spanning negative and positive angles. Drag must be nonnegative. Outside the supplied range the endpoint value is held and flagged. No Mach or Reynolds corrections are inferred.

For nonuniform geometry insert this optional block inside the relevant XMLRotor. The following values are a schema example only. Enter chord in metres and signed pitch offset in degrees. Geometry and polar values are interpolated between stations and held constant outside the first and last stations. Analytical mode ignores this geometry.

```xml
<BladeAerodynamics>
  <Sections>
    <Section Radius="0.10" Chord="0.53" Twist="-0.9" Airfoil="Airfoils/inboard.csv"/>
    <Section Radius="0.85" Chord="0.53" Twist="-7.65" Airfoil="Airfoils/inboard.csv"/>
    <Section Radius="1" Chord="0.53" Twist="-9" Airfoil="Airfoils/tip.csv"/>
  </Sections>
</BladeAerodynamics>
```

MainBladeCount, MainFlapInertia, MainHingeOffset, MainFlapStiffness, MainLiftSlope and MainLiftOffset allow sensitivity checks. Changing blade count alone does not update inertia, blade meshes, hinge mechanics or drivetrain. R44 declares Nb=2 and bladeCount=4. The loader still uses bladeCount for compatibility. The stock R44 also contains absolute external polar paths. Check those before using modes 2, 4 or 5.

### Reproduce the comparisons

```powershell
.\build\Release\FlightLab.exe -v AH64 --test rotor-disc --unit kt --speed 60 --set MainSolver=2 --output disc.csv
.\build\Release\FlightLab.exe -v AH64 --test level-power --unit kt --speed 0:150:15 --set MainSolver=2
python apps/FlightLab/blade_checks.py --output results.csv --disc detailed-disc.csv
ctest --test-dir build -C Release -R "BladeRegression|HelicopterLabUI" --output-on-failure
```

The included Sikorsky SC2110 and SSC-A09 files are sensitivity examples. NASA CR-177455 describes the AH-64A tabbed HH-02 and NACA 64A006 tip, with nine degrees of washout ([NASA report](https://ntrs.nasa.gov/citations/19890008207)). The exact simulated Apache variant is unspecified. The UH-60A uses SC1095 and SC1094 R8 in multiple regions ([NASA airfoil report](https://ntrs.nasa.gov/citations/20040081236)). Calibrating either aircraft requires matching its actual section data, flap mechanics, trim conditions and control configuration. Do not use experimental modes as validated aircraft presets.

## Rotor-head mechanics

The original analytical model and the default numerical blade modes solve flap equilibrium instantaneously. Two optional switches are available through the FlightLab tuning list and saved HelicopterDynamics variants. Both default to zero.

- MainFlapDynamics = 1 enables transient mean and first-harmonic flapping for MainSolver 1–5 with dynamic inflow and cyclic flapping. Start with MainSolver 1 for a matched linear comparison.
- MainHubModel = 1 computes equivalent stiffness using half the blade count times the per-blade centrifugal plus elastic spring. The original equation gives the same result for the stock four-blade, zero-spring Apache. This switch can be tested separately from transient flapping.

For the mechanical comparison use the AH64, disable SAS, and run head-roll-pulse or head-pitch-pulse with the default 5% input, 0.5 s hold and 2 s record. The airframe is restrained at its hover pose and shaft speed is held at target. Compare with roll-pulse and pitch-pulse to see how freely moving aircraft rates differ. The fixed-body rig does not simulate a pilot or compensate for flight-path drift.

| Channel | Meaning |
| --- | --- |
| HeadResponse_Nm, HeadCross_Nm | Change in main rotor moment about the aircraft CG relative to pre-pulse trim, on the commanded and other cyclic axes. |
| HeldMoment_Nm, HeadT90_s | Summary only with Time history unchecked. Last held response and first sampled time reaching 90% of that signed value. Minus one means unavailable. The minimum measurable rise time is one step, 4.17 ms. |
| PeakHead_Nm, PeakCross_Nm | Absolute peaks during the input hold, also in summary mode. |
| ArmRoll_Nm, SpringRoll_Nm, ShaftRoll_Nm | Main rotor force lever arm, equivalent flap spring, and tilted aerodynamic torque. Their sum is MainRoll_Nm. Pitch equivalents use positive nose-up. |
| OtherRoll_Nm, OtherPitch_Nm | Residual aircraft moments after subtracting main rotor contributions at the rig evaluation stage. |
| HubRoll_Nm, HubPitch_Nm | Existing local rotor-axis moments without mount lever arm. Do not add these to aircraft-axis components. |
| FlapFrequency_Hz | Undamped rotating frequency from the effective hinge and spring approximation. This is not measured blade modal data. |

The transient solver applies an implicit average-acceleration Newmark step to three harmonic amplitudes. It includes flap velocity in sectional airflow and coupled sine/cosine inertial terms. The initial state uses equilibrium, rates reset on rotor rejection or shutdown and the persistent harmonics are transformed between hub and wind axes. The original solver path retains its existing seed convention for comparison. Body rates use the existing forcing approximation. Individual blade elasticity, lag and torsional modes, explicit shaft angular acceleration forcing and damper dynamics are outside this model.

For a per-blade flap inertia I, normalized offset e, spring k, blade count N and speed omega in rad/s, the optional hub stiffness is (N/2) times [1.5 I omega² e/(1-e) + k]. See [NASA NDARC rotor dynamics](https://rotorcraft.arc.nasa.gov/Publications/files/NDARCTheory_v1_6_938.pdf#page=91). [NASA CR-177455](https://ntrs.nasa.gov/citations/19890008207) describes the AH-64A physical flap/feather bearing 11 inches from the shaft. The physical bearing and an equivalent hinge for a flexible rotor need not coincide. The separate lead-lag hinge is not the flap hinge.

Reproduce the tests from the Sim2027 root in PowerShell.

```powershell
.\build\Release\FlightLab.exe -v AH64 --test head-roll-pulse --set MainSolver=1 --set MainFlapDynamics=1 --set MainHubModel=1 --trace --output head.csv
python apps/FlightLab/head_checks.py --output comparison.csv --traces traces.csv
.\build\Release\FlightLab.exe --head-regression
```

The comparison CSV distinguishes 1 s and 10 s roll records with Duration_s. StopCode 2 means the body origin reached ground level. StopCode 3 indicates the body up projection fell below 0.25. A completed record does not imply stable flight. No aircraft or SAS presets are changed by the checks.

## Simulated pilot and hover workload

Choose **pilot-hover** for calm air or a sinusoidal horizontal wind. Set peak wind to 5 and the unit to kt. **pilot-steady** uses a half-cosine ramp to constant wind. Angle is the direction the air moves toward, measured from initial forward toward the left in degrees. Default 90 gives a lateral wind. The half period or ramp defaults to 5 seconds. The target is the original position, altitude and heading, starting at airborne trim. The controls dialog allows initial body rates p, q and r. No uncommanded bank, noise or atmospheric turbulence is added.

The pilot is an external test driver compiled into FlightLab. No pilot feedback is installed or saved in a .veh file. Disable SAS isolates the pilot from any saved aircraft augmentation. Existing hover trim remains active. The default AH64 uses no rate augmentation. The pilot uses delayed position, velocity, attitude and angular rates. It has no wind preview, access to rotor loads or direct control of the rigid body.

### Read the results

History on plots individual commands, motion and cumulative workload at 240 Hz. Select the last sample for totals. History off gives final results for each point. Sweep speed, delay, authority, gain, direction, hold, threshold, slew, initial rates, altitude, ISA, height or fuel. The x variable alpha is height in feet. Pilot settings reset to presets when switching maneuvers. A test sweep changes only its indicated variable.

- PilotRoll_pct, PilotPitch_pct and PilotPedal_pct are signed corrections relative to neutral after automatic trim. A command of 1 means 1% of normalized center-to-stop travel. Collective corrections are percentage points added to the trimmed lever setting. They exclude aircraft trim offsets and any aircraft-generated SAS. Collective is the actual normalized lever before mixing.
- RMS measures typical magnitude including a held offset. Mean is the signed average. Variation is standard deviation about the mean. Travel adds the absolute changes throughout the record. Reversals require at least 0.5 percentage points of motion in the opposite direction. CyclicRMS_pct combines the pitch and roll components in quadrature.
- ActiveUpdates_Hz counts decisions that change any control target per elapsed second. It is not a count of separate hand movements. PilotLimited_pct measures time the requested correction exceeds the chosen input limits. Aircraft trim and downstream mixer limits can separately reduce remaining authority.
- InBox_pct measures samples simultaneously within 2 m horizontally, 1 m vertically and 5 degrees of initial heading. These are chosen lab tolerances, not airworthiness or handling standards. HoverWithinLimits also requires the full record to complete. Check Completed and StopCode first. A stopped test only reports statistics over the recorded portion.
- This idealized controller makes 10 decisions per second with a nominal 0.18 s observation delay rounded to the physics step, a 0.07 s first-order response and default slew of 0.6 normalized command units per second per axis. It changes targets when the difference is at least 0.002. Default incremental authority is 0.5 per axis. Zero authority means no corrections. A common gain scales all axes. CLI --heading-gain scales heading error and its square root scales yaw-rate feedback. Results depend on these choices. They do not predict human workload or a real pilot reaction-time limit.

For lab-only mechanical sensitivity use cg-forward, cg-left or cg-up in metres. This moves rotor and stabilizer moment arms relative to a fixed-mass CG and recalculates trim. Body drag remains at the CG. Inertia scale factors ixx-scale, iyy-scale and izz-scale vary one principal moment at a time. Fin-scale scales the area of the stabilizers as a group. These experiments neither redistribute payload mass nor introduce new downwash physics.

### Hover derivatives

Select hover-derivatives for ten central differences about powered hover, with SAS disabled, shaft speed fixed and one second of rotor settling for each side of each perturbation. Axis IDs 0–2 are forward, left and up velocity in m/s. 3–5 are roll, pitch and yaw rate in rad/s. 6–9 are normalized roll cyclic, pitch cyclic, pedal and collective. Positive roll is right, pitch nose-up, yaw about the upward body axis. Perturbations are ±0.1 m/s, ±0.01 rad/s and ±0.005 command. The collective derivative includes production trim blending across the hover point.

Angular Accel columns are rad/s² per perturbation unit. Linear Accel columns are m/s² per unit. Main, Tail and Airframe moment columns are N·m per unit, about body axes. Airframe is the remaining rig moment after subtracting both hubs and mount arms. Body drag acts at the CG. The existing stabilizer model includes local motion due to body rotation but does not feed main rotor wake into the tail flow. These derivatives describe constrained response near hover. They are not eigenvalues of the free aircraft.

### Command line

```powershell
.\build\Release\FlightLab.exe -v AH64 --test pilot-hover --unit kt --speed 5 --untrimmed --trace --output pilot.csv
.\build\Release\FlightLab.exe -v AH64 --test pilot-steady --unit kt --speed 5 --direction 90 --hold 5
.\build\Release\FlightLab.exe -v AH64 --test pilot-hover --unit kt --speed 5 --delay 0.18 --authority 0.06:0.12:0.005 --gain 1 --slew 0.6 --threshold 0.002
.\build\Release\FlightLab.exe -v AH64 --test hover-derivatives
.\build\Release\FlightLab.exe --pilot-regression
python apps/FlightLab/pilot_checks.py --output build/pilot-study
```

The CLI defaults to mph. The form field aliases prop, input, throttle, beta, gear and flaps correspond to delay, authority, gain, slew, threshold and direction respectively in the two pilot tests only. The script uses kt and pilot-only feedback. Its trace file samples every 24th physics step for display. Summary metrics use all samples.

## Forward flight from powered hover

Run from the repository root. Use kt explicitly on the command line.

```powershell
$f = '.\build\Release\FlightLab.exe'
& $f -v AH64 --test lift-ramp --unit kt --speed 0:60:5
& $f -v AH64 --test transition-trim --unit kt --speed 0:130:1
& $f -v AH64 --test forward-roll-pulse --unit kt --speed 100 --input 0.02 --trace
& $f -v AH64 --test forward-pitch-pulse --unit kt --speed 100 --input 0
```

- The lift stand holds hover controls, body level and governed shaft speed. Speed increases linearly over hold seconds and stays constant until duration. LiftGain_pct compares axial main-rotor force with the initial hover. This isolates rotor response and does not predict free climb.
- Each transition-trim point starts with the powered hover rotor state and pilot trim offsets. The solver balances forces and moments at the specified speed with fixed shaft RPM. Positive CollectiveSaving_pp means a lower collective than in hover. Use only Valid=1. Failure to find trim does not prove a speed limit. The older level-power test initializes the rotor independently at speed.
- The roll, pitch and yaw pulse tests release the vehicle from transition trim, add input for hold seconds, then restore the solved pilot commands. Compare PeakBankChange_deg with a zero-input baseline. The default pulse is 2% for half a second in an eight-second run. No pilot feedback is applied.
- AH-64 enables `MainTrackFlow=1` and `TailTrackFlow=1`. Append `--set TailTrackFlow=0` to compare against the previous main-only configuration. The R44 retains its original settings. Tracking requires dynamic inflow and follows the steady map as velocity and thrust change. Negative thrust mirrors the axial coordinate and flow direction. A lower bound on the relaxation rate prevents frozen inflow in reversed flow. This is a numerical approximation. Vortex ring state and autorotation remain uncalibrated.
- Run `FlightLab --inflow-regression` for idle, ground effect, collective step convergence and descent recovery. Run `Sim2027 --ah64-test` to check startup and liftoff in the vehicle simulation.

## Cruise trim diagnostics

Run `python apps/FlightLab/cruise_checks.py --output build/cruise` from the repository root. Compare only Valid=1 rows within the same test. Each trim point starts from powered hover. The last converged point is a solver result and the sweep ends at 150 kt. The roll and pitch pulses use a 2% command for 0.5 seconds. Pilot-hover speed is gust speed.

For transition-trim and forward pulses, the following CLI-only --set adjustments apply to the test rig for one run. They do not change the aircraft file. Example:

```powershell
build\Release\FlightLab.exe -v AH64 --test transition-trim --unit kt --speed 100:145:1 --set RigStabDeg=3 --set TailTrackFlow=1
```

- RigStabDeg adds a fixed angle to the horizontal tail lift calculation, positive trailing edge down (-10 to 35 degrees). It models neither rotor wake nor an automatic schedule. RigStabScale scales horizontal tail area (0 to 3).
- RigMastDelta rotates the main shaft forward by the specified degrees (-8 to 8). RigPitchScale multiplies longitudinal control gain and limits (0.5 to 2). Changing gain also changes hover sensitivity.
- MainPitch_Nm, TailRotorPitch_Nm, StabPitch_Nm and FinPitch_Nm are body moments, positive nose up. They sum to NetPitch_Nm in steady free-air trim. MainLong_deg is the actual rotor cyclic angle. PitchInput is the pilot command before hover trim.

## Scheduled stabilator and yaw tests

The AH-64 uses StabMode=0 (fixed) until the automatic schedule is calibrated. The following modes affect horizontal tail forces only. Use FlightLab parameters or the HelicopterDynamics XML attributes. Positive angles are trailing edge down.

- StabMode=1 interpolates StabLowDeg to StabHighDeg between StabLowKt and StabHighKt using true airspeed and holds the endpoints outside that interval. The default endpoints are both zero at 0 and 120 kt.
- StabCollectiveGain multiplies main blade collective minus StabReferenceDeg, in degrees. StabPitchRateGain multiplies the nose-up rate in degrees per second. Both gains default to zero. The sum with the interpolated angle is bounded to -10 through +35 degrees.
- StabMode=2 commands 25 degrees through 80 KTAS and returns to automatic scheduling above 80 KTAS. StabSlew limits movement in degrees per second. The default 10 deg/s is a test assumption. Equilibrium starts initialize at the target. Dynamic tests integrate actuator travel. RigStabDeg requires mode 0.
- TM 1-1520-251-10 section 2.68 documents the inputs, indicated range and approach command. The interpolation, gains and actuator rate are simulator parameters. No rotor wake, cockpit mode selector or visual stabilator linkage is included here.

Example experiments from the repository root

```powershell
$f = '.\build\Release\FlightLab.exe'
& $f -v AH64 --test transition-trim --unit kt --speed 0:140:5 --set StabMode=1 --set StabHighDeg=3
& $f -v AH64 --test lift-ramp --unit kt --speed 120 --trace --set StabMode=2 --set StabHighDeg=3
& $f -v AH64 --test forward-yaw-pulse --unit kt --speed 100 --input -0.02 --trace
```

Compare StabCommand_deg and Stab_deg during a ramp. Inspect StartPedalInput (pilot command before trim), TailPitch_deg, TailInduced_mps and PeakYaw_dps on pedal pulses. The current Apache pitch linkage has 10 degrees of longitudinal travel each way. Tail collective follows the TailCollective axis section, whose limits differ from the rotor metadata.

The Longbow drag comparison in cruise_checks.py uses a 41.60 square foot aggregate estimate (Naval Postgraduate School, Construction and wind tunnel test of a 1/12th scale helicopter model, Table 5.3). Subtracting 7.2 square feet of modeled tail profile drag gives about 3.195 square metres for the body. The comparison ignores induced drag and installation differences.
