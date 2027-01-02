# Native vehicle definitions

This reference covers the Sim2027 XMLObject .veh reader. The allowlists at the end come from the loader. The other tables describe verified fields and common workflows, not every nested legacy property. [VehicleSchema.md](VehicleSchema.md) covers the historical serializer. [Vehicle and world architecture](../developer/Vehicle-and-World-Definitions.md) describes the design direction.

## Drone flight control

An optional `Autopilot` child of a native `XMLStartupProfile` initializes per-aircraft flight controls. See the **Cruise - Drone hold** profile in `vehicles/P51/p-51d.veh`. This example also works as a scenario vehicle child with the tag spelled `autopilot` (lowercase). A scenario child overrides supplied fields of a resolved startup profile. Compact definitions can use the scenario child without a native profile. Reload the vehicle and restart the scenario after changing definitions. No mesh cook is required.

```xml
<Autopilot enabled="1" altitudeHold="1" headingHold="1"
           altitude="current" heading="current" throttle="0.7" autoTrim="1"/>
```

Only airborne wing and rotor vehicles support this controller. Absent configuration leaves it disengaged. Within an explicit element the four switches default to 1 and accept 0 or 1. Heading is clockwise degrees from north (0 to 360). Altitude is metres MSL (-1000 to 100000). Both default to `current`. Throttle is a normalized startup lever setting (0 to 1) or `automatic` for the entry trim value. For rotorcraft this sets initial collective. The rotor trim routine initializes hover. Auto-trim for fixed wings uses the panel or propeller solver where available, before applying pitch and bank offsets. Flight hold sends control demands through normal physics, damage and actuator processing.

The scenario root accepts `startPaused="1"` or `"0"` (default). Legacy airTarget navigation is preserved unless a flight-control configuration overrides it. A scenario may contain multiple independent autopilots. The legacy range controller remains limited to one airTarget.

## Fixed guns and the Mustang range

Run `build\Release\Sim2027.exe --scenario MustangRange.xml` from the repository root.
The P-51D begins airborne heading north. Press **Insert** once to arm, then
hold **Delete** to fire all available guns. Release to stop. Press Insert again
to make safe. Both actions can be rebound under Aircraft. The desktop window
title shows safety, remaining rounds and range hits over shots fired.
The second Mustang starts about 265 m ahead. Press **F5** with the default
actor to follow it and **F1** to return to your cockpit. You still control
your own aircraft while watching the target. The title shows total range
hits (including panels) and separate aircraft hits and affected systems.
The red and white virtual panels flash green on a hit. Fly through them freely.
Restart the scenario for fresh ammunition and an undamaged target.

Native XMLObject installations opt in under `Weapons`. See
`vehicles/P51/p-51d.veh` for the complete six-belt example.

```xml
<FixedGuns RateHz="12" SpeedMps="838.2" TracerEvery="3" ExpendedKg="0.112">
  <Belt Gun="Left.50-0" Rounds="400"/>
</FixedGuns>
```

All fields are required when present. RateHz is per gun (0 to 30, excluding
zero), SpeedMps is initial speed relative to the aircraft (0 to 1500 m/s,
excluding zero), TracerEvery is an integer from 0 to 100000 (0 disables,
otherwise the first shot and every Nth thereafter). ExpendedKg is the mass
removed per shot (0 to 1 kg, excluding zero). Mass_Empty must already include
the full load and exceed the total expended mass. Rounds is an integer from
1 to 100000. Each of 1 to 16 belts selects a unique XMLGun by Name, whose
MountName selects a unique XMLMountPoint. Location uses legacy feet converted
to forward, port and up metres (Z, -X, Y). Orientation X and Y are pitch up
and yaw right in degrees. Roll has no effect. A missing FixedGuns leaves
legacy weapons inactive. Compact vehicle.xml is unchanged. Reload the
vehicle after edits. Check the resolved count with --check-vehicle.

### Missile store definitions

Run `Sim2027.exe --scenario F14BRange.xml` to exercise the mixed loadout.
The backtick key cycles the gun, infrared and radar sights. Insert toggles
master arm. Slash releases one selected store per press with power and a
valid indication. Delete continues to fire the cannon. The window title
shows the selected family, remaining inventory and lock state. On US
keyboards these are the keys below Escape and next to right Shift.
Rebind either action under Aircraft.

