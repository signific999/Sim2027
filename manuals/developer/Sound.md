# Sim2027 vehicle audio

Audio starts automatically for interactive vehicles and scenarios. Windows routes the stereo XAudio2 stream to the default playback device. Desktop playback is muted while another window is focused. VR stays live and uses the mounted camera orientation. Headset rotation relative to the mount is not yet included.

Set SIM2027_VOLUME before launching. The default is 0.65 and the range is 0 through 1. Zero disables audio. For example, in PowerShell from the simulator directory, run

    $env:SIM2027_VOLUME = '0.4'
    .\build\Release\Sim2027.exe --scenario Apron.xml

## Evaluation

### F-16

Ready for Takeoff remains hot. Select Engine Off on the runway, keep the throttle at idle and press J once. The simulated starter drives a 25-second start with light-off at 5.5 seconds. This is a listening approximation. The F110 idle loop fades in as starter sound falls away. C drives the powered canopy. Opening it changes exterior detail, with gap noise dependent on airflow. Dynamic wind responds to airspeed, crossflow, exposed gear, airbrake and maneuver buffet.

Use `build/Release/Sim2027.exe --f16-audio build/falcon-trial` with an unused directory. Paired parked cockpit and exterior WAVs start the engine at 1 second, close the canopy at 28 seconds and reopen at 32.5 seconds. The test checks fuel and thrust onset, idle handover, motion endpoints and cabin attenuation.

### Raceta

The existing FlightSystem="Raceta" selects the rocket mix. The bank skips legacy jet layers and reads [atmospheric exhaust](../../sounds/Raceta/Source.txt). Missing audio produces a load warning and leaves synthesized thrust. The main engine controls ignition and rundown. Lift output adds sustained jet noise. Attitude, reverse, lateral and dorsal thruster demand drive short valve and flow sounds. These are audio estimates from the commanded loads. There is no change to thrust or input timing.

The mounted listener hears hull motion and cabin ventilation in vacuum. Airborne exhaust and external traffic attenuate with atmospheric density. Walking aft raises pump and door levels. Chamber pressure controls ventilation inside the lock, and the remaining pressure difference controls equalization hiss. Door and ramp travel trigger drive and end-stop sounds. Near the flight seat these reach the listener at reduced level. The lunar habitat retains its separate pressure cue.

Run `build/Release/Sim2027.exe --raceta-audio build/rocket-trial` with an unused directory. The paired 19-second WAVs prescribe lift at 1 s and ignition at 2 s. Air fades from 6 to 10 s, main thrust stops at 12 s, and attitude and translation jets fire between 14.5 and 17 s. The airlock WAV runs the lunar chamber controller from a station inside the lock. Vent at 1 s, open at 14 s, close at 25 s and refill at 37 s. Tests check vacuum silence, cabin energy, pressure, isolation and final seal. Use --sound-test for the shorter signal checks.

### R44

Run `build\Release\Sim2027.exe --r44-cycle build\r44-trial` with an unused directory. The two WAVs use the same live runway run. The cockpit is insulated and the exterior is a close aft perspective at fixed gain. The test starts the helicopter at 2 seconds and engages the clutch at 8 seconds after a period of engine-only idle. It increases collective to 32% and lowers it between 80 and 91 seconds, closes the manual throttle at 95 seconds and forces the engine running state off at 106 seconds. The recording continues to less than 5 shaft RPM. This takes several minutes with the existing drivetrain model. Use --r44-preview with a new WAV path for the shorter synthetic run.

The vehicle starter leads into a [recorded Cessna 172E idle](../../sounds/R44/Source.txt) pitched from crank speed. The six-cylinder recording carries combustion texture with quiet procedural exhaust underneath. The old helicopter field recording and legacy rotor loop both contain independent blade beats and are excluded. One main rotor pulse follows each visual blade passage (12.83 Hz at 385 rotor RPM). Tail noise follows the tail hub separately. With low manual throttle the engine pitch approaches the configured idle independently of the rotor. This approximates freewheeling for audio only. During cranking and belt take-up the starter and six-cylinder exhaust use crank speed. After synchronization the governor uses the combined inertia. Forced preview cutoff is a test event.

### AH64

Run `build\Release\Sim2027.exe --shaft-preview build\shaft-trial` with a new directory. The cockpit and exterior WAVs share one live runway simulation with scripted controls. The exterior mix is a close aft perspective at fixed gain. The pilot hears more exterior detail from the open right side.

