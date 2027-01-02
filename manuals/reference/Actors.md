# Actors and scenarios

## Resume a session

Exit normally with **Esc** or the window close button. Sim2027 saves the live session to `%LOCALAPPDATA%\Sim2027\LastSession.simstate`. On the next Startup Screen, choose **Resume desktop** or **Resume VR**. The restored scene appears paused. Look around, zoom, or use F1–F4 to inspect your view. Ctrl+Tab switches between desktop and VR while paused. Check your physical controls, then press and release **Enter** to continue. **Esc** or closing the window while paused leaves the save unchanged.

**Launch desktop** and **Launch VR** still start from your selections. The next normal exit replaces the single checkpoint, including after a direct command-line launch. Closing the launcher, running diagnostics and starting playback from the command line leave it alone. In-session recording review returns to the live scene before saving. Forced termination and crashes do not create checkpoints.

Resume uses the saved actor, original setup, simulation clock and dynamic state with the current installation and display settings. Keep the referenced actor, entry, scenario and vehicle definitions available. Editing them can change results or prevent restoration. A damaged or unsupported file may hide the resume buttons. A failed write leaves the previous checkpoint in place.

See the [scenario and campaign plan](../developer/Scenarios-and-Campaigns.md) for proposed mission and progression features.

## Starting with accessories enabled

An optional `<accessory name="Headlamps"/>` child of a scenario vehicle turns on the named ToggleAccessory switch for that instance. Omit it for the normal off state. Each name must be declared on that vehicle and may appear once. Reload the scenario to apply edits. See [CarLights.xml](../../scenarios/CarLights.xml) for a two-car walk-around.

## First transfer

Choose **SaltLake** under **Scenario**. The launcher selects the scenario's entry point and time zone. Launch desktop or VR. You start in the F-15D with a Roadster ahead, a parked trainer nearby and an airborne jet passing the field.

1. Let the aircraft settle with the throttle at idle. Press **Tab** to step out beside the cockpit.
2. Hold **Up** for about seven seconds. Watch the desktop title for **Tab to enter Car**. The left stick can also move the pilot.
3. Press **Tab** and then **F2** for a chase view. Drive with W, A, S and D. Stop before exiting.

A pilot can board within 3.5 m of either side entry point. For the Eagle, approach beside the forward cockpit. The nearest eligible entry wins. Exit requires wheel contact near the surface and speed below 0.8 m/s. Exiting parks the vehicle and keeps its identity and fuel. The walking pilot follows sampled ground height and a simple body boundary around vehicles. Wings, moving impacts, ladders, doors and walkable interiors do not have detailed collision geometry.

## Selecting an actor

    Run-Sim2027.cmd --actor Actor2.XML
    Run-Sim2027.cmd --actor Actor2.XML --scenario Walk.xml
    Run-Sim2027.cmd --scenario SaltLake.xml
    Run-Sim2027.cmd --scenario LunarOrbit.xml
    Run-Sim2027.cmd --actor Actor1.XML --entry runway --vehicle F15D

An actor argument alone opens the launcher with that actor's device profile. Add --start for a direct free camera session. Actor and scenario bare filenames resolve under actors and scenarios. Explicit paths are accepted. A scenario supplies its own entry and vehicle list. It can be combined with date, time, zone, window and VR switches.

Actor1.XML is the default. Its existing profile stays in %LOCALAPPDATA%\Sim2027\controls.txt. Actor2.XML uses controls-Actor2.txt and starts with defaults until you save bindings from its launcher. Other profiles use the actor filename stem, so choose unique stems. The two legacy XML files were copied into actors. Changes take effect on the next launch. Separate processes have independent control profiles and simulations. There is no network synchronization or shared multiplayer world yet.

See [Actor overrides](ActorOverrides.md) for seat cycling, recording and adding a location, and the [command inventory](ActorCommands.md) for all bindings.

## Actor1 controls