The infrared practice indication uses a running airborne engine as a heat
proxy and works with the radar in standby. The radar indication uses a
locked AWG-9 contact. Shift+M toggles standby and Q commands boresight
acquisition or breaks lock. The HUD shows I or R and the remaining count.
The cockpit plays a growl during infrared search and a steady whine on
acquisition. Radar search pulses and changes to a brighter sustained tone
on lock. These cues describe the selected sight. Switching to guns silences
them without changing guidance for stores already in flight.

The **Radar** action group also accepts operator bindings independent of
the vehicle's keyboard commands. Named controls cover power, search mode,
scan width, bars, range, antenna elevation, contact selection, lock,
boresight, north up and automatic TWS. **Acquire selected** and **Break
lock** are separate from the existing lock toggle. Pressing **Acquire
selected** again preserves an existing lock. HSD repeater, heading bug
and course actions require the heading display as well as radar. Actions
are unbound by default and respond once per press. When a keyboard command
and a named binding request the same radar action in one update it runs
once. Test with `--gun-test` on the two mixed-loadout ranges.

After separation, both types steer toward the original moving contact using
the same simplified game response. The Sidewinder follows its engine heat
proxy independently. The Sparrow needs continuous electrical power and an
AWG-9 lock on the same contact aboard the launching aircraft. Unlocking,
switching targets or entering standby ends its guidance permanently, even
if the track remains visible. The store continues under motor power or
coasts with gravity and drag. The title shows GUIDED or FREE for each
launch. A pass ends when the target is behind the store or its indication
is lost. Unguided stores continue to collide. Misses expire after 30 seconds
without exploding. Restart to reload.

Missiles check the animated vehicle meshes, buildings, ground and water
each flight step. A simplified central collision volume also counts close
passes on structurally modeled aircraft. The volume is a gameplay aid.
One impact retires the store and produces one burst. A nearby vehicle can
also take damage. The response uses illustrative component and surface
damage, service failures and a short physical impulse. The two families
share damage behavior. The window title tracks vehicle hits separately
from total bursts. Neither counter contributes to gun accuracy.

Motor smoke persists after burnout. Launch and explosion reports have
distance delay. Motor noise changes pitch with relative motion. Water
impacts use a separate splash and sound. Particle detail can be turned
off independently of audio and gameplay. Session version 25 adds the hit
and burst counts. Short-lived sounds and particles are transient.

Run `--gun-test` for independent moving passes with effects on and off,
`--gun-view` for the trail, burst and aftermath captures, and `--sound-test`
for the spatial mixer checks.

Initial mass and inertia include the stores. Release removes their mass,
first moment, point inertia and drag. The common flight parameters are
illustrative. Session version 24 and recordings preserve the assigned contact
and guidance state. Earlier free-flight saves continue unguided.

### Eagle and Falcon practice loadouts

Run `Sim2027.exe --scenario F15DRange.xml` or
`Sim2027.exe --scenario F16Range.xml`. Both use the same master arm,
selection, launch, gun and seeker controls described above. The Eagle
carries four infrared and four radar stores. The Falcon training fit
uses two wingtip infrared stores. Its sight cycles between gun and
infrared. Radar remains available independently of missile selection.

Both aircraft opt in through an active `AirSearchRadar` XMLAction in
`Avionics/Actions`. This selects the shared simulation radar and its
default scan settings. It starts in standby. It is an illustrative
training sensor, without aircraft-specific hardware fidelity. Only
one radar action is allowed. Existing AWG9 settings and validation
also apply here. The `Radar:Cmd` commands in each definition use these
keyboard bindings.

| Key | Function |
|---|---|
| Shift+M | Toggle radar standby and transmit |
| Ctrl+M | Cycle search mode |
| Q | Acquire the forward contact or break lock |
| Shift+Q | Select next sampled contact |
| Ctrl+Q | Lock selected contact or break lock |
| Shift+N / Ctrl+N | Eagle scope range up / down |

The F-15D upper-left display shows the radar sweep. The lower-left
display shows the tactical picture. F-16C pilots can cycle to SMS
after HUD on either display with NumPad1 or NumPad3. NumPad2 swaps
displays and NumPad5 cycles the shared HSD and SMS range. SMS shows
inventory, master arm, seeker state and sampled radar contacts.
The HUD returns to waypoint navigation on gun selection.

Reload after editing the definitions. Recook the Eagle with its new
StoreRails.fbx and display materials before packaging. Both aircraft
use the same separate store families as the Tomcat. Version 26
snapshots include their new station and radar state.

