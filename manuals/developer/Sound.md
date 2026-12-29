# Sim2027 vehicle audio

Audio starts automatically for interactive vehicles and scenarios. Windows routes the stereo XAudio2 stream to the default playback device. Desktop playback is muted while another window is focused. VR stays live and uses the mounted camera orientation. Headset rotation relative to the mount is not yet included.

Set SIM2027_VOLUME before launching. The default is 0.65 and the range is 0 through 1. Zero disables audio. For example, in PowerShell from the simulator directory, run

    $env:SIM2027_VOLUME = '0.4'
    .\build\Release\Sim2027.exe --scenario Apron.xml

## Evaluation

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
