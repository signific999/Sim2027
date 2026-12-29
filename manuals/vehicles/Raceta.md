# Raceta flight guide

From . launch scripts/launch/Run-Raceta-Earth.cmd, scripts/launch/Run-Raceta-Moon.cmd or Run-Raceta-Mars.cmd. Append --vr on the command line for OpenXR. The craft starts on the ground in follow view. These keys assume Actor1.

## First flight with Actor1

1. Put the CH throttle fully aft, release both toe brakes and center the stick and pedals. Start on the runway. F1 enters the cockpit. The first four stations can fly, as can follow view. Leave the airlock sealed.
2. On Earth, push the CH Pro Throttle mini-stick up for about five seconds for a short hop. Use shorter pulses on the Moon and Mars. Release and wait for vertical speed to settle near zero. Move the mini-stick left or right to translate sideways. The T.16000M hat controls the view. Use the pedals to turn.
3. Ease the throttle forward. The stick commands pitch and bank in assisted modes. Center it to recover level attitude. At idle in normal hover the ship brakes automatically. A short press on CH button 0 commands stop and hover. Allow stopping distance. Above 40 m/s the ship first enters BRAKING. Dock mode is unavailable above 40 m/s.
4. Once over open, flat ground, move the throttle to idle and press CH button 5 for approach and landing. Keep controls centered. The ship brakes before descending. Check clearance and speed on Land. Manual flight inputs cancel automatic approach. Wait for touchdown and speed below 0.5 m/s before opening the lock.

### USB and keyboard reference

Button numbers follow the zero-based DirectInput labels shown by the simulator. Button 0 is the first button, often numbered 1 on the hardware. Change them in the launcher under Raceta. Vehicle pitch, roll, throttle and rudder and Aircraft toe brakes use your existing assignments. The CH mini-stick is proportional on both axes. Each axis has a 20% center dead zone. Use diagonals for combined translation. Raceta also accepts an optional centered lift axis. The helicopter collective shares the CH main axis and is deliberately ignored.

| Control | Keyboard | Flight command |
|---|---|---|
| T.16000M pull / push | S / W | Nose up / down |
| Stick left / right | Z / C | Roll left / right |
| T.16000M hat | Arrow keys | Look around. Hat down looks up. Tap straight forward to ease back to the forward cockpit view. |
| CH mini-stick up / down | R / F | Climb / descend |
| CH mini-stick left / right | J / K | Translate left / right |
| Stick 0 (trigger) | Y | Level and hold horizontal velocity |
| Stick 1 | T | Atmospheric assist with pitch-guided climb and coordinated turns |
| Stick 2 | B | Toggle angular rate damping in inertial flight |
| Stick 3 held | I | Reverse thrust |
| Stick 4 | Page Up | Managed vertical ascent to 150 km |
| CH main lever | E / Q | Forward thrust, keyboard increase / decrease |
| CH 0 | X | Cancel guidance, brake and hover |
| CH 1 | H | Toggle inertial flight / assisted hover |
| CH 2 | N | Dock mode, low-speed translation |
| CH 3 | V | Hold current horizontal velocity and arrest vertical motion |
| CH 4 | O | Arm insertion during ascent or circularize at 100 km or higher |
| CH 5 | Page Down | Brake, approach and land vertically |
| WINWING pedals | A / D | Yaw left / right |
| Either toe brake | X for full assisted stop | Proportional braking, strongest pedal wins |

After a stop, brake, reverse or mode selection, bring the throttle below 2.5% to reconnect it. Drive shows AXIS LIVE when ready. Return to hover using CH 0. In inertial mode the ship falls under gravity and retains momentum and rotation. Rate damping arrests rotation when centered. It cannot arrest descent. In dock mode maximum target speeds are 3 m/s forward, 2 m/s sideways and 1.5 m/s vertically. This is precision control without automatic docking.

## Thrust and stopping distance

Only the rear engines deliver full forward acceleration (about 2.6 g). The belly bank ramps up in about 0.63 seconds and supplies up to 1.15 g sustained. Earth gravity consumes most of this. Keep the ship level for maximum lift. All ratings use Earth g on every world.