| Time | Event |
|---|---|
| 0–2 s | Parked, engines off |
| 2 s | Shared starter engaged at minimum collective |
| Around 17 s | Light-off, then acceleration to governed speed by about 42 s |
| 44–55 s | Collective raised to 53% and lowered on the ground |
| 57 s | Second engine disabled |
| 62 s | First engine disabled, rotors continue turning |

The end is determined by the simulation reaching less than 5 shaft RPM. The rig has one starter and governor, with separate fuel and shaft power. The preview disables engines directly for the test. It adds no cockpit controls. There is no independent battery, ventilation, APU or clutch event. The original starter, idle and rotor recordings remain. Include the [shutdown recording credits](../../sounds/TwinTurboshaft/Source.txt) with the optional FlightGear sample.

The mixer uses main and tail blade passage rates separately. At 6,000 shaft RPM these are 19.28 Hz and 94 Hz. A load-dependent rotor pulse and transmission texture follow the actual rotor force and shaft power. The ground wash fades over two main rotor radii and with increasing speed. These are listening approximations. Use the separate air-flight preview below to compare right-side exposure and a forward descent.

### Piston aircraft

Run `build\Release\Sim2027.exe --piston-preview build\piston-trial` with a new directory. Each aircraft gets two 20-second stereo WAVs at the same master gain. The before files use Standard, the after files use the installed profiles. The script prescribes RPM and throttle, evaluates the native manifold pressure schedule and uses the live capture and mixer paths. There is no forward speed in these isolated comparisons.

* P51 exterior, aft quarter. Idle for 2 seconds, accelerate to 2,700 RPM by 7 seconds, cut throttle at 9 seconds, restore it from 12 seconds and run down from 16 seconds. Listen for an immediate change of exhaust and blower strength while the propeller holds speed.
* P38 closed cockpit. Start at 2,400 and 2,430 RPM. From 6 to 11 seconds the right engine converges to the left. At a 30 RPM split the six firing events per revolution give a 3 Hz beat. Listen for the left engine alone around 14 seconds and the right alone around 18 seconds. Use headphones.

Two more cockpit files per aircraft exercise the actual actuator commands and travel rates.

* Parked (12 s). Idle at 900 RPM in still air. Open at 1.5 s and close at 6.5 s. The engine becomes clearer with the canopy open. Rail and handle sounds follow travel. The two V12 profiles suppress extra gap noise below 6 m/s equivalent airspeed and fade it in through 44 m/s.
* Gear (20 s). Hold 2,150 RPM and 48 m/s. Command retraction at 1 s and extension at 10 s. P51 stops at 6 and 15 s, P38 at 9 and 18 s. Audio follows normalized actuator travel. The endpoint sound is a proxy for a mechanical lock. Reversing in transit does not produce a false endpoint.

The V12 profiles use optional [FlightGear sounds](../../sounds/PistonAircraft/Source.txt) for gear travel, stops and clicks. GearedV12 also uses a generic recorded piston engine loop with limited pitch variation. This is not a Merlin recording. Retain the source notice and FlightGear credits when copying the sound directory.

The mixer keeps separate crank, compressor and blade phases per engine. It does not force phase lock or change the governors. Equal RPM holds the phase difference reached during convergence. Exhaust pulse shape, blower frequencies and spool times are artistic approximations. The geared tone follows crank speed. The turbo tone lags load and boost. A windmilling disk retains blade noise after fuel cutoff. Stereo separation applies to mounted views. The flyby retains a common vehicle position. Run --sound-test for beat, synchronization, power, windmilling, shutdown and channel checks.

### Airflow

Run `build\Release\Sim2027.exe --air-flight-preview build\flight.wav` with an unused output path. This regression needs the installed F15D and AH64 definitions, meshes, polars and rotor recording.

* 0–12 s. The F15D panel solver samples a scripted pull from 3 to 28 degrees, unloads and sweeps from Mach 0.55 to 1.29. Engine controls are fixed. Buffet follows estimated loss of lift relative to linear lift, with onset at 8% and saturation at 34%. It is an audio cue, not a calibrated stall warning. The wave texture peaks at the authored drag peak and fades within 0.35 Mach. Remote shock timing is unchanged.
* 12–24 s. AH64 baseline cabin with a forward speed of 28 m/s and right-side flow. A scripted descent ramps to 4 m/s, then levels out. Rotor speed and load are prescribed.
* 24–36 s. Same input with the permanent right opening and optional rotor recording. The side opening admits more external sound on the right, with directional airflow and a load-dependent wash. The recording fades in during loaded forward descents and is low-pass filtered to soften the already limited source. This is a blade-interaction approximation, not a vortex-ring-state detector.

