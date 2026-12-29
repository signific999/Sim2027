# Vehicle Lab for automobiles

Run **Run-FlightLab.cmd** and choose Corvette/CorvetteC6.veh, Bavaria or ArmoredCar. For a direct start from ., use the following PowerShell command.

```powershell
.\build\Release\FlightLab.exe --open Corvette
```

## Compare a change

1. Select **skidpad**. The lab starts at 20 mph, settles into a 45.72 m radius turn and ramps the target speed after four seconds. Inspect Lateral_g, Roll_deg and the individual wheel channels.
2. Pin the run. Choose RearSlope, enter 18 and use **Apply + run**. Compare the new trace against the pinned run. Use **Reset tuning** to return to the file values.
3. Choose **lane-change**. Clear **Time history**, choose speed and enter 25:60:5 in the range box. Press F5 and select PeakError_m. Inspect the speed the car retained as well as how closely it followed the path.
4. Export CSV for repeatable comparisons. Save a new .veh variant next to its source to preserve relative assets. Restart the simulator with that variant for a driving check. Reload after external edits.

## Maneuvers

- Acceleration starts from rest. Gear zero selects the lab upshift schedule, with a 160 ms throttle cut. Positive gears hold a ratio. T30_s through T100_s are elapsed times crossing those speeds, with -1 for unreached thresholds. Quarter_s and Trap_mph measure the first quarter mile and instantaneous crossing speed.
- Braking applies pedal input from 70 mph to below 0.25 mph. Stop_ft and StopTime_s remain -1 for an incomplete stop.
- Coast starts at 60 mph in second. Compare RPM, Lock, Torque_Nm and FuelCut against gear zero for neutral.
- Skidpad reports the best qualifying one-second block of filtered lateral acceleration near the intended radius. The test ends when radial error exceeds 2 m after entry or time runs out. A slow vehicle can run out of power before it reaches its grip limit.
- Step-steer feeds a rate-limited control input after half a second, holds the request for two seconds and releases it. Compare yaw rate, sideslip, body roll and recovery.
- Lane-change follows a 3.6 m excursion and return over two 27 m sections at 40 mph. Slalom follows a sine wave of 3 m amplitude with 27 m half-period at 35 mph. Both use a preview controller. The pad and path tests command steering after joystick mapping. Errors measure the combined driver and car. These courses are local tests without an official pass speed.
- Bump runs over a 50 mm raised cosine profile 1.5 m long at 30 mph. Inspect body motion, contact load and suspension compression. The model uses sprung-body motion with compliant contacts and lacks independently suspended wheel masses.
- Tire sweeps slip angle from -18 to 18 degrees at fixed speed. Gear 1 selects the front, 0 the rear. Prop is the load multiplier relative to one quarter of vehicle weight, flaps is longitudinal slip ratio. When sweeping a field, input sets a fixed angle in units of 18 degrees. Fy_N uses an imposed angle opposite the lateral contact velocity.

## CLI examples

```powershell
$lab = '.\build\Release\FlightLab.exe'
& $lab -v Corvette --test skidpad --trace --output pad.csv
& $lab -v Corvette --test lane-change --sweep speed 25:60:5 --metric PeakError_m --output lane.csv
& $lab -v Corvette --test tire --gear 0 --sweep flaps -0.3:0.3:0.01 --output rear.csv
& $lab -v Corvette --test step-steer --set FrontBar=13000 --trace --output step.csv
& $lab -v Bavaria --test coast --gear 2 --trace --output coast.csv
& $lab -v ArmoredCar --test braking --speed 30 --output stop.csv
& $lab --road-regression
& $lab --road-ui-test
```

A valid row means the solver produced a sample. Check achieved speeds, path error and completion separately. Wheel channels follow vehicle file order. Pressure is a normalized brake command multiplier. Utilization is the fraction of peak combined tire response, which may fall after breakaway. Lateral_g is filtered with a 0.1 second time constant. Inputs default to mph. CSV column suffixes identify output units.

## Model and limits

The optional RoadDynamics element enables the shared contact model. FrontGrip, RearGrip and LongGrip multiply surface friction. FrontSlope, RearSlope and SlipStiffness set initial slip response. SlidingGrip sets residual grip. LoadSensitivity reduces the friction coefficient at higher loads. Ackermann blends in the inner/outer steer angle difference. FrontBar and RearBar are cross-axle rates in N/m. Spring, damper and inertia settings scale the existing values. BrakeScale multiplies brake torque. ABS sets the approximate slip threshold for pressure modulation above 3 m/s, with zero disabling it. These are simulation estimates. Untagged vehicles retain the earlier contact model.

