# Earth temperature

In WorldEditor, change **Temperature** from **Legacy** to **Natural** for geographic climate or **Manual** for a controlled experiment. Switch on **Dynamic weather** and **Automatic surfaces** if you also want precipitation to build up, melt, dry or freeze on the ground.

## Choosing a temperature model

| Mode | Air temperature |
|---|---|
| Legacy | Preserves the earlier standard or authored lapse profile. No extra temperature areas, thermal inversions or material offsets. |
| Manual | Uses the sea-level temperature or the current weather key, then applies the local daily cycle and elevation correction. For an exact prescribed temperature profile, turn off Day / night and Inversion and leave both adjustments at zero. |
| Natural | Uses the offline monthly low and high temperatures and reference elevation. The reference is corrected once for the difference between the atlas elevation and the target altitude. When an atlas sample is unavailable, the model estimates temperature from latitude and season. |

With Natural selected, the editor's **Climate bias C** is the departure from normal. Existing key temperatures retain their original units. A 15°C key gives the baseline climate, a 10°C key cools it by 5°C and a 20°C key warms it by 5°C. **Adjustment C** adds a further uniform shift without changing the keys.

**Day / night** uses longitude and UTC to approximate the local solar cycle. Expect the lowest air temperature around 03:00 solar time and the highest around 15:00. The swing comes from the local atlas range or the manual **Daily range C**. Cloud cover, wind and precipitation attenuate it. The daily swing fades near the poles. Turning this off holds the air-temperature cycle steady while the sun can still heat exposed surfaces.

## Inversions and localized fronts

An **Automatic** inversion is strongest on a sheltered valley floor in light wind under clear night skies. Wind, cloud and morning mixing weaken the cold pool. **Fixed** applies the configured cooling regardless of shelter, cloud, time and wind. Cooling reaches its full strength 600 m below the selected top and tapers linearly to zero at that elevation. Air above the top follows the normal lapse rate.

A **Moving area** adds an independent warm or cold anomaly. Speed components in metres per second define the initial direction of motion along a great circle. Radius zero applies the change everywhere. The edge fades inside the radius. With a nonzero duration the area switches on at the start hour and off at the end hour. Zero duration leaves it active. The precipitation area has its own motion. To keep them together, align their initial coordinates, velocities and start times.

## What the readings mean

- **Dew point** is an approximation from air temperature and relative humidity. It cannot exceed the local air temperature. The dry limit is bounded for display.
- **Freezing level** is the highest altitude where the model air temperature reaches 0°C. An inversion may create another freezing pocket below it.
- **Falling snow level** uses an air-temperature threshold of 0.5°C in saturated air, increasing to 2.5°C at the dry limit. Actual precipitation phase is evaluated locally. A cold pocket can receive snow while warmer air above it supports rain.
- **Accumulated snow** depends on earlier precipitation, clearing and melt. Snow can persist below the current falling snow level.

## Surface temperatures

**Surface temperatures** supplies separate estimates for asphalt, concrete, bridges, runway pavement, soil, snow and water. Disabling it makes all seven estimates follow the air. Exposed asphalt warms faster than concrete. Bridge decks lose retained heat more quickly and can freeze before the approaching pavement. Airport condition overrides still take priority when enabled.

Solar heating combines current solar exposure with the solar angles two and four hours earlier. These lagged terms emulate delayed heating and cooling and make a timeline seek repeatable. Clouds, precipitation, wind and shade modify the estimates. Disabling **Solar heating** suppresses the direct sunshine and clear-night radiative terms. Rain and the milder daily water cycle can still affect the estimates.

The model is a scenario approximation. It does not solve heat diffusion through a bridge or track latent heat in a snowpack. Snow and water readings are thermal estimates, and a positive snow reading indicates melt potential. The model has no forecast feed and does not reproduce actual conditions on the selected date.

## Example near the freezing point

For a controlled comparison at 2,000 m MSL, choose Manual and set sea-level air to 15.9°C with a lapse rate of 6.5°C/km. Turn off Day / night and Inversion. Set 100% humidity, calm wind, no cloud cover and 4 mm/h precipitation. Enable surface temperatures, solar heating and automatic surfaces. Advance three hours from local solar midnight. Air remains near 2.9°C, yet the exposed bridge estimate falls below freezing and the asphalt estimate stays above it. Advance to the afternoon to compare the thaw.

## Scenario fields and resolution

Open [Wasatch Temperature](../../scenarios/WasatchTemperature.xml) for a complete example. The optional `temperature` element is a direct child of `dynamicWeather`. Omit it to retain the legacy model. Reload the scenario after editing XML. A WorldEditor preview updates immediately. Saving a weather preset, launching from the editor and resuming preserve these fields.

| Attribute | Interpretation | Default |
|---|---|---|
| `mode` | 0 legacy, 1 manual, 2 natural | 0 |
| `adjustment` | Uniform temperature shift from -40 to 40 degrees C | 0 |
| `daily`, `range` | Daily cycle switch (0 or 1), manual daily span in degrees C (0 to 60) | 1, 12 |
| `inversion`, `strength`, `ceiling` | 0 off, 1 automatic, 2 fixed. Cooling 0 to 35 degrees C. Top -500 to 10000 metres MSL | 0, 8, 1800 |
| `surfaces`, `solar` | Material temperature and solar heating switches (0 or 1) | 1, 1 |
| `anomaly` | Local shift from -50 to 50 degrees C | 0 |
| `lon`, `lat` | Initial center in degrees east and north | -111.95, 40.7 |
| `radius`, `fade` | Extent 0 to 5000 km, inner edge fade 0.1 to 5000 km | 100, 20 |
| `east`, `north` | Initial speed components from -100 to 100 m/s | 0, 0 |
| `start`, `duration` | Elapsed hours, 0 to 720. Duration zero leaves the change active | 0, 0 |

All modes use the parent weather settings for the lapse rate and authored temperatures. Natural uses the [monthly climate atlas](Temperature-Atlas.md). Each aircraft samples the air column at its own geographic position. Above 11 km the temperature departure from the standard atmosphere is held at its 11 km value. The pressure model is unchanged.

The terrain survey provides valley shelter and a horizon estimate along the direction of the sun. It resolves ridges and broad valleys. Individual trees, buildings and small cuttings do not cast thermal shadows. Beyond the loaded terrain patch, shelter defaults to 0.5 and exposure to 1. The material history uses the current terrain exposure as an approximation for earlier intervals.

Wheel contacts evaluate the weather profiles at the contact coordinates. The renderer interpolates profiles on a 9 by 9 grid centered on the observer, with a spacing of 1/16 degree near the center and coarser spacing toward the horizon. Beyond four degrees the outer profiles extend to the edge of the view. The front boundary and elevation are evaluated per pixel. Shading and snow retention can differ locally from wheel contact in steep terrain. Ice shares the reflective pavement finish with water. Inspect **Local** for liquid and frozen fractions.