Native XMLObject vehicles opt in with `<Missiles Enabled="true">` under
`Weapons`. Omit Enabled or use false for inactive legacy lists. Every
enabled list contains 1 to 32 XMLMissile entries. Each requires a unique
Name, a unique MountName resolving to a Weapons/MountPoints/XMLMountPoint,
and a Loader child containing a vehicle library path such as
`Sparrow/Sparrow.veh`. The importer also accepts the old
`Aircraft\Sidewinder\Sidewinder.veh` form. GroupName is descriptive.
Fixed stations use the same Location conversion as guns, within 100 m of
the datum. Optional Orientation defaults to zero when absent. When
present, provide X (pitch up), Y (yaw right) and Z (roll about forward),
each finite and within ±360 degrees. For example,
`<Orientation><X>1</X><Y>0</Y><Z>0</Z></Orientation>` raises the nose one
degree. The attached model and initial release pose use these angles.
Reload the aircraft after saving to update the simulator. The stations follow
the fuselage during wing sweep. The operating mass and inertia include
installed stores. The loader checks for a positive remainder after release.

A referenced XMLObject declares one direct child such as
`<Munition Guidance="Infrared" Label="AIM-9" MassKg="85" DragArea="0.012"/>`.
All four attributes are required. Guidance selects Infrared or Radar.
Label is display text of 1 to 32 bytes. MassKg is positive through 10000 kg
and DragArea is effective drag area from 0 to 10 square metres. The world
handles independent flight. Legacy autonomous motor and control settings
do not drive it. Shared native meshes support both attached and released
rendering. A missing store folder warns and disables the entire missile
loadout. An installed folder with a broken definition fails loading.

The F-14B demonstrates four infrared and two radar stores. Reload the
aircraft after edits. Recook each changed mesh in its own family. The
additional StoreRails.fbx mesh requires a fresh F-14B cook before pairing
the updated definition with a packaged geometry cache. Compact
vehicle.xml has no missile store binding.

### Gun range simulation

The Earth practice simulation uses 120 Hz steps, four-second round lifetime,
launch wind, simplified drag and gravity. Rates, belt loads, mass loss and
effects are simulation presets. The scenario vehicle child
`<practicePanel north="650" size="36"/>`
places a vertical square at the initial altitude, north in metres (0 to
20000, excluding zero), with full side length in metres (1 to 200). Optional
`east` defaults to 0 metres and accepts −20000 through 20000. Up to
32 panels are supported. Reload the scenario after edits. Use --gun-test
for a headless check and --gun-view for cockpit, exterior and damage RGBA
captures. The damage views include scripted surface hits for inspection.

### P-38 Lightning range

Run `build\Release\Sim2027.exe --scenario LightningRange.xml` from the repository
root. Insert toggles the safety. Hold Delete for the four .50-caliber guns,
period for the 20 mm cannon, or comma for both. Holding both separate
triggers also fires both groups. Each belt feeds once per firing cycle even
when the combined command overlaps a separate trigger. All three commands
can be rebound under Aircraft. F5 follows the uncrewed P-38 and F1 returns
to the player. The title reports the two ammunition totals separately.

