# Actor commands and overrides

[Full actor and Controls inventory](ActorCommands.md) lists the XML commands, the named Controls registry and the disposition of legacy commands. Regenerate it with `python tools/diagnostics/actor_commands.py`.

Open **Controls → Actor** to reassign movement, camera, POV and the four shortcuts below. Clear **Available only** if the selected vehicle has a single seat. Actor XML supplies defaults. A saved assignment or explicitly cleared slot takes precedence.

| Actor 1 default | Action |
|---|---|
| / | Next operator position when the button is free |
| Shift + / | Previous operator position |
| Ctrl + Shift + Q | Start or stop recording a live scene |
| Ctrl + Shift + P | Add an entry from the current location |

Both actors declare the seat pair. Only Actor 1 supplies the recording and entry shortcuts. The XML reader recognizes the original `ViewNextOperatorPos` command and its `reverse` argument. Each press changes one seat, wraps at either end, returns to the occupied vehicle's normal view and centers the view. If the same key or button is assigned to missile release on a missile-equipped aircraft, release has priority. **Shift + F1** still advances to the next seat. **F1** recalls the first seat from inside the vehicle.

`ToggleRecording` uses the session recorder and file chooser. **Ctrl + Shift + F1** remains available. Playback and automatic competition capture keep control of their own recordings.

The importer treats `CopyLocation` as `AddWorldEntry`. A desktop dialog shows the location and lets you edit the name and unique ID. **Add entry** writes to WorldEntries.txt for the next launch. **Cancel** leaves it unchanged. The saved pose follows the occupied vehicle, walking actor, or free camera, including heading, pitch and height above the local start surface. It uses the session time zone on Earth and UTC elsewhere. It does not preserve speed, roll or orbit state. Use session recording or resume for motion.

## Input behavior and legacy commands

- `ToggleVisibleActor` switched the default viewpoint between the active actor and an inactive actor. `SpawnActor` copied the first actor, added the copy at the home position and transferred control to the first inactive actor. Both remain historical references. F5 cycles observed vehicles.
- Legacy Insert and Delete applied head roll. The current simulator reserves them for aircraft safety and firing defaults. The two Shift rows use the shared Shift state. Generic cargo tie-down and aggressor commands have no general actor dispatch. Debug and HDR XML commands are omitted.
- Walking, looking, camera selection and POV use the Actor rows. Normal and orbit controls have independent bindings. External and Follow share orbit controls. In those views and Sun, a shared distance binding takes precedence over zoom. Fixed uses zoom. Shift accelerates normal movement and Shift with Normal view retains the seat shortcut.
- A primary POV defaults to the first active device. Actor 2 starts with normal POV unassigned. Directional rows retain diagonal components. Profiles saved before these rows existed inherit the XML defaults and discard the four inert generic arrow defaults. Explicitly cleared Actor rows remain empty.
