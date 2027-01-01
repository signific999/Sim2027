# Vehicle dynamics

The AH-64 is by request only, pending license confirmation. It is excluded from standard downloads. Requests do not authorize distribution while the license remains unconfirmed.

Use [FlightLab](../user/FlightLab.md) for fixed-wing trim, performance maps, control response, and tuning.

## Fighter approach instruments

The F-14B, F-15D and F-16 have a simulated preset for KSLC runway 34R. Within 80 nautical miles, the HSI range drums show slant distance to the threshold. The F-14B bearing pointer indicates true direction to the threshold. The F-15D and F-16 show the runway course and a correction to the centreline. The F-16 glide index follows the airport's slope with a 15 m threshold crossing height. Corrections centre behind the threshold. Outside coverage or without the airport, range reads zero and the range flag appears where fitted.

The frequency drums show the XML radio preset. This exercise uses geometric guidance, with no live tuning, radio propagation or connection to the separate waypoint displays. The F-14B oxygen indicator starts at an assumed 10 litres and declines at 0.5 litres per simulated hour. See [native instrument settings](../reference/NativeVehicle.md#approach-instruments-and-oxygen) for configuration.

## Native PCFS vehicles

Run `Run-Sim2027.cmd --vehicle Corvette` and hold **S** until the engine catches. Expect about 900 RPM in neutral. Press **1** and use **A** or a mapped accelerator. Run `build\Release\Sim2027.exe --inspect-vehicle vehicles\Corvette\CorvetteC6.veh` for model dimensions, motor connections, fuel mode, instruments and profiles. See the [legacy XML inventory](../reference/VehicleSchema.md) for the original field names.

The XML Category field is organizational. Sim2027 reads the installed systems independently. A wheel transmission, jet nozzles and wings can act on one rigid body in the same step. An airborne or spaceborne scenario can specify altitude and speed independently of category. Supply a speed for spaceborne starts.

### Governed propellers

Run `Run-Sim2027.cmd --vehicle P51`. E and Q adjust throttle. The optional **Aircraft / Prop RPM or helicopter throttle** axis sets the governor command and defaults to full RPM. The P51 lever spans 1,600 to 3,000 engine RPM. The governor changes pitch within its stops, so it can fall below the selected RPM at low power. The ground start runs at idle with the gear down. Airborne starts trim the throttle and flight controls for level flight.

For another aircraft, use a TurboPistonEngine with its full-throttle Torque/TorqueCurve sampled uniformly from 0 through 10,000 RPM. Set the manifold pressures in inHg and CriticalAltitudeFt in feet. PropTransmission/AirfoilLinks selects the zero-based IsProp airfoil and signed prop-to-engine GearRatio. The Propeller block supplies diameter and mean chord in feet, blade count, inertia, pitch stops in degrees, PFactor and MinGoverningRpm. Use Map Piston, PitchSource Governed and an active PropGovernor action. GovMotorIndex selects the tachometer. Bind Throttle2 to an Airfoil/Propeller section targeting that foil. Transmission Groups animate shaft rotation in turns. VisualNodes identifies the blades. Mark lifting surfaces with Role="Wing" and use the wing aspect ratio for the aggregate induced drag estimate. Mesh ViewRange is in feet.

The solver integrates 16 blade sections with assumed constant geometric pitch, an approximate section polar and axial induced flow. It reflects torque and inertia through the gear ratio, applies thrust at the hub and includes reaction torque, gyroscopic moment, asymmetric loading and an estimate of slipstream on the tail. Airframe tanks contribute to a pooled fuel allowance divided equally among prop drives. Tank selection and changing fuel center of gravity are outside this model.

Run `ctest --test-dir build -C Release -R Propeller --output-on-failure` for the bench, airborne trim and runway checks.

### Airframe ground contacts

Cars load fixed body contacts from GroundPoints/Points independently of wheel suspension. A named submesh selects an FBX vertex. If any index in that submesh exceeds its control-point range, the car importer treats the entire group as polygon corners and maps each corner to its control point before applying the mesh transform. This is the convention inferred for the two ArmoredCar files. An empty SubmeshName uses the explicit Point instead. The body solver uses Reaction, Damping and Friction. RotationFriction and RotationDamping are not separate torque terms.

Run Sim2027.exe --planet-test to drop the inverted EV onto both base pads and check support above the emergency floor. A second test drives one side over a rounded obstacle about 34 cm high at 2 m/s. Larger rocks use approximate contact against the wheel hubs and body points. The individual facets and small decorative stones do not have collision meshes.

Fixed-wing vehicles can specify body contacts in GroundPoints/Points with XMLGroundContactPointVertex, an empty SubmeshName and Index="-1". Point coordinates are in feet, with X right, Y up and Z forward. Reaction is spring stiffness in N/m, Damping is in N·s/m and Friction scales the surface coefficient. These contacts stay active with the wheels retracted. The lower propeller contact represents the swept arc and does not model blade damage.

For aircraft with verified exterior FBX control-point indices, set `MeshContacts="true"` on GroundPoints. Named points use the transformed vertex and follow the rotation and translation of bound nodes. The F-14B uses 14 points on the ventral fins, inlets, radome, chin pod, wingtips, canopy and twin tails. The tips move with the wing sweep. The solver limits damping according to the effective mass at each contact.

### Vehicle accessory switches and lighting

Use [Run-Car-Lights.cmd](../../scripts/launch/Run-Car-Lights.cmd) to start on foot facing the Corvette and Bavaria at Salt Lake at dusk. Both have their low beams on. Walk to a door and press **Tab** to enter. Stop and press **Tab** again to inspect the lamps from outside.

| Control (US keyboard) | Function |
|---|---|
| J | Headlamps and running lights |
| Shift+J | Parking lights, independent of headlamps |
| K | High-beam selection, effective with headlamps on |
| Shift+K | Bavaria fog lamps |
| I | Corvette cabin lamp |
| Semicolon / apostrophe | Left / right turn signal. Press again to cancel. |
| Backslash | Hazards. Switching off restores the selected turn signal. |

The last two rows can be remapped under Car in Controls. Signal timing continues when the car is parked. Outside the test scenario the switches start off. The primary engine powers the daytime lamps when the headlamps are off. Brakes and reverse work with the master off. The Corvette flashes its outer red ring on the selected side while its inner and center brake lamps continue to show braking. Shift with Minus or Equals adjusts instrument brightness on both cars.

Add a command under the existing `Commands/Cmds` and a fixture under the existing root `Lights` element. This example adds a work light without requiring a lens mesh.

```xml
<XMLCmd Id="O" Data="0" Onpress="ToggleAccessory">
  <Arguments><string>WorkLight</string></Arguments>
</XMLCmd>
```

```xml
<Spot Source="WorkLight" X="2.6" Y="0" Z="0.3"
      Yaw="0" Pitch="-8" Cone="24" Range="55" R="550" G="460" B="320" />
```

* Choose an unused uppercase Aâ€“Z key. Optional `<Modifiers>Shift</Modifiers>` goes inside XMLCmd. Avoid global bindings and existing vehicle commands. A held key toggles once per press. Switch state belongs to the occupied vehicle.
* Source accepts a switch name, Engine (running primary wheel drive), Brake (MainBrakes section above 0.02) or Reverse (negative gear). Optional Requires must be on and Unless must be off. Use a shared Source for paired emitters and lenses. See the Corvette definition for mutually exclusive low and high beams.
* Spot and Point positions are in meters from the vehicle origin, with X forward, Y left and Z up. Yaw is positive left, pitch positive up, and Cone is a half-angle between 0 and 90 degrees. Point omits these angles. R, G and B are nonnegative intensity values. Range is in meters, up to 2000. Emitters use the shared 64-light budget and do not cast individual shadows.
* Spot and Point accept `Size` (visible source radius in meters, zero disables bloom), `DayScale` (full daylight fraction of projected intensity, default 1) and `SoftRadius` (meters, adds its square to the attenuation denominator, default 0). Daylight scaling blends with solar elevation and leaves the visible source independent. Spot also accepts `GlowCone` (visible half-angle in degrees, defaults to the beam cone). Place the emitter just outside its lens to avoid depth occlusion.
* For visible Point and Spot emitters, `BloomIntensity` (0–4) scales the halo, `BloomRadius` (0.5–3) scales its footprint, `GlareIntensity` (0–3) scales veiling glare and `Diffraction` (0–1) adjusts faint rays. Defaults are 1, 1, 1 and 0.05. These main-view settings leave road illumination unchanged. Set Size above zero to draw the source.
* `<Lens Material="WorkLamp" Source="WorkLight" Mode="White" />` adds emission to an existing opaque solid FBX material. Up to eight distinct lens materials are supported. Dim and Bright use the material tint. White overrides Bright, which overrides Dim. A lens does not illuminate the ground by itself.
* Restart after changing the definition. The offscreen `--vehicle-test` captures cumulative switch states in command order under build and checks that repeated polling does not toggle again.

### Optional XML settings

Existing definitions can stay in place. The following extensions resolve ambiguity when adding content.

* On a mesh, legacy MeshScale values convert from feet with a factor of 0.3048. Without a scale, geometry defaults to meters. A child `<CoordinateSystem ScaleMode="Meters"/>` ignores MeshScale, while `ScaleMode="Explicit"` uses it as a direct multiplier. Mesh Rotation attributes X, Y and Z are degrees. FBX unit metadata is ignored.
* Inside a wheel transmission use the following zero-based links. Each transmission needs explicit links when several drive wheels independently. A single transmission can use existing Drive flags.

```xml
<WheelLinks>
  <XMLWheelLink WheelIndex="2"><GearRatio>1</GearRatio></XMLWheelLink>
  <XMLWheelLink WheelIndex="3"><GearRatio>1</GearRatio></XMLWheelLink>
</WheelLinks>
```

* On starter and gear commands, MotorIndex selects the zero-based motor. Starter commands also read the first legacy argument. Untargeted shifts operate the primary transmission. Map Accelerator separately from Throttle for mixed propulsion.
* For wheel drives, `<FuelSystem Mode="Auto"/>` on the motor or root meters fuel when capacity and consumption are positive. Finite and Unlimited override automatic selection.
* Use `<InputAliases><Alias Source="Aileron" Input="Steering"/></InputAliases>` at the root to redirect every group using that source. Avoid a blanket alias if separate groups need flight roll and road steering.
* Choose a profile in the launcher, pass `--profile "Ready for Takeoff"`, or set the scenario vehicle's `profile` attribute. A profile can supplement its Groups with motor and transmission states. Example child of StartupProfiles for a wheel drive:

```xml
<XMLStartupProfile Name="Warm" Environment="Ground">
  <Motors><Motor Index="0" State="Running"/></Motors>
  <Transmissions><Transmission MotorIndex="0" Gear="0"/></Transmissions>
</XMLStartupProfile>
```

### Current limits

There is one coupled helicopter drivetrain. Rotor calibration remains R44-oriented. Fixed-wing lift uses aggregate aerodynamic coefficients. Multiple wheel drives share pedal inputs. Mirrors use camera feeds with a combined limit of six mirrors and camera displays. Unsupported legacy sources such as Radio and Function can produce inactive bindings. Inspect diagnostics before relying on a newly copied vehicle.

## Bavaria Sport

Start with `Run-Sim2027.cmd --vehicle Bavaria`. The default runway start is cold and in neutral. Hold **S** until the engine catches, select **1**, then accelerate. Use **F1** for the driver seat.

| Control | Default |
| --- | --- |
| Seat belt | Shift+B |
| Parking brake | P |
| Gas / brake | A / Space |
| Steer left / right | Comma / period |
| Gear | 1 through 5, 0 for neutral, R for reverse |
| Sequential shift | B4 up and B5 down (zero-based DirectInput button indices), or map Vehicle / Shift up and Shift down |
| Rear mirror | Hold [ or ] to pan. Add Shift to tilt |
| Left mirror | Hold Ctrl with the same mirror controls |
| Steering column | U / Shift+U |
| Dashboard brightness | Shift+minus / Shift+equals |

Choose **Vehicle / Steering** and turn the wheel right during detection. Check for -1 at left lock, 0 at center and +1 at right lock. Use full or reverse for direction. Steer left/right buttons can be used alongside the wheel. Duplicate inputs in the same direction use the larger value. A mapped shift action replaces its legacy button for that direction. Dedicated **Car / Accelerator** and **Car / Brake** bindings override the right and left toe inputs, respectively. Without those or toe bindings the car uses Vehicle / Throttle and Vehicle / Shared brake.

The native loader reads the piston engine, five forward gears, reverse, final drive and driven wheels. The empty torque table uses the legacy PCFS 20-point profile scaled to the defined peak torque. Fluid coupling and limited-slip torque transfer are approximations. The 2WD model does not engage the generic 4WD commands.

Cockpit mirrors use adjustable rear cameras with one shared image per mirror for both VR eyes. They omit the host vehicle and use reduced terrain grids. Reverse enables BackupCam on NavCenter. The [instrument cluster](../developer/Bavaria-Panel.md) lights all ten symbols for 1.5 seconds when you engage the starter. The fuel warning comes on below 15 percent. Run `build/Release/Sim2027.exe --bavaria-panel-test` to check the gauges and warnings. Run `build/Release/Sim2027.exe --bavaria-test` for the automated drivetrain and input checks.

## F-16 startup

Ready for Takeoff and Airborne Clean start with the engine running. For a ground start choose Engine Off, keep the throttle at idle and press J once. The engine takes about 25 seconds to settle at idle. C opens and closes the powered canopy. To launch the ground start directly, use `Run-Sim2027.cmd --vehicle F16 --entry runway --profile "Engine Off"`.

## Robinson R44

Run `Run-Sim2027.cmd --vehicle R44` for a cold start on the runway. Selecting the R44 in the launcher also changes the untouched Salt Lake City default to the runway. An explicit `--entry slc` starts airborne with hover trim applied once. Use F1 for the cockpit.

1. In Input mappings, select Helicopter / Collective and move the lever toward maximum during detection. Axis shows signed device travel, Mapped shows the selected slot, and Action shows the combined output of both slots. Verify 0.00 at minimum and 1.00 at maximum. Swap full and reverse if needed.
2. Lower collective to 5% or less. Hold S until the starter cuts out at 400 RPM. Release S to restore keyboard cyclic.
3. Let the engine settle at idle. Press C (Aircraft / Canopy by default) to engage the clutch. The rotor needles and blade sounds follow belt take-up. Set engine throttle to at least 90% for the governor and wait for roughly 385 main rotor RPM before raising collective.

Helicopter / Collective overrides Vehicle / Throttle for the R44. With both unbound, E raises collective and Q lowers it. W/S and A/D control cyclic and Z/X operate the pedals. The optional Aircraft / Prop RPM or helicopter throttle defaults to full. At 90% or above the governor targets 1,632 engine RPM. See the [rotor model and validation notes](R44-Rotor-Assessment.md).

## PCFS vehicle folders

Copy a folder containing its original `.veh`, referenced FBX files, textures and adjacent `.fbm` directories into `vehicles`. Restart Sim2027. The launcher and `--help` discover definitions automatically. Only selected vehicles load their geometry. A single definition uses its folder name. With multiple definitions, select the exact ID such as `Example/B.veh` for a specific variant. Set `DefaultVariant="true"` on a definition to select it by folder alias. Otherwise the first filename in sorted order wins.

    build\Release\Sim2027.exe --check-vehicle vehicles/Example/B.veh
    Run-Sim2027.cmd --vehicle Example/B.veh --entry runway

The check reports missing files, unresolved bindings, unsupported layouts and inactive sources. Discovery alone does not imply compatibility. The PCFS adapter now reads the engine, wheel, body mesh, airfoil and operator lists independently. It supports the R44 piston and rotor layout as well as conventional and advanced turbofans and the control layouts tested with the [F-15D](F15D.md) and F-14B. Each wheel has its own contact and offset. Wheel FBXs can be shared or distinct. Other aircraft, rotorcraft, cars and spacecraft may need additional adapters. Multiple native models can render together. Instances of the same definition share GPU geometry and textures.

The native C++ path uses XmlLite, ufbx 0.17.1 and Windows Imaging Component. Supply same-stem FBX files for COB references. Keep mesh names local. The loader looks for external texture basenames in the matching FBM directory and then beside the mesh. It supports up to 32 texture slots. Missing images use material colors and produce a warning during baking.

The first load writes geometry, bind data and mipmaps under `build/vehicle-cache`. Keep that location writable. The cache key includes the mesh paths, asset sizes and modification times, animated node list and emissive material names. Physics and control settings are read on each load. If you replace assets while preserving both size and timestamps, clear the cache while Sim2027 is closed. Older cache entries remain until cleared.

## F-14B Tomcat

    Run-Sim2027.cmd --entry runway --vehicle F14B
    Run-Sim2027.cmd --entry slc --vehicle F14B

The runway uses the Ready for Takeoff profile with the canopy closed, flaps down and parking brake engaged. Press **P** once to release the parking brake. The title bar clears PARK when released. Space remains the momentary wheel brake. The airborne start uses Fast and Clean with the parking brake released. Both starts use running engines. Cold and Dark applies the stored group positions. A full jet startup sequence remains pending.

Press **F1** from outside for the pilot view. Repeated presses cycle pilot look-down, rear operator, rear look-down and pilot. These are camera positions for one user. The views use the separate VR eye locations when a headset is active. G operates the gear, C the canopy and B the speed brake. F and Shift+F step through the declared flap positions. Automatic wing sweep follows the legacy Mach schedule from 20 to 68 degrees, with rate and flap limits from the aircraft file.

The flight model combines the named surfaces into the existing wing solver. Sweep animates the wings. Individual foil forces, sweep-dependent aerodynamic coefficients, full instrument calibration, additional HUD modes and mission avionics remain pending. The canopy actuator also slides the striped grip above the starboard hook panel. The loader uses pilot and nozzle locations to identify auxiliary windshield or nozzle exports that use +Y forward.

Run `build\Release\Sim2027.exe --f14-test` to test both startup profiles, seats, paired steering, parking brake, takeoff, gear and sweep. The offscreen `--vehicle-test` saves F14B-prefixed captures in build.

## Sim2027 XML vehicles


Select a vehicle from the launcher or run a command from the project folder.

    Run-Sim2027.cmd --entry runway --vehicle Roadster
    Run-Sim2027.cmd --entry slc --vehicle Trainer
    Run-Sim2027.cmd --entry slc --vehicle Helicopter
    Run-Sim2027.cmd --entry slc --vehicle Jet
    Run-Sim2027.cmd --entry slc --vehicle Fanjet
    Run-Sim2027.cmd --entry tycho --vehicle Explorer

Roadster starts on the surface. Other vehicles start parked at the runway. On elevated Earth entries, fixed wings start near level flight and Helicopter starts near hover, subject to the available power. Air-breathing vehicles start parked in very thin air or vacuum. Explorer starts with zero velocity and throttle. Gravity acts immediately. On Tycho, pitch up and increase thrust to climb.

## Default controls

| Action | Car | Aircraft and spacecraft |
|---|---|---|
| W / S | Accelerate / brake | Nose down / up |
| A / D | Steer left / right | Roll left / right |
| Z / X | | Yaw left / right |
| E / Q | | Increase / decrease throttle |
| Backspace | Reset vehicle and fuel | Reset vehicle and fuel |
| Right mouse drag | Orbit chase camera | Orbit chase camera |

These keys follow the corresponding camera action bindings. Vehicle actions in Input mappings also feed the solver. A dedicated throttle assignment takes priority over E/Q, including at zero. Clutch input disconnects the drive wheels progressively. For a helicopter, raise power for climb and pitch forward to accelerate. The title bar shows vehicle speed in m/s, commanded throttle, fuel remaining, shaft RPM and gear. Only the car has a shifting gearbox. The coordinates and altitude in the title are the camera's.

## Provisional XML interface

Use one subfolder per vehicle under vehicles. Copy an example folder, rename the folder, edit vehicle.xml and restart. The folder name is the selector and case-sensitive command-line ID. The XML reader rejects unknown attributes and unsupported versions. Keep the element names and attribute case shown in the examples.

The optional vehicle attribute fbx="airframe.fbx" reserves an existing file alongside vehicle.xml. Keep its textures and other assets in that vehicle folder. Phase 2 validates the FBX reference and uses the XML proxy geometry. The F15D uses the separate PCFS1 rig pipeline. Its generated runtime assets accompany vehicle.xml in the offline package.

The simulation uses SI units and a right-handed body frame. X points forward, Y left and Z up. Geometry and pivots are measured from the center of mass in the unanimated body frame. Local simulation axes are east, north and up.

| Vehicle attribute | Meaning |
|---|---|
| version | 1 |
| kind | car, wing, rotor, space |
| engine | piston, turbine, turbojet, turbofan, rocket |
| mass, fuel | Dry mass and initial fuel in kg |
| inertia | Three principal moments in kg m^2 along body X Y Z |
| area, span | Reference area in m^2 and span or rotor diameter in m |
| rating | Piston or turbine shaft watts, jet or rocket thrust in newtons |
| consumption | Fuel kg per joule for shaft power, kg per newton-second for thrust |
| ratio | First gear including final drive, or input shaft revolutions per output revolution |
| radius | Bounding sphere in m for collision sensing and chase camera scale |

Use a single aero element. All vehicles require drag. Wing definitions also specify zeroLift (lift coefficient at zero angle), slope per radian, maxLift, induced drag factor and authority (roll, pitch, yaw moment coefficients). Rotor definitions specify efficiency from zero exclusive through one.

Each wheel specifies mount (uncompressed hub position), radius, and optional drive and steer flags, 0 or 1. At least one wheel contact and one part are required for these prototypes. The solver queries the terrain under each wheel. Edit surfaces.csv to assign approximate Earth rectangles in degrees. Available materials are pavement, grass, dirt, ice and rock. The last matching row wins. Earth defaults to dirt and other bodies to rock. The supplied airport zones are illustrative, with no global road or material classification.

Each part supplies a unique node name, center and full size, with optional linear RGB color. An optional parent must refer to a previously declared node. The channel can be fixed, pitch, roll, yaw, steer, throttle or shaft. Rotation is about axis through pivot. Gain scales a normalized command into radians or multiplies the shaft angle. Wheel spin, suspension and steering animate independently of these parts.

## Solver scope and verification

src/simulation/dynamics/dynamics.h contains the 240 Hz rigid-body and force models. src/vehicles/drive.h connects input, terrain, planetary gravity, moving tangent frames and rendering. The accumulator accepts at most 100 ms per rendered frame to bound catch-up work. The engine uses a diagonal body inertia tensor and world angular momentum. Fuel changes mass while inertia and center of mass stay fixed. The atmosphere uses a layered Earth model, an exponential Mars approximation and lunar vacuum. Wind is a solver input and defaults to zero.

The simplified tire model limits combined longitudinal and lateral forces by surface grip and suspension load. The wing model uses lift, drag, sideslip, stall attenuation and angular damping. The rotor uses an actuator disk approximation. Engine response, automatic shifting, cyclic forces and attitude jets are approximate. The sample values are illustrative and have not been calibrated against real vehicles. Terrain contact includes a penetration guard for hard landings. There is no crash or damage solver.

For multiple objects, supply dyn::sense with sensors from Vehicle::sensor() in one shared coordinate frame and a callback receiving the two indices. Swept spheres test linear motion over a step. Use [scenarios](../reference/Actors.md) for multiple vehicles. Each has its own local simulation frame. Interplanetary transfers, changing central bodies during flight, and multi-body orbital propagation remain outside this implementation.

Run --dynamics-test for physics checks and --vehicle-test to advance each discovered vehicle for two seconds and save 1280 x 720 RGBA8 frames under build. The latter uses Salt Lake City and an oblique chase view. The dynamics checks use the six bundled examples. Run CTest after changing the solver.

## Normal maps

For Blender assets, use a non-color tangent-space normal image through a Normal Map node into the shader normal input. Export the FBX with material links and keep image files beside the FBX, in its matching .fbm directory, or under Textures or Textures/Interior. Use the same primary UV set for color and normals. Sim2027 reads external files. The shared FBX loader handles vehicles, wheels, and imported planetary site meshes.

An FBX normal link takes priority, even when two materials with different diffuse textures share a normal. A missing explicit file produces a warning. With no link, the loader searches beside the color image. It removes a trailing `_col`, `_diffuse`, `_basecolor` or `_D` and looks for `_nrm`, `_normal`, `_N`, `_normalGL`, `_normalDX`, `_normal_GL` or `_normal_DX`. It tries the original extension, PNG, JPG and BMP. Existing luminance relief remains available when no normal is sampled.

The default is Blender/OpenGL (+Y). A name ending in `_DX` or `_normalDX` selects DirectX (?Y). To force a convention for all meshes in a vehicle, set `NormalMapFormat="DirectX"` or `NormalMapFormat="OpenGL"` on the root XMLObject. Omit the attribute or use `"Auto"` for filename detection.

Images use a separate budget of 32 normal maps per model. The importer caches linear XY mipmaps as BC5 for dimensions divisible by four, otherwise RG8. The shader reconstructs positive Z and derives the tangent frame from the current animated surface and UV derivatives. Use `--check-vehicle path/to/file.veh` to see unique map counts. The editor checkbox previews the effect at full strength or off without modifying the vehicle.

## Buoyancy

Use a direct child of the .VEH XMLObject or proxy vehicle root to specify a watertight displacement envelope. The example is the included unpowered Pontoon.

```xml
<Buoyancy LengthM="18" BeamM="7" HeightM="1.6" BottomM="-0.8" VolumeM3="196"/>
```

Dimensions are metres along forward, left and up. BottomM is the signed keel height relative to the body origin. VolumeM3 is the effective displacement at full immersion. At rest, the approximate draft in metres is HeightM times loaded mass in kilograms divided by the product of water density and VolumeM3. Allow reserve displacement for waves. Use realistic inertia for the hull dimensions. Omit FloodSeconds or set it to zero for a sealed hull. Positive values set time to full flooding at complete immersion.

Without this element the simulator estimates a floodable volume from loaded mass and dimensions. Trapped air initially supports some weight. Flooding progressively reduces available displacement to 22% over eight fully submerged seconds. This is an approximation without vehicle-specific compartment damage. Water applies distributed buoyancy, drag and vertical damping. Wheels contact the bed. The renderer and physics share the same long waves. Water density is approximated as 1000 kg/m? inland, 1025 at sea and 1160 in Great Salt Lake.

Use `state="floating"` for independently simulated scenario vehicles with an explicit hull, including unoccupied vessels. Optional speed is in m/s. See `scenarios/Water.xml` and `vehicles/Pontoon/vehicle.xml`. The proxy kind `passive` allows floating bodies without an engine or wheels. A large hull can float and respond to waves, but deck contact, ship propulsion and mooring are separate future features.

## Truman carrier

Truman uses a tapered 24 × 5 buoyancy grid. Column forces drive heave and pitch. A transverse fit to the sampled water surface drives roll against gravity, speed-dependent linear damping and quadratic damping. Turn relative to the swell to change the response. The three Oahu carrier scenarios start on heading 090° in a 12.5-second swell from 162° with 18° directional spread. See [directional swell controls](../user/Water.md#directional-swell).

The native vehicle Buoyancy element enables this model with RollGM (4.3 m transverse metacentric height), RollRadiusBeam (0.375 times the 42 m model beam), AddedRollFraction (0.18) and RollDampingRatio (0.085 at rest). These estimates produce an effective roll inertia of about 2.39 × 10¹⁰ kg m² at the configured mass. The radius follows the [ITTC seakeeping guideline for unknown mass distributions](https://www.ittc.info/media/1667/75-02-07-021.pdf#page=3). The other values are simulation assumptions. This is a small-angle model without measured Truman response curves, flooding stability or a detailed hull pressure solution.

Run `build\Release\Sim2027.exe --carrier-test --seakeeping` with Truman installed. It checks a 3° roll release, head, beam, following and quartering waves, and three Oahu presets. Each wave run measures 120 seconds after 35 seconds of settling. It also verifies the VR camera mount and the stabilized optical signal at 340 m with both a moving and a fixed-height reference eye.

### Truman bridge

Run [desktop](../../scripts/launch/Run-Truman-Bridge.cmd) or [VR](../../scripts/launch/Run-Truman-Bridge-VR.cmd) to start at **Helm**. The desktop and VR launchers share the same carrier. The scenarios are Truman.xml, TrumanElevator.xml, TrumanLaunch.xml and TrumanRecovery.xml.

[Run the automatic recovery](../../scripts/launch/Run-Truman-Recovery.cmd) to start 380 m short of the wire group on a 3.5 degree descent. Leave the controls neutral. The autopilot commands idle at capture and hands back after release. A miss hands back at full throttle 45 m beyond the aim point. Reload the scenario to repeat. Run `Sim2027.exe --carrier-test --recovery` for measurements sampled at 60 Hz and a third-wire stop check.

The airborne [scenario](../../scenarios/TrumanRecovery.xml) uses an optional `recovery` child. Its required `host` names a preceding carrier with wires. The jet needs aerodynamic panels, gear and a hook. The controller replaces the initial airborne pose using the wire group center and deck motion. Set `closingSpeed` in m/s relative to the deck (45 to 100) and `crossingHeight` in meters above the mean wire anchor height for the aircraft origin on the reference glide path (1 to 15). These are input bounds. Only the supplied F-14B setup has been tested.

* Use the normal ship controls. The compact dials show gyro heading and shaft RPM as a percentage of maximum. The amber digits show true heading and speed over ground in knots. The three scales show rudder order, turn rate in degrees per minute and shaft order. The two circular faces measure 71 mm in diameter in the simulator.
* At Helm in the normal view, aim the right controller at the rim and hold the trigger. Sweep the pointer around the axle to turn. Aim at the power handle, squeeze and move the controller forward or aft. Full travel is 24 cm. A pulse confirms pickup. Release to leave the command set. Hardware axis movement takes over. No drawn pointer is required for pickup.
* With Actor1, press U to stand to port of the helm. Face aft and use the doorway between the chart desks. Descend ten flights (five levels) inside the island, then exit to port through the short passage. From the deck, approach the rounded hatch labelled CVN 75 / BRIDGE just forward of the locker. The hatch opens automatically from either side. Approach a station on the same level and press U to take it. The desktop title identifies the nearest reachable station. Use F1 to return to the first station and Shift+F1 to cycle views.
* The port gallery door is forward of the helm on the left wall. The starboard door is just aft of the command chairs on the right wall. Both slide aft automatically on approach. Follow the narrow passage around the forward windows to cross between them. The gates at the aft ends are fixed. The original high sill limits the downward view from Helm. Step onto the gallery for a clear view of the deck.
* The overhead panel repeats heading, speed and rudder order. The port plot shows up to 16 other scene vehicles heading-up with six-second relative velocity vectors. It uses simulator positions and velocities without radar propagation or terrain masking. The bridge lighting turns red automatically at dusk. Bridge and stair lights use a second baked grid with half-metre spacing.
* The Blender build loads tools/vehicles/truman/truman_equipment.py and truman_ao.py. Preserve the ShipAO layer for baked contact shading. Six workshop stations line the hangar sides. On deck, the four modeled arresting cables dip between supports. During capture the simulator switches to two moving spans. The physics sweep uses the straight line between the anchors at 10 cm above the deck.
* The prototype uses the existing ship scale and a simulated room layout. Static walk barriers protect the stairs, boundaries and large fittings. Avoid walking through moving equipment. Use an aircraft lift for hangar access. The radios, paper chart tables and physical pushbuttons are decorative.
* [Night VR](../../scripts/launch/Run-Truman-Bridge-Night-VR.cmd) starts off Oahu at 09:00 UTC. Running lights use viewing sectors. The deck perimeter, angled landing area, bow, stern, mast and island lamps fade in daylight. The island uses nearby work lights. The 63 fixed hangar and bay spots marked `Bake="Hangar"` share a warm tint and bake at vehicle load into a 133 × 27 × 9 lighting grid. The nearest equipped ship supplies the grid to all meshes inside its hangar bounds. It follows ship motion, uses approximate ambient fill and does not cast dynamic shadows. The optical landing aid is independent.

#### Island directory

Use Shift+F1 to cycle stations and F1 to return to Helm. U checks for a clear place to stand on the same level. If the view has no safe footing, switch to an operator station first. On Truman, CatchOperator and RearObservation are observation views without a verified walking exit. The levels are a simulator interpretation of the island. The numbers match the signs at the landings.

| Level | Station and route |
|---|---|
| 09 | Signal Watch on the exposed platform. Take the separate stairs aft from Pri-Fly. The overhead hatch slides open automatically. |
| 08 | Primary Flight Control. Air Boss monitors deck status, elevator travel and approaching traffic. Mini Boss has a traffic plot. |
| 07 | Navigation Bridge. Helm, chart desks, forward walk-around gallery and a seven-window starboard office. |
| 06 | Flag Bridge. Use the independent north-up plot and port lookout. |
| 05 | Aviation Weather. Walk through the port doorway to the curved Weather Lookout. Press U by the binocular stand to face outboard and hold Ctrl+Shift+B for magnification. |
| 04 | Air Operations briefing room. |
| 03 | Communications watch and equipment racks. |
| 02 | Flight Deck Control. The two tables track scene vehicles on deck and in the hangar. Up to eight physical counters follow the position marks. |
| 01 | Take the passage to port, turn aft and continue to the second stairwell. |
| 00 | Descend eight more flights and leave through the port hatch at Hangar Control. |

#### Aft island

From any landing on 02 through 08, take the starboard opening and turn aft. Follow the overhead pipes past the first cross passage. The signed room opens on your port side. Both doorways lead into the same room. Follow the main passage farther aft for the fire station and electrical panels. Press **U** alongside a station to sit down or stand up.

| Level | Aft station | Outdoor route |
|---|---|---|
| 08 | Signal Office with communications racks and traffic repeater | Use either aft hatch to walk around the stern-facing end of the island. The forward port door stays closed to clear the Signal Watch stairs. |
| 07 | Captain’s Ready Room with navigation desk, traffic repeater and settee | Two port hatches and one starboard hatch connect to a continuous aft gallery. The forward walk-around has separate entrances. |
| 06 | Flag Conference with plotting table and staff briefing board | Two port hatches and one starboard hatch lead to separate gated galleries. |
| 05 | Weather Analysis with observation board and navigation display | Interior only. The Weather Lookout is forward. |
| 04 | Air Wing Planning with chart table and briefing cards | Interior only |
| 03 | Radio Central with communications racks | Interior only |
| 02 | Deck Services with air operations repeater | Three port and two starboard exits in addition to the forward vestibule |

The hatches slide automatically as you approach. Red watch illumination applies in the aft rooms on 03 and 06 through 08. The passages retain white lighting. The displays repeat existing ship data. Rack controls, electrical panels and briefing cards are visual details.

Hold Ctrl+Shift and press D to switch deck lamps, F to cycle Flag Bridge range, L to change watch lighting or I to adjust brightness. In VR use the right trigger on the lower display keys at Air Boss or the range strip at Flag Bridge. The deck lamp switch leaves running lights and FLOLS active.

The island fit-out is generated by `tools/vehicles/truman/truman_levels.py` and `tools/vehicles/truman/truman_aft.py` during the bridge export. Use the source scene for regeneration. The finished scene is vehicles/Truman/Bridge.blend.

#### Starboard navigation console

At Helm, aim the right VR controller at a screen key and squeeze the trigger once. On desktop, hold **Ctrl+Shift** with each key below. Select HDG or SPEED to capture the current value, then use the corresponding minus and plus keys in the row above. Wheel or throttle input overrides its own hold. These controls maintain a heading and speed over ground. They do not steer around land or traffic.

| Key with Ctrl+Shift | Function |
|---|---|
| N | Switch between CHART and CONN |
| R | Cycle chart ranges of 2, 8 and 24 NM with traffic ranges of 0.25, 1 and 4 NM |
| G then [ or ] | Toggle heading hold, adjust by 1° |
| V then comma or period | Toggle speed hold, adjust by 0.5 kt |
| L | Cycle automatic, red and white bridge lighting |
| I | Cycle display brightness through 100%, 55% and 25% |
| M and W | Toggle simulated rain on forward windows and operate the wipers independently |
| B (hold) | Momentary 3× binocular view from Helm, keyboard only. Release before moving in VR. |

The north-up chart estimates the coastline from terrain elevations. It has no soundings or navigational hazards. Amber shows the bow direction and green dots project three minutes of ground travel. Green squares show contacts within the traffic range. WIND REL gives the apparent wind source clockwise from the bow. CONN adds roll, pitch, rudder angle, shaft speed and power order. One simulated drive supplies all four shafts.

Both eyes share an 8 Hz display near the bridge. Shoreline data stays cached until the range changes or the ship moves eight chart pixels. From above deck the renderer skips enclosed hangar fittings. Deep inside the hangar it skips the bridge instruments and exterior lamp sprites while retaining the baked lighting.

#### Optical landing aid

The port-side FLOLS uses a five-cell display. From the approach sector, the amber ball moves above or below the green datum row. The bottom cell is red. Both eyes share one signal computed from the current camera position. The lens assembly moves with the hull. The signal is observer-dependent, so evaluate it from a pilot view. It is a simulator approximation.

While driving Truman or walking aboard, use the following shortcuts.

| Keys | Action |
|---|---|
| Ctrl+Shift+7 | Toggle the display off or back to normal |
| Ctrl+Shift+8 | Toggle green cut lights |
| Ctrl+Shift+9 | Toggle flashing red wave-off lights |
| Ctrl+Shift+0 | Restore normal mode |

The FLOLS element under Lights in Truman.veh defines the aim point, angles, optical centre, viewing sector and an assumed 4 m pilot-eye offset. The default 3.5° path follows the ship's angled landing area. Each frame uses the same ship position and attitude as the rendered deck. Heave moves the whole ship. Pitch and roll change the height of the aim point according to its offset from the ship origin. With Stabilized enabled, the glide angle remains referenced to gravity. Setting it to false rotates the glide path with the deck. The eye offset is a fixed simulation setting and needs separate tuning for different aircraft.

#### Detail levels and diagnostics

The Truman flight deck keeps the original color atlas on its first UV layer. Preserve the second UV layer named `RecoveryTile` on export. It maps each eight-metre square to a 2048² normal and ORM tile with rolled nonskid and recessed tie-downs. The simulator draws the recovery markings and tire wear in ship coordinates using `recoverySurface` in world.hlsl. Blender previews the original paint with the new surface relief. If the landing axis or wire anchors move, update the shader line equations and check the lamp positions. The bridge carrier test captures nonskid, markings, overhead and deck views.

All four elevator meshes carry a separate `LiftTile` UV set on the top plates and warning strips. Preserve the `LiftNonSkid` and `LiftHazard` material names, including Blender's numbered variants for the plate artwork. The renderer shares the flight deck's eight-metre normal and ORM tile and generates the stripes and port elevator guide paint in the same coordinates. The lift sides and mechanisms retain their original materials. Set `TRUMAN_LIFTS=1` for the bridge test to capture the surface and edge of every platform at both stops in `build/bridge-lift-*.rgba`.

Truman switches visual meshes based on distance to the ship origin divided by magnification. A 7.5% margin on each side of a threshold suppresses repeated swaps. The original contact mesh, animated elevator platforms and optical signal remain independent of the visual tiers. The following counts are eligible mesh triangles and batches before visibility filtering, excluding light sprites.

| Tier | Nominal start | Triangles | Batches |
|---|---:|---:|---:|
| Close | 0 m | 335,917 | 141 |
| Approach | 320 m | 104,383 | 57 |
| Distant | 1,150 m | 27,594 | 6 |
| Horizon | 3,200 m | 8,803 | 6 |

#### Interior visibility and profiling

The Blender export uses `tools/vehicles/truman/truman_visibility.py` to write the render groups, compartment boxes and portals in `ShipDetail/Visibility`. One compartment can have several boxes. Keep the hull, supporting decks and dynamic equipment independent of furniture. For a new room, add a box, link its openings to adjacent rooms and assign the fittings to a named group. Give small controls a separate group with a range in metres. An untagged mesh keeps its parent group's settings. Geometry outside every group still follows the original four distance tiers.

Visibility is evaluated in ship coordinates before stereo rendering. The viewer can see adjoining rooms through aligned openings. Windows remain open to the visibility calculation. A portal with a positive `Near` distance is traversed only within that distance plus eye padding. The solid aft hatches use 3.5 m, so the passage appears before the door starts sliding. The renderer allows 24 cm around openings on desktop and 75 cm in VR. Interior detail uses an 8% switching margin and responds to magnification. Small console fittings, moving deck counters and instrument graphics do not cast sunlight shadows. The baked hangar lighting and walk barriers remain active independently of mesh visibility.

For a paired desktop measurement, set `TRUMAN_PROFILE=1`, `TRUMAN_LEVELS=1` and `TRUMAN_ISLAND=1` before running the bridge test. It writes `build/truman-visibility.csv`. Filter 0 submits all eligible compartments at the selected distance tier. Filter 1 applies the new visibility, detail and caster rules. The test alternates the order, discards six warm-up pairs and measures 30 pairs per view. Mesh calls include auxiliary views and shadow passes. Shadow calls are a subset. Preparation time measures scene submission on the CPU. GPU timings cover one 1440 × 900 render.

For live desktop or headset traces, set `SIM2027_PROFILE=1`. Join `ships.csv` and `passes.csv` by frame under `build/profiles`. Ship counts are per shared submission. Shadow batches and triangles are eligible casters before pass selection. The GPU pass log includes per-eye timings.

Run `build\Release\Sim2027.exe --carrier-test --bridge` for the two-way route, controller input, support, optical response, synthetic swell, LOD transitions, flight operations and lift tests. Diagnostic images are raw 1440 × 900 RGBA8 files in `build/bridge-*.rgba`. Run `--carrier-test` alone to exercise the shorter carrier test.

Set the environment variable `TRUMAN_REVIEW=1` for the bridge test to capture the 16 matched inspection views at 22:30 UTC with white interior lights. These images use the pattern `build/bridge-polish-NN.rgba`. Leave the variable unset for normal benchmarking.

`tools/vehicles/truman/truman_variant.py` loads `tools/vehicles/truman/truman_finishes.py` to generate normal maps, roughness and metal masks and the shared print atlas. `tools/vehicles/truman/truman_bridge.py` loads `tools/vehicles/truman/truman_fittings.py` to place the detailed furniture, window hardware, instrument trim and desk accessories. Keep the atlas crop rectangles in sync between those files. The printed charts and channel labels are illustrative. The operational chart and traffic repeater remain live. The port display shows the outer range on the left and ring interval on the right, both in nautical miles.

The simulator combines the baked island lights and contact shading with a ship-relative approximation of daylight from three window banks. Sun patches follow the hull orientation and the sun. This lighting does not trace individual equipment shadows. Preserve the `IslandShell` material on exposed bridge faces so they use the island paint without interior lighting. Set `TRUMAN_ISLAND=1` for the bridge test to capture the exterior from the bow, port, starboard, aft quarter and overhead, along with the gallery, both open doors, the port and starboard glazing, the upper weather hood, the wiper drives and a night view.

The Phase 8 refit uses the source bridge floor, upper slab, roof edges and antenna housings. `tools/vehicles/truman/truman_layout.py` supplies the measured wall, rail, doorway and light positions to both generators. Run `python tools/vehicles/truman/truman_variant.py` followed by `blender -b build/TrumanSource.blend --python-exit-code 1 -P tools/vehicles/truman/truman_bridge.py` from the repository root. The latter loads `tools/vehicles/truman/truman_shell.py` to replace the original opaque window faces, build the gallery and export the simulator meshes. The build saves the editable model as [Bridge.blend](../../vehicles/Truman/Bridge.blend) and exports [Bridge.fbx](../../vehicles/Truman/Bridge.fbx) for the simulator. Regenerating replaces both files. Keep manual edits in a separate copy or incorporate them into the generator. The build inputs live under art/truman/source outside the vehicle catalog. The simulator uses the Glass_Bridge material and outward normals to distinguish the exterior coating from the clear interior view. Blender's viewport does not reproduce the simulator shader.

Run `blender -b build/TrumanSource.blend --python-exit-code 1 -P tools/vehicles/truman/truman_shell_test.py` to compare five orthographic projections, sample the original deck heights outside the stair cut and check the forward gallery centerline through 1.70 m. The same test checks the aft passage, cross aisles, new hatches and gallery routes against legacy geometry at five heights. Use the simulator bridge test to check the walk barriers, door travel and visibility tiers.

The [editable source](../../vehicles/Truman/Bridge.blend), FBX and textures are local vehicle art excluded from Git. Keep the whole Truman folder together. To regenerate from the original model, use the following commands from the project root. This replaces the generated carrier, including manual edits in Bridge.blend. The first script uses Python with Pillow, NumPy and Windows Arial Bold. The initial build used a copy of the live Blender scene saved at build/TrumanSource.blend.

```powershell
python tools/vehicles/truman/truman_variant.py
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' -b build/TrumanSource.blend --python-exit-code 1 -P tools/vehicles/truman/truman_bridge.py
```

Run both steps in order. The first creates material maps and the base configuration. The Blender step loads tools/vehicles/truman/truman_hangar.py, locates lamps on the deck triangles and writes their positions back to Truman.veh. It exports Bridge.fbx, Approach.fbx, Distant.fbx and Horizon.fbx. Keep all four files together. CompanionORM enables linear occlusion, roughness and metalness channels in matching `*_orm.png` files. Tangent normals use the existing normal-map import path.

### Carrier scenarios

Choose a scenario in the launcher or run one of the following from the simulator folder.

| Command | Starting position |
| --- | --- |
| `Run-Sim2027.cmd --scenario Truman.xml` | Command the carrier south of Honolulu, heading east at 8 m/s. An F-14B is parked near the bow. |
| `Run-Sim2027.cmd --scenario TrumanLaunch.xml` | F-14B aligned with Cat1. The carrier maintains a constant power setting. |
| `Run-Sim2027.cmd --scenario TrumanRecovery.xml` | Automatic F-14B short final and arrestment. |
| `Run-Sim2027.cmd --scenario TrumanElevator.xml` | Bavaria on elevator 1, facing inboard. |

**Ship.** Use the throttle axis or W for power and the rudder controls to steer. The shaft drive spools over several seconds. Use Shift+F1 to cycle operator positions while seated. Press U to stand or take a nearby station. With Actor1, use Tab to board a nearby stopped aircraft or return to the deck from it. In VR the left thumbstick click handles both actions, giving nearby vehicles priority while walking. Stopping is relative to the deck. The ship retains its last power and helm settings when you leave.

**Catapult.** Start with the parking brake set and throttle idle. Press J to extend the launch bar. Wait for the title bar to show the connected station. Let the blast deflector rise where fitted. Throttle up, then press the backslash key (`\`) to launch. The shuttle releases the parking brake and accelerates to the configured deck-relative speed. Fly away and press J to retract the bar. J also disconnects before firing. For another rail change `catapult="Cat1"` in a scenario copy to Cat2, Cat3 or Cat4.

**Recovery.** Lower the gear, press H and wait for the hook to deploy. Touch down on the angled landing area before the wires. Reduce power after capture. The title shows arrested during payout. Once stopped, raise the hook with H and release the parking brake with P to taxi. A high pass or a crossing outside the endpoints will miss the wire.

**Elevators.** Press 1 through 4 while controlling the ship or walking aboard. Use Ctrl+1 through Ctrl+4 from a vehicle on deck so the unmodified number keys remain available for gears. Elevator 1 starts up and the others start down. Full travel takes 102 seconds at the authored rate of 0.5 ft/s. In the Bavaria keep PARK engaged during travel, then start with S, select first gear, release PARK with P and drive straight through the opening using A. The hangar and flight deck overlap vertically. Contact covers the selected floor faces, without wall or ceiling collision.

### Authoring

Declare the floating ship first. A second vehicle with `state="deck" host="Truman"` may use a named catapult or body-local `forward`, `port` and `height` in metres and clockwise `heading` in degrees. The highest floor under the height probe wins. Use height 12 for the hangar and 30 for the flight deck. Set `Platform="true"` on SurfaceHandler for a moving platform. Carriers with launch rails or wires default to this mode. This keeps interior standing and sitting faces in other vehicles separate. SurfaceHandler references zero-based exterior FBX polygon indices before triangulation, or whole nodes through Groups. TopOnly selects just the top 12 cm of a platform. The exported elevator tops supersede stale individual face numbers.

MarinePropeller uses total ShaftPowerKW, Propellers, DiameterM, Efficiency and ShaftRPM. The marine shaft and hull coefficients are simulation estimates. The model uses distributed wave buoyancy, axial drag, an immersed actuator disk and a rudder force at the stern. It assumes a continuous power supply. Wake foam follows instantaneous heading and speed for up to four vessels. There is no persistent wake history. The launch and recovery models use a constrained shuttle and regulated cable payout, without structural failure simulation.

The launch bar must finish extending within 2.5 m of the shuttle. A late hookup takes up the offset at up to 0.8 m/s. During recovery the hook must cross the cable within 15 cm of the deck. The two cable legs pull at the hook and the nose gear casters during payout. The simulated regulator targets 90 m of runout. These are simulation settings. A gear-up aircraft can skid over the deck edge.

Run `build\Release\Sim2027.exe --carrier-test` to sample the landing area, bow cover and four rail paths, then test delayed hookup, launches, banked recoveries, wingtip strikes, belly and inverted landings and lifts. The test accelerates the Bavaria lift for runtime only and saves an exterior frame in `build/truman.rgba`.

## Glass and lamp covers

Use `Run-Sim2027.cmd --vehicle R44 --entry kslcapron --reflections 1` for a terminal apron view. Switch to the exterior and orbit at window height to see the pavement and taxi markings move across the glass. Use `--reflections 0` for comparison. Local scenery reflections default to on in the simulator.

In Vehicle Editor, open Vehicle XML and select XMLObject. The R44 has four editable numeric attributes. GlassReflection scales reflected energy (0 to 2, default 1). GlassRoughness scales the width of the solar highlight (0 to 4, default 1, with a minimum filtered width). GlassAbsorption controls neutral darkening (0 to 1, default 0.009). GaugeReflection controls instrument covers separately (0 to 2, default 1). Set it to zero for completely clear gauges. Changes invalidate the geometry cache.

For existing assets, list exact FBX node names separated by semicolons without extra spaces in these optional XMLObject attributes. Bind each node once. Material prefixes work without XML.

| Attribute | FBX material prefix | Use |
|---|---|---|
| OuterGlassNodes | Glass_Outer_ | Outer member of a paired canopy, normals outward |
| InnerGlassNodes | Glass_Inner_ | Inner member, normals toward the pilot |
| GaugeGlassNodes | Glass_Gauge_ | Instrument cover with a soft simulated cabin window reflection |
| LensGlassNodes | Glass_Lens_ | Separate transparent cover above a bulb or reflector |
| CoatedLampNodes | Clearcoat_ | Solid colored lamp with a glossy finish |

Keep single sheets two-sided with Glass_. InstrumentClearFace also selects gauge shading. Use separate geometry for a transparent lens over an emitter. Switched solid Lens materials retain their existing emission controls and receive the polished reflection automatically. The cabin lighting approximation does not capture actual instrument or window geometry.

## Liveries and clearcoat

Choose a livery in the launcher or use `Run-Sim2027.cmd --vehicle R44 --livery "Helisimmer 1"`. The launcher remembers the selection. Use `build\Release\Sim2027.exe --check-vehicle vehicles\R44\r44.veh --livery "N-7183C"` to check import without starting a flight.

Each mesh reads its own nested Liveries list. XMLMeshLivery Name identifies the choice, Description supplies the additional launcher label, and SourcePath is relative to the .veh folder. Keep filenames unchanged. The loader tries the selected name, the mesh default and then the first entry. A missing folder leaves the base textures intact. Each matching color or normal image overrides only that file. For example, an R44 repaint can replace texture.png and omit immat-white.png to retain the base registration. A shared normal map remains active across all repaints unless replaced by name. The cache includes the selected folders and their image metadata.

Prefix opaque painted material names with `Clearcoat_` to use the Corvette reflection shader on solid or textured paint. Keep the existing UV layout and external image links. Leave glazing and instrument materials separate.

### R44 authoring

Use `vehicles\R44\R44-VR.blend` for the upgraded model. The pre-upgrade R44.blend remains separate. Export to R44.fbx at **Scale 0.01**, **Visible Objects** enabled, **Apply Modifiers** enabled, animation disabled, relative paths, no embedded images. Keep the hidden spare ASI and Garmin layers in Blender. Exporting hidden objects can obscure the manifold-pressure gauge. Keep the vehicle XML scale unchanged. Expected import after this upgrade is 23 pivots, 28 sections, 18 groups, 28 color textures and six normal maps. Check with --inspect-vehicle and run --r44-test and --vehicle-test from the simulator root.

### Spinning blade rendering

The renderer reads the existing transmission-driven propeller blade nodes or helicopter RotorTurn rotation sections. No blur mesh or extra texture is needed. Give a propeller's blades a common rotating parent or use root-level blade nodes. For a helicopter, put the complete rotor under one rotating node per shaft with the pivot on the shaft. Keep stationary parts outside the rotating subtree. Use evenly spaced blades with distinct tips and opaque blade geometry.

At mesh upload, the renderer estimates the blade count, radius, chord and colors from the outer mesh. It keeps triangles inside the central 14 percent of the radius solid. Split hub triangles at the blade roots if they stretch into the swept area. Unrecognized assemblies retain the mesh animation. The shader approximates a 1/40 second exposure using shaft RPM and visible blade count. Thin blades get extra contrast. The blur receives vehicle and cloud shadows but does not cast a moving blade shadow.

At close range one transparent box per shaft bounds a swept volume. The renderer slices the mesh at 64 radial stations and estimates local twist from the principal chord direction. It caches axial center, half depth, projected width and angle for 37 pitch settings in a shared texture (37 KiB per shaft). Model the propeller at minimum pitch and the helicopter rotor at zero collective. The renderer interpolates profiles using actual pitch, including cyclic variation for helicopters. It tilts helicopter discs with the solved flap harmonics and applies the mean coning angle beyond the hinge. No static droop is synthesized.

The pixel shader integrates a smooth density approximation along each ray up to the nearest solid surface. It uses 8 to 32 samples depending on viewing angle, then lights the result once. The effect blends into the cheaper flat disc between 24 and 40 radii of effective viewing distance. Mirrors and sparse meshes without enough cross sections use the flat disc directly.

Run `build\Release\Sim2027.exe --spin-test` from the project root to check the P-51 and R44. It writes four 1280x720 RGBA captures per view under `build/spin-*.rgba`, including speed sweeps, a cockpit view, distance fallback, a propeller pitch sweep, a synthetic rotor coning sweep, four quarter turns for side-view alignment and four sun directions for lighting inspection. The test checks disc geometry and alignment automatically. Inspect the lighting captures visually.

### Collimated cockpit instruments

The native loader reads enabled Interior/Panels instrument instances. HUD and F14HUD select a node by the second argument. K14Sight selects a material by the first argument and reads target span in feet and manual range in yards from arguments three and four. One active instrument per rig is supported. A surface name must uniquely identify the intended aperture across the model.

The glass clips a directional pattern evaluated separately for each eye. The windscreen layout follows the supplied photograph. It has a softer green projection, a fixed split-wing datum, true heading in tens of degrees, a velocity marker and a five-degree attitude ladder. The heading ribbon sits above both side scales. The lower left shows normal G to tenths and Mach to hundredths. The side scales are inferred. Left shows indicated knots with 10-knot ticks, right shows thousands of feet MSL with 200-foot ticks. The pitch markings and 50% peak opacity are visual estimates. The tape layout uses true heading in tens of degrees, ideal indicated knots from FlightLab's Earth pitot model (blank below 150 knots), altitude in hundreds of feet from geometric MSL, G in tenths and a five-degree ladder. Its upper cross is a visual reference pending gun alignment. These are flight layouts without waypoint guidance or mode switching. Geometry is tuned to the supplied cockpit meshes.

The Eagle layout uses the [F-15C flight manual, figure 38](https://www.digitalcombatsimulator.com/upload/iblock/1ad/F-15C%20DCS%20Flaming%20Cliffs%20Flight%20Manual%20EN.pdf#page=46) as a front-seat approximation for the D model.

Set Rig::optic.cue to a forward body-space direction (+X forward, +Y left, +Z up) to display a jet aiming ring. Clear it when tracking ends.

The gyro sight assumes steady tracking and estimates time of flight from manual range and nominal muzzle speed (850 m/s). The moving mark includes angular deflection and gravity. It omits drag, gun convergence and gyro transients. A future gun model should supply calibrated flight time. Adjust spanFt and rangeYd on the rig for manual ranging.

Run --vehicle-test and compare cockpit-vr-0.rgba and cockpit-vr-right-0.rgba under build with the appropriate vehicle prefix. The aperture should move while the boresight remains aligned. The 90-degree pair checks bank.

## Wheel drive and engine braking

The Corvette, Bavaria and ArmoredCar use an optional Overrun element inside each wheel motor's Transmission. These are simulator tuning values, not factory specifications. For example, the Corvette uses

```xml
<Overrun LockRPM="1450" ReleaseRPM="1120" EngageSeconds="0.50" PumpingNm="56" />
```

LockRPM and ReleaseRPM are measured at the transmission input using the selected gear, final drive and driven wheel speeds. Set idle < release < lock < maximum RPM. EngageSeconds sets the positive time for lockup capacity to ramp in. PumpingNm is the additional closed-throttle loss at maximum RPM, tapering to zero at idle. Omitting this element preserves the legacy fluid coupling.

Selecting neutral or fully depressing the clutch disconnects engine torque. Shifts reset lockup. During overrun, closed throttle and sufficient shaft speed allow the driven wheels to turn the engine with fuel cut. Fuel resumes under throttle and before idle. The Corvette has unmetered fuel and still models the firing state. Its five-layer mixer reduces combustion and intake while retaining RPM-dependent mechanical noise and exhaust resonance.

Run Sim2027.exe --coast-test from the project directory. An optional unused output directory records CSV telemetry and WAV files. Each run accelerates in second to 60 mph, then holds second, selects neutral, or shifts to fifth. The legacy_fifth case disables the new model. CSV time starts on lift-off. Audio includes two seconds of acceleration. Negative axle torque means braking during forward motion.