| Input | Action |
|---|---|
| Up / Down | Walk forward / backward |
| Left / Right | Turn on foot or look sideways in the cockpit |
| Home / End | Look up / down |
| Shift | Walk faster |
| W / S and A / D on foot | Additional forward / backward and strafe controls |
| Right mouse drag | Desktop look or orbit |
| Actor1 Tab, Actor2 Shift+Tab, or left thumbstick click | Exit or board a vehicle |
| U | Stand or take a nearby station aboard Truman or Raceta |
| Left thumbstick click aboard Truman | Stand or take a station. Nearby vehicles take boarding priority while walking. |
| F1 | Return to the pilot's own first-person view |
| F2 | Follow your heading on foot or in a vehicle |
| F3 | Orbit from a world-relative bearing |
| F4 | Watch from a fixed position |
| F5 | Cycle the observed vehicle without changing who controls it. F1 returns |
| Arrows in follow or external view | Orbit horizontally and vertically |
| Numpad + / - | Zoom in normal or fixed view, change distance in follow or external view |
| Page Up / Page Down | Raise or lower the seated viewpoint |
| F10, Enter or right thumbstick click | Recenter VR |
| Ctrl + A/D, W/S, Q/E, Z/X in VR | Adjust horizontal, longitudinal, vertical and yaw offsets |
| Ctrl + Shift + F6 / F7 | Advance or rewind time |
| Ctrl + Shift + F8 / F9 | Advance or rewind a day |
| Z / X | Keyboard rudder when flying |
| Backspace | Restart the scenario or single-vehicle session |

Actor2 has a smaller set of commands. Each actor defines its own boarding shortcut. Removing the command leaves keyboard boarding unbound. Actor2 uses this entry under Commands / Cmds.

```xml
<XMLCmd Option="Any" Id="Tab" Onpress="EnterExitVehicle">
  <Modifiers>Shift</Modifiers>
</XMLCmd>
```

On foot or in a vehicle, use F2 or F3 to orbit with right-drag and change distance with the mouse wheel. F4 holds the camera at the last F2 or F3 position and tracks you as you move. F1 returns to first person. Pressing F4 again after F1 restores the same location unless you used F2 or F3 in between. F4 remembers its own zoom.

Desktop optical zoom reaches 8x in normal view and 256x in F4 fixed view. Zooming out widens the perspective toward 180 degrees.

F12 remains the default VR fallback for actors without keyboard recenter commands. The desktop zoom does not alter the headset optics. Seated eye placement uses the detailed aircraft's seat, with a generic elevated view for proxy vehicles.

The XML reader handles the supported XMLCmd Onheld and Onpress actions with Shift and Control modifiers. Held commands stop when released. Specific view modes take priority over Any, and matching actor keys take priority over other keyboard bindings. Actor view commands replace the old keyboard look, V cockpit and recenter aliases. Non-keyboard mappings remain available. The first active joystick POV hat supplies PointOfView0 where defined. Legacy recording, debug, cargo, hand meshes, avatar spawning, alternate crew positions and unrelated commands are outside this implementation.

## Creating scenarios

Copy an XML file in scenarios and restart the launcher. Each scenario uses one planetary body and one local pilot. The root entry refers to an entry ID from --help. The pilot can start in a vehicle by ID or on the ground by location.

    <scenario entry="runway">
      <pilot east="-10" north="16" heading="138"/>
      <vehicle id="Eagle" type="F15D" heading="354"/>
      <vehicle id="Car" type="Roadster" east="-3" north="19" heading="354"/>
      <vehicle id="Pass" type="Jet" state="airborne"
               lat="40.797" lon="-112.03" altitude="2500" heading="90"/>
    </scenario>

Vehicle IDs must be unique. The type is the case-sensitive folder name in vehicles. East and north are meters relative to the entry. Use lat and lon together in decimal degrees for absolute placement. Heading is clockwise from north in degrees. State defaults to parked. Those vehicles settle on the terrain once and remain stationary until entered. An airborne vehicle needs altitude in meters above the body's height datum and can use a starting speed in m/s or its normal aircraft trim. A spaceborne vehicle requires a spacecraft, altitude and speed. Optional verticalSpeed is positive up in m/s. Pitch and bank are degrees. A moving vehicle follows its dynamics without an AI pilot. Flight paths and orbital stability are not guaranteed.

Use --scene-test for input, transfer and spawn checks. Use --scene-render for 1280 x 720 offscreen captures of the two Earth scenarios.
