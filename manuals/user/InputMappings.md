# Input mappings

Select a vehicle in the launcher and click **Controls**. For a scenario, the dialog uses the pilot's starting vehicle. Without a vehicle you can still edit the global profile. The title identifies the vehicle used for the preview. With a vehicle selected, **Available only** starts checked to hide unsupported actions. With the filter off, unavailable actions appear in gray.

## Set up a new controller

The simulator checks connected DirectInput devices at startup and when Windows reports a change. It uses unambiguous recommendations automatically. No setup dialog opens. Unknown devices, conflicting devices of equal priority and optional triggers wait for manual setup. Automatic choices are temporary. Saving unrelated edits keeps the original assignments on disk.

**Steering priority.** With a single recognized wheel, the wheel takes priority over a legacy single global steering axis. Disconnect it and the original axis returns, with its saved direction. An explicit global edit or a category, family or vehicle override takes priority over automatic selection. The R440 template supplies steering only. Its unplugged pedal axes are ignored.

**Choose your own fallback.** In Controls, select the action and scope. Assign a full axis on the preferred device to Primary and a full axis on a different device to Fallback (the Alternate slot). Save. Only the first connected axis contributes. Centering a wheel or moving the other device does not switch sources. To keep a different steering device active even when a wheel is attached, set it as the only axis in that scope.

To inspect or adjust the automatic choices, open **Controls → Set up device** and select its name. Setup edits global mappings for this actor. Category, family and vehicle overrides still take priority.

1. Check the device name and suggested function. **Verified** means the device ID and control layout match a template. **Probable** uses the device role and axis conventions. **Uncertain** calls for guided identification.
2. Move the controls. Confirm that turning or moving right, pulling back, increasing power and pressing a brake increase their respective values. Driver inversion can vary even on matching hardware.
3. Review the checked rows. A dedicated throttle or pedals take precedence over the corresponding stick controls. Select a row to see why it was proposed or left unchecked. A wheel can offer **Replace...** for an occupied driving axis. Check that row and confirm the swap to change that global action. A protected manual binding must be edited in Controls. The optional primary trigger always requires selection.
4. For an unknown or reversed axis, select the action under **Identify or calibrate an axis**, then **Guide me**. Capture rest first, then the requested limit. For a centered axis, capture the opposite limit as well. Move one physical control at a time. Set the dead zone from 0 to 30 percent and verify both limits before choosing **Use this axis**. The range and dead zone follow that physical axis across this actor's bindings. Direction belongs to the individual assignment.
5. **Apply** shows the checked count. Check a row to enable it. Applying updates the Controls draft and shows the changed global assignment. Use **Save** in Controls to keep it. **Cancel** in Controls discards pending assignments, device decisions and calibration. **Skip for now** defers setup. **Ignore device** opts the device out of automatic selection after Save and keeps saved assignments.

If you change USB ports, a unique disconnected product and layout match offers to transfer its global and scoped assignments and calibration. Confirm only if it is the same unit. Identical devices can be ambiguous. Use **Monitor** to identify each and configure them manually. Save Controls once on the old port to record the hardware layout for older profiles.

**Export template** writes the current global device assignments and checked suggestions immediately. The default folder is `%LOCALAPPDATA%\Sim2027\controllers`. Restart to load the template. Calibration, button chords and vehicle overrides stay in the actor profile. See [controller templates](../../controllers/README.md) for the XML format and supported controls.

## Identify a physical button

Select the assignment in Controls and click **Monitor**. For a connected joystick slot the monitor selects that controller and outlines the input. You can also select another controller at the top. Resize the window or move it alongside Controls. The monitor samples while either window has focus.

Press a button, move a hat or sweep an axis. The grid shows all inputs reported by the selected DirectInput controller. Blue means assigned and gray means free. Active inputs turn green when assigned or amber when free. The highlight fades for two seconds after activity. The outline marks the latest input. Click a tile to inspect it without operating the controller. **Mapped only** hides unassigned tiles. A diagonal lights both POV directions.

The assignment panel includes modifier combinations, the selected vehicle's effective assignments and any displaced assignments in the current editing scope. Unavailable actions are labeled. **Locate in Controls** filters the mapping list for the outlined input and closes the monitor if it covers the results. Use **Clear filters** to return. Monitoring and locating do not edit assignments. **Detect input** is the separate command for assigning a new input.

Axis values show DirectInput counts in the configured range of −10,000 to +10,000, signed position, calibrated signed response (or the standard 12% center dead zone) and peak-to-peak spread over the last half second. Leave an axis still to check for jitter. Movement of 3.5 percentage points selects an axis, so a resting throttle can stay at one end without repeatedly taking focus. Individual actions can apply different curves. The recent list keeps the last six input changes.

## Set up walking and camera controls

Select **Actor**. In **Normal** view, Up and Down walk, Left and Right turn or look sideways, and Home and End look vertically. Hold Shift to move faster. In **External** and **Follow**, the arrows orbit the subject. Search for **orbit** to change these independently. Locate shows the assignments across views, so the same arrow can appear twice.

