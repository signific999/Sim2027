# Actor command inventory

Generated with tools/diagnostics/actor_commands.py. The XML tables include active elements only. The command column follows the held, then pressed priority of the native parser. Release hooks are listed for reference. The simulator samples held controls each frame.

The named input list covers the Controls registry. Vehicle-local XML commands and hardcoded application shortcuts are separate. See [Actor controls](Actors.md) for context and conflicts.

## Actor1.XML

79 rows. Mapped (49), Legacy only (5), Excluded (5), Handled directly (2), Actor runtime (16), Report only (2).

| Mode | Input | Command | Release | Arguments or data | Implementation |
|---|---|---|---|---|---|
| Normal | Left | ActorTurnLeft | ActorNoTurn | 0 | Mapped / Normal - Turn left |
| Normal | Right | ActorTurnRight | ActorNoTurn | 0 | Mapped / Normal - Turn right |
| Normal | Up | ActorWalkForward | ActorNoWalk | 0 | Mapped / Normal - Walk forward |
| Normal | Down | ActorWalkBackward | ActorNoWalk | 0 | Mapped / Normal - Walk backward |
| Normal | Shift+Up | ActorWalkForward | ActorNoWalk | 0 | Mapped / Normal - Walk forward |
| Normal | Shift+Down | ActorWalkBackward | ActorNoWalk | 0 | Mapped / Normal - Walk backward |
| Normal | Shift+Left | ActorTurnLeft | ActorNoTurn | 0 | Mapped / Normal - Turn left |
| Normal | Shift+Right | ActorTurnRight | ActorNoTurn | 0 | Mapped / Normal - Turn right |
| Normal | Shift+Home | ActorLookUp | ActorNoTurn | 0 | Mapped / Normal - Look up |
| Normal | Shift+End | ActorLookDown | ActorNoTurn | 0 | Mapped / Normal - Look down |
| Normal | Home | ActorLookUp | ActorNoTurn | 0 | Mapped / Normal - Look up |
| Normal | End | ActorLookDown | ActorNoTurn | 0 | Mapped / Normal - Look down |
| Any | Shift+Ctrl+P | CopyLocation |  | 0 | Mapped / Add entry from current location |
| Any | Shift+Ctrl+Q | ToggleRecording |  | 0 | Mapped / Toggle recording |
| Any | Shift+Ctrl+A | AggressorControl |  | 3 | Legacy only / no equivalent actor dispatch |
| Any | Shift+Ctrl+G | AggressorControl |  | 6 | Legacy only / no equivalent actor dispatch |
| Any | Shift+Ctrl+O | ToggleDebugText |  | 0 | Excluded / debug |
| Any | Shift+Ctrl+I | ToggleBoundingBoxes |  | 0 | Excluded / debug |
| Normal | PageUp | ArrowKeys | ArrowKeyRelease | 0 | Mapped / eye height |
| Normal | PageDown | ArrowKeys | ArrowKeyRelease | 0 | Mapped / eye height |
| Normal | Insert | ArrowKeys | ArrowKeyRelease | 0 | Legacy only / head roll |
| Normal | Delete | ArrowKeys | ArrowKeyRelease | 0 | Legacy only / head roll |
| Any | LeftShift | SetShift | SetShift | 0 | Handled directly / Shift state |
| Any | RightShift | SetShift | SetShift | 0 | Handled directly / Shift state |
| Any | Shift+Ctrl+F6 | AdvanceTime |  | 60 | Actor runtime |
| Any | Shift+Ctrl+F7 | AdvanceTime |  | -60 | Actor runtime |
| Any | Shift+Ctrl+F8 | AdvanceDate |  | 1 | Actor runtime |
| Any | Shift+Ctrl+F9 | AdvanceDate |  | -1 | Actor runtime |
| Any | NumPadPlus | ViewZoomIn |  | 0 | Mapped / Zoom in / alias of Add |
| Any | Add | ViewZoomIn |  | 0 | Mapped / Zoom in |
| Any | Subtract | ViewZoomOut |  | 0 | Mapped / Zoom out |
| Any | F1 | ViewNormal |  | 0 | Mapped / Normal view |
| Any | F2 | ViewFollow |  | 0 | Mapped / Follow view |
| Any | F3 | ViewExternal |  | 0 | Mapped / External view |
| Any | F4 | ViewFixed |  | 0 | Mapped / Fixed view |
| Any | F5 | CycleVisibleSource |  | 0 | Mapped / Cycle visible source |
| Any | F10 | RecenterVRHMD |  | 0 | Actor runtime |
| Any | Slash | ViewNextOperatorPos |  | 0 | Mapped / Next operator position |
| Any | Shift+Slash | ViewNextOperatorPos |  | reverse | Mapped / Previous operator position |
| Any | Ctrl+G | CargoToggle |  | 0 | Legacy only / generic cargo tie-down |
| Normal | Shift+Ctrl+V | SpawnActor |  | 0 | Report only / clone actor and switch control |
| Any | Tab | EnterExitVehicle |  | 0 | Actor runtime |
| Any | BackSpace | ToggleVisibleActor |  | 0 | Report only / view another actor |
| External | NumPadPlus | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer / alias of Add |
| External | Add | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer |
| External | Subtract | ViewExternalFarther |  | 0 | Mapped / External and follow - Move farther |
| External | Left | ViewExternalAngleLeft |  | 0 | Mapped / External and follow - Orbit left |
| External | Right | ViewExternalAngleRight |  | 0 | Mapped / External and follow - Orbit right |
| External | Up | ViewExternalAngleUp |  | 0 | Mapped / External and follow - Orbit up |
| External | Down | ViewExternalAngleDown |  | 0 | Mapped / External and follow - Orbit down |
| Follow | NumPadPlus | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer / alias of Add |
| Follow | Add | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer |
| Follow | Subtract | ViewExternalFarther |  | 0 | Mapped / External and follow - Move farther |
| Follow | Left | ViewExternalAngleLeft |  | 0 | Mapped / External and follow - Orbit left |
| Follow | Right | ViewExternalAngleRight |  | 0 | Mapped / External and follow - Orbit right |
| Follow | Up | ViewExternalAngleUp |  | 0 | Mapped / External and follow - Orbit up |
| Follow | Down | ViewExternalAngleDown |  | 0 | Mapped / External and follow - Orbit down |
| Fixed | NumPadPlus | ViewZoomIn |  | 0 | Mapped / Zoom in / alias of Add |
| Fixed | Add | ViewZoomIn |  | 0 | Mapped / Zoom in |
| Fixed | Subtract | ViewZoomOut |  | 0 | Mapped / Zoom out |
| Sun | NumPadPlus | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer / alias of Add |
| Sun | Add | ViewExternalCloser |  | 0 | Mapped / External and follow - Move closer |
| Sun | Subtract | ViewExternalFarther |  | 0 | Mapped / External and follow - Move farther |
| Normal | PointOfView0 | ViewLookPOV |  | 0 | Mapped / directional POV |
| External | PointOfView0 | ViewExternalPOV |  | 0 | Mapped / directional POV |
| Follow | PointOfView0 | ViewExternalPOV |  | 0 | Mapped / directional POV |
| Any | RecenterHMD | RecenterVRHMD |  | 0 | Actor runtime |
| Any | Return | RecenterVRHMD |  | 0 | Actor runtime |
| Any | Ctrl+A | OpenXRHMD_AddOffset |  | X, -1 | Actor runtime |
| Any | Ctrl+D | OpenXRHMD_AddOffset |  | X, 1 | Actor runtime |
| Any | Ctrl+W | OpenXRHMD_AddOffset |  | Z, -1 | Actor runtime |
| Any | Ctrl+S | OpenXRHMD_AddOffset |  | Z, 1 | Actor runtime |
| Any | Ctrl+Q | OpenXRHMD_AddOffset |  | Y, 1 | Actor runtime |
| Any | Ctrl+E | OpenXRHMD_AddOffset |  | Y, -1 | Actor runtime |
| Any | Ctrl+Z | OpenXRHMD_AddOffset |  | H, -1 | Actor runtime |
| Any | Ctrl+X | OpenXRHMD_AddOffset |  | H, 1 | Actor runtime |
| Any | Shift+Q | ToggleHDR |  | 0 | Excluded / HDR |
| Any | Shift+E | IncreaseHDRExposure |  | 0 | Excluded / HDR |
| Any | Shift+W | DecreaseHDRExposure |  | 0 | Excluded / HDR |

