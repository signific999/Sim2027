# Sim2027 Vehicle Editor

Run `Run-VehicleEditor.cmd`, drag a .veh onto the window, or pass a file path.

```bat
Run-VehicleEditor.cmd "vehicles\F14B\F14Bv6.veh"
```

The editor is a native Windows x64 C++ application. The Visual Studio projects VehicleEditor and Sim2027 link VehicleRendering.lib and share the DirectX 12 shaders, FBX preparation, material bindings, wheel transforms and vehicle shadow pass. The editor starts in the bind pose and can preview control animations without running the physics simulation or loading planetary data.

## Workspace

Use **File** to open a vehicle (Ctrl+O), save (Ctrl+S), save a copy (Ctrl+Shift+S), close the vehicle (Ctrl+W), or exit (Alt+F4). Close leaves the editor running. Exiting saves the window position, size and maximized state for the next session. If the monitor layout changes, the editor fits the window to an available display. The toolbar keeps common commands visible. In compact windows, use **File > Save As**.

The left panel contains layer switches and eight workspace tabs. Select a part, node, control, command or vehicle tree item there and edit its fields in **Properties** on the right. The center viewport resizes with the window. **View** contains framing and lighting controls, and **Tools** opens FlightLab.

## Working in the viewport

| Input | Action |
| --- | --- |
| Middle drag | Orbit around the current focus |
| Shift + middle drag | Pan across the view |
| Ctrl + middle drag | Raise or lower the view along body Z |
| Wheel | Zoom |
| W / S, A / D, Q / E | Fly forward / back, left / right, down / up. Hold Shift for faster movement |
| Click | Select the nearest marker on screen. Click repeatedly to cycle overlapping markers |
| F / Shift + F / Home | Frame selection / fit whole vehicle / reset view |
| G / R | Toggle Move handles / start a component rotation |
| X, Y, Z during a transform | Constrain to the corresponding body axis |
| Shift + X, Y, Z | Constrain movement to the plane perpendicular to that axis |
| Enter or left click | Accept the preview |
| Esc or right click | Cancel a preview |
| Shift + left click | Immediately place the selected item on the nearest opaque surface at the pointer |
| Ctrl + D / Delete | Duplicate / delete the selected component |
| Ctrl + Z / Ctrl + Y | Undo / redo up to 32 document changes |
| Ctrl + O / Ctrl + S / Ctrl + Shift + S | Open / save / save as |

Click the viewport for keyboard control. Use **Shadows** to toggle cast shadows. Sunlight stays on. **Rotate sun** adjusts azimuth horizontally and elevation vertically. Click to accept. View and lighting settings are temporary.

## Moving a point in the vehicle tree

On the F-15D, expand **Weapons → MountPoints** and select **PortInner**, its **Location**, or an X, Y or Z coordinate. The marker shows the same point for all three selections. Press **F** to center the point and orbit around it while keeping your current viewing angle and zoom. **Shift + F** fits the vehicle at the current angle.

Choose **Move** or press **G**. Drag a red X (forward), green Y (left) or blue Z (up) arrow to move along that vehicle axis. Drag the center to move in the screen plane. The vehicle coordinates update in the selected display units. The mounted missile follows the point while the rail stays fixed. Release to accept one undoable change or press **Esc** during the drag to cancel. Press **G** again to hide the arrows. Save to persist changes.

For a loaded missile, select its mount or Location and press **R** or click **Rotate**. Press **X** for roll, **Y** for pitch or **Z** for yaw. Move the mouse to adjust the angle (40 pixels per degree). Left click or Enter accepts, Esc cancels. The pivot is the mount location. The readout shows degrees, with positive pitch up and positive yaw right. For exact values, edit the angle rows on the selected mount. The file stores pitch, yaw and roll in X, Y and Z respectively.

Double-click a property value or select it and press **F2**. Press **Enter** to apply or **Esc** to cancel the inline edit. You can also use the value box and **Apply**. Vehicle X, Y and Z use the displayed units. Loaded missile mounts also expose pitch, yaw and roll in degrees, including when Orientation is absent.

The position fields follow the gizmo throughout the Vehicle tree. **X** points forward, **Y** left and **Z** up. To center an F-14B mount laterally, set **Vehicle Y left** to 0. Adjust **Vehicle X forward** to space the mounts along the fuselage.

For advanced editing, turn on **View → Show XML coordinates in vehicle tree**. The extra rows show the original file values. Legacy Location coordinates use feet with X right, Y up and Z forward. Editing either set updates the same point. Toggling the display leaves the file unchanged.

Editing a mount's **@Name** updates its MountName references in the same undo step. If a file already has a broken reference, select the affected missile under Weapons → Missiles and set **@MountName** to the exact mount name.