- Automatic sink recovery can use 1.35 g for up to 12 seconds. The reserve replenishes gradually between uses. Check Drive for remaining boost and Land for stopping height and clearance. PULL UP warns when estimated stopping distance exceeds clearance. Level the ship and command lift. A warning cannot guarantee recovery.
- Reverse is limited to 0.20 g, lateral translation to 0.12 g and downward thrust to 0.08 g. Dock control requests up to 0.025 g of translation in addition to gravity support. The main drive can still slow the ship rapidly when pointed opposite the velocity.
- For fast braking in space, idle the throttle, select Shift + 4, wait for retrograde alignment, then advance the main throttle. Reduce power before reaching the desired speed. Gravity continues to act. X requests an assisted stop, which can take many minutes at orbital speed.

## Flight control and orbital insertion

Press Ctrl + 9 or select the green mode name on either forward display. The highlighted button identifies the active mode. Transfer opens the navigation page. Gear operates the landing gear. The other tiles command flight modes immediately.

| Shortcut | Mode | What it holds |
|---|---|---|
| Shift + 1 | Attitude | Captures orientation in the local navigation frame. Translational motion continues. |
| Shift + 2 | Altitude | Captures current altitude above the reference body. Horizontal motion continues. Vertical input releases the hold. |
| Shift + 3 | Prograde | Points the nose along the velocity vector. |
| Shift + 4 | Retrograde | Points the nose against the velocity vector. Forward thrust then slows the ship. |
| Shift + 5 | Flight path | Captures horizontal velocity and climb or descent angle. Requires at least 1 m/s horizontally. |

Pointing modes leave translation unassisted. Gravity still acts. A substantial rotation input releases pointing guidance into rate damping. The velocity vector uses the simulator’s local planetary frame. The prograde and retrograde commands require at least 1 m/s.

1. Start a single-ship Raceta flight, close the lock and use a flight station. Center the stick, pedals and mini-stick, release the toe brakes and idle the throttle.
2. Press Page Up or stick button 4. During ASCENT, press O (letter O) or CH button 4. The focused screen switches to Orbit and shows ORBIT ARMED. The ship clears the pad, pitches up to climb under main power and gradually levels off. Allow about seven minutes for the complete managed Earth ascent and insertion from Salt Lake. Watch TANGENT increase. At 150 km the ship levels off and finishes circularizing. Page Up alone retains the vertical climb.
3. If already level at 100 km or higher, press O to start immediately. Keep controls centered. INSERT shows progress, remaining velocity change and estimated seconds. From rest at 150 km over Earth, expect just over five minutes to reach about 7,813 m/s. Watch TANGENT rather than altitude.
4. ORBIT STABLE / COAST indicates that insertion has finished and translational thrust has shut down automatically. Press H once to release attitude guidance without braking. O resumes insertion along the current heading. X actively brakes and can take the ship out of orbit.

## Cabin lighting

Use **Ctrl + L** for the master switch. Plain **L** retains the airlock sequence. **Ctrl + Shift + L** steps through Night, Cruise, Normal, Work and Emergency. The ship starts with the ceiling lights off as configured by CabinCeiling in Raceta.veh. Switching the master off and back on retains custom levels. Selecting a preset resets them.

Press **Ctrl + 0** or touch **LIGHTING** on the Systems page. Choose a preset at the top, then touch a brightness bar to adjust the flight deck, main cabin, aft cabin or airlock. The bottom bar dims all four zones together. Instrument brightness remains independent. Two optional USB actions are **Raceta / Cabin lights** and **Raceta / Lighting preset**.

The airlock changes to amber while cycling and cool white at exterior pressure or with the rear door open. Check the controller for actual pressure and door state. Emergency lighting is a manual preset.

## Synthetic terrain vision

From either front seat with the HUD on, press Ctrl + Shift + T. The terrain follows each eye through darkness, fog and clouds. OUTLINE draws silhouettes, GRID adds a surface grid, and SYNTH adds relief shading and elevation contours. Ctrl + 8 opens Terrain. Use the footer to return to Nav, cycle modes, adjust gain or mute terrain alerts. Bind **Raceta / Toggle synthetic terrain** in the controller setup to use a spare USB button. Plain T still selects atmospheric assist.

