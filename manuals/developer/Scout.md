# Scout expedition

Use the Release build and run scripts from the same checkout. All launchers accept extra simulator arguments, including `--vr`.

```bat
scripts\launch\Run-Scout-Earth.cmd
scripts\launch\Run-Scout-Titan.cmd --vr
```

The launchers select `scenarios/ScoutEarth.xml` and `scenarios/ScoutTitan.xml`. Use Earth to check mechanical clearances and Titan to try the expedition instruments. Scout has an open driving position intended for a suited pilot.

## Exchange cargo pods

Run `scripts\launch\Run-Cargo-Exchange.cmd` for the runway exercise. The ship starts with standard freight aboard and a loaded Scout pod 45 m ahead. The other two launchers start with the Scout pod already aboard.

1. Open **CARGO** with Ctrl+Shift+9. Land level on dry ground with the gear down and thrust off. If carrying Scout, secure the rover first.
2. Press **RELEASE POD** and then **CONFIRM** within five seconds. Four supports extend. Wait for **POD RELEASED** before lifting vertically. Leave clearance above the parked module before translating.
3. Press **TARGET SCOUT POD** at the bottom of the page to change the selected pod. The title identifies the active target. The numbers show the target's distance, the ship's height above the mating position, the motion required along each ship axis and the turn needed to match headings.
4. Fly to the selected pod. Hover level with gear down, speed below 1 m/s, 4–24 m above the mating position, within 12 m horizontally and 25° of the parked heading. Keep the overhead approach clear. The guidance does not plan around buildings.
5. Press **RECONNECT**, then **CONFIRM**. The ship aligns above the pod and descends automatically. Wait for **POD CONNECTED**. The Scout is now available through the normal deployment controls.
6. To get the freight back, land away from the freight, secure the Scout pod, release it, then choose **TARGET FREIGHT POD** and repeat the approach.

Exchange is a surface operation. A detached pod stays on site during local flight in this scene. Do not rely on save/reload or a scenario restart to preserve an exchange. The configuration supports one parked alternate in addition to the mounted load. The operator must keep the approach and departure path clear.

## Deploy and drive

1. Park on level terrain. Leave at least 15 m clear to port for steering and recovery. Clear both sides of the lift and keep people out of the ramp path.
2. Select **CARGO** on either bridge display or press Ctrl+Shift+9 on the focused panel. Aim with the controller and squeeze the trigger. On desktop, look at a button and click or press Enter.
3. Select **DEPLOY**. Allow about 11 seconds on level ground. Follow doors, lift, ramp and lock progress. Wait until the deck is down and the ramp is out.
4. Select **ROLL OUT**. The unoccupied rover travels toward port to an offset of 8 m. Watch the overhead diagram and speed. Use **STOP** to interrupt motion and **RESUME** once the path is clear.
5. Approach the stationary rover and use the configured **Enter or exit** action to board. Drive with the normal car controls. On Titan, Ctrl+M toggles the survey map, Ctrl+J changes zoom, Ctrl+B marks a waypoint, Ctrl+N cycles targets and Ctrl+I cycles mast views. Stop before using Ctrl+K to change drive mode.

Press **STOP** a second time once the remote drive has stopped to cancel it and enable boarding. The carrier accounts for the 2,200 kg rover when clamped. The charging connector is visual only.

## Recover from outside

1. Return to the **port side**, on the left when looking toward the ship's nose. Leave the lift down. Aim for a stop 8 to 12 m from the bay centre. Both nose-first and tail-first approaches work.
2. Point along the ramp and stop. Automatic recovery can start within 15 m of the bay centre, up to 2 m off the centreline and 25 degrees off the ramp direction. Inside 7 m the rover must also fit between the guides. If **PULL CLEAR OF RAMP** appears, move back outside the 7 m zone and try again.
3. When the display says **READY - TAB TO EXIT**, press **Tab** or your assigned exit control. Move clear of the driving path and approach the panel beside the opening. Look for **PRESS IN TO RECOVER**. Press **IN** there or **RECOVER** on the bridge.
4. Keep clear while the rover steers itself in. **SETTING UP** means it may drive away from the bay first to straighten its approach. If a command is declined, the reason stays visible for five seconds. Follow the prompt and retry. **CLEAR THE RAMP** can mean you are standing in the path. Move beside the opening.
5. Wait for **ON DECK - SECURE**. Press **CLOSE** outside or **SECURE** on the bridge. Verify the clamps and doors have closed before flight.