Run `build\Release\Sim2027.exe --air-preview build\air.wav` with an unused filename. The stereo output contains seven 15-second segments at fixed master gain.

| Start | Script |
|---|---|
| 0, 15, 30 s | F15D isolated airflow with Standard, legacy-reference and Dynamic controls |
| 45, 60, 75 s | Same comparison with constant engine power |
| 90 s | P51 at 15 m/s relative airflow, canopy opens at 92 s and closes by 103 s |

Each fighter segment accelerates to 600 kt, slows to 240 kt and cycles the airbrake from 10 to 15 s with alternating crossflow. Only Dynamic reacts to the brake and lateral component. Reference reproduces the historical mph interpolation, density gain and cap inside the modern mixer. It is a listening fixture only. The preview uses synthetic state and bypasses live actuator and camera bindings.

The F15D opts into dynamic wind. Equivalent speed controls the rush, exposed gear and brake noise. True airspeed controls sample pitch. The pressure proxy uses the simulator's existing density ratio capped at sea level. Crossflow shifts a small component of cabin noise laterally. A partially open canopy adds a whistle and wider openings add turbulent noise. The P38 and P51 now use their authored suppression flags for listener filtering. Travel and endpoint sounds follow canopy movement. The endpoint click is a proxy for latching. No independent latch sensor or calibrated aerodynamic separation signal drives this mix.

Run these from . after a Release build.

    .\build\Release\Sim2027.exe --sound-test
    .\build\Release\Sim2027.exe --sound-device-test
    .\build\Release\Sim2027.exe --sound-preview build\listening.wav

The first checks installed sample banks, stereo energy, shutdown, mechanical events, delay, Doppler and shock timing. It expects the local vehicle WAV files. The second adds a half-second silent XAudio2 stream. The last renders a 30-second stereo WAV to an unused path using scripted inputs and the live mixer. This is a listening fixture, not a recorded flight.

| Start | Listen for |
|---|---|
| 0 s | F-15D cockpit acceleration and burner |
| 5 s | Fixed observer, Mach 1.5 pass, delayed double boom |
| 10 s | P-51 propeller acceleration |
| 15 s | R44 rotor and blade pulses |
| 20 s | Corvette shift and tire slip |
| 25 s | Water wash and hull impacts |

For an interactive evaluation, compare the same F-15D power change in Normal, Follow and Fixed views. On rollout listen for initial strut loading and subsequent rolling noise. Compare the R44 at low and high collective, the Corvette under acceleration and braking, and the Truman underway with the passive Pontoon.

## Implementation and limits

The main thread samples each scene unit and keeps up to 48 seconds of local position and operating state. A worker mixes 10 ms blocks at 48 kHz. The listener receives the newest arrived emission. Speed of sound is estimated at the source. This is a local propagation approximation with a synthesized double impulse, no reflections or terrain shielding. History starts at scene entry and resets on large position changes.

The loader reads 8-bit and 16-bit PCM mono or stereo WAV files referenced by vehicle XML. It mixes each clip to mono for positioning and applies a short loop crossfade. Up to four motors have independent sample controls per vehicle. All layers share one vehicle position. Missing recordings use procedural sound. Rotor, propulsion, tire, water and mechanism levels are initial tuning values. The audio engine does not modify physics. Offline tour export remains silent.

## Armored Car diesel

The original vehicles/ArmoredCar/engine.wav is the main idle recording. It stays audible at speed. The three additional loops in sounds/ArmoredCar follow crank speed, with overlapping transitions at 600-1030, 950-1575 and 1725-2475 RPM. Torque controls the additional exhaust level. The existing starter, combustion pulses, turbo, fan and cabin filter remain in the mix. These layers blend different vehicles to approximate a heavy six-cylinder diesel.

Include sounds/ArmoredCar/Source.txt when distributing the sounds. The file lists the recording credits and licenses. Run Sim2027.exe --sound-test for steady-state checks, or Sim2027.exe --road-preview ArmoredCar Diesel.wav for a scripted exterior and interior run.