The magenta line projects current motion and acceleration for up to 30 seconds, with five-second marks. Amber indicates projected clearance below 150 m. Red warns of a predicted conflict within 20 seconds. PULL UP indicates eight seconds or less, or insufficient predicted lift recovery within the warning window. During a controlled approach, the guidance suppresses routine warnings for the intended landing surface. Muting SVS leaves the independent sink recovery warning active.

Use this as a terrain aid. It does not identify towers, buildings, other vehicles or a safe landing site. The prediction assumes current acceleration continues. Turning, changing thrust and terrain between samples can change the outcome. Grid detail fades at regional data boundaries and at high altitude. A blank region does not establish safe clearance. SVS is hidden while walking, outside the cockpit, during transfers or when the HUD is off.

Local flight instruments and SVS cover Earth, the Moon, Mars and the solid-surface catalogue, including rocky and icy moons. Start Raceta at a **surface** entry. The guided transfer network remains limited to Earth, the Moon and Mars.

## Travel to the Moon or Mars

Use a single-ship session, sit at a flight station and reach at least 100 km altitude. A completed circular orbit is optional.

- Press Ctrl + F10 for the Moon, Ctrl + F11 for Mars or Ctrl + F9 for Earth. These shortcuts depart immediately. Choose a different body.
- Alternatively, open Ctrl + 5 and use Ctrl + N or NEXT TARGET to select the destination. Check the body name. Select ARM, then CONFIRM within four seconds. On desktop use right-mouse look and click or press Enter with the pointer over the button. In VR use the right controller.
- Allow 36 simulated seconds for guided travel, including five seconds to turn onto the route. The nose tracks the path through departure and curves onto the arrival tangent. The route is still a compressed, scripted transfer with a separate powered orbital capture. Keep the controls neutral during the automatic insertion at the destination. Wait for ORBIT STABLE if staying in orbit.
- To land, press X or CH 0 and allow horizontal speed to fall, then press Page Down or CH 5. Check Ctrl + 7 for terrain, drift and clearance. The descent is vertical. Guidance cannot select a safe site or avoid obstacles.

| Other controls | Function |
|---|---|
| F1 | From outside, return to your last cabin location and look direction. Press again inside for the captain’s seat. Return through the inner doors first if in the lock or on the ramp. |
| Shift + F1 | Cycle the 11 stations. The first four can fly. |
| F2 / F3 / F4 | Follow the ship / orbit independently of ship heading / fixed observer tracking the ship |
| + / − or mouse wheel | Move closer or farther in F2 and F3. Use the hat to orbit horizontally and vertically, including in VR. |
| Right mouse + motion | Look around. Arrow keys also turn the view. |
| U | Stand in cabin view. Press again in the main cabin to sit at the nearest station. |
| ↑ / ↓ or W / S | Walk forward / backward |
| ← / → | Turn left / right |
| A / D | Sidestep left / right |
| Shift | Hold for faster walking |
| P / Space | Change pages while seated. P operates the airlock while walking. |
| B / P / C while walking | Inner doors / equalize pressure / rear door and platform |
| G while seated | Toggle landing gear above 1.5 m clearance. Extension is also allowed below this height. Systems shows gear state. |
| O | During ascent, start building orbital speed immediately. At altitude, begin insertion along the heading. |
| Ctrl + F9 / F10 / F11 | Above 100 km in a single-ship session, transfer to Earth / Moon / Mars. Select a different body. |

Each exterior view remembers its own position and zoom when switching modes during the session. For underside inspection, use F2 or F3, hold the hat down and move closer with +. The orbit camera can reach 12 cm above terrain. The 45 cm minimum distance is measured from the ship center, so zooming too far can put the camera inside the hull.

## Walking through the airlock

Park on flat ground, deploy the gear, set forward power to zero and wait for speed below 0.5 m/s. Press F1 for the cabin, U to stand, then walk aft. The arrow keys, sidestepping and Shift use the same acceleration and braking inside and outside. Release the walk key a little before the desired stopping point.

### Through access on Earth

When the airlock reads **PRESSURE MATCH**, press **B** and **C** while walking, in either order. Both doors can move together. Wait for **PASSAGE OPEN** before crossing the ramp. You can walk straight through in either direction. Close each door separately with its own key once clear. P is unnecessary.