The C6 reference is [Car and Driver's instrumented 2005 Corvette Z51 road test](https://www.caranddriver.com/reviews/a15132706/2005-chevrolet-corvette-z51-road-test/). Its 400 lb-ft rating informed the 542 Nm engine setting. The simulated car retains its five forward ratios and fluid coupling. The reference car used a six-speed manual. Launch method, gear changes, tires and road surface can affect comparisons.

| C6 metric | Before | Revised | Z51 reference |
|---|---:|---:|---:|
| 0-60 mph, s | 5.55 | 5.16 | 4.3 |
| 0-100 mph, s | 12.27 | 11.05 | 9.9 |
| Quarter mile, s | 13.95 | 13.52 | 12.7 |
| Trap speed, mph | 106.5 | 111.5 | 113 |
| 70-0 mph, ft | 170.7 | 165.5 | 166 |
| 300 ft skidpad, g | 0.956 | 0.976 | 0.98 |
| 40 mph lane-change peak error, m | 4.79 | 0.29 | n/a |
| 35 mph slalom peak error, m | 17.08 | 0.37 | n/a |

The Corvette loses the slalom line by 40 mph. At 60 mph it misses by 10.44 m versus 5.83 m originally. Both lose the course and speed, so that comparison cannot establish a usable limit. Test recovery manually before tuning further. The Bavaria and ArmoredCar profiles are preliminary and lack matched real-world targets.


## Road engine profiles and updated presets

The Corvette keeps its existing idle treatment and five mix controls. From 2450 to 4400 RPM the engine fades most of the recorded rev texture into crank-synchronous tones and load-driven intake and exhaust. At 5200 RPM and 55% throttle the middle 90% of 100 ms cabin RMS readings span 0.89 dB, previously 3.83 dB. This measurement excludes tire, wind and road effects. The tuning leaves the C6 vehicle definition unchanged.

The Bavaria Sport is modeled as a 1492 kg rear-drive gasoline six with a 750 RPM idle, a 6500 RPM limit and a 300 Nm torque curve. The Armored Car is modeled as an 11,584 kg four-wheel-drive six-cylinder turbodiesel with a 600 RPM idle, a 2900 RPM limit, a 1425 Nm peak and a 6.2 final drive. These are design assumptions for the simulator. Both engines are synthesized from RPM and load and have separate starter, overrun and cabin treatments.

| Release measurement | Bavaria Sport | Armored Car |
|---|---:|---:|
| 0 to 60 mph | 7.03 s | 24.29 s |
| 50 mph braking | 85.8 ft | 118.4 ft |
| 300 ft skidpad | 0.871 g | 0.731 g |
| Peak lane change error at 40 mph | 0.40 m | 0.67 m |
| Peak slalom error at 30 mph | 0.11 m | 0.20 m |

Armored Car defaults use 35 seconds for acceleration, 50 mph for braking, step steering and coast, 30 mph for slalom and fourth gear for skidpad, lane change, braking, step steering and coast. The slalom at 35 mph exceeds its capabilities on this course. For direct comparisons specify matching speed and duration and a suitable gear for each vehicle.

Use the following commands from the simulator folder with fresh output filenames. The first 15 seconds are external, the last 15 seconds are in the cabin. The Corvette holds 5200 RPM. The other previews run through scripted starter, acceleration, shift and lift-off sequences.

```powershell
.\build\Release\Sim2027.exe --road-preview Corvette C6-hold.wav
.\build\Release\Sim2027.exe --road-preview Bavaria Sport.wav
.\build\Release\Sim2027.exe --road-preview ArmoredCar Diesel.wav
.\build\Release\Sim2027.exe --sound-test
```


## Off-road traction tests

Select an automobile and use the surface menu to the right of Clear baseline. Select pavement, dirt, grass, ice or rock. Pin a baseline before switching surfaces to overlay results. The tire rig and all driving maneuvers use the same terrain friction calculation as Sim2027. The surface is uniform over each run. The bump test still applies the specified height profile. Soil deformation, ruts and mud depth are outside this test.

For comparable stops start at 30 mph and allow 40 seconds. For a skidpad comparison with ice, start the Armored Car in fourth at 6 mph and allow 45 seconds. Zero sustained g means no qualifying block if the car leaves the circle immediately. Stop_ft of -1 means the car did not stop within the duration.

CSV SurfaceID codes are 0 pavement, 1 dirt, 2 grass, 3 ice and 4 rock. BaseMu is the surface friction coefficient. TerrainGrip is the per-vehicle multiplier applied before tire load sensitivity and the directional grip coefficients. DirtGrip, GrassGrip and RockGrip default to 1. The Armored Car uses 1.23, 1.28 and 1.09 respectively. Set any one to 1 to compare against the previous tires on that surface. These are tuning estimates.

```powershell
$lab = '.\build\Release\FlightLab.exe'
& $lab -v ArmoredCar --test braking --surface dirt --speed 30 --duration 40 --trace --output dirt.csv
& $lab -v ArmoredCar --test braking --surface dirt --speed 30 --duration 40 --set DirtGrip=1 --trace --output original.csv
& $lab -v ArmoredCar --test skidpad --surface grass --gear 4 --speed 6 --duration 45
& $lab -v ArmoredCar --test tire --surface rock --sweep flaps -0.3:0.3:0.01 --output rock.csv
```

## Planetary driving

See the [Armored Car EV guide](../vehicles/Rover.md) for planet selection, loose regolith, battery telemetry and matched Moon, Mars and Earth tests.
