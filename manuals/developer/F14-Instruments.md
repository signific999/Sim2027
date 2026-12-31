# F-14B instruments and AWG-9

The native XMLObject example is `vehicles/F14B/F14Bv6.veh`. Reload the vehicle after editing. Recook packaged geometry when changing screen materials. The material and slot already participate in the mesh cache key.

* The legacy `AirspeedIndicatorController` with two ordered Data groups supplies needle and Mach disk angles in degrees. The lookup in `combined_asi.h` uses calibrated knots and the disk includes the low Mach blank sector. A single group retains its knots input.
* `VerticalVelocity` in `FeetPerMinute` saturates at the outer authored limits for three symmetric ranged rotation sections with unit links. The example uses ±6,000 ft/min.
* `WingAOA` uses the zero-based airfoil index for table-driven jets, including incidence, local rotation and sweep. Without a usable panel it retains the body airflow estimate.
* Advanced turbofan `EgtLagSec` is a time constant in seconds for the temperature indicator only. Negative values fail loading. Missing or zero retains the instantaneous mapping. Positive values use a minimum of 0.2 s. Shutdown cools toward ambient with a 0 °C display floor. The simplified engine model has no separate ignition transient.
* Active `F14VDI_ATTD` and `F14HSD` actions select the two square vector screens. Each requires a nonempty Materials list with distinct material names. The first argument is a positive update period in milliseconds (defaults 15 and 100 respectively). The third HSD argument supplies width/height (default 0.9, greater than zero through 2). The example uses zero quarter turns. Only the upright layout is implemented.

The VDI shows attitude. Its 15 ms interval is inherited from the example, with no claim of historical accuracy. The HSD shows true heading, ground track, groundspeed and manually selected course and heading references. It can repeat the tactical display. The separate analogue HSI uses a [fixed geometric approach](../vehicles/Vehicles.md#fighter-approach-instruments). Radio tuning and automatic steering are absent. The four screens use the existing Raceta tile buffer, shared font and mesh shader. Each samples independently on simulation time, with a shared list for both eyes.

## Landing gear and speed brake

The G command toggles the existing doors and legs plus the cockpit-only `GearLever` actuator. Its normalized stroke of 0–1 at 2 units/s rotates the handle from −18° down to +30° up about the mesh Z axis. Ready for Takeoff and Cold and Dark start down. Fast and Clean starts up. The standard weight-on-wheels guard still applies.

All three wheel windows show wheels at stroke 0. The legs finish moving at 1, and the doors finish closing at 2. Half-scale links to the UP sections keep the underlying striped faces exposed throughout travel. The B command drives the speed brake through IN at 0, the checked face between endpoints, and the extended symbol at 1. The panel follows mechanical position. No electrical failure or transition lamp logic is implied.

For native XMLObject sections with `Behavior` set to `Visibility`, `VisibilityFilter` defaults to `GreaterThan` and `VisibilityValue` defaults to 1. The other scalar rules are `GreaterOrEqual`, `LessThan`, `LessOrEqual`, `EqualTo` and `NotEqualTo`. The range rules `RangeInnerIncl`, `RangeInnerExcl`, `RangeOuterIncl` and `RangeOuterExcl` compare the transformed section value to `VisibilityValueLow` and `VisibilityValueHigh` (defaults 0 and 1, in section output units). Unknown rules and inverted bounds fail loading. The simulator and VehicleEditor use the same pose evaluator. Reload after edits and recook packaged geometry for the new handle binding.

## Installing a sensor

Add an active action under `Avionics/Actions` on a native XMLObject. The sensor is optional and requires no screen or particular vehicle name. The following example runs with the default settings.

```xml
<XMLAction>
  <Active>true</Active>
  <Name>AWG9</Name>
  <Data>
    <string>ReferenceRangeNm=90</string>
    <string>ScanRateDps=80</string>
    <string>NotchKts=60</string>
  </Data>
</XMLAction>
```

One active sensor per rig is supported. Omitted settings use the values shown. Reference range is in nautical miles (greater than 0 through 400), scan speed in degrees per second (1 through 360) and radial ground speed rejection in knots (0 through 1,000). Duplicate, unknown, out-of-range or nonfinite settings fail loading. The loader accepts the historical name `F14AWG9`.

Add independent active `DDD` and `TID` actions with `Materials/string` entries naming their mesh materials. Positional `Arguments/float` values are the update interval in milliseconds (default 100, positive through 10,000), clockwise quarter turns (0–3, default 0), width/height (0.25–4, default 1) and rotation trim in degrees (±360, default 0). The DDD uses a rectangular plot, the TID a circular plot. Legacy `F14DDD`, `F14TID`, `F14VDI_ATTD` and `F14HSD` correspond to `DDD`, `TID`, `VDI` and `HSD`. Screens without a sensor produce a diagnostic for DDD and TID. Reload changes and recook installed geometry after enabling rear screens or changing materials or rotation.

The 20 Hz model starts in standby. It scans active aircraft in the same scene, with a 24-track limit, simplified altitude and velocity filtering, sampled terrain occlusion and a two-second single-track loss timer. There is no per-target radar cross section, detailed clutter simulation, weapons integration or full legacy HUD symbology. The HUD uses the existing in-view cue for a locked contact.

## Trying the radar

Load `RadarFlight.xml`. Press F1 to enter the cockpit from Follow, then Shift+F1 twice for the rear station. Press Shift+M to transmit and allow a full sweep. The two other aircraft are in front of you. The controls come from `Commands/Cmds` using `CallCustomStateIntAction` and targets `Radar:Cmd` or `HSD:0:Mode`. The legacy targets with the F14 prefix are accepted.

| Keys | Function |
|---|---|
| Shift+M, M | Transmit or stand by, cycle PD search / RWS / TWS / pulse |
| Ctrl+M | TWS manual or automatic azimuth centering on hooked track |
| Y, Shift+Y | Scan width, bars |
| Semicolon, Shift+semicolon | Elevation up, down |
| ], Shift+] | Increase, decrease display range |
| Ctrl+numpad + or − | Next or previous hook |
| Numpad 5, Q | Lock or break, close boresight acquisition or break |
| N | North up or heading up |
| Numpad decimal | Pilot NAV or TID repeater |
| Numpad 6 / 4, 3 / 1 | Heading bug and course in 5° steps |

