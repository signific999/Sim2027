# Native vehicle definitions

This reference covers the Sim2027 XMLObject .veh reader. The allowlists at the end come from the loader. The other tables describe verified fields and common workflows, not every nested legacy property. [VehicleSchema.md](VehicleSchema.md) covers the historical serializer. [Vehicle and world architecture](../developer/Vehicle-and-World-Definitions.md) describes the design direction.

## Carrier arresting hook

The native F14B example uses `Extras/ArresterHook` with `Enabled` set to true. Its fully deployed `Position` is in **feet** in the original vehicle axes (X starboard, Y up, Z forward). The loader converts this point once. The optional child below selects a damped hinge for carrier deck contact and arrestment.

    <Articulation Node="HookRoot" TravelDeg="75" HoldNm="1600" DampingNmsPerRad="450" />

All four attributes are required. Bind an existing top-level animated exterior node whose pivot is forward of and above the deployed tip and within 0.1 m laterally. The pivot comes from the cooked mesh in meters. Link length is the pivot-to-tip distance. The hook swings aft and up about the aircraft lateral axis. Travel from full deployment must be positive and at most 90 degrees. Hold-down torque in N·m and viscous resistance in N·m·s/rad must be positive. The example resistance values are estimates.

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

On native XMLObject aircraft, use `<Aerodynamics><WindSound Response="Dynamic">…</WindSound></Aerodynamics>` as in vehicles/F15D/f15c_all.veh. The case-sensitive dimensionless selector defaults to Standard. Other values fail validation. Check the airflow entry in the --check-vehicle Profiles line. Restart the simulator to recreate banks after editing. Compact definitions retain standard behavior.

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

At the P0 review, F14B reported CanopyHandle_Cylinder unbound and four inactive groups. F15D and F16 each reported four inactive groups. Function and Radio are not recognized group sources here. Inspect the group name before changing a binding. Unsupported fields can otherwise be ignored by legacy readers. Never treat a clean load as proof that an arbitrary attribute took effect.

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
| SuspensionReferenceGravity | Positive m/s², absent disables scaling | Electric rover reference for static sag |
| SuspensionScale | Positive ratio, default 1, requires reference gravity | Multiply springs and anti-roll bars by min(1, scale × local surface gravity / reference gravity). Dampers use the square root |
| TitanPowerScale | Positive ratio, default 1 | Multiply electric peak torque and power only on Titan |
| TitanSlipAllowance | Fraction 0 through 1, absent retains drive value | Full-throttle allowance on Titan. Diagnostic -1 means no override |
| FlightSystem | Omit for normal assembly, Raceta for the cruiser | Select dedicated cruiser code |
| FlyByWire | Omit or F16, incompatible with FlightSystem | Select the F16 controller |
| GlassReflection, GlassRoughness | 0 through 2 and 0 through 4, both default 1 | Glass material scales |
| GlassAbsorption, GaugeReflection | 0 through 1 and 0 through 2, defaults 0.009 and 1 | Optical material settings |
| OuterGlassNodes, InnerGlassNodes, GaugeGlassNodes, LensGlassNodes, CoatedLampNodes, ShellGlassNodes | Semicolon-separated node names, omit if unused | Assign a node once across these lists |
| NormalMapFormat, CompanionORM | Auto, DirectX or OpenGL and a true flag, default Auto and off | Normal decoding and companion material lookup |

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
| [Aerodynamics](../../src/vehicles/loading/panel_loader.inl) | SurfaceModel="Tables" enables panels. GroundEffectSpanFt must be positive. WaveDrag uses ordered WaveDragOnsetMach, WaveDragPeakMach and WaveDragSupersonicEndMach plus positive peak and end multipliers. Prefer explicit Role="Wing" over name inference. Reference Area is converted from ft² |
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

`Acceleration`, `Accelerator`, `AccelerometerController`, `Actuator`, `Aileron`, `Airspeed`, `AirspeedIndicatorController`, `AltimeterController`, `AltitudeMSL`, `AttdGyroController`, `BankAngle`, `BodyTurnRate`, `Brake`, `ClockController`, `DirectionGyro`, `DirectionGyroController`, `Elevator`, `EngineRPMController`, `EngineSpeed`, `EngineTemp`, `F14SweepGoverner`, `FuelFlow`, `FuelQty`, `LeftToe`, `ManifoldPressure`, `ManifoldPressureIndicatorController`, `None`, `ParkingBrake`, `PitchAngle`, `PropGovernorLever`, `PropMixture`, `PropPitchMeterController`, `PropThrottle`, `RadarAltitude`, `RightToe`, `Rudder`, `ShaftRotationVelocity`, `ShipDisplayDigit`, `ShipTurnRate`, `SideslipAngle`, `Steering`, `TaxiSteering`, `Throttle`, `Throttle2`, `Time`, `TwoAxisInputController`, `VerticalSpeedIndicatorController`, `VerticalVelocity`, `WheelRPM`, `WingAOA`, `WingSweep`

<!-- /loader-lists -->