Each `Belt` accepts optional `Group="MachineGun"` (default) or `Group="Cannon"`.
It may override RateHz, SpeedMps, ExpendedKg and TracerEvery individually
with the same units and limits as FixedGuns. Reload the aircraft after
changes. The P-38 example is generated by `tools/vehicles/p38/definition.py`.
NoseGun1 through NoseGun4 each carry 500 rounds. NoseGun5 is the lower
central cannon with 150 rounds. Capacities follow the armament section of
the [P-38 flight manual](https://stephentaylorhistorian.com/wp-content/uploads/2020/04/lockheed-p-38-lightning-pilot-flight-operation.pdf#page=51).
The practice load assumes the existing operating weight includes the belts.
The cannon has a separate report, flash and tracer appearance. Its hits count
once for scoring and start with twice the machine-gun severity at equal impact conditions.

On the P-38 and P-51D, a common trigger starts all ready machine guns
together. Each gun then advances its own cooldown. The small differences
in belt RateHz are illustrative settings for independent actions. They
are not measurements of individual guns. The 120 Hz clock can group shots
in one tick and overlapping flashes can still look simultaneous.

### Practice impacts

On aircraft, a round's velocity relative to the moving skin and its angle
to the local surface normal determine the severity of the strike. A
slower or glancing round has less effect. Wing damage also accounts for
the authored panel dimensions, nearby punctures and whether the triangle
belongs to a moving control. Repeated impacts can buckle and release an
outer wing. Inboard hits still affect the broader wing zone. A strike
on detached debris cannot damage or score against the aircraft again.
Turning off effects leaves collision and damage active.

### Aircraft system damage

On fixed-wing aircraft with structural bindings, gun impacts can impair
shared services. The P-51D, P-38, F-14B, F-15D and F-16 ranges exercise
this path. Skin and internal contacts transfer damage through the existing
component zones. Ricochets leave exterior damage. A service failure adds
no extra hit to the score.

The window title reports four readings for a damaged target or occupied
aircraft. LEAK is the current loss in grams per second. Fuel drains from
the engine stores in proportion to their contents. Metered engines lose
power when empty. HYD shows remaining hydraulic pressure. Pressure loss
slows actuators and wing sweep and reduces primary control authority.
Propeller aircraft retain more manual control. BUS shows electrical reserve.
Instrument lighting dims and powered gauges, lights, sights and displays
lose power below 45 percent. Mechanical flight instruments remain available.
HEAT measures excess heat on a normalized scale. Reducing power and
increasing airflow limit the rise. Heat and low voltage reduce engine output.

Existing gauge bindings determine cockpit coverage. For example, the F-14B
indicates rising exhaust temperature and the F-16 TEST page shows system
readings while powered. The model uses shared aircraft-wide reserves and
illustrative response curves. It does not resolve separate pipes, buses or
individual tank routing. No new vehicle fields are required.

Version 16 snapshots preserve service damage and transient reserves.
Older snapshots start with healthy services. Recordings restore them on
seek. Run `--gun-test` for moving and controlled range bursts and matched
flight checks, and `--damage-test` for service response and gauge checks.

Aircraft skin hits can stop, glance off, or enter the airframe. The
range status counts entries (Pen), exits, internal interceptions and
ricochets (Bounce) separately. A round scores at most once even if it
continues into a practice panel. A reflected round leaves a short
amber trail. Exit marks have a wider raised lip.

On entry, the portion of the path inside the mesh can affect one
abstract component region. Engines, center, tail and both wings use
the resolved damage profile and structural bindings. The outer regions
follow sweep and flex and disappear when their panels separate. The
first subsequent distinct skin crossing is treated as the exit. A
round that exhausts its travel allowance inside stops. At most one
bounce or one pass through an aircraft is simulated per round.

These are game estimates. The regions stand in for internal systems.
The model does not simulate material layers or explosive ammunition.
Snapshot version 15 preserves the remaining travel and event state
for a continuing round. Earlier saved rounds start without these flags.
The range status shows the affected structural part and remaining
integrity or separation. Use `--gun-test` for live bursts on all five
ranges and a separate controlled comparison of both projectile classes.

Scoring panels, detached debris and world surfaces stop rounds.
Target punctures follow animated parts. Cannon hits leave
larger marks. Snapshot version 10 saves this distinction. Older marks
retain their original small appearance. Surface effects use the water
level, terrain, raised road decks, surface type and weather. Dry-land
scuffs last up to 12 seconds subject to particle capacity. They do not
modify terrain. Use `--gun-view` for the lake and runway fixtures in
`build/hits-water.rgba` and `build/hits-runway.rgba`. The lake fixture
shows steep .50, steep 20 mm, shallow .50 and shallow 20 mm strikes
from left to right. Compare with `build/hits-foam.rgba` one second
after entry. The direction of travel controls plume tilt and spray.
Peak dimensions and lifetimes are illustrative visual settings. The
20 mm effect is wider, taller and longer lived. Overlapping bursts
reduce secondary particles as the effects pool fills.

### Rooftop landings

On Earth, vehicles use resident building roof triangles for individual
skid, wheel and body contacts. The penetration guard and radar height
reference follow the roof below the vehicle and return to terrain beyond
its edge. Choose a broad flat roof with room for the entire vehicle.
Slopes retain their surface normal in the shared contact solver. Raceta
uses its own center clearance and gear height for vertical support.
This support does not model rotor clearance, wall strikes or rooftop
equipment. GPU-only buildings have no landing surface. Run `--r44-test`
for powered rooftop settling and lift-off and `--building-test` for a
mapped Utah roof and additional vehicle contact checks.

### Building impacts

Earth rounds test the resident airfield and city wall and roof records,
including the full-height pitched roof details. The grid is published
with its road region. It uses wrapped longitude and latitude cells of
0.0005 degrees and local east/north offsets in metres at each building
origin. Heights use the same surveyed ground and roof elevations as the
renderer. The collision surface stays at full detail through distance
and density changes. Without a resident index, terrain and other targets
continue to work. GPU-only clutter and rooftop fittings are excluded.

The first surface stops the round. Wall strikes throw masonry dust and
chips. Roof strikes throw darker debris and sparks. Material responses
are illustrative. Damage is cosmetic and local. Repeated hits within
19 cm on matching surfaces enlarge the mark. The latest 256 sites are
retained in snapshot version 11. Older saves start with no building marks.
There is no penetration, structural collapse or change to range scoring.

Run `build\Release\Sim2027.exe --building-test` from the root to time
indexed contact tests and two ten-second streams at 100 rounds/s.
The paired test includes projectile travel and particle updates, excludes
the first second from timing and reports CPU milliseconds per simulated
60 Hz frame. Rendering and GPU cost are excluded.

For the original offline wall-only estimate, build target `BuildingBudget`
in Release and run `build\Release\BuildingBudget.exe` from the root.
It reads `data/utah-buildings.bin`, indexes walls in 32 m cells and times
1,000 batches of 800 short segments near building footprints. This
isolates wall queries. Roof intersections, terrain placement, procedural
buildings, rendering and live collision response are outside the test.

### M61A1 rotary cannon ranges

Start a range from the launcher or run
`build\Release\Sim2027.exe --scenario F14BRange.xml` from the project root.
Each range pairs the player with an uncrewed aircraft of the same type.
The jet ranges offset the panels to either side of the target flight path.

| Scenario | Initial 20 mm rounds | Capacity reference |
| --- | ---: | --- |
| F14BRange.xml | 675 | [MAPS Air Museum](https://mapsairmuseum.org/grumman-f-14b-tomcat/) |
| F15DRange.xml | 940 | [USAF Eagle fact sheet](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104501/f-15-eagle/) |
| F16Range.xml | 500 | [USAF Fighting Falcon fact sheet](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104505/f-16-fighting-falcon/) |

Press **Insert** to arm. Hold **Delete** to fire. The separate cannon and
combined triggers also operate the single cannon. The HUD shows the remaining
rounds. A box around the digits means armed, a line below them indicates rotor
speed, and a fixed sight appears while armed with ammunition. The fixed sight
is a practice reference. It does not predict impact or lead a moving target.
Use F5 to inspect the target and F1 to return. Reload to reset the range.

```xml
<FixedGuns Mechanism="M61A1" RateHz="100" SpeedMps="975" TracerEvery="5" ExpendedKg="0.105">
  <Belt Gun="M61" Rounds="675" Group="Cannon"/>
</FixedGuns>
```

Mechanism defaults to Fixed. M61A1 requires exactly one Cannon belt and
accepts a positive RateHz up to 100. The 100 Hz maximum corresponds to the
[published 6,000 rounds per minute](https://www.gd-ots.com/wp-content/uploads/2017/11/F-16.pdf).
The simulation integrates rotor travel over a 0.2 s spin-up, stops feeding
on release and coasts down in about a third of a second. Timing, muzzle
speed, tracer interval, mass loss, sound and damage strength are practice
presets. ExpendedKg represents mass leaving the aircraft, with ammunition
included in the starting mass. The Tomcat and Falcon use the legacy mounts.
The Eagle's new right-side gun position is an approximate visual installation.
The native .veh takes precedence over the older compact F15D vehicle.xml.
Reload the aircraft after definition changes.

For jet targets set `propulsion="Jet"` on airTarget. This selects one or two
jet engines with a single nozzle each. The rear engine zone lies aft of
engineStart, which must be between tailStart and zero. The positive
nacelleRadius is measured in metres from each nozzle center in the lateral
and vertical plane. It must be less than the absolute lateral offset on
twins or wingRoot on singles. This zone takes precedence over the tail.
Damage progressively reduces dry and augmented thrust and shuts down the
affected engine. Each engine uses its own nozzle arm and smoke source.
Other hits use the existing airframe zones. Restart the scenario after changing zones.

### Vehicle condition and failure inspection

Run `build\Release\Sim2027.exe --scenario MustangFailure.xml` or
`--scenario LightningFailure.xml` to fly with a developing engine fault.
The title shows remaining component function, oil reserve and heat on
normalized scales. The existing RPM and manifold instruments follow the
propulsion model. Oil and heat are diagnostic percentages, not calibrated
cockpit gauges. Use `--damage-test` for headless inspection and `--resume-test`
to verify continuation. Restart the scenario to restore healthy components.

The optional top-level native `.veh` element below is the Mustang example.
Reload the vehicle and restart the scenario after definition changes.

```xml
<DamageModel wingRoot="0.62" tailStart="-3.1" engineStart="1.2">
  <Component Id="leftWing" Role="Port"/>
  <Component Id="rightWing" Role="Starboard"/>
  <Component Id="tail" Role="Tail"/>
  <Component Id="body" Role="Center"/>
  <Component Id="engine" Role="Engine"/>
</DamageModel>
```

Distances follow the body-metre rules below. Roles bind once to the airframe
and propulsion topology. Use exactly one of each role. Twins replace Engine
with PortEngine and StarboardEngine and require nacelleRadius. The P-38
generator assigns leftEngine and rightEngine by hub position. IDs are
unique, case sensitive and 1–64 bytes long. Engine order and vehicle name
do not select a side. The optional propulsion selector defaults to
Propeller and also accepts Jet under the nozzle rules above.

For native vehicles of any category, a single body component can instead
use `<DamageModel type="Body"><Component Id="shell" Role="Body"/></DamageModel>`.
This records condition and attached marks without aircraft-specific forces.
Native exterior meshes without a configured damage model use a single
`body` component. Compact vehicles without an exterior rig have no mesh
to intersect. Aircraft system failures require explicit component bindings.

All occupied, unoccupied and parked vehicles with exterior meshes participate
in swept projectile contact. The shooter is excluded. Existing
`<damageReceiver/>` tags are accepted and optional. Under a scenario vehicle,
`<componentFailure component="engine"
level="1"/>` injects a fault at startup without fabricating punctures.
Level is an integer from 1 to 5, default 1. Replace engine with the
component ID from that vehicle. The older `damage` effects event is unchanged.
The airTarget controller accepts `<airTarget/>` to use aircraft definitions
and still accepts the older explicit scenario zones as overrides.

Snapshot version 12 stores per-unit condition keyed by ordered component
IDs. Earlier target saves reconstruct integrity from hit counts and retain
their failure progression. New fluid and heat fields start at full reserve
and zero heat for these older saves.

### Separable ailerons

Run `build\Release\Sim2027.exe --scenario MustangBreakup.xml` for the
left aileron or `--scenario LightningBreakup.xml` for the right aileron.
Use `--scenario MustangWingBreakup.xml` or `--scenario LightningWingBreakup.xml`
to release the outer wing and its aileron together.
For jets launch TomcatWingBreakup.xml, EagleWingBreakup.xml or
FalconWingBreakup.xml with the same switch. Each starts with a port tip fault.
Use F2 for follow view. The status line reports remaining travel and
separation. These tests start with a level 3 component fault. On a
vehicle with these bindings, direct surface hits can also accumulate damage.

The optional native fixed-wing `Structure` element sits alongside
`DamageModel`. This example uses two Mustang bindings.

```xml
<Structure>
  <Aileron Id="leftAileron" Section="aileronLeft" CenterM="-0.79 4.38 -0.16"
           MassKg="8" SpanM="2.15" ChordM="0.42"/>
  <Wing Id="leftOuterWing" Mesh="0" CutM="3.37" Panel="0" AreaFraction="0.32"
        CenterM="-0.2 4.42 -0.14" MassKg="55" SpanM="2.29" ChordM="1.2"/>
</Structure>
```

Supply 1–24 unique IDs of 1–64 bytes distinct from the damage component IDs.
For Aileron, Elevator, Rudder, Flap and GearDoor, Section identifies a
rotating root-level leaf of matching role. A Rudder may instead bind
two root leaves with coincident pivots and matching hinge axes. GearDoor requires a
visual-only section with target None. Only doors support VisualMap here.
For Wing, Mesh selects the zero-based opaque static mesh. The optional
DetailMesh attribute selects a distinct zero-based mesh of static opaque
outboard fittings (P-38 uses DetailMesh="1"). It defaults to none.
The cook moves geometry beyond CutM on this mesh with the tip. Keep
fittings beyond the 0.42 m crease region. The cut must leave skin in
each of six 0.07 m strips and an outboard tip. CutM is the
signed port coordinate in metres (absolute value 0.1–100, one cut per
side). The entire static skin outboard of that plane separates, so use
only on suitable geometry. CenterM must lie outboard. AreaFraction is the
lost fraction of the selected panel (or aggregate semispan), strictly between 0 and 1.
Panel is the zero-based matching flap panel on panel aircraft. Omit
Panel on aggregate aircraft.

On a variable-sweep wing, Section selects the rotating root section
(e.g. Left Wing on the F-14B). CutM and CenterM are measured at the
unswept model pose. The cook splits the pivot skin and direct movable
children. Optional SpoilerPanel identifies a same-side zero-based spoiler
panel that loses its area on release. A fixed wing may set SlatSection
to a rotating leading-edge section on Mesh (e.g. LeftUpperSlat on the
F-16) to split that control at the cut. Without these selectors the
static skin alone is cut. The section must resolve to one root node.
Rebuild the geometry package after changing the sections. A shared
F-16 flaperon panel retains its lift area on aileron loss. CenterM is forward, port and up in body metres. It must be on
the correct side and within one surface span of the hinge axis or wing cut reference line. MassKg is
included in the aircraft's original dry mass and must be positive and
below five percent of it. SpanM must exceed 0.1 m and be below the
aircraft span. ChordM must exceed 0.05 m and be at most SpanM. Total part mass cannot exceed 20 percent of dry mass.
Estimated remaining inertia must stay positive. Restart after editing.
Wing cut changes invalidate the local geometry cache. Recook geometry
before packaging. Without a binding the original surface stays
attached. Compact vehicle.xml definitions are unchanged.

Use the surface ID in `componentFailure` with a level from 1 to 5.
Levels 1–2 reduce control travel. Horizontal controls also bend. Levels 3–4 also progress
under airflow. Level 5 releases immediately on the next physics step.
Snapshot version 14 also preserves the pose of controls on detached wings.
Version 13 saves bend and free-flight state. Earlier snapshots
start with intact attachments. See the [geometry inventory](../developer/Fixed-Wing-Structure.md).

### Uncrewed propeller practice aircraft

One airborne Earth aircraft with native propeller propulsion may opt in
with this scenario child. Without it, vehicles
are unaffected by rounds. Reload the scenario to apply changes.

```xml
<airTarget wingRoot="0.62" tailStart="-3.1" engineStart="1.2"/>
```

All three distances are required, in body metres from the model origin.
Points aft of tailStart (between −20 and 0, exclusive) count as tail hits.
Outside wingRoot (absolute port distance between 0 and 10, exclusive), hits
belong to the corresponding wing. Remaining points forward of engineStart
(between 0 and 10, exclusive) count as engine hits. Other hits affect the
central fuselage. These approximate zones are tuned for the range Mustang.
The scenario must select a different aircraft for the pilot.

Without `nacelleRadius` the target must have a single engine. For twins,
add the attribute as in `LightningRange.xml`. The radius in metres must
be positive and smaller than each hub's absolute lateral offset. Each
engine must drive one propeller, on opposite sides, forward of engineStart.
Forward hits within the specified radius of a hub in the lateral and vertical
plane belong to that engine before checking for wing hits. Central hits
on a twin do not cut either engine. Each damaged engine develops its own
smoke trail and power loss. The normal propeller simulation applies thrust
and windmilling drag at the displaced hubs. A damaged aggregate wing loses
lift and shifts the center of lift toward the less damaged side.

The target controller requests level flight on the initial course. Swept
rounds test the cooked non-glass body and rigid animated triangles. The
first 128 punctures remain attached to their parts. Wheel meshes and glass
are excluded. Entry and exit marks share this limit and are surface overlays.
Wing and tail hits reduce effective panel area and control authority and
increase drag. Engine hits and single-engine central hits progressively reduce piston power
through reduced shaft torque and eventually cut the engine. Pilot mixture
commands are independent of damage. The smoke source
follows the damaged part. These are illustrative failures, with no claim
of measured structural or engine vulnerability. Saves retain hit counts,
marks, smoke timing, controller trim, and failure progression.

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

### Operator actions and vehicle profiles

The optional XMLObject child `InputActions` assigns functions to named operator inputs. Reload the vehicle after editing. No mesh recook is required. Each `Action` needs a unique `Name` and one compatible `Function`. These are case-sensitive identifiers with no units. `None` disables a route. The loader rejects duplicate rows, unknown names, incompatible types and missing targets. Functions requiring unavailable systems are inactive. Compact vehicle.xml models use capability defaults. Vehicle Editor offers the supported combinations under **Tools → Input actions**.

| Name | Default or supported behavior |
|---|---|
| PrimaryTrigger | Selected weapon on armed aircraft, primary guns on gun-only aircraft |
| SecondaryTrigger | Cannon if installed |
| ModeCycle | Cycle installed weapons |
| Increase, Decrease | Transmission shifts or radar range |
| PrimaryX, PrimaryY | Centered axes. Steering on ground vehicles, roll and pitch in flight, cyclic on rotorcraft |
| PowerLever | Collective, accelerator or throttle according to the installed drive |
| Auxiliary1, Auxiliary2 | Unassigned until defined |

For example the shared Raceta base provides the following routes to its variants.

```xml
<InputActions>
  <Action Name="PrimaryTrigger" Function="Stabilize"/>
  <Action Name="SecondaryTrigger" Function="AtmosphericAssist"/>
</InputActions>
```

`input::describe` resolves the active model, including inherited options. `ActiveControls` applies the actor's global, category, family and variant assignments when entering a vehicle. The vehicle folder and file identify profile scopes only. Physical assignments are stored in the actor controls file. See [Input mappings](../user/InputMappings.md) for device configuration. Run `Sim2027.exe --operator-test` for capability, migration, release and inheritance checks, and `--mapper-test` for the launcher dialog.

### Named auxiliary switches and actuators

The Corvette C6 definition exposes two existing switches to the operator.
These rows are direct children of the vehicle's optional `InputActions`
element.

```xml
<InputActions>
  <Action Name="Auxiliary1" Function="ToggleAccessory" Target="Headlamps"/>
  <Action Name="Auxiliary2" Function="ToggleAccessory" Target="HighBeam"/>
</InputActions>
```

Bind **Operator / Auxiliary 1** and **Operator / Auxiliary 2** in Controls.
Each press toggles the named switch once. The original vehicle keyboard
shortcuts still work. An accessory target is the exact switch name from a
`ToggleAccessory` command's first argument. For an actuator, use
`Function="ToggleActuator"` and the exact name of an existing
`Avionics/Actuators/XMLActuator`. These two functions take no units and
require a nonempty target. The native loader rejects missing references.
The simulator resolves targets when loading the vehicle and applies
the toggles only to the occupied vehicle. Omitted rows add no such
toggles. Reload after editing the definition. No mesh cook is needed.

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
| PaintReflection | Unitless 0 through 1, default 0.05 when enabled | Clearcoat reflection strength when viewed straight on |
| PaintGrazing | Unitless 0 through 1, default 0.86 when enabled | Reflection strength at a shallow viewing angle. Must be at least PaintReflection |
| PaintRoughness | Unitless 0 through 1, default 0.006 when enabled | Lower values sharpen reflected detail |
| GlassAbsorption, GaugeReflection | 0 through 1 and 0 through 2, defaults 0.009 and 1 | Optical material settings |
| OuterGlassNodes, InnerGlassNodes, GaugeGlassNodes, LensGlassNodes, CoatedLampNodes, ShellGlassNodes | Semicolon-separated node names, omit if unused | Assign a node once across these lists |
| NormalMapFormat, CompanionORM | Auto, DirectX or OpenGL and a true flag, default Auto and off | Normal decoding and companion material lookup. CompanionORM also applies to alpha-emissive paint. A matching *_orm.png supplies linear occlusion, roughness and metalness while paint alpha retains the emission mask. Recook geometry and reload after changing the maps. |

For a glossy finish on any native vehicle, prefix the mesh's painted material names with `Clearcoat_` (case-sensitive). Copy the Vesper GT settings into the existing opening tag, retaining the vehicle's other attributes.

```xml
<XMLObject PaintReflection="0.05" PaintGrazing="0.86" PaintRoughness="0.006" CompanionORM="true">
```

Any one paint attribute enables the settings for the vehicle's opaque clearcoat surfaces, including coated lamp housings. The world shader leaves glass and switched lenses on their own shading paths. Omit all three paint attributes to retain the original clearcoat response. Values must be finite numbers. Reload the vehicle after tuning them. The settings reuse cached geometry. Run `Sim2027.exe --check-vehicle <file.veh>` to see the resolved values on the `Clearcoat` line when enabled.

Choose the base color in the material or diffuse texture. If the material uses a normal map, supply a diffuse texture too. The normal-only import path does not set the clearcoat flag. For metallic paint, use the optional companion map's blue channel for metalness and green for base roughness. These are separate from the clearcoat. Recook and reload when changing mesh materials or texture maps.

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