Open Systems with **Ctrl + 6**. AUTO matches Earth field pressure when parked and blends toward the configured cabin setpoint over the first 1,500 m above terrain. The modeled rate limit is 0.35 kPa/s, so allow time after a rapid descent. SEALED regulates to the configured pressure and prevents simultaneous access. EQUALIZE selects ambient pressure while parked and returns to AUTO on departure. Change modes with the doors shut. Through access requires Earth, at least 70 kPa outside, and all three readings within 0.1 kPa of one another. These are simulation settings.

### Going out with separate door cycles

1. Press B to open the inner doors. Allow 2.5 seconds. Walk into the chamber, clear of both doorways.
2. Press B again to shut the inner doors. Wait until fully shut.
3. Compare LOCK with OUTSIDE. If they differ, press P and wait for EXT EQUAL. A cycle takes 12 seconds. Skip this step if already equal.
4. Press C. The loading door lowers and the platform extends. Allow about 10 seconds. Wait for RAMP READY.
5. Walk down the center of the ramp and continue onto the ground. No Tab is needed. To close the ship, stand clear just behind the ramp and press C.

### Coming in

1. Approach the ship from behind. If the ramp is already down, walk up. If it is stowed, use P if needed to match outside pressure, then C. Stand clear while it extends.
2. Walk up the center and into the chamber. Press C to retract the platform and raise the door.
3. When both sides are closed, press P if needed to equalize to cabin pressure. Wait for CABIN EQUAL.
4. Press B. Walk through the inner doorway, then press B again to seal the ship. Return to the bridge with F1.

The lock blocks door movement across an occupied threshold, opening against a pressure difference and opening both sides together unless through access is available. If a door will not close, move clear of its threshold. If the pressures already match, P is unnecessary. While seated, B and C retain their existing flight functions.

## Cockpit displays

The two front displays are independent. Shift + F1 cycles seats. The captain starts on Flight and the copilot on Navigation. A bright cyan top line identifies the console receiving keyboard input.

| Control | Function |
|---|---|
| Ctrl + Left / Right | Focus the captain / copilot screen |
| Ctrl + M | Cycle Forward → Compact → Wide on the focused screen |
| P / Shift + P | Next / previous page |
| Ctrl + 1 through 9 | Select a page directly |
| Ctrl + H | Cycle the HUD through off, minimal, flight and landing |
| Ctrl + T | Cycle synthetic terrain through OFF, OUTLINE, GRID and SYNTH |
| Ctrl + Shift + T | Toggle the last terrain presentation. The initial choice is GRID. |
| Ctrl + Shift + Up / Down | Adjust terrain brightness separately from the instruments |
| Ctrl + Up / Down | Increase or decrease brightness between 15% and 200% |
| Ctrl + B | Toggle sunlight boost |
| Ctrl + N | Change the destination shown on the Transfer page |
| Left click or Enter | Activate the control under the center of the view |

Forward is the default at both seats. Each pilot has all eight tabs, instruments, action buttons and plots within 67.2 cm of the 120 cm screen width, directly ahead. The larger summaries between seats are read-only. Compact restores the previous layout with side columns and plots. Wide restores the original large instruments. Each seat remembers its layout during the session. To compare, press Ctrl + Right followed by Ctrl + M.

The plots show up to 30 seconds of history. The newest sample is on the right. Each plot scales independently and resets on a target change, planetary handoff or a change into or out of transfer. Use numerical readouts for precise comparisons.

| Page | Additional information in Forward and Compact |
|---|---|
| Flight | Ground and body-axis speeds, flight-path angle and atmospheric conditions. In space these columns show orbital energy and targeting. |
| Nav | Ground and body-axis speeds beside range, closure and relative bearing |
| Drive and Systems | Force, thrust-to-weight ratio and remaining acceleration with load and lift history |
| Orbit | Orbital energy, circular speed fraction, flight-path angle, target data and altitude trend |
| Transfer | Destination radius, surface gravity, arrival circular speed, remaining range to surface and closure history |
| Land and Terrain | Braking margin, upward acceleration available, terrain elevation and lift load with clearance and vertical speed history |