## Actor2.XML

37 rows. Actor runtime (1), Mapped (34), Inactive (1), Legacy only (1).

| Mode | Input | Command | Release | Arguments or data | Implementation |
|---|---|---|---|---|---|
| Any | Shift+Tab | EnterExitVehicle |  |  | Actor runtime |
| Normal | Left | ActorTurnLeft | ActorNoTurn |  | Mapped / Normal - Turn left |
| Normal | Right | ActorTurnRight | ActorNoTurn |  | Mapped / Normal - Turn right |
| Normal | Up | ActorWalkForward | ActorNoWalk |  | Mapped / Normal - Walk forward |
| Normal | Down | ActorWalkBackward | ActorNoWalk |  | Mapped / Normal - Walk backward |
| Normal | Shift+Up | ActorWalkForward | ActorNoWalk |  | Mapped / Normal - Walk forward |
| Normal | Shift+Down | ActorWalkBackward | ActorNoWalk |  | Mapped / Normal - Walk backward |
| Normal | Shift+Left | ActorTurnLeft | ActorNoTurn |  | Mapped / Normal - Turn left |
| Normal | Shift+Right | ActorTurnRight | ActorNoTurn |  | Mapped / Normal - Turn right |
| Normal | Shift+Home | ActorLookUp | ActorNoTurn |  | Mapped / Normal - Look up |
| Normal | Shift+End | ActorLookDown | ActorNoTurn |  | Mapped / Normal - Look down |
| Normal | Home | ActorLookUp | ActorNoTurn |  | Mapped / Normal - Look up |
| Normal | End | ActorLookDown | ActorNoTurn |  | Mapped / Normal - Look down |
| Normal | PointOfView0 |  |  | 0 | Inactive / empty handler |
| External | PointOfView0 | ViewExternalPOV |  | 0 | Mapped / directional POV |
| Follow | PointOfView0 | ViewExternalPOV |  | 0 | Mapped / directional POV |
| Any | F1 | ViewNormal |  | 1 | Mapped / Normal view |
| Any | F2 | ViewFollow |  | 1 | Mapped / Follow view |
| Any | F3 | ViewExternal |  | 1 | Mapped / External view |
| Any | F4 | ViewFixed |  | 1 | Mapped / Fixed view |
| Any | Slash | ViewNextOperatorPos |  |  | Mapped / Next operator position |
| Any | Shift+Slash | ViewNextOperatorPos |  | reverse | Mapped / Previous operator position |
| Any | Ctrl+G | CargoToggle |  |  | Legacy only / generic cargo tie-down |
| External | NumPadPlus | ViewExternalCloser |  | 1 | Mapped / External and follow - Move closer / alias of Add |
| External | Subtract | ViewExternalFarther |  | 1 | Mapped / External and follow - Move farther |
| External | Left | ViewExternalAngleLeft |  | 1 | Mapped / External and follow - Orbit left |
| External | Right | ViewExternalAngleRight |  | 1 | Mapped / External and follow - Orbit right |
| External | Up | ViewExternalAngleUp |  | 1 | Mapped / External and follow - Orbit up |
| External | Down | ViewExternalAngleDown |  | 1 | Mapped / External and follow - Orbit down |
| Follow | NumPadPlus | ViewExternalCloser |  | 1 | Mapped / External and follow - Move closer / alias of Add |
| Follow | Subtract | ViewExternalFarther |  | 1 | Mapped / External and follow - Move farther |
| Follow | Left | ViewExternalAngleLeft |  | 1 | Mapped / External and follow - Orbit left |
| Follow | Right | ViewExternalAngleRight |  | 1 | Mapped / External and follow - Orbit right |
| Follow | Up | ViewExternalAngleUp |  | 1 | Mapped / External and follow - Orbit up |
| Follow | Down | ViewExternalAngleDown |  | 1 | Mapped / External and follow - Orbit down |
| Fixed | NumPadPlus | ViewZoomIn |  | 1 | Mapped / Zoom in / alias of Add |
| Fixed | Subtract | ViewZoomOut |  | 1 | Mapped / Zoom out |