## Drive onto the lift manually

The dashboard switches to the mast camera when you approach the deployed lift from port within 20 m along the ramp axis and 8 m across it. A nose-first approach shows the front camera. A tail-first approach shows a mirrored rear view. If the survey map is open, close it with Ctrl+M. Cycle Ctrl+I back to the driver's seat if you are viewing the mast.

The dashed blue line marks the bay centreline. The red, amber and green traces predict the wheel paths at the current steering angle on a level surface. They indicate near, middle and far distances. Leave extra clearance on uneven terrain. The top strip gives the sideways correction, distance along the ramp axis and heading correction. The heading cue describes where the nose should turn. Steering response reverses when backing up.

A cab-only parking tone accelerates as you approach the centre within 9 m in the inward gear. Stop when **PARKED - TAB TO EXIT** appears. The final capture requires the rover to be within 18 cm along the ramp, 15 cm across and 3 degrees of straight. Press **Tab**. Near the bay, the simulator checks for safe standing room at the ramp shoulders and tries the control-panel side first. If both exits are obstructed, you remain seated. Once outside, press **CLOSE** when the display says **ON DECK - SECURE**. For small overshoots the **IN** command can return a straight rover to centre from up to 2.5 m past it.

### Reading the bay lights

| Light | Meaning |
|---|---|
| White | Open bay waiting for an approach |
| Amber | Move into position or stop. Brighter lights indicate the side to move toward. |
| Pulsing green | Positioned for automatic recovery, subject to path and surface checks |
| Steady green | Rover centred on deck |
| Blue running lights | Remote drive in progress |
| Red | Stopped, obstructed or command refused. Read the status strip. |

## Outside stations

Approach the outward face of either side panel on foot in Normal view, within 2.4 m. Close the expedition map with Ctrl+M if open. Use the XR trigger or desktop gaze and click or Enter. The ray reaches 2.2 m. With Num Lock enabled the keypad also works in reach.

| Station | Numpad | Bridge |
| --- | --- | --- |
| OPEN | 1 | DEPLOY |
| CLOSE | 2 | SECURE |
| OUT | 3 | ROLL OUT |
| IN | 4 | RECOVER |
| STOP | 5 | STOP |
| RESUME | 6 | RESUME |

Release the trigger between commands. A held trigger cannot activate a second switch. Both stations and the bridge send the same request IDs to the carrier.

## Native definitions

These are optional direct children of the native vehicle definition. The compact vehicle.xml path is unchanged. Positions are in vehicle-local metres, ordered forward, port, up. Reload the scenario after editing definitions. Rebuild native code after changing algorithms. Re-cook assets after geometry or binding changes.

### Carrier and cargo stores

`vehicles/Raceta/Raceta.veh` defines the shared cruiser and its default freight. `ScoutCarrier.veh` is a small selection generated by `tools/vehicles/scout_carrier.py`. Its CarrierBase names the complete sibling .veh and its Stores/Items replaces the selected cargo. No recursive variants are accepted.

The native reader binds the XMLStore with Role="DetachableCargo" to the named XMLMountPoint under Stores/MountPoints. Node is the original exterior FBX object. IncludedKg is the freight mass already counted in Mass_Empty, in kilograms, strictly between zero and half the ship's mass. The 1,200 kg allocation is a simulation estimate. It leaves the ordinary loaded ship mass unchanged. The unlabeled legacy inertial bodies remain unchanged. Inertia and vertical centre-of-mass corrections are approximate.

The item's Loader references one nested .veh within the ship directory. The role is optional and unmarked stores remain untouched. Cargo modules use XMLObject Type="Cargo" and are loaded as attachments. The mesh paths resolve from the carrier directory. StandardPod.veh selects the original geometry with RetainedMesh Node. ScoutPod.veh supplies a replacement mesh and a RoverBay. The pod's own Stores/Items has a Role="Rover" with a Loader relative to vehicles, such as Scout/Scout.veh. Both loaders use one folder and a .veh filename separated by a forward slash. Duplicate roles, invalid paths and missing mount references fail loading.

