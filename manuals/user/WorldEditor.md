# Sim2027 World Editor

Run `Run-WorldEditor.cmd`. Choose a destination from **Explorer > Worlds** under its planet or moon, then click **New scenario** (Ctrl+N). Select a vehicle in the Library and click the ground, water or a carrier deck. Set its starting conditions and click **Add vehicle**. Press Tab for an overhead view.

Click **Units** on the bottom status bar or use **View > Units** to switch between Metric (m, km, m/s) and Imperial (ft, mi, mph). The editor remembers your choice and shares it with Sim2027. Weather controls use the same units, including manual wind speed. Changing the display leaves stored measurements unchanged. The **Scenario** page edits raw XML attributes in their file units.

Shared is the default Earth renderer. The window title shows the active
renderer. For one Classic comparison session run
`.\Run-WorldEditor.cmd --earth-renderer classic`. Launch normally to return
to Shared. The simulator has its own **Earth renderer** selector in
**Graphics & Scenery**.

## Toolbar and shortcuts

**Atmosphere** toggles fog and haze. **Clouds** toggles the cloud preview. Switch to perspective with Tab to see both. Drag a slider for a quick adjustment or click its value to type a precise number. The entry, vehicle and scenery dialogs also pair sliders with numeric fields for coordinates and angles. Floating vehicles have a throttle slider. Boxes have separate red, green and blue sliders.

Use **File** for scenarios. Ctrl+O reveals installed scenarios in Explorer. Open one as a copy, then use Ctrl+Shift+S to save under a new name. Ctrl+W closes the draft. **Edit** contains scenario commands and history. Select an unlocked object to see its tools. **Move** limits dragging to position, **Rotate** uses the heading ring on vehicles and boxes, and **Scale** resizes boxes. **Select** restores the usual handles. F1 opens the controls reference.

## Launch Sim2027 from the editor

F5 opens the entry chooser when no scenario is open. With a scenario open, F5 runs it immediately if unchanged. To start elsewhere without launching the draft, use **Simulation > Launch from entry...** or **Set start** (Ctrl+F5). While picking, Enter or F5 opens the simulator at the selected start.