The vehicle tree recognizes known position fields, including wheels and operator locations. Moving a seat also shifts its configured VR eye point. Moving a light array shifts its vertices together. The separate **Nodes** tree is for inspecting mesh geometry.

## Input actions

Open a vehicle and choose **Tools → Input actions**. Pick a named input, then the vehicle function you want it to operate. For example, **PrimaryTrigger → FireSelectedWeapon** follows the selected sight on a jet. The vehicle tree selects the new or updated entry in **Input actions**. Auxiliary actions can also target a named actuator or accessory when the vehicle defines one.

Choose **None** to disable a named action for this vehicle. To restore the simulator default, select the override in the tree and click **Delete**. Undo and redo work for these edits. Save and reload the vehicle in the simulator to use the changes. For variants that inherit from a carrier base, edit the base definition.

The menu lists functions by input type. Each vehicle responds only to functions its systems support. Assign the actual joystick button, key or axis in the simulator's control settings. The vehicle file stores only function names and any selected targets.

## Commands and vehicle tree

Select **Commands** in the left panel to browse the vehicle's command bindings. Expand a binding to see its second keys. Select the Commands root for table settings such as MasterModifiers. Search by key, function, name or argument. **Next** or Enter cycles through matches.

- **New** creates a top-level binding. **Second key** adds a child to the selected command. **Copy** duplicates the selected branch alongside the original. New and copied bindings start with the ID `Unknown`. Assign a valid ID in the grid.
- Edit Id, Name, Option, Data, Modifiers, OperatorPos and the press, held and release handlers in the property grid. Use space-separated modifiers such as `Control Shift`. Editing a handler in the grid updates both the legacy event attribute and its nested Function attribute.
- To add a parameter, type its value, choose **Shared**, **Press**, **Held** or **Release**, then select **+ Argument**. Select an argument row and click **Remove** to delete just that argument. **Delete** removes the selected command and its second keys.
- **Vehicle tree** shows objects with attributes or child elements and individual list entries. Select an object to edit its scalar fields and attributes in the grid. Search locates the owning object and highlights the first matching property. Expand it to reach nested objects. **Edit XML** edits that subtree. Raw XML edits use the exact values you supply, so keep both handler representations consistent.
- Select a list and click **Add** to copy its last entry. Select a particular entry to insert a copy after it. Use **Move up**, **Down**, or **Delete** on an entry. Check copied names and index references before saving. For an unfamiliar empty collection, use **Edit XML** to supply the first item.
- Under **Transmission ? GearRatios**, each forward gear has its own **Gear** and **Ratio** attributes. Changing Gear moves the ratio to that position. Adding, moving and deleting maintain consecutive numbering. Reverse is a separate transmission property.
- **Show in vehicle tree** and **Show in commands** jump between the two views at the same command. Applied edits support undo, redo and save. The editor stores the command definition. The simulator only executes handlers, key combinations and arguments it currently implements.

## Inspector and control testing

The right-hand property grid follows the current selection. Double-click a property or press F2 and enter a value. Enter commits the edit and Esc cancels it. Alternatively, select a row and edit the field below the grid with **Apply**. Use the native XML units and enum spellings. Node statistics are read-only. Control edits support undo and redo. Only applied edits are saved.

1. In **Nodes**, expand an FBX or type part of a node name. Click the geometry to select its node. Click repeatedly to cycle through overlapping surfaces. The selected part and its children are highlighted in blue. Use **Frame node** for a closer view. Face and vertex counts refer to the source mesh. Dimensions are body-aligned bounds including descendants. A shared wheel asset has normalized dimensions.
2. Select a uniquely named node in a body FBX and click **Create section**. The editor binds the mesh index and node name automatically. The new section starts with a 30 degree rotation about the local X axis per unit of input and no physics side effect. Edit Name, Gain, RotationType, Behavior, limits and other fields in the grid. Shared wheel instances cannot be bound individually this way.
3. In **Sections**, drag the slider to test a single section. Use the Min, Input and Max fields and **Test** to specify a range and exact value. A section with no bound nodes can affect simulation state without moving any geometry.
4. In **Groups**, select or create a group. Choose a section and press **Link**. Repeat to build a set. Edit each member's Scaler and Relative properties in the grid. Scrub the group to see its combined effect. **Unlink** removes the chosen membership. A group needs a name before an actuator can reference it.
5. In **Actuators**, link named groups the same way. **Open** and **Close** run the motions using the authored rates. The arrow buttons move between steps. **Pause** freezes playback. The slider sets a preview position. **Reset** restores the authored starting states. To see a linked sequence, open Gear Doors Main on the F-15D. Watch the struts move and the doors close again.