## Controls registry

189 named actions. The key column gives the compiled Windows key constant before XML, device defaults or personal bindings. A dash means no compiled keyboard key.

| Action | Key |
|---|---|
| Move forward / back | — |
| Move forward | 'W' |
| Move backward | 'S' |
| Strafe | — |
| Strafe left | 'A' |
| Strafe right | 'D' |
| Ascend / descend | — |
| Ascend | 'E' |
| Descend | 'Q' |
| Look horizontal | — |
| Look left | — |
| Look right | — |
| Look vertical | — |
| Look up | — |
| Look down | — |
| Boost | VK_SHIFT |
| Mouse look | VK_RBUTTON |
| Increase speed | — |
| Decrease speed | — |
| Time forward | 'T' |
| Time backward | 'G' |
| Next day | 'Y' |
| Previous day | 'H' |
| Reset to entry | VK_BACK |
| Airport low pass | '1' |
| Mountain view | '2' |
| Orbit | '3' |
| Airport detail | '4' |
| Region overview | '5' |
| Vehicle / Roll | — |
| Vehicle / Roll left | — |
| Vehicle / Roll right | — |
| Vehicle / Pitch | — |
| Vehicle / Pitch up | — |
| Vehicle / Pitch down | — |
| Vehicle / Rudder | — |
| Vehicle / Rudder left | 'Z' |
| Vehicle / Rudder right | 'X' |
| Vehicle / Throttle | — |
| Vehicle / Brake | — |
| Vehicle / Clutch | — |
| Vehicle / Steering | — |
| Vehicle / Steer left | — |
| Vehicle / Steer right | — |
| Aircraft / Gear | 'G' |
| Aircraft / Canopy | 'C' |
| Aircraft / Airbrake | 'B' |
| Aircraft / Step flaps | 'F' |
| Aircraft / Cockpit view | — |
| Aircraft / Wheel brakes | VK_SPACE |
| Aircraft / Left toe brake | — |
| Aircraft / Right toe brake | — |
| VR / Recenter view | VK_F12 |
| Pilot / Enter or exit | — |
| Aircraft / Parking brake | 'P' |
| Aircraft / Prop RPM or helicopter throttle | — |
| Helicopter / Collective | — |
| Vehicle / Shift up | — |
| Vehicle / Shift down | — |
| Car / Accelerator | — |
| Car / Brake | — |
| Raceta / Lift up | — |
| Raceta / Lift down | — |
| Raceta / Translate left | — |
| Raceta / Translate right | — |
| Raceta / Level and stabilize | — |
| Raceta / Stop and hover | — |
| Raceta / Toggle inertial | — |
| Raceta / Precision docking | — |
| Raceta / Velocity hold | — |
| Raceta / Circularize | — |
| Raceta / Approach and land | — |
| Raceta / Atmospheric assist | — |
| Raceta / Ascent to 150 km | — |
| Raceta / Reverse thrust | — |
| Raceta / Rate damping | — |
| Raceta / Lift axis | — |
| Raceta / Lift axis down | — |
| Raceta / Lift axis up | — |
| Raceta / Toggle synthetic terrain | — |
| F16 / Left page | VK_NUMPAD1 |
| F16 / Swap displays | VK_NUMPAD2 |
| F16 / Right page | VK_NUMPAD3 |
| F16 / Left dim | VK_NUMPAD4 |
| F16 / HSD range | VK_NUMPAD5 |
| F16 / Right dim | VK_NUMPAD6 |
| F16 / Left brighten | VK_NUMPAD7 |
| F16 / Mark position | VK_NUMPAD8 |
| F16 / Right brighten | VK_NUMPAD9 |
| F16 / Next steerpoint | VK_NUMPAD0 |
| F16 / Clear marks | VK_DECIMAL |
| Raceta / Cabin lights | — |
| Raceta / Lighting preset | — |
| Twin piston / Left throttle | — |
| Twin piston / Right throttle | — |
| Twin piston / Left governor | — |
| Twin piston / Right governor | — |
| Twin piston / Left mixture | — |
| Twin piston / Right mixture | — |
| Piston / Instrument light rheostat | — |
| Aircraft / Exterior lights master | 'L' |
| Aircraft / Cycle landing and taxi lights | 'K' |
| Aircraft / Position lights | — |
| Aircraft / Anti-collision lights | — |
| Aircraft / Formation lights | — |
| Aircraft / Exterior floodlights | — |
| Aircraft / Refueling lights and probe | 'R' |
| Raceta / Exterior master | — |
| Raceta / Searchlight | — |
| Raceta / Next planetary system | — |
| Raceta / Arm or confirm transfer | — |
| Raceta / Destination site | — |
| Car / Left turn signal | VK_OEM_1 |
| Car / Right turn signal | VK_OEM_7 |
| Car / Hazard lights | VK_OEM_5 |
| Aircraft / Toggle gun safety | VK_INSERT |
| Aircraft / Fire guns | VK_DELETE |
| Aircraft / Fire cannon | VK_OEM_PERIOD |
| Aircraft / Fire all guns | VK_OEM_COMMA |
| Aircraft / Cycle gun and missile sight | VK_OEM_3 |
| Aircraft / Release selected missile | VK_OEM_2 |
| Operator / Primary trigger | — |
| Operator / Secondary trigger | — |
| Aircraft / Select guns | — |
| Aircraft / Select infrared missile | — |
| Aircraft / Select radar missile | — |
| Aircraft / Maintained master arm switch | — |
| Operator / Primary X | — |
| Operator / Primary Y | — |
| Operator / Power lever | — |
| Operator / Cycle mode | — |
| Operator / Increase setting | — |
| Operator / Decrease setting | — |
| Operator / Auxiliary 1 | — |
| Operator / Auxiliary 2 | — |
| Radar / Cycle search mode | — |
| Radar / Standby or transmit | — |
| Radar / Cycle scan width | — |
| Radar / Cycle scan bars | — |
| Radar / Increase range | — |
| Radar / Decrease range | — |
| Radar / Next contact | — |
| Radar / Previous contact | — |
| Radar / Lock selected or break | — |
| Radar / Elevation up | — |
| Radar / Elevation down | — |
| Radar / North up | — |
| Radar / Toggle TWS automatic | — |
| Radar / Boresight or break | — |
| Radar / Acquire selected | — |
| Radar / Break lock | — |
| Radar / HSD radar repeater | — |
| Radar / Heading bug up | — |
| Radar / Heading bug down | — |
| Radar / Course up | — |
| Radar / Course down | — |
| Actor / Next operator position | Actor XML |
| Actor / Previous operator position | Actor XML |
| Actor / Toggle recording | Actor XML |
| Actor / Add entry from current location | Actor XML |
| Actor / Normal - Walk forward | Actor XML |
| Actor / Normal - Walk backward | Actor XML |
| Actor / Normal - Turn left | Actor XML |
| Actor / Normal - Turn right | Actor XML |
| Actor / Normal - Look up | Actor XML |
| Actor / Normal - Look down | Actor XML |
| Actor / Normal - Raise eye | Actor XML |
| Actor / Normal - Lower eye | Actor XML |
| Actor / External and follow - Orbit left | Actor XML |
| Actor / External and follow - Orbit right | Actor XML |
| Actor / External and follow - Orbit up | Actor XML |
| Actor / External and follow - Orbit down | Actor XML |
| Actor / External and follow - Move closer | Actor XML |
| Actor / External and follow - Move farther | Actor XML |
| Actor / Zoom in | Actor XML |
| Actor / Zoom out | Actor XML |
| Actor / Normal view | Actor XML |
| Actor / Follow view | Actor XML |
| Actor / External view | Actor XML |
| Actor / Fixed view | Actor XML |
| Actor / Cycle visible source | Actor XML |
| Actor / Normal POV up | Actor XML |
| Actor / Normal POV right | Actor XML |
| Actor / Normal POV down | Actor XML |
| Actor / Normal POV left | Actor XML |
| Actor / Orbit POV up | Actor XML |
| Actor / Orbit POV right | Actor XML |
| Actor / Orbit POV down | Actor XML |
| Actor / Orbit POV left | Actor XML |