1. Set the date, time, clouds, visibility, wind, sea state and [ground conditions](Weather.md#ground-seasons-and-local-snow) in the editor. For a sharper snowline, reduce **Snow width**. The default is 60 m (about 197 ft) across the entire transition.
2. Choose **Set start** on the toolbar. In perspective or map view, click an entry marker or its label to use a named start. To create a temporary point, press on the terrain and drag toward a landmark, along a road or down a runway. A single click uses the current view heading.
3. The teal pin marks the start. The gold arrow shows the direction of travel. Drag its tip to adjust heading without moving the pin. Click elsewhere to reposition. Select **Open simulator** or press **Enter** when ready. Press **Esc** to cancel.
4. In the normal simulator launcher, leave **Free camera** selected or pick a vehicle and startup profile. Choose desktop or VR as usual. Picking a vehicle keeps the chosen entry. Run remembers the category, vehicle, startup profile and livery for future WorldEditor launches. Browsing another category leaves Free camera active if the selected vehicle is outside the filter. Select a tile to load its preview. Orbital entries use Free camera and preserve the last surface selection.

A temporary start defaults to 2 m (6.56 ft) above the surface and level pitch. Use the toolbar **–** and **+** controls for height. Hold Shift for 100-unit steps. **Details** lets you enter exact coordinates, clearance, heading, pitch and time zone. Hold **Ctrl+Shift** and right-click the terrain to preview a start. Plain right-drag looks around, even during placement.

A **Picked point** belongs to the running simulator session and its resume checkpoint. It creates no entry or scenario file. When you pick a mapped road bridge from above, the pin reads **Bridge deck** and the simulator measures the start from the deck. Picking beneath the span leaves the surface below available. The point follows the underlying surface, so check for obstructions and choose suitable terrain for the vehicle. Orbital-only worlds support named orbital entries. **Simulation > Launch from entry...** still opens the full list directly.

The editor stays open. The simulator uses the same instant, displayed in the destination's time zone. The handoff includes unsaved weather edits, visibility and cloud switches, ground melt progress, water settings, building preview and Earth atmosphere and exposure settings. The selected entry supplies position, heading, pitch and clearance. Starting a new simulation resets animated effects. Map mode, survey overlays, scenario vehicles and the editor camera's flight path stay in the editor.

The handoff requires a matching Sim2027.exe beside WorldEditor.exe. It starts a fresh session without changing the normal launcher's remembered entry or vehicle. Choosing a scenario in the launcher instead gives that scenario control of the start and vehicles.

## Recorded sessions

Choose **Live > Open recording** to review a saved flight without running the simulator. See [Recording and playback](Recording-and-Playback.md) for the transport, overlays and analysis controls.

## Venus

Choose **Explorer → Worlds → Venus → Venus - Orbital view** and use the mouse wheel to descend. **View → Venus terrain layer** cycles through survey, stereo, coverage and material diagnostics. In Natural view, use **View → Atmosphere** to toggle clouds and haze independently. See [Planetary surfaces](PlanetarySurfaces.md) for the colors and height references.

## Weather and ocean preview

Open **View > Atmosphere > Weather inspector** or choose **Weather** in the Inspector. Use perspective on Earth for the full preview. Click a choice to cycle through it, or type a number and press Enter. Scroll within the panel for additional controls.

- **Sky** sets the pattern, cloud quality, layer heights above sea level in metres or feet, cover from 0 to 1, density and drift. Scroll down for the ten combined sky and visibility presets.
- **Air** controls clarity, fog, haze and inversion depth. A ceiling of zero follows terrain.
- **Wind** sets ocean roughness from Calm to Storm, whitecaps and the wind profile. The editor holds the waves at a fixed instant while you navigate. Changes to roughness still appear immediately. Manual wind drives cloud drift and can override wave height. Scenario water rules can also override the sea state.
- **Area** sets local radius and transition, seed, evolution, seasonal variation, motion and layers.
- **Ground** previews [snow, wetness, plowing and seasonal vegetation](Weather.md#ground-seasons-and-local-snow). Ground edits automatically update the open scenario. Increasing wetness with Ground off enables calendar mode with zero snow. Use Ctrl+S to save, or Ctrl+Z to undo.
- **Zones** edits four atmospheric regions. Cycle the region number and choose departure, fixed coordinates or connected basin. The maximum basin radius is 90 km (about 56 mi).

The editor restores the last weather preview when you reopen it, including visibility switches, wind, regional weather, snow, ocean settings, orbital atmosphere and exposure. **Reload startup settings** reads the simulator preferences. **Restore scenario weather** reads the active draft. **Write cloud layer to scenario** copies the Sky layer and Area values into the draft for undo and save.

Use **Capture time and weather** on the Scenario or Weather page to copy the current date and time, cloud layer, weather area, air and visibility, active atmospheric regions, wind, ocean state, whitecaps and ground conditions into the draft together. Press Ctrl+S to save. Capture again after adjusting the preview clock or sky. This replaces the scenario's atmospheric regions. Renderer quality, exposure and preview switches stay local. Existing Water elements remain in place. The simulator's option to ignore scenario weather still takes precedence.

### Comparing Earth's atmosphere

Choose an Earth perspective view and pause the timeline near sunrise or sunset. In **View > Atmosphere**, turn off **Clouds** and **Atmosphere (fog and haze)** to see the clear sky. Face the Sun, then turn 90° and 180° at the same altitude. The amber band should fade toward Earth's shadow. A faint pink arch can appear above the shadow.

**Earth scattering** works from sea level to orbit. Clear air still scatters light over land, water and clouds. Enabling haze restores the aerosol contribution at the selected clarity. Between 48 and 65 km (about 157,500 to 213,300 feet), the renderer blends from a lookup table to direct integration along each sightline.

Use **Orbital atmosphere** to switch between **Previous Sim2027**, **Earth scattering** and **GlobeDemo**. The last option uses the legacy optical parameters with the current renderer. Choose the display curve independently under **Earth exposure**. Both controls are also in **Weather > Air**.

**Ozone absorption** is on by default in **Earth scattering**. To compare it, choose **Simulator auto**, wait for the exposure to settle, then choose **Lock meter** and toggle **Ozone absorption**. Look along the horizon, where light passes through a long section of the ozone layer. The two legacy modes keep their original settings.

| Exposure mode | Use |
|---|---|
| Simulator auto | The default. Adapts to scene brightness and compresses highlights as in flight. |
| Lock meter | Holds the current automatic reading while you switch atmospheric models. If no reading exists, it meters the first frame. |
| Manual EV | Uses a fixed exposure with the simulator highlight curve. Set 0 EV for a repeatable starting point. |
| GlobeDemo HDR | Applies the legacy exponential curve with an exposure factor of 2 at 0 EV. |
| Original clamp | Reproduces the original editor display, clipping values above white. |

Use **Darker** and **Brighter** for half-stop changes or enter a value from −8 to +8 in **Weather > Air**. Each additional stop doubles the light before the display curve. **Reset to 0 EV** clears the adjustment. The editor restores these preview settings next session. They do not change the saved scenario or the simulator settings.

## Editing entries

Clear the object selection and open **Inspect**. Use **Save view as entry** to make a copy, or click terrain and choose **New entry at selected point** for a start two metres above ground. For a custom entry, **Edit entry** opens its saved values. **Update from view** fills in the camera location, ground clearance, heading and pitch while retaining the entry ID, name and time zone. Review the values before saving. Press R to return to the saved location. Close a draft that uses the entry before changing it.

## Previewing city buildings

**View > Buildings > Density** defaults to **Match simulator**. This reads the launcherâ€™s saved building density on startup. Select it again to reread changes while the editor is open. Choose Off, Light, Standard or Dense to override the preview. Trees and ground clutter keep their existing Light settings.

**View > Buildings > Architectural detail** controls nearby 3D roofs, balconies and rooftop equipment. Automatic follows the simulatorâ€™s density rule and draws them at Standard and Dense. Basic keeps textured walls and flat roofs. Full enables available close-up details even at Light density. Off hides the generated buildings in every detail mode. These choices persist in the editor session without affecting the launcher.

Building either public CMake target, `Sim2027` or `WorldEditor`, updates both executables. Close both applications before rebuilding to avoid locking the files.

## Exploring interiors and returning to a world

Press G in the viewport to fly through walls and terrain. Right-drag to look, W/S to follow the sight line, A/D to strafe, Q to descend and E to rise. Hold Z for precision (0.2 m/s) or Shift for speed (15 m/s). The wheel steps 25 cm at a time. G exits fly mode and restores the scenario A shortcut. R returns to the entry.

Use the Worlds group in Explorer to resume each planet's last camera and date. A named entry jumps directly to that destination. Closing the editor stores the views, active planet, clock display, entry overlay and window placement in build/world-editor-session.txt.

Enable **Layers > Entry locations + headings** for pink entry markers with heading, height above ground and pitch. Search Explorer by region, entry name or ID.

## Workspace

- Use Explorer to search and navigate. Click a group to expand it or a location to visit it. Search also covers scenario files, draft objects, active vehicles and airport IDs. Scenario files open as copies.
- **+ Add** opens the Library. Pick a model to start placing it. The crosshair shows placement is active. Click in the viewport, or use **Use selected point** for an existing ground selection. Press Escape to cancel placement. The first preview of a model can take a moment to load.
- The Inspector displays the camera or selected scenario object. Click a dark value field and press Enter to commit, or Escape to cancel. Use **All properties** for the full dialog. Use **Clear selection** for the camera controls.
- Choose **Select** for combined handles, **Move** for the centre handle or **Rotate** for the ring. **Scale** works on boxes. Drag the centre right or up to enlarge, left or down to shrink. The base stays in place. Hold Shift for increments of ten percent of the starting size.
- In Layers, hide or lock draft vehicles, boxes and lights. Locked objects remain visible but cannot be picked. Visibility is local to the editor and does not remove content from saved scenarios. Toggle draft labels and live markers separately.
- Use each tab strip's arrow to dock the current tab on the opposite side. The minus button collapses the stack. Drag the inside border to resize. **View** reopens panels and resets the layout. F11 toggles the unobstructed viewport.
- On Earth, click UTC next to the date to switch to local time. The closest entry within 150 km supplies its Windows zone, shown in the status bar. This approximation can cross zone boundaries. Solar means local mean solar time from longitude. The ruler follows the selected clock, including the local date. Type a date and time as YYYY-MM-DD HH:MM, or scrub the 24-hour ruler. Play starts at 60x. The speed button cycles through 600x, 3600x, 1x and 60x. Day controls and Now change the date. The timeline previews illumination and sky only. Simulator UTC follows the live session without changing it.
- The status bar shows the surface coordinates and elevation under your cursor, or the camera location when no surface is hit. Scale is approximate in perspective.

## Vehicle starts

Use **Edit vehicle** or Enter for all starting conditions. The profile list comes from the vehicle definition. Automatic uses the simulator’s ground or flight default. Change the assignment with **Pilot starts here**. Clearing it starts the pilot on foot. These are scenario choices. Vehicle definitions stay in VehicleEditor.

| State | Position and motion |
| --- | --- |
| Parked | Place on terrain or a mapped road bridge and turn the heading ring. The suspension settles on the selected surface. |
| Airborne | Set altitude above sea level or edit AGL in the Inspector. Drag the double arrow beside the ring to change height. Hold Shift for 10 m or 10 ft increments, depending on the selected units. Leave speed blank for automatic speed. Climb, pitch and bank set the starting flight path and attitude. |
| Spaceborne | Set altitude, speed, climb, pitch and bank. |
| Floating | Choose a buoyant vessel, click water, then set heading, speed and throttle. |
| Deck | Place the host ship first, then select a vehicle and click the deck. Free starts use forward and port offsets with heading relative to the ship. A named station sets position and heading. Choose **Release station to move freely** to keep the current pose and enable the handles. |

For a parked vehicle over a mapped bridge, **Inspector > Inspect > Bridge deck** switches between the deck and the surface beneath it. Use this to correct older scenarios, then save. Picking from above selects the deck automatically. A move or duplicate uses the new position. Keep floating starts on water and use the separate Deck state for ships.

Scenario XML stores the choice on the vehicle as `roadDeck="1"` for a parked bridge start. Omitted or `0` preserves ground or water placement. The editor preview and simulator resolve the deck from the local road mesh when loading the scenario. An explicit bridge start requires a mapped deck at that position.

Click a marker or label to inspect a vehicle. **Duplicate** (Ctrl+D) copies the selected vehicle’s start settings. Click the new location. Deck copies open the station picker. Copies receive unique IDs and leave the pilot in the original vehicle. Moving the host ship also moves its deck vehicles.

## Place and edit

1. Click the surface to choose a location. Press A for a vehicle, B for a box or L for a point light. The first vehicle is assigned to the pilot by default.
2. Select a draft marker or select an object in **Explorer > Scene**. Press F to centre it overhead. The selected object has a white label and a turquoise handle.
3. Drag the centre to move. Drag the ring to turn a vehicle or box. Shift snaps the heading to multiples of 15 degrees. Point lights shine in every direction and have no rotation ring.
4. Release to commit one change. Escape cancels during the drag. Ctrl+Z and Ctrl+Y undo and redo. Click a surface and press M to move the current selection to that point.
5. Press Enter to edit properties or Delete to remove the selection. Box dimensions are width, depth and height in metres. Enter three values separated by spaces. Box height above terrain refers to the base. Light height refers to the source.
6. Ctrl+S saves XML in `scenarios`. F5 uses the captured date and time, stored in UTC to the minute. Scenarios without a captured time use the current editor clock.

### Staging aircraft

Open **FlightHold.xml** for a paused example with three aircraft. The lead is your startup aircraft. The left aircraft uses a startup profile and the right aircraft uses scenario overrides. To change seats at launch, use **Pilot starts here**. Any of the three can have its own drone autopilot.

1. Add an airborne aircraft. Set its initial heading, altitude and speed, or leave speed blank for the normal flight default.
2. In **Flight control**, switch on **Drone autopilot**. Heading and altitude hold can capture the starting values or use selected targets. **Current** follows your placement until launch. A selected altitude is above mean sea level.
3. Choose automatic or fixed startup throttle. Fixed-wing altitude hold adjusts pitch. It does not regulate speed. An aircraft with too little power can still stall. Rotorcraft use collective for altitude and cyclic and pedals for stabilization. Use a hover or low-speed start for helicopters.
4. For fixed-wing aircraft, **Auto-trim** uses the available vehicle trim model at the starting speed. Use **Reset flight overrides** to return to the startup profile.
5. On the Scenario page select **Start paused** if you want to inspect the scene or switch to VR before releasing it. Save and run with F5.

Press **Enter** to release the pause. During flight **Ctrl+Shift+F4** switches drone hold on or off for the occupied aircraft. Re-engaging captures the current heading and altitude. **Backspace** (Reset) restarts the scenario, including its pause preference. Restarting while paused keeps the new scene paused.

Damage is automatic for vehicles with supported exterior geometry, including unoccupied and parked vehicles. A vehicle without detailed damage bindings can register body hits. No target designation is needed. Drone hold does not steer around terrain or traffic, coordinate formation spacing or replace lost control authority.

Dragging vehicles in flight preserves their altitude. Ground starts are settled by the simulator, so the final model can shift slightly on slopes. Direct movement changes the edited object's location to absolute latitude and longitude. Other entry-relative objects keep their offsets.

## Expert pilots

Open **PilotPatrol.xml** to inspect a pair of Mustangs. One flies a repeating circuit. The other follows it and can briefly remember its position when contact is lost.

1. Select an airborne fixed-wing aircraft. Under **Flight control**, choose **Add expert pilot**. Start with a vehicle without drone overrides, a startup hold or a recovery assignment.
2. Set **TAS** to a reachable true airspeed. Choose **Follow route** for one pass through the points, or **Escort** and the aircraft to follow. With an empty route, **Create circular patrol** adds 16 points. **Repeat patrol** is available on routes with at least two points.
3. Adjust **Caution** for more spacing and earlier power conservation. Increase **Commitment** to keep pursuing the assignment as conditions change. Neither slider adds control authority.
4. Check the whole route for terrain clearance. Save and restart the scenario. **Enter** releases the pause and **F5** cycles follow views. The status line shows the active skill. **Remove expert pilot** also removes its route. Use Undo to restore both.

Open **PilotChallenge.xml** for a spectator exercise. Two AI pilots fly parallel three-gate courses. Gate count comes first, then points for altitude and speed accuracy. The exercise ends when both finish or after two simulated minutes. Keep the lanes comparable when editing the scenario. See [Expert pilot qualification](../developer/ExpertPilot.md) for scoring and XML fields.

## Navigation and monitoring

Left-drag away from handles to pan. With a vehicle selected, middle-drag orbits the vehicle and the wheel zooms toward or away from it, wherever the pointer is in the viewport. In satellite view, middle-drag rotates the map around the vehicle. Single-click empty space in the viewport to deselect the vehicle and resume orbiting and zooming around the terrain under the cursor. Left-dragging to pan keeps the vehicle selected. Right-drag to look around. R returns to the current entry. Home frames the planet. Use the Live menu to follow a running vehicle or synchronize UTC. Draft edits do not change running vehicles.

## Files and limits

**Inspector > Scenario** lists the installed XML files and opens the selected file in the active viewport. Select a vehicle ID for its Inspector or **Attributes** for its XML fields. Select a child row to inspect its attributes, then use **Parent** to go back. Enter commits a field using the simulator loader. Ctrl+Z undoes it. This includes nested elements such as deck starts, grouped scenery, vehicle damage and water rules. Fields on this page use the XML units. Keep IDs and references consistent. Use Inspect for the normal vehicle, box and light handles. Grouped scenery uses the Scenario page. Free deck starts have handles. A named station has a fixed marker.

Ctrl+S saves changes to the open file. Use **Save As** to keep the original. Saving rewrites XML formatting and removes comments.

**Run Scenario** (F5) skips saving when the file is unchanged. For a new scenario, choose a filename once. For an edited file, **Save and run** updates the named file, **Run saved version** launches the last saved version and keeps your edits open, and **Cancel** returns to editing. Entries are stored separately in `WorldEntries.txt`.

## Finding planetary destinations

In **Explorer → Worlds**, click a world name to resume its view. Use the plus or minus beside it to browse without moving the camera. Expand regions to find their destinations. Search by world, entry name or ID across worlds. Saved views appear with **My /** alongside built-in locations. Use the **Entry** menu to create or manage saved views.

The deferred performance work is in [manuals/developer/WorldEditor-Performance-Plan.md](../developer/WorldEditor-Performance-Plan.md).

## Two Tomcats off Maui

Open **MauiAirWing** in **Inspector > Scenario** to try the finished example. **MauiCarrier** is a separate scenario.

1. Start a new scenario at Maui. Place Truman on water at latitude 20.98, longitude -156.43. Choose **floating**, heading 90 degrees and zero speed.
2. Select Truman and open **Deck layouts > Flight deck**. Choose **Add vehicle here**, select F14B and choose **Catapult 2**. Set **Ready for Takeoff** and assign the pilot.
3. Choose **Select Truman**, then **Hangar deck > Add vehicle here**. Choose F14B, **Hangar parking 1** and **Cold and Dark**. Leave the pilot on the first Tomcat.
4. Press Esc to see the full ship, then save. Each aircraft keeps its assigned position relative to the ship.

To arrange vehicles by hand, choose **Free on deck**. Drag the centre to move, drag the ring to turn, or hold Shift when releasing a move within three metres of a station to snap. The layout shows station occupancy. Wheel warnings check the selected support surface. Spacing warnings use vehicle body radii and can miss protrusions such as wings. Check the model visually.

Elevators have their own layouts. Choose **Start upper** or **Start lower** on the ship, then place a vehicle on that elevator. The initial position is saved with the scenario. The simulator controls subsequent motion.
