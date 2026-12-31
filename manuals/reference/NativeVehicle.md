# Native vehicle definitions

This reference covers the Sim2027 XMLObject .veh reader. The allowlists at the end come from the loader. The other tables describe verified fields and common workflows, not every nested legacy property. [VehicleSchema.md](VehicleSchema.md) covers the historical serializer. [Vehicle and world architecture](../developer/Vehicle-and-World-Definitions.md) describes the design direction.

## Approach instruments and oxygen

Under `Avionics`, use the following optional elements for the native cockpit. Reload the vehicle after changes. Existing geometry and compact vehicle definitions are unaffected.

```xml
<Approach Airport="KSLC" Runway="34R" Radio="VOR1" RangeNm="80" />
<OxygenSupply Litres="10" LitresPerHour="0.5" />
```

The three fighters use a **simulated fixed approach preset** for KSLC 34R. This is a geometric instrument exercise. It neither receives real radio signals nor models tuning, terrain masking or magnetic variation. The preset frequency is the selected XMLRadio's FrequencyStart in MHz. It does not identify a real station. Set Radio to one unique Radios entry's Name, with a positive FrequencyStart within FrequencyMin and FrequencyMax. Airport selects an installed ICAO and Runway selects its open end, including any displaced threshold. Use a positive RangeNm up to 200. The loader rejects invalid or duplicate settings. Missing airport content produces a diagnostic and no reception.

Rig::evaluate supplies XMLAvionicInput Source values at Index 0. ApproachFrequency gives the preset MHz. ApproachCourse gives the rounded true incoming course in degrees. ApproachBearing gives the true bearing to the threshold. ApproachRange gives slant distance in nautical miles. ApproachDeviation gives a signed angular course correction in degrees, positive right. ApproachGlide gives the signed slope correction in degrees, positive up, using the runway's authored slope and a 15 m crossing height. The two corrections centre behind the threshold. Off Earth or beyond range the bearing, distance and corrections return zero, raising the range flag where fitted. The course and preset remain selected. Legacy unqualified Radio and Function bindings still produce diagnostics.

OxygenLitres supplies the remaining indicated liquid volume. The F-14B example assumes 10 litres initially and a constant 0.5 litres per simulated hour, with a zero floor. These values are illustrative. The gauge does not model crew physiology or regulate life support. Litres must be positive and LitresPerHour nonnegative. Each source requires its corresponding configuration. The component test exercises the three aircraft on and off course, signal loss, and the oxygen gauge after one hour.

## Local mesh cache

The native loader reuses baked geometry and textures in each installation's `build/vehicle-cache`. A mesh or texture change can create a new entry. Loading a rig refreshes the directory timestamp without modifying its files. Keep the numeric folder names and the `--check-vehicle` cache line intact for offline cooking.

Above 8 GiB the loader removes the least recently used complete entries until about 6 GiB remains. It checks after a bake and on the first cache hit, then at most once every two minutes for further hits. Active rigs and entries used in the last two minutes can temporarily exceed this budget. The next check retries cleanup. Staging folders, unknown files, links to other directories and packaged resources are outside this policy. Each installation has its own budget.

## Detachable surface cargo

For a cruiser variant, set `CarrierBase` to a complete sibling .veh filename and supply one Stores block with the selected DetachableCargo. The variant can override Name and Category. The selected file owns its DefaultVariant marker. Set it on only one file in the folder. The stock `Raceta` alias selects `Raceta.veh` with standard freight. Select `Raceta/ScoutCarrier.veh` for the Scout pod.

The [definition resolver](../../src/vehicles/loading/vehicle_definition.h) loads the base and selected pod before assembly, startup discovery and sound bank selection. Both Raceta choices have two RocketEngine motors and the Fast and Clean and Cold and Dark profiles. The editor resolves its in-memory snapshot against the original file directory. Restart after editing a base or variant and recook any changed geometry.

Run `python tools/vehicles/check_fleet.py --strict vehicles/Raceta` to check both choices and the folder alias. The native `--check-vehicle` command emits a UTF-8 `Metadata:` JSON line with name, category, motors, startupProfiles and carrierBase. The last field is the declared sibling filename, empty for a complete vehicle. The cache line remains available to the cooker.