On desktop, use right mouse and motion to aim at the display. Look for the gold pointer. Select a bottom tab or its keyboard equivalent. Click the HUD or brightness labels in the upper right to cycle the HUD or toggle sunlight boost. The flight page footer switches between assisted and inertial flight, the drive footer adjusts throttle by 10 percentage points, and the landing footer brakes. Page changes alone do not engage flight modes.

In OpenXR, point the right controller and squeeze the trigger or use A / Select. A short haptic pulse acknowledges a screen press on supported controllers. Controller interaction is experimental. The keyboard remains available. Optical finger tracking is not implemented.

| Page | What to look for |
|---|---|
| 1 Flight | Heading tape, pitch ladder, velocity marker, speed in m/s, altitude, vertical speed, clearance, thrust and relative bearings |
| 2 Nav | Heading-up compass, position, track and terrain ahead. Below 100 km a sampled relief map follows the vehicle. Red marks sampled ground above the vehicle. Green shows track and violet shows the target bearing. |
| 3 Drive | Axial and lift commands, total load and reserve. The model uses a common thrust limit. |
| 4 Orbit | Local two-body estimate, periapsis and apoapsis above the reference radius, circular and escape speeds and approximate insertion delta-v. Red flags a path intersecting the reference sphere. |
| 5 Transfer | Destination range, azimuth, elevation, signed turn and line-of-sight closure. Positive closure means approaching. The solar diagram is schematic. Select a target with Ctrl + N or Next Target. Press Arm and then Confirm within four seconds above 100 km. The indicated Ctrl + function key executes directly. |
| 6 Systems | Vehicle and door status, outside pressure, temperature, density, gravity and selected propulsion mode |
| 7 Land | A nose-up 48 by 32 metre terrain grid with gear locations, slope, drift, estimated stopping distance and time to contact at current vertical speed |
| 8 Terrain | Forward terrain profile on the current heading. The dashed line extrapolates vertical motion at current groundspeed. |
| 9 Control | Flight mode selectors, gear and guidance status. Select the mode name in the header or press Ctrl + 9. |

During guided travel, both front displays temporarily show the route. Closure is the compressed simulator rate. The destination is the planet center. The HUD switches to remaining time and range. Orbit assist engages on arrival.

Near level flight, the display projects the highest sampled terrain angle in each forward direction onto the VDI. The hue and horizon bands aid orientation. Terrain samples are periodic and omit buildings, vehicles and other obstacles. Landing estimates assume level flight attitude and available thrust. A low orbit estimate does not account for drag, local terrain, rotation of the planet or other bodies.

The secondary consoles remain navigation repeaters. The aft touchscreen shows cabin, chamber and outside pressures in kPa. The three touch targets operate the inner doors, equalization and outer door. L and the Systems footer provide a contextual lock command.


## Operating limits

The flight model integrates rigid-body translation and rotation at 240 Hz. It uses the vehicle mass and principal inertia, two main nozzles, four differential lift units and modeled maneuvering thruster pairs. Assisted flight allocates a common translation thrust budget. Reaction control torque has separate limits. Propellant is unlimited and drag is simplified. There is no detailed wing lift, reentry heating, reactor or damage simulation. PARK indicates a stationary grounded craft, without mechanical clamps. The transfer follows a 36-second guided trajectory and engages orbit assist on arrival. X brakes out of orbit. Wait for horizontal speed to decrease before descending. Terrain contact uses the height under the center of the ship. Choose flat, open landing areas.

The cabin uses first-person movement, a 25 cm floor sampling grid and seat exclusions. The chamber cycles between the current cabin pressure and the simulated outside pressure over 12 seconds. The model does not simulate air mass flow, suit life support or decompression injury. The ramp walk surface follows a measured centerline profile with a short blend to local terrain. Full-body avatars, optical hand input and complete furniture collision are unavailable. The windshield HUD spans roughly 197 degrees. The GPU evaluates vector instruments for each eye. Terrain samples refresh approximately every 350 ms.

## Art and checks

The editable finish pass is in vehicles\Raceta\Raceta_Finish.blend. Keep the original blend and FBXs as sources. Sim2027 uses the FBXs with native glazing, clearcoat and normal maps. Blender shader graphs do not transfer directly. Test with build\Release\Sim2027.exe --raceta-test. The diagnostic writes RGBA captures to build.