For a joystick hat, search for **Normal POV** or **Orbit POV**. Pick any direction, select **Primary** or **Alternate**, choose the controller, then choose **All four directions** for that hat. This replaces the selected slot on all four rows in that view group. Choose an individual direction instead to customize just one row. Diagonals move both axes. To follow the first active primary hat on any controller, choose **Keyboard and mouse** and **All four directions - Any primary POV**. Actor 2 starts with only orbit POV enabled.

F1 through F4 select normal, follow, external and fixed views. Actor 1 also uses F5 to cycle the observed vehicle. Numpad plus and minus control zoom in normal and fixed views and distance in external and follow views. See [Actor overrides](../reference/ActorOverrides.md) for seat, recording and location shortcuts.

## Find an action or identify a button

The list groups actions by function. Choose a category such as **Weapons**, **Driving** or **Radar**, then narrow it to assigned or unassigned actions. Search matches words in any order in the action, category, resolved function and assigned control names. For example, try **trigger**, **collective** or **button 4**. Enter moves from search to the results.

**Locate** works in reverse. Open it, then move a joystick axis, press a button or key, move a hat, scroll or click inside the prompt. Esc cancels. Locate clears the filters so you can see every match in the edited scope and the selected vehicle, including modifier combinations and both directions of an axis. It never changes an assignment. Changing category, assignment filter, search, availability or scope exits Locate. **Clear filters** returns to the whole list. Turn **Available only** back on to hide unrelated controls.

- **Match** means the binding applies in both the edited scope and the selected vehicle.
- **Override** means a more specific scope supplies the assignment.
- **Overridden** means a more specific assignment or dedicated axis or switch takes priority.
- **Inactive** means the vehicle does not support this action.

Select a result and check **Effective assignment** for the winning scope and buttons, including unsaved changes. **Edit assignments for** still controls where edits are saved. For example, select Family to change a binding for this vehicle family while leaving the global assignment intact. **Detect input** changes the selected binding slot, so use **Locate** for inspection.

## Connect a device

1. Choose an action and a **Binding slot**. Primary and Alternate both activate button actions. Full axes on separate devices use the fallback order described above. Use Alternate to retain a keyboard binding when adding a joystick button.
2. Optionally choose Shift, Ctrl, Alt or a combination in **Hold modifier**. Use **Detect input** and press the button or key alone. You can also choose a device and control manually. For a modifier combination, hold the chosen modifiers during use. A matching combination takes precedence over the unmodified button.
3. Move the control and check the live reading. A green mark appears alongside visible actions whose input exceeds half travel in either direction. The preview shows the assignments being edited. Check the function and override messages to see which assignments the selected vehicle will use.
4. Choose **Save** to commit changes across all scopes. **Cancel** discards the changes made since opening the dialog.

For a centered axis, move the stick in the positive direction indicated by the prompt. For a pedal or lever, move toward maximum. Use **full** or **reverse** as appropriate. Verify the readings at both ends before driving or flying. Use **Refresh devices** if Windows has not reported a connection change. OpenXR inputs are available in VR.

## Share controls across vehicles

**Edit assignments for** determines which vehicles receive an edit. Start with Global, then add exceptions. The available scopes run from general to specific.

| Scope | Applies to |
|---|---|
| Global | All vehicles using this actor profile |
| Category | Vehicles of the selected type, such as rotorcraft |
| Family | The selected vehicle and its variants |
| Variant | Only the selected definition, when available |

The most specific assignment for each action wins. Editing either slot creates a local copy of that action's slots. **Clear slot** removes one assignment. **Inherit action** removes the whole local override and follows the parent again. **Reset this scope** resets all actions at that level. In Global it restores factory assignments. More specific overrides remain intact.

Operator actions express a shared intent. For example, **Primary X** can control the R44 lateral cyclic or Corvette steering, and **Power lever** can control collective or accelerator. A direct assignment to the corresponding axis takes priority. To use the shared axis, select the more specific scope, open the direct action and clear its slots. This leaves the global axis available in other vehicles.

Check the message below the binding controls when reusing a button. It lists other active actions assigned to the same input for this vehicle. Review direct controls as well as shared operator actions. Independent actions can run at the same time. Assignments that apply to unrelated vehicle types can share a button.

## One trigger across aircraft

An example for a joystick with a trigger and four other buttons follows.

| Button | Action |
|---|---|
| 1 | Operator / Primary trigger |
| 2 | Operator / Secondary trigger |
| 3 | Aircraft / Fire all guns |
| 4 | Aircraft / Cycle gun and missile sight |
| 8 | Aircraft / Toggle gun safety |

On the P-51D, the primary trigger operates all six machine guns. On the P-38 it operates the four machine guns, while the secondary trigger operates the cannon. **Fire all guns** combines them. On the F-14B, F-15D and F-16, the primary trigger follows the selected weapon. Release the trigger before switching modes. Hold for continuous gun fire or press once per missile. A missile requires a valid lock. Direct gun and missile actions remain independent overrides, so leave them off the shared trigger.

For a physical two-position switch use **Aircraft / Maintained master arm switch**. An assigned maintained switch takes priority over the safety toggle. Use a separate button for each independently reported stage of a two-stage trigger. Check whether holding the second stage keeps the first button pressed as well.

Legacy profiles with the same button on **Fire guns** and **Release selected missile** transfer that shared binding to **Primary trigger** on load. Separate assignments remain available. Check both slots before saving.