The [Scout vehicle guide](../developer/Scout.md) describes the native XMLObject Stores extension, selection rules, units, docking controls and scenario example. `Role="DetachableCargo"` binds an XMLStore on a cruiser to a nested pod .veh. A pod may itself carry a `Role="Rover"` store. The simulator and editor resolve the module before mesh preparation. Reload the scenario and recook after changing geometry or bindings. Untyped legacy stores and the compact vehicle.xml path keep their prior behavior.

## Car lighting

The XMLObject loader resolves `Lights/Lens`, `Spot` and `Point` inputs before rendering. `Source` is required. `Requires` and `Unless` are optional gates using the same names. Unknown channels and reserved names used as accessory targets fail loading. See the [vehicle control guide](../vehicles/Vehicles.md#vehicle-accessory-switches-and-lighting) for keys, optical units and examples. Compact vehicle.xml is unchanged.

| Source | Meaning |
|---|---|
| Running | Headlamps or ParkingLights selected. Missing switches count as off. |
| DRL | Primary wheel drive running with Headlamps off. |
| SignalLeft, SignalRight | Selected side or hazards, 1.5 cycles per simulation second, 50 percent duty, lit first. |
| LeftActive, RightActive | Same selection throughout both phases. Use as Unless to reserve a dual-purpose lamp. |
| Brake, Reverse, Engine, Always | MainBrakes above 0.02, negative gear, running drive or constant power. |

Switches are per instance and start off unless a scenario selects them. `Rig::draw` combines simultaneous lens levels by maximum brightness. Restart after edits. Source and switch changes do not require new geometry. Changing material bindings or the FBX requires a new cook for packaged vehicles. Run `Sim2027.exe --car-lights` to check both cars and write 1600 by 900 RGBA views to build/car-lights.

## Cruiser exterior lighting

For XMLObject vehicles with FlightSystem="Raceta", each optional Lights/AircraftLight requires a case-sensitive Circuit. Supported names are Nav, Beacon, Strobe, Formation, Hull, Landing, Taxi, Corner, ForeLeft, ForeRight, AftLeft, AftRight, Ramp, Threshold, Search, Bay, Main, Jet0 through Jet3, Roll, Pitch and Yaw. These use the aircraft fixture units, flash intervals and limits below. Cruiser circuits own switching and aiming. Use body fixtures without aircraft actuator, sweep or section conditions. The compact format is unchanged. Missing fixtures leave the bank empty. Unknown circuits fail loading. Reload the vehicle after edits.

The cruiser controller updates Rig::cruiserLamps. Rig::drawAircraftLights submits beams separately from point-source glare. The optical pass samples depth at the source and uses the headlamp bloom and diffraction shader. Strips retain their line geometry. The Raceta wing covers use resolved HDR emission for the position lights and the two white strobe pulses. The existing bloom pass scatters only visible pixels. Optical glare fades in per eye as the 0.48 m lens falls from 5.5 to 1.5 projected pixels. Lens emission still works with bloom disabled. Fixed Hull fixtures illuminate the ship through a baked field with 192 by 144 by 36 samples at 0.2 m spacing from body coordinates (-16,-14.4,-3.6) in forward-left-up metres. Brightness changes at runtime. Changes to Hull position, power, beam or range require a new bake. Run tools/bake_raceta_hull.py with Blender against the cruiser geometry cache after geometry or fixed reflector layout changes and rebuild. The bake is separate from vehicle cache keys. Run Sim2027.exe --exterior-test for keyboard, touch, USB, preset, acquisition and rendering checks.

## Aircraft exterior lights

XMLObject .veh files can declare up to 64 AircraftLight elements under Lights. Reload the vehicle to apply edits. The native loader resolves bindings after controls load, independently of cached geometry. Missing fixtures leave the previous behavior intact. Compact vehicle.xml is unchanged.

```xml
<Lights>
  <AircraftLight Role="Position" Mesh="1" Node="WingL" At="-0.961 9.21 0.226"
    Optical="true" Aperture="0.044" Lens="true"
    Axis="0.57 0.82 0" HalfAngle="59" RGB="1 0.012 0.004" Size="0.052" MaxSweep="25" />
</Lights>
```

| Attributes | Meaning and validation |
| --- | --- |
| Role | Required. Position, Recognition, AntiCollision, Formation, Flood, Refuel, Landing, Taxi or Approach. |
| At, RGB | Required space-separated triples. Rest position in body metres (forward, left, up), each within Â±200. Nonblack linear RGB channels from 0 to 1. |
| Mesh, Node | Optional pair. Zero-based exterior mesh and exact animated node name. Otherwise attached to the body. |
| Size, End | Size in metres from 0.001 to 1 (default 0.05). Optional second position makes a strip 0.005 to 10 m long. |
| Optical, Aperture | For non-cruiser point fixtures, Optical="true" selects the shared glare pass and requires the aperture diameter in metres (0.001â€“1). Defaults to false with Aperture omitted. Size remains the legacy sprite and spot softness parameter. |
| LensObject | Exact exterior FBX object name. Optional. Requires Optical and excludes procedural Lens. Uses the entire object unless a face or patch selector is supplied. Mesh and Node must match the animated owner. Each owner supports eight independent switching groups. Fixtures with identical switch, flash and interlock fields can share a group even with different tints. |
| LensFaces | Optional comma-separated zero-based FBX polygon indices and inclusive ranges in increasing order, for example `24-31` on the F-15 taxi lamp. Requires LensObject. An invalid range or missing object fails the cook. |
| Lens, LensAxis | Lens="true" adds a 1 mm thick emissive disc centred at At when lit. Requires Optical. Defaults to false. Optional LensAxis is a nonzero local direction triple, normalized on load, valid only with Lens. Defaults to Axis. Supply LensAxis when a lens has no Axis. The disc normal does not redirect the beam. |
| LensPatch | Optional diameter in metres (0.001 to 1), mutually exclusive with LensFaces. The cook splits the original skin triangles inside a sphere centred at At and switches only the enclosed area. A patch that misses the object fails the cook. |
| LensDuplicate | Optional second exterior object name. Omit unless an unbound duplicate of LensObject should be excluded. The cook checks matching vertex and face counts and vertex separation below 0.5 mm. |
| Axis, HalfAngle | Optional nonzero outward direction, normalized at load. Lens visibility half-angle 1â€“180 degrees, default 90 with Axis, omnidirectional without it. Explicit angle requires Axis. |
| Range, Beam, Power | Range (0.1â€“1000 m) and cone half-angle (1â€“89 degrees) together add a spotlight and require Axis and a point source. Relative Power defaults to 1, minimum 0.001, maximum 10 for sprites or 50000 for spots. |
| Period, On, Phase | Steady by default. Flash cycle 0.1â€“60 s and lit duration 0.005 s through one cycle are paired. Optional start offset 0 through one cycle in seconds, default 0. |
| Gear | Optional Up or Down requires the bound gear actuator to be within 1% of that stop. |
| MinSweep, MaxSweep, GearOverride | Optional sweep limits in degrees from the 20Â° forward stop plus travel. Lower exclusive (default âˆ’1), upper inclusive (default 90). Requires sweep control. GearOverride=true bypasses the interval with gear down and requires MinSweep. Default false. |
| Section, Low, High | Optional resolved section output in its native units, lower inclusive and upper exclusive, defaults âˆ’1e9 and 1e9. Empty intervals fail loading. |

Rig::drawAircraftLights submits spot illumination separately from source visibility. Optical points use the same depth-sampled glare and per-eye 1.5 to 5.5 pixel transition as the cruiser when the emitting face is visible. Without a visible disc the optical source remains active throughout its viewing sector. Strips and legacy points use depth-tested sprites. Reload the definition after edits. Changes to solid cover bindings, selections, tint, patch placement and switching slot assignments invalidate cooked geometry. Recook packaged vehicles after these edits. L toggles exterior master, initialized from engine enablement at startup. Approach indication operates independently with engines enabled. Anti-collision also requires an enabled engine. Position (including Recognition), anti-collision and flood groups start selected. Formation defaults on unless Lights has FormationOnStart="false". The F-14B and F-15D strips and the F-16 upper and lower formation lamps start off. Assign Aircraft / Formation lights in Controls to toggle them. K cycles automatic, taxi, landing and off, skipping unavailable beams. Automatic selects landing from 20 m/s when both exist. R toggles refuel lighting (initially off). A Refuel lamp with Section follows that section instead. Optional Lights attribute RefuelCommand names a ToggleActuator command ID whose actuators R also toggles, as on the F-14B probe.

Run `Sim2027.exe --fighter-lights` from the repository root to exercise the three aircraft and save 1920Ã—1080 RGBA captures under build/fighter-lights.

## Mesh visibility intervals

For XMLObject vehicles, each MeshList/XMLMeshLOD may specify an optional `MinViewRange` in feet. Without it the mesh is visible from the origin through the inclusive `ViewRange`. An explicit minimum excludes the lower endpoint and requires a finite upper limit with `0 <= MinViewRange < ViewRange`. Invalid intervals fail loading. The compact vehicle.xml path is unchanged.

For example, the F-14B interior ends at 90 ft. Its distant mesh uses `MinViewRange="90" ViewRange="150"`. At exactly 90 ft the original remains visible. The distant model takes over immediately beyond that point. Overlapping intervals intentionally draw together, as with the 40 ft cockpit detail layer. The limits use distance from the vehicle origin and scale together with view magnification in Rig::draw. Both eyes share this decision. The editor's high magnification preview shows the near assembly.

Reload the vehicle after editing. The loader resolves ranges from XML after either baking or reading the cache. Range-only edits do not require a new bake. Adding or reordering meshes requires recooking and checking mesh references. Deploy the matching definition and cooked package together. Older executables ignore the new lower limit and would draw overlapping variants.

## Carrier arresting hook

The native F14B example uses `Extras/ArresterHook` with `Enabled` set to true. Its fully deployed `Position` is in **feet** in the original vehicle axes (X starboard, Y up, Z forward). The loader converts this point once. The optional child below selects a damped hinge for carrier deck contact and arrestment.

    <Articulation Node="HookRoot" TravelDeg="75" HoldNm="1600" DampingNmsPerRad="450" />

All four attributes are required. Bind an existing top-level animated exterior node whose pivot is forward of and above the deployed tip and within 0.1 m laterally. The pivot comes from the cooked mesh in meters. Link length is the pivot-to-tip distance. The hook swings aft and up about the aircraft lateral axis. Travel from full deployment must be positive and at most 90 degrees. Hold-down torque in NÂ·m and viscous resistance in NÂ·mÂ·s/rad must be positive. The example resistance values are estimates.

The fully deployed Hook actuator enables the deck solver. It balances wire tension, resistance and deck support each physics step. The visible node and the two cable legs follow the same angle. Without this child the existing fixed-tip behavior remains. Compact definitions are unchanged. Restart to reload. Check `articulatedHook` and `hookLengthM` with `--check-vehicle`. Existing animated pivots require no new mesh cook.

## Piston rotor sound

An optional XMLMotor JetStartKey is one uppercase A-Z key on a single TurbofanEngine with SoundProfile="F110". Omit it for existing instant engine behavior. Check jetStartKey in --check-vehicle. With an Off startup motor, pressing the key starts a simulated 25-second sequence, provided fuel and operating conditions permit. Rig::power drives RPM, fuel and thrust during the start. The mixer follows elapsed starter time. On the Canopy XMLActuator, optional SoundRole="PoweredCanopy" selects powered travel, endpoint clicks and a progressive seal. Other actuator sound roles are rejected. The default retains the ordinary motion cues. These native settings require reloading the vehicle. The compact vehicle.xml path is unchanged.

The R44 uses `SoundProfile="PistonRotor"` and `<Aerodynamics MainSoundBlades="2">`. MainSoundBlades is an optional integer count from 1 through 12 on a native PistonRotor definition with rotors. Invalid values and incompatible profiles fail validation. If omitted, the live mixer uses the main rotor's resolved blade count. Check the mainSoundBlades entry in the --check-vehicle Components line. Restart to reload. This audio-only override changes neither the rotor solver nor the cooked geometry. Compact definitions are unchanged.

On native single piston rotorcraft, the existing Commands/Cmds command with Onpress="TogglePistonClutch" and Id="C" enables the belt clutch. Check beltClutch=1 in --check-vehicle after restarting. Without the command the shaft stays coupled. IdleRPM must exceed StarterCutoutRPM (equivalent shaft RPM) and IdleTorque must be positive. Cold parked starts separate crank and hub speed. The startup model estimates 12% unloaded inertia and three seconds of belt tension buildup. Airborne starts use the coupled governor. Compact definitions are unchanged.

For this belt-driven piston layout, EngineSpeed in Percent and ShaftRotationVelocity use the same governor target as 100%. The two inputs follow crank and rotor speed independently. The existing IdleManifoldInHg and RatedManifoldInHg values are absolute intake pressure endpoints in inches of mercury. Both are required and positive, with rated above idle. The ManifoldPressure instrument interpolates by governor throttle, limited to ambient pressure, and equalizes at zero crank speed. The R44 endpoints of 9 and 28.5 are estimates for the gauge, independent of the torque model. Reload the vehicle after edits.

The R44's two audible passages per revolution match its listening fixture. Its HeliSharp handling preset retains four blades. At 1,632 shaft RPM the 0.2359 gear ratio gives approximately 385 main rotor RPM and 12.83 audible passages per second. Tail sound uses the second hub's blade count, gearing and load.

## Twin turboshaft sound

The AH64 example sets `SoundProfile="TwinTurboshaft"` on XMLObject and `SoundRole="MainRotor"` on one XMLMotorSound with SoundSource RPM and a SoundFile. Both are dimensionless and case sensitive. Under this profile the loader requires two TurboshaftEngine motors, a Silantro main and tail pair in that order and exactly one marked main rotor recording. Other RPM clips follow their owning turbine. Unmarked legacy definitions retain the previous mix. See the resolved sound field from --check-vehicle. Restart after changes. No geometry cache or compact vehicle format changes are needed.

The shared starter uses the first readable StarterSequence recording once per engagement. RPM clips use their existing low and high RPM, pitch and volume curves. The rotor clip follows gearbox RPM independently of turbine operation. Transmission and blade layers use engine output, actual hub gearing, blade count, rotor force and radar height. The optional shutdown recording lives in sounds/TwinTurboshaft. Missing recordings omit the affected layer while procedural rotor and mechanical sounds remain.

## Piston aircraft sound profiles

On the native XMLObject root use `SoundProfile="GearedV12"` for crank-driven blower sound (P51) or `SoundProfile="TurboV12"` for a lagged exhaust-driven compressor (P38). These dimensionless selectors require one to four TurboPistonEngine motors and one linked propeller per motor. Other combinations fail validation. Without the attribute these piston aircraft use Standard. Compact definitions are unchanged. See the sound value in the --check-vehicle Profiles line.

The mixer reads crank RPM, manifold pressure in inHg, ambient pressure in Pa, fuel, starter and mixture state. Blade passage follows the absolute transmission GearRatio and the Propeller Blades count. Cockpit pan uses the signed hub position relative to the vehicle origin. Existing recordings remain as texture under synthesized orders. With missing recordings the synthetic layers still run. Restart to reload definitions and banks. The resolved blade count is transient and does not change the cooked geometry format.

## Wind response

Dynamic also enables an audible lift-loss estimate on fixed and flap panels with upright normals and table polars. The panel solver compares actual lift with a near-zero linear continuation at the slat-adjusted angle and averages by dynamic pressure times area. This observation does not feed back into force calculations. Wave texture follows the existing Mach schedule when wave drag is enabled. Without suitable tables or a wave schedule, the corresponding sound is absent.

Two optional settings are illustrated by vehicles/AH64/AH64.veh. Restart after editing. Both are read from native XML and require no recook.

| Location | Values and validation | Audio use |
|---|---|---|
| Interior/OperatorPositions/XMLOperatorPosition attribute AcousticOpening | None (default), Left or Right, case sensitive. Invalid values fail validation. | Mounted seat only. A permanently exposed side takes precedence over the ordinary cabin or movable canopy filter. The check command reports openSeats. Does not alter geometry. |
| Aerodynamics attribute RotorVortexFile | Optional local .wav basename for definitions with Rotors. Directory components, other extensions and non-rotor definitions fail validation. | The mixer reads a PCM loop beside the definition. If absent or unreadable it reports the missing recording and retains normal rotor sounds. Relative descent and forward speed in m/s, normalized rotor speed, load and density govern the layer. |

On native XMLObject aircraft, use `<Aerodynamics><WindSound Response="Dynamic">â€¦</WindSound></Aerodynamics>` as in vehicles/F15D/f15c_all.veh. The case-sensitive dimensionless selector defaults to Standard. Other values fail validation. Check the airflow entry in the --check-vehicle Profiles line. Restart the simulator to recreate banks after editing. Compact definitions retain standard behavior.

Standard retains the legacy importer's ft/s interpretation. Dynamic treats LowVelocity and HighVelocity as mph, uses true relative airspeed for sample rate and density-adjusted relative speed for gain. LowFrequency and HighFrequency are playback ratios. LowVolume and HighVolume are linear gain controls subject to soft compression. The native mixer adds procedural airflow even when the sample cannot load. Dynamic uses the existing Airbrake and gear actuator conventions. The setting does not affect rolling sample units or the physics cache.

## Validate a change

Run from the workspace root after building Release. Use the same asset tree as the simulator.

```powershell
.\build\Release\Sim2027.exe --check-vehicle vehicles/Kestrel/Kestrel.veh
python tools/vehicles/check_fleet.py vehicles/ArmoredCar
python tools/vehicles/check_fleet.py
python tools/vehicles/vehicle_reference.py --check
python tests/vehicles/definition_test.py
```

The first command assembles one rig and reports resolved profiles, component counts, dry mass and cache location. Append --livery and a name for a particular paint scheme. The fleet tool emits a JSON array, checks startup names and checks default selection when passed a folder or run across the fleet. A single file check omits sibling comparisons. Exit 0 means no errors. Add --strict to fail on warnings too. Missing assets, invalid parameters and failed loader checks require attention. Livery selection is informational. The tool covers native .veh only. Successful assembly does not exercise sound samples, control response, flight performance or every legacy tag.

## Discovery and reload

Place each family in vehicles/Folder. The folder ID selects the marked default, otherwise the first sorted .veh. With multiple files use Folder/Name.veh for explicit variants. Set DefaultVariant="true" on one XMLObject in a family. The older Simulation/DefaultVariant child text is also read. Multiple defaults are errors in the fleet check. See [vehicles.h](../../src/vehicles/vehicles.h) and [start metadata](../../src/vehicles/vehicle_start.h).

The compact vehicle.xml version 1 path is used when no .veh is found in the folder. It has independent attributes such as kind, engine, mass, fuel, inertia, area, span, rating, consumption, ratio and radius, plus a passive kind. Do not add native options there. F15D illustrates .veh precedence.

Reopen the vehicle or restart the session after edits. Restart the launcher to refresh discovery. For distributed geometry update the cook when meshes or derived render inputs change. Preserve source assets separately from vehicle.s27.

## XMLObject attributes

| Attribute | Values and default | Effect |
|---|---|---|
| Name, Category | Display strings, fallback ID and Other | Library metadata. Use Marine for ships. Category does not select forces |
| DefaultVariant | true or false, absent unless marked | Select the folder alias |
| SoundProfile | Standard, Sport, Diesel, V8, PistonRotor, TwinTurboshaft, F110, GearedV12 or TurboV12 | Select built-in mixing and sample behavior alongside XML sounds. Standard opts out of named banks |
| ExpeditionMast | true or false, default false | Electric rover mast controls and the existing expedition display geometry |
| SuspensionReferenceGravity | Positive m/sÂ², absent disables scaling | Electric rover reference for static sag |
| SuspensionScale | Positive ratio, default 1, requires reference gravity | Multiply springs and anti-roll bars by min(1, scale Ã— local surface gravity / reference gravity). Dampers use the square root |
| TitanPowerScale | Positive ratio, default 1 | Multiply electric peak torque and power only on Titan |
| TitanSlipAllowance | Fraction 0 through 1, absent retains drive value | Full-throttle allowance on Titan. Diagnostic -1 means no override |
| FlightSystem | Omit for normal assembly, Raceta for the cruiser | Select dedicated cruiser code |
| FlyByWire | Omit or F16, incompatible with FlightSystem | Select the F16 controller |
| GlassReflection, GlassRoughness | 0 through 2 and 0 through 4, both default 1 | Glass material scales |
| GlassAbsorption, GaugeReflection | 0 through 1 and 0 through 2, defaults 0.009 and 1 | Optical material settings |
| OuterGlassNodes, InnerGlassNodes, GaugeGlassNodes, LensGlassNodes, CoatedLampNodes, ShellGlassNodes | Semicolon-separated node names, omit if unused | Assign a node once across these lists |
| NormalMapFormat, CompanionORM | Auto, DirectX or OpenGL and a true flag, default Auto and off | Normal decoding and companion material lookup. CompanionORM also applies to alpha-emissive paint. A matching *_orm.png supplies linear occlusion, roughness and metalness while paint alpha retains the emission mask. Recook geometry and reload after changing the maps. |

Example from the expedition rover, showing only the relevant root attributes

```xml
<XMLObject Name="Survey rover" Category="Cars and Trucks" SoundProfile="Standard"
           ExpeditionMast="true" SuspensionReferenceGravity="1.352"
           SuspensionScale="0.64" TitanPowerScale="1.25" TitanSlipAllowance="0.65">
    <!-- Supply the normal mesh, chassis, motor and control definitions. -->
</XMLObject>
```

[Compatibility reader](../../src/vehicles/loading/vehicle_options.inl) handles older files without SoundProfile. Bavaria maps to Sport, ArmoredCar to Diesel, Corvette to V8, R44 to PistonRotor and F14B/F15D/F16 to F110. Electric motors disable the diesel mix. A legacy electric Kestrel stem or folder with no expedition attributes gets the original rover defaults. Any explicit expedition attribute replaces that fallback as a group. Declare the complete set when migrating. New files should explicitly select Standard when no specialized sounds are intended.

[Audio](../../src/audio/sim_sound.h) still implements the banks. SoundFile and SoundSource select clips and triggers. The reader handles LowSpeed/HiSpeed, LowFreq/HiFreq and LowVol/HiVol, or LowVelocity/HighVelocity, LowFrequency/HighFrequency and LowVolume/HighVolume for rolling and wind. Check --sound-test after changing banks.

## Component fields and consumers

| Path or feature | Current contract |
|---|---|
| MeshList, Interior/OperatorPositions | [Geometry preparation](../../src/simulation/loader.cpp) binds resources and seats. References to mesh nodes must survive re-export. Mesh liveries expose Name and Description |
| Properties, GroundPoints | Mass_Empty and Inertia use legacy conversions. GroundPoints uses Reaction, Damping and Friction. Points may reference SubmeshName and Index or supply Point. The position helper converts X,Y,Z feet to Z,-X,Y meters |
| Motors/Motors | Type and transmission links select a supported topology. Motors are required unless Buoyancy is present. Use a matching stock template for required nested data |
| TurbofanEngine, AdvancedTurbofanEngine | DryThrust and Afterburner in lbf, FuelLbs, IdleRPM, MaxRPM, MaxMilitaryThrottlePosition, NormalFuelRate, AfterburnerFuelRate. ThrustAltitudeTableAb and ThrustMachTable need increasing AltitudeFt or Mach keys and Multiplier values |
| [TurboPistonEngine](../../src/vehicles/loading/prop_loader.inl) | PropTransmission with AirfoilLinks, Torque/TorqueCurve, MaxFuelLbs, FuelLbs, CriticalAltitudeFt, RatedManifoldInHg, IdleManifoldInHg. FuelTanks/Tanks contributions are divided among prop engines |
| [PistonEngine or ElectricMotor](../../src/vehicles/loading/car_loader.inl) | Transmission uses ReverseGearRatio, Gear, DriveRatio, FluidClutchStallRPM and consecutive positive GearRatios entries with Gear and Ratio. ElectricDrive uses PowerKW, BatteryKWh and RegenNm. Read wheel links, chassis and Mirrors together |
| [Rotorcraft](../../src/vehicles/loading/rotor_loader.inl) | Aerodynamics/Rotors plus RotorVersion HeliSharp or twin-shaft Silantro. One linked transmission. PistonEngine with RotorLinks or two TurboshaftEngine motors. Rotor fields include bladeCount, radius, effectiveRadius, chord, twist, liftSlope, liftOffset, drag, designRPM and rotationalInertia |
| [Aerodynamics](../../src/vehicles/loading/panel_loader.inl) | SurfaceModel="Tables" enables panels. GroundEffectSpanFt must be positive. WaveDrag uses ordered WaveDragOnsetMach, WaveDragPeakMach and WaveDragSupersonicEndMach plus positive peak and end multipliers. Prefer explicit Role="Wing" over name inference. Reference Area is converted from ftÂ² |
| Controls, InputAliases | Groups bind Source and SourceIndex or an avionics mapping. InputAliases maps Source to Input. Links use SectionName, Scaler and Relative. Unknown group sources report the affected group and stay inactive |
| StartupProfiles | Name, Environment, Default, Groups entries with Name and Value, Motors with Index and State, Transmissions with MotorIndex and Gear. Declare Environment explicitly to avoid legacy name inference |
| Avionics | F16 reads PCFS7.Modules.F16FlyByWire arguments MaxPitchRate, MaxNegPitchRate, RollRateGain, MaxRollRate, InputSlewRate and HighAoaPitchLimitDeg as key=value with 0 < value < 100. Optical bindings include HUD, HUD2, F14HUD and K14Sight |
| MarinePropeller, Buoyancy, SurfaceHandler, ShipDetail | See [deck assembly](../../src/vehicles/carrier/deck_mesh.inl) and Truman for the supported geometry and visibility conventions. Deck operations remain compiled |
| RocketEngine | Raceta assembly reads DryThrust and uses dedicated control and display mappings. It does not register a general rocket solver |

## Tuning and source lists

[Native loader](../../src/vehicles/loading/native_vehicle.h) rejects unknown FlightDynamics and RoadDynamics keys. Omission retains current model values. Use the ranges below with the generated lists. Control source recognition alone does not ensure that the selected rig supplies a signal.

- FlightDynamics requires positive LiftScale and Downwash in [0,1] with zero allowed for Downwash. For nonempty overrides Cd0, Induced, IncidenceDrag, FlapMaxLift and damping terms must be nonnegative. CL0, MaxLift, LiftSlope and authority components must be positive.
- RoadDynamics applies to wheel drives. Default bounds are [0.05,3]. DirtGrip, GrassGrip and RockGrip use [0.5,1.5]. Slopes and SlipStiffness use [1,40]. Bars use [0,250000]. Ackermann uses [0,1]. LoadSensitivity and ABS use [0,0.4]. SlidingGrip uses [0.05,1].

<!-- loader-lists -->

Generated by tools/vehicles/vehicle_reference.py from native_vehicle.h.

### FlightDynamics attributes

`CL0`, `Cd0`, `Downwash`, `FlapMaxLift`, `IncidenceDrag`, `Induced`, `LiftScale`, `LiftSlope`, `MaxLift`, `PitchAuthority`, `PitchDamping`, `PitchStability`, `RollAuthority`, `RollDamping`, `YawAuthority`, `YawDamping`, `YawStability`

### RoadDynamics attributes

`ABS`, `Ackermann`, `BrakeScale`, `DirtGrip`, `FrontBar`, `FrontDamper`, `FrontGrip`, `FrontSlope`, `FrontSpring`, `GrassGrip`, `LoadSensitivity`, `LongGrip`, `PitchInertia`, `RearBar`, `RearDamper`, `RearGrip`, `RearSlope`, `RearSpring`, `RockGrip`, `RollInertia`, `SlidingGrip`, `SlipStiffness`, `YawInertia`

### Recognized control group sources

`Acceleration`, `Accelerator`, `AccelerometerController`, `Actuator`, `Aileron`, `Airspeed`, `AirspeedIndicatorController`, `AltimeterController`, `AltitudeMSL`, `ApproachBearing`, `ApproachCourse`, `ApproachDeviation`, `ApproachFrequency`, `ApproachGlide`, `ApproachRange`, `AttdGyroController`, `BankAngle`, `BodyTurnRate`, `Brake`, `ClockController`, `DirectionGyro`, `DirectionGyroController`, `Elevator`, `EngineRPMController`, `EngineSpeed`, `EngineTemp`, `F14SweepGoverner`, `FuelFlow`, `FuelQty`, `LeftToe`, `ManifoldPressure`, `ManifoldPressureIndicatorController`, `None`, `OxygenLitres`, `ParkingBrake`, `PitchAngle`, `PropGovernorLever`, `PropMixture`, `PropPitchMeterController`, `PropThrottle`, `RadarAltitude`, `RightToe`, `Rudder`, `ShaftRotationVelocity`, `ShipDisplayDigit`, `ShipTurnRate`, `SideslipAngle`, `Steering`, `TaxiSteering`, `Throttle`, `Throttle2`, `Time`, `TwoAxisInputController`, `VerticalSpeedIndicatorController`, `VerticalVelocity`, `WheelRPM`, `WingAOA`, `WingSweep`

<!-- /loader-lists -->