The tester shares section and group transforms and actuator timing with the simulator. Playback runs only the visual rig and steering. There is no live joystick input, flight dynamics or avionics execution. The inspector's Value field is the saved actuator start value. The test input and animation progress are temporary. Selecting another control resets the preview. Use **XML** for nested lists such as event arguments or new step entries. Review custom script references after renaming or deleting controls.

## Editing

Use a layer checkbox to set visibility. The component dropdown selects a list and reveals its layer. Select a row or marker to show the local axes. Red is X forward, green is Y left and blue is Z up. The six transform fields are in metres and degrees in this body frame. Apply with Enter or **Apply**. Unconstrained rotation adjusts yaw and pitch. R then X adjusts roll.

Use **Properties** or double-click a row for its original attributes and leaf values. These use the units in the .veh file, including feet for ordinary positions and inches for wheel dimensions. The editor converts legacy (right, up, forward) positions to the simulator's body coordinates for the viewport. Use **XML** for the entire selected element and **Vehicle XML** for the full document. Apply each dialog before saving.

| Layer | What the widget shows |
| --- | --- |
| Wheels | Rendered tires and selectable hubs. The selected wheel shows its radius and axle. Choose a local wheel FBX on Add |
| Operators | Eye station, seated figure and viewing direction. Moving a seat also translates a nonzero VR eye by the same distance |
| Airfoils | Rectangular reference surfaces based on Width, Chord, Sweep, Dihedral and AOI. These are aerodynamic stations, not mesh outlines |
| Nozzles | Outlet ring, exhaust outline and forward thrust arrow. Select the motor before adding or duplicating a nozzle. Review Percent on that motor |
| Lights | Body-space light vertices and a direction cone. Moving the first vertex translates the array |
| Cameras | Frustum using orientation, zoom and aspect. Configure materials and activation separately |
| Contacts | Markers and normals. Move a vertex contact to convert it to an explicit body point with Index -1 |

Wheel and contact rotations use an optional Alignment element with X, Y and Z attributes in body degrees. Wheel alignment is visual in both applications. Contact orientation is editor metadata. Physics still uses the terrain normal. Changing a station does not deform the airframe FBX. The simulator only consumes the fields it implements.

## Saving and limits

Save writes a temporary file, parses it, then replaces the destination. Save As writes XML only. Keep definitions beside their FBX files and textures. Editing preserves unknown XML elements and comments but can normalize whitespace, quoting and encoding declarations. The editor checks common indexed wheel and airfoil links during deletion. Review named references, group actions, startup profiles and motor shares after structural edits. XML validity alone does not guarantee a runnable vehicle. Verify with `build\Release\Sim2027.exe --inspect-vehicle path\to\vehicle.veh`.

An unresolved FBX vertex is flagged in the component list and is not drawn at a guessed position. The original F-15D has two such contacts. Select a row and Shift-click an opaque surface to replace its binding. Legacy lights defined solely by mesh nodes or index lists require XML editing. The light widgets do not simulate emitted lighting. The preview requires the local FBXs referenced by the vehicle and follows the simulator's asset rules.

## Development checks

Build with `cmake --build build --config Release`. Run `ctest --test-dir build -C Release --output-on-failure` for the simulator and XML round-trip tests. The optional Windows desktop check `python tools/diagnostics/editor_ui_test.py` checks the File menu, visible control bounds at three window sizes and editing on temporary F-14 and Bavaria copies. Both editor tests require the local F-14 assets.

## Placement

Open Truman and choose **Placement**. Select a level to isolate its surface. Press F to frame it. Select a station to inspect its properties or preview another vehicle at that location. The preview uses the model geometry and nominal wheel clearance. Test actual startup profiles in WorldEditor.

- Choose an unassigned platform support mesh and **New level**, or **Add to level** to extend an existing level. The bottom list links a moving level to a platform actuator. Upper uses its closed stop and lower uses its open stop.
- Choose **+ Place** and click the surface. Set the station name and heading in Properties. **Move** waits for a new point. Esc cancels. **+ Catapult** links a station to an existing rail.
- Use stable IDs. Changing an ID or removing a station can invalidate scenarios that reference it. Save the vehicle, then reopen the scenario to reload the definition.

The optional XMLObject child `Placement` has Version 1 and Units Meters. Each Level has Id, Name, optional Actuator, one or more SurfaceRef children naming platform nodes, and optional Station children. A parking station uses Forward and Port in metres and Heading in clockwise degrees from the bow. A catapult station references the rail through Catapult. Scenario vehicles reference IDs through host, level and station. Free placement omits station and stores forward, port and heading instead. The loader derives height from the support triangles.