The radar lock command explicitly selects NumPad5. Windows key polling combines the two Enter keys. Older NumPadEnter declarations still report a fallback to numpad 5, leaving Enter available for VR recentering.

## Focused regression

In an x64 Visual Studio developer shell from the repository root, use a separate build directory to avoid replacing an active simulator.

```powershell
cmake -S . -B build/instruments -G "Visual Studio 17 2022" -A x64
cmake --build build/instruments --config Release --target SimulationEngine
cl /nologo /std:c++20 /EHsc /MD /O2 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DXR_USE_PLATFORM_WIN32 /DXR_USE_GRAPHICS_API_D3D12 /I. /Ideps/include tests/vehicles/f14_instruments.cpp /Fobuild/instruments/ /Febuild/instruments/f14-test.exe /link /libpath:build/instruments/Release SimulationEngine.lib SimPhysics.lib windowscodecs.lib shlwapi.lib xmllite.lib ole32.lib gdi32.lib user32.lib
.\build\instruments\f14-test.exe
```

Keep assertions enabled. The test uses local assets and reports warmed CPU list generation time and peak list size. It checks all four screen surfaces in cooked geometry and exercises renamed and invalid definitions.

The scenario regression needs the simulator's shader resources and rendering library. Run from the same shell after building the simulator. Rebuild all targets if shared physics headers change.

```powershell
cmake --build build/instruments --config Release --target Sim2027
.\build\instruments\Release\Sim2027.exe --f14-test
cl /nologo /std:c++20 /EHsc /MD /O2 /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /DXR_USE_PLATFORM_WIN32 /DXR_USE_GRAPHICS_API_D3D12 /I. /Ideps/include tests/vehicles/radar_scene.cpp /Fobuild/instruments/ /Febuild/instruments/Release/radar_scene.exe /link /STACK:8388608 /libpath:build/instruments/Release build/instruments/Sim2027.dir/Release/Capture.obj build/instruments/Sim2027.dir/Release/launcher.res build/instruments/Sim2027.dir/Release/shader_resources.res VehicleRendering.lib deps/native/x64/release/lib/openxr_loader.lib SimulationEngine.lib SimPhysics.lib shlwapi.lib xmllite.lib d3d12.lib dxgi.lib windowscodecs.lib user32.lib gdi32.lib comctl32.lib shell32.lib ole32.lib dinput8.lib dxguid.lib advapi32.lib
.\build\instruments\Release\radar_scene.exe --capture
```

Omit `--capture` for headless tracking checks. With the flag the test checks independent VDI timing and writes 1280 × 720 RGBA8 rear and pilot views to `build/radar-rear.rgba` and `build/radar-repeat.rgba`.
