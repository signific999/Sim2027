# Fleet sound review

**F-16 sound update.** The [optional cold start](Sound.md#f-16), powered canopy motion and latch, progressive cockpit insulation and dynamic air response are implemented. The table below records the baseline.

**Raceta sound update.** The [rocket mix](Sound.md#raceta) now covers thrust transitions, internal vibration, maneuvering jets, cabin ventilation and pressure-dependent airlock machinery. The rows below document the original findings. Truman is the next high-priority vehicle.

**R44 sound update.** Recorded startup and engine layers, two audible main blade passages per revolution, tail rotor, load response and a separate engine unload transition are now in the PistonRotor mix. See [R44 evaluation](Sound.md#r44) for the scripted cutoff and drivetrain limitations.

**AH64 sound update.** The shared starter, two turbine voices, main and tail rotor passages, transmission, ground wash and coast-down are implemented. The additional FlightGear shutdown recording brings the register to 42 installed and 32 archive-only hashes. See [AH64 evaluation](Sound.md#ah64). Older findings below record the baseline.

**Listening revision.** The [register](../../audit/air-archive.csv) now covers 41 installed and 32 archive-only WAV hashes. Four FlightGear recordings support the revised geared engine, handle and landing gear effects. Both piston profiles have softer compressor tones and separate parked canopy and full-travel gear previews.

**Piston engine update.** P51 now has a geared blower and direct exhaust mix. P38 has two independently phased and panned turbo voices. Both use the loaded propeller geometry, manifold pressure and fuel state. The original inventory and priorities below describe the pre-change fleet. See [piston comparisons](Sound.md#piston-aircraft).

**Second pass.** F15D now has maneuver buffet and wave-drag texture. The AH64 uses right-side exposure at both stations and the verified FlightGear blade vortex sample. The [register](../../audit/air-archive.csv) now has 37 installed and 32 archive-only distinct files. The owner reports FlightGear provenance for the additional recordings. Only the rotor sample was added. See [rotor notes](../../vehicles/AH64/Docs/RotorAudio.md) and [comparison runs](Sound.md).

**Implementation update.** The review below records the pre-change baseline. The first pass adds F15D dynamic wind, airbrake and gear airflow, crossflow, opening noise, canopy movement and P38/P51 insulation. See [listening instructions](Sound.md) and the [local WAV register](../../audit/air-archive.csv). The register counts identical files once and records one example path. It covers loose WAV files only. Archive-only recordings remain outside the runtime pending provenance review.

The first investment should be opening the P-38 and P-51 cockpits acoustically. The second should be making engine load and operating transitions recognizable in those aircraft and the AH-64. Keep the F-16, R44, Corvette and diesel ArmoredCar as comparison runs. They have the strongest evidence of responsive mixing in their respective classes.

## Scope and evidence

Excluding demo vehicles, this audit covers 13 vehicle folders, 14 legacy definitions and one compact definition. ArmoredCar has two powertrains. F15D has both formats. All 42 nonempty legacy WAV references resolved and opened as 8- or 16-bit WAVs locally, counting repeated references. Shared F110, R44, Corvette, ArmoredCar and tire samples were present. The likely gaps below concern playback and coverage. A repeated file can have different controls, and loaded layers can be bypassed.

Reviewed [profile selection](../../src/vehicles/loading/vehicle_options.inl), [controls](../../src/vehicles/drive.h) and [bank loading, state capture and rendering](../../src/audio/sim_sound.h). The installed Release executable passed `--sound-test`. This is a source and asset audit with scripted mixer measurements. No fresh build, subjective listening, live actuator sweep or headset test was performed. Priorities reflect coverage and likely player feedback, not measured recording quality.

Shared effects include propagation delay, Doppler, direction and distance filtering, sonic shock, wind, wheel roll and slip, compression and shift impacts, gear movement, ignition, water wash and entry impacts when driven by state. Sources share one position per vehicle. Compact definitions lack dedicated sound declarations. Bank selection uses session type and the first definition for a directory, so verify the resolved path before attributing a bank to a particular variant.

## Cockpit findings

* Mounted views already reduce and filter the viewed unit. The additional listener insulation pass affects the entire scene, including traffic. R44, electric and specialized road banks always receive closed insulation. Other rigs receive variable insulation only with jets and a Canopy actuator. A skipped pass leaves the own-vehicle sample blend at its closed default while outside traffic misses that extra attenuation.
* F14B, F15D and F16 are the jet candidates. The F16 scripted closed/open RMS pairs were 0.0221/0.0397 at idle, 0.0355/0.0618 at 70% and 0.0450/0.1070 at full power. That is about 5, 5 and 7.5 dB more level open. The F14B curve test leaves 37% seal at 10% opening. Verify actual actuator travel and direction separately on each rig.
* P38 and P51 both have C commands, canopy groups and suppression settings. The jet gate excludes both. Wind currently responds to airspeed and mounted view, with indirect changes through filtering and gain. There is no dedicated crack whistle, open cockpit buffeting, travel or latch event. Gear hydraulics follow gear travel.
* No explicit permanent open-seat audio mode was found. Confirm seat exposure visually for Truman and any external mounted stations. A vehicle name or glass mesh cannot establish exposure. The scanner stores one insulation value across operator positions. Raceta has airlock sounds but no corresponding path through listener insulation.

### First change and acceptance criteria

1. Resolve exposure per listening station at load time. Support fixed enclosed, permanently exposed and actuator-driven seats. Bind actual normalized travel, preserve existing jet defaults and support the two piston canopies. Keep legacy behavior for unspecified seats. Avoid applying full attenuation blindly to definitions with insulation 1, such as AH64. Preserve a structural path for vibration and controls.
2. Crossfade exterior engine detail and nearby traffic with seal loss. Keep headset/intercom and structural cues stable. Add a brief unlatch, motion matched to manual or powered travel and one closure click. Drive a narrow leak sound at partial opening and broad buffeting at larger openings from relative airflow and density. In still air parked, opening should reveal the ramp without producing a high-speed roar.
3. Record identical runs at 0, 10, 50 and 100% travel and back, first parked beside a running neighbor, then taxiing and flying at matched power. Compare own engine and neighbor separately, high-frequency energy, RMS and peak headroom. Check interrupted travel, engine off, crosswind, camera changes and exterior observer invariance for listener filtering. Test one permanently exposed seat and one sealed control. Repeat mounted desktop and VR runs. The current scripted F16 check cannot detect broken bindings.

## Dynamic air proposal

Start with the F15D. A pilot should hear acceleration with power fixed, distinguish a hard pull from a straight pass at the same speed and hear the airbrake stay out after its actuator stops. Aim for readable cues first. These are tuning proposals without measured cockpit spectra.

### What the legacy F-15 did

The installed F14B, F15D and F16 wind.wav files are byte-identical. Their authored high volumes are 1.7, 3 and 1 respectively. The [F15D definition](../../vehicles/F15D/f15c_all.veh#L1132) spans 0–1500 with playback ratios 0.3–2.5 and volume 0.3–3. The local Sim80 and Sim2026 Library3D64/AeroDynamics.cs implementations of GetWindFreqVolume use body speed in mph, linear pitch and square-root volume interpolation. Density scales volume separately. Sim80 PCFS80/Modules/RigidBodyObject.cs passes these controls to SoundEffects.cs, where VolumeChange caps at 2 before listener scaling. This identifies a plausible source of the remembered character. The exact historical build and final listening level are unknown.

The [current mixer](../../src/audio/sim_sound.h) uses wind-relative speed multiplied by the square root of relative density, converts to ft/s for the sample, interpolates volume linearly and caps it at 1 before a separate wind fade. At sea level in still air the F15D sample reaches that cap around 231 knots and maximum pitch around 889 knots. The old pitch range extended to about 1,303 knots. At altitude the current pitch falls with density too.

|Still-air sea-level speed|Legacy pitch ratio|Current pitch ratio|Legacy volume control after cap|Current volume control after cap|
|---|---:|---:|---:|---:|
|150 kt|0.55|0.67|1.22|0.76|
|300 kt|0.81|1.04|1.60|1.00|
|600 kt|1.31|1.79|2.00|1.00|

These are control values before wind weighting, insulation, other layers and output gain. They cannot be read as loudness measurements.

### Proposed playback

1. **Steady rush.** Keep the familiar sample. Test the historical mph pitch range using true wind-relative speed. Shape level with dynamic pressure (q = ½ρV² in Pa, V in m/s), a soft knee and a low-speed fade to silence in calm air. Give high speeds room to grow. Avoid applying density twice. Keep the historical square-root curve as a listening reference. Compare at matched overall loudness.
2. **Canopy and direction.** Separate smooth closed-glass hiss from turbulent exposed airflow. Peak the leak whistle at a small gap, then trade it for irregular low-frequency pulses. Use signed local crossflow for a subtle left/right bias. A parked crosswind can be audible. Keep exterior flyby sound independent of cockpit-only turbulence.
3. **Maneuver buffet.** Blend a rough, intermittent rumble with aerodynamic separation or a calibrated approach to stall angle, weighted by available pressure. Release smoothly on unloading. If the solver lacks a reliable signal, defer the layer. G alone would give false warnings. Keep structural creaks separate.
4. **Configuration drag.** Use F15D Airbrake deployment fraction and pressure for a sustained aft roar, with a separate start/stop mechanism. Add gear-door cavity noise during travel and exposed-strut rumble while extended. On piston aircraft try flap-edge turbulence. Keep tire roll tied to contact.
5. **Atmosphere.** Let actual gusts change the rush. Test a subtle Mach-dependent change in texture only after the basic mix works. Keep the existing delayed sonic boom for remote observers. Avoid a cockpit bang when crossing Mach 1.

Implement as an opt-in airflow response resolved from definitions at load time. Preserve the current fallback. Feed smoothed scalar controls to the mixer and reuse the existing wind layer. Keep existing rolling-sample units separate. Check that a renamed example behaves identically.

### Listening trial

Render three otherwise identical runs with current, historical-reference and proposed airflow. Keep original levels for peak checks and make loudness-matched listening copies. Include wind-only stems and complete mixes. Start with a stationary calm cockpit, then a crosswind, a 150–600 kt sweep, a constant-speed pull and unload, airbrake extension/hold/retraction at an appropriate speed and a power reduction at fixed airspeed. Repeat at equal true speed in thinner air and equal dynamic pressure at different speeds. Test canopy movement parked and during low-speed taxi. Check for silence in vacuum, loop repetition, clicks, clipping and masked alerts. Ask listeners to identify acceleration, brake position and unload without looking.

## Additional effects absent from the reviewed vehicle mixer

|Priority and vehicles|Proposed sound and trigger|
|---|---|
|First · aircraft|Distinct gear uplock and downlock clunks on confirmed engagement. A stopped or reversed transit should never announce a false lock.|
|First · powered cockpits|Switch detents, relay clicks, avionics fan and ventilation spin-down. Let electrical power and equipment state make a cold cockpit audibly different from an energized one.|
|First · P38, P51, fighters|Short panel and harness creaks on load changes. Vary intensity with load rate, with a cooldown to prevent chatter.|
|Next · AH64 and R44|Rotor wash reflected from nearby ground or water, with a separate spray layer over water. Drive from rotor thrust and distance to surface.|
|Next · cars and aircraft|Rain on glass or roof, isolated droplets becoming a wash, tire spray on wet pavement. Require actual precipitation and wetness inputs.|
|Next · ArmoredCar, Kestrel, Bavaria, Corvette|Suspension rebound, loose gravel hitting the underside and individual surface joints. Use wheel travel and surface transitions to complement continuous scrub.|
|Next · Raceta and Truman|Local pumps, fans and door seals. Make machinery change with station and equipment state. Preserve the existing airlock cycle cue.|
|Later · supported avionics|Model-specific warning tones from confirmed warning states, with priority, cancellation and repeat rules. Verify each system before assigning a sound.|

## Vehicle priorities

|Vehicle|Current coverage|Next audible improvement|
|---|---|---|
|P51 — first|Two references to propeller.wav and synthesized motor and wind|Fix opening first. Separate exhaust under load from propeller blade rate. Add crank, catch, supercharger and throttle-back sounds.|
|P38 — first|Two runninglow.wav references and wind, separate motor controls but a common position|Fix opening. Pan engines by side and preserve small RPM differences. Test one engine stopped and a slow synchronization sweep.|
|AH64 — first|Two turbine start and idle sets, RotorUH60.wav and rotor synthesis. Hub capture resets motor count when active.|Verify independent starts and rundown before buying clips. Separate turbine speed from rotor speed, replace the generic rotor cue with matched main and tail rotor sound and add transmission whine.|
|Raceta — high|Wind, paired Engine.wav, Viper idle and thrust, jet-like spool and burner synthesis, airlock activity|Separate rocket ignition, sustained thrust and cutoff. Retain cabin vibration in vacuum. Follow pressure and door state for airlock hiss and isolation.|
|Truman — high|Marine load, low-frequency propulsion and water effects, no dedicated clips|Add machinery and propeller wash with distinct bridge and exposed deck perspectives. Test low-speed maneuvering.|
|Kestrel — medium|Electric shaft harmonics, road contact and fixed cabin treatment|Add reduction gear, regenerative coast and mast motion if audible at the station. Check low-speed terrain feedback.|
|ArmoredCar EV — medium|Electric synthesis and tires, no dedicated motor clip|Confirm EV bank selection beside diesel in one scene. Add inverter load, cooling and heavy suspension travel.|
|Bavaria — medium|Sport six-cylinder synthesis, overrun and tires. Two Engine7 references bypassed by road-six rendering.|Add measured intake and exhaust under load and compare lift-off with the Corvette.|
|F15D — medium|Legacy twin fan, interior, burner, wind and shared F110 bands. Compact file has no clips.|Verify both launch paths. Add staggered spool-up and distinguish the two engines at idle.|
|F14B — refine|Shared F110 plus twin starters, engine, interior, burner, wind and gear rumble|Check rumble against wheel contact. Its sample uses airspeed and gear state. Add canopy drive and wing sweep movement.|
|F16 — refine|Shared F110 supplies burner coverage alongside fan, interior and wind|Keep as canopy reference. Add starter and latch sounds and compare partial opening with full opening.|
|R44 — refine|Rotor and piston recordings, synthesized starter replacing the starter loop, blade pulses and load, fixed cabin|Add tail rotor and freewheel rundown. Verify any removable-door configuration before adding exposure controls.|
|Corvette — refine|Dedicated idle, intake, pull, rev and C5 layers, V8 synthesis, tires and cabin|Check shift transients and exhaust decay across views. Preserve throttle detail at low speed.|
|ArmoredCar diesel — refine|Idle plus three speed bands, combustion, turbo, fan, starter, tires and cabin|Add driveline lash and chassis movement on rough ground. Preserve smooth band transitions.|

For repeatable comparisons see [Sound evaluation](Sound.md). Extend the existing checks with the piston canopy sweep, independent AH64 starts and an EV/diesel pair before using sample count as a measure of progress.
