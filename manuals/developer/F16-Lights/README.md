# F-16C exterior lights

The [vehicle definition](../../../vehicles/F16/f-16.veh) uses 20 visible emitters. The arrangement follows the late F-16C nose-door installation in [T.O. GR1F-16CJ-1, figure 1-60](https://info.publicintelligence.net/HAF-F16.pdf#page=169). The [air refueling system description](https://info.publicintelligence.net/HAF-F16.pdf#page=92) identifies the slipway lights and floods. The [F-16C lighting panel overview](https://www.digitalcombatsimulator.com/upload/iblock/3dc/5p9ejw7gi488n9zd15csrxxs8os2dflk/DCS_F-16C_Early_Access_Guide_EN.pdf#page=69) provides a second reference for the visible circuits.

| Role | Count | Location and behavior |
|---|---:|---|
| Position | 7 | Red port and green starboard on the inlet and above and below each outer wing. One white rear-facing lamp at the exposed tail-root tip. |
| AntiCollision | 1 | White fin-cap strobe with a narrow mask toward the cockpit. One 95 ms pulse each second with the engine running. |
| Formation | 2 | White upper and lower fuselage lights, switched off at startup. |
| Flood | 2 | White lights forward of the speed brakes on both sides, aimed inboard and up at the vertical stabilizer. |
| Refuel | 6 | Four small slipway lamps, an aft-facing flood behind the canopy and a forward-facing flood on the fin leading edge. |
| Landing and Taxi | 2 | Separate beams on the forward edge of the opening nose gear door. The landing beam is lower and narrower. Both require extended gear. |

Coordinates use native body metres with X forward, Y left and Z up. The FBX contains duplicate inlet lenses and two alternative tail-root assemblies. The definition emits once per inlet and uses the exposed AftPosLight2 station. The original AftPosLight1 is buried behind the chute fairing. The upper formation lamp uses a patch on RadarDomeTop because all five original FwdFormationLight face centers lie 29-32 mm inside the skin. The original FBX, cockpit landing gear indicators and actuator bindings are unchanged.

The two nose-door lights bind to the existing FrontGearDoor pivot in mesh 0. Their XML positions and directions are in the closed-door pose. With GearDoors at 2 and Gear at 0, NoseGearDoor rotates to its −89° section limit. In the deployed pose the landing axis points 5.14° down and the taxi axis points 11.31° down relative to the aircraft. Automatic beam selection changes at 20 m/s. These aim angles, lens sizes, intensities, flash cadence and several inferred mounting points are visual estimates.

The shared light controls provide a representative visible configuration. This pass does not model the aircraft's complete flash selector, covert infrared modes, electrical buses or mechanical opening of the painted refueling receptacle. The refuel toggle controls lighting only. No additional geometry or material slots are required.

## Optical faces

Nine emitters use dedicated FBX geometry. The inlet lights use all four faces on each side, with the duplicate meshes excluded at cook. Both wing objects use faces 5-9 above the wing and 0-4 below it. The rear position lamp, strobe and lower formation light use their complete original meshes.

Nine emitters use circular patches on the existing skin for the upper formation lamp, fin floods and refueling lights. The fin illuminator moved 70 mm forward and 40 mm up to clear the swept edge. Only the thin nose door edge lacks a suitable surface. Its 110 mm taxi and 145 mm landing discs rotate with the door. Apertures are model-fit estimates. The FBX is unchanged.

The checker verifies wing face ranges, duplicate inlet geometry, dorsal skin coverage and patch reach. It samples 32 rim points per door disc for outward clearance over 50 mm against the rigid door alone, since the surrounding fuselage stays fixed during deployment. For an offline check append `-- --cache-index path/to/index.txt` to the Blender command with a matching F-16 native mesh cache.

## Verification

Rebuild Sim2027 with aircraft lighting support and reload the aircraft. From the project root on Windows, run

```powershell
.\build\Release\Sim2027.exe --check-vehicle vehicles/F16/f-16.veh
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' -b --factory-startup --python-exit-code 1 -P tools/vehicles/f16_lights.py
```

The [background check](../../../tools/vehicles/f16_lights.py) imports the base mesh, checks mounting distances, rays, station counts and port/starboard colors, and applies the native cached pivot and axis to the two door lights. It also checks both nominal cockpit eyes against the strobe mask. Review actual light coverage from both sides, above and below, check gear cycling on the ground, and evaluate cockpit glare with the headset.