For the exchange scenario, parkedCargo references the carrier unit ID and its alternate selection, plus normal scenario coordinates and heading. The two choices must share the same base file. The spare must be on dry ground at least 30 m from the carrier. The simulator preloads the alternate rig and displays only its stationary pod until selected. The cockpit, controls and flight state belong to the original carrier session.

### RoverBay

The reader assigns the lift mesh index from the shared MeshList and resolves the rover reference before constructing the scene. The old inline format remains supported. Mechanism="Transverse" uses a six-wheel electric payload up to 3,000 kg with compatible wheel mounts. Replace identifies the original cargo object removed from the cooked geometry. The seven moving parts each require a distinct animated node. NetKg is the added lift mass above standard freight in kilograms, 0–3,000. The current 350 kg conversion is estimated. Scout contributes 2,200 kg while clamped. The service connector is visual only.

### ExpeditionMount

An electric vehicle with `ExpeditionMast="true"` may supply one ExpeditionMount. The loader reads the attributes once into vehicle options. Without it, the historical forward and aft origins are (-1.28, 0, 2.92) and (-2.12, 0, 2.92), with a 0.568 m screen at (2.251, 0, 1.315) tilted 0.23 radians.

The Scout definition is generated by `tools/vehicles/scout.py` at `vehicles/Scout/Scout.veh`.

```xml
<ExpeditionMount Forward="-1.44 0 1.115" Aft="-1.87 0 1.115" Screen="1.17 0 .615" Width=".388" Tilt="13.178029" />
```

* Forward and Aft are mast camera eye positions consumed by the scene camera. They must be more than 0.01 m apart.
* Screen is the centre of the world-space expedition display. Each of the three position attributes requires exactly three numbers with vector length below 100 m.
* Width is the full display width, 0.1 through 2 m. Tilt is in degrees from vertical, positive toward the nose, from -85 through 85. The expedition renderer uses these values to position the same survey display for both eyes.

## CPU checks

Run `python tools/vehicles/check_fleet.py --strict vehicles/Raceta` and `build\Release\Sim2027.exe --sound-test` to compare inherited profiles and mixed rocket ignition. The folder alias selects standard freight. The Scout carrier uses the same flight system with a different pod.

Run `ctest --test-dir build -C Release -R "ScoutExpedition|RacetaFixtures"` after the Release build and `python tools/test_scout_bindings.py` for renamed and invalid definitions. The scenario test loads the authored Titan dune height field and Saturn tracks on CPU. Earth uses the baseline ground model. It exercises scene updates and simulated panel inputs. It does not render frames or perform a complete interplanetary flight. The Titan start is four metres east of the dune entry to clear the lift.

## Cooked geometry

From the loose development tree with a matching Release executable, run

```powershell
python installer/cook_vehicles.py --root . --output build/p1-vehicle-resources Raceta Scout
python tests/vehicles/cooked_variant_test.py build/p1-vehicle-resources
```

Each family produces a shared rig and a build-only `.cook.json` with SHA-256 hashes for the definitions, linked pods and payload, and generated resources. Recook after changing source art, bindings or the baker. The manifests do not track edits to raw meshes and textures.

| Cooked output | Installed path |
|---|---|
| Raceta.s27 | vehicles/Raceta/vehicle.s27 |
| Raceta/ScoutCarrier.veh.s27 | vehicles/Raceta/ScoutCarrier.veh.s27 |
| Scout.s27 | vehicles/Scout/vehicle.s27 |

Keep all five .veh files at their original relative paths, including both files in Raceta/Modules. The loader tries the selected filename with `.s27` appended before the shared family resource. An inherited cargo selection in a cooked family requires that sibling file. Rename the sidecar with its selection. The binary format remains S27RIG01. Legacy single-resource families and loose development assets require no conversion.

The isolated regression test checks a renamed carrier, missing and corrupt sidecars, and both shared packages without FBX assets. Also run `--scout-test` in the assembled installation to verify the exchange and deployed rover with scenario dependencies present.

## Verification checklist

Inspect both sides during deployment, outbound travel, reverse travel and securing. Check that the same rover stays visible through each transition. Try a stopped cycle, an off-axis recovery and a transfer with the lift open. Test both controller and desktop rays on each station, including a held trigger across buttons. Check the map and camera origins seated in VR. These are manual checks, not a record of tests completed.
