# Authoring Earth weather in WorldEditor

Open **Inspector > Weather** in an Earth view. The inspector previews edits as you make them. Use **Perspective** with clouds and atmosphere enabled to see the sky. The overhead map is useful for positioning regions. Scroll the inspector to reach controls below the visible rows.

## Try a passing shower

1. Open **Dynamic > Presets / Save, load** and choose **Passing shower**. This replaces the current weather, including surface and wind overrides. Save a personal preset first if you want to return to your previous conditions.
2. Open **Keys** and choose **Start sequence now** to make the current date and time hour zero. This also restarts elapsed ground melt. The clock pauses.
3. Use **Preview h** to compare conditions at 0, 0.35, 0.8 and 3 hours. Click the number to type an exact hour. Gold marks on the day ruler show key times. Drag the ruler or use Play to advance time.
4. Open **Local** and move the pointer over a road or runway. At 0.35 hours the rain rate reaches 9 mm/h. At 0.8 hours precipitation has stopped, and the pavement can still be wet. The rate drives accumulation and drying. This version does not draw falling raindrops or snowflakes.
5. To limit the shower to an area, return to **Dynamic** and choose **Draw precipitation area**. Drag on the terrain from the initial center to the outer edge. Enter east and north speeds to move the cell. The placement circle shows its position at hour zero. The **Local** panel reports its center at the current preview time.

Use **Capture time and weather** in a perspective view to include weather edits in the open scenario, then save the scenario. For a single launch, choose **Set start**, pick an entry or drag on the ground and open the simulator. The simulator still offers its normal vehicle selection.

## Controlling weather

| Page | Controls |
|---|---|
| **Sky** | Cloud pattern and quality, manual layer and quick visual presets |
| **Air** | Atmospheric clarity, fog layer, exposure and orbital preview |
| **Wind** | Water, prevailing wind, gusts, turbulence and winds aloft |
| **Area** | Cloud radius and transition, seed, evolution, seasonal distribution, movement and layers |
| **Zones** | Four independent fog or haze regions, including terrain-connected basins |
| **Ground** | Manual or calendar snowline, melt, wetness, clearing and airport conditions |
| **Dynamic** | Presets, sea-level temperature, humidity, lapse rate, precipitation, fog and surface automation |
| **Temp** | Geographic climate, daily cycle, inversions, surface heating, temperature areas and map readings |
| **Keys** | Elapsed-time keyframes and preview clock |
| **Local** | Conditions on the terrain under the pointer or directly below the camera |

**Dynamic weather** activates the timeline and automation. The **Dynamic** wind behavior on the Wind page independently controls gusts and turbulence. With no keys, edit the sea-level temperature and precipitation directly. Fixed humidity applies to condensation even when the timeline is off. Leaving fixed humidity off uses the ambient estimate.

The temperature lapse rate is the temperature decrease in degrees Celsius per kilometre of elevation. **Automatic fog** uses time of day, location, humidity and wind. **Automatic surfaces** uses precipitation history, temperature, drying time, the configured snow transition width and clearing. It replaces the manual ground moisture and snow amounts. Individual airport overrides still take precedence. Leave automatic surfaces off to preserve an authored dry valley and fixed mountain snowline.

**Local** shows the target cloud cover and layer visibility. Individual cloud shapes, terrain occlusion and additional regional fog can change the view. Wind is the reference wind at 10 m above the surface. Mapped pavement shows surface conditions after clearing for the road, bridge, runway or taxiway below the pointer. Unpaved ground shows conditions before clearing.

## Temperature and climate

Open **Weather > Temp** in an Earth view. The [Earth temperature model](Temperature.md) operates independently of the Dynamic weather switch. Turn on **Dynamic > Dynamic weather** and **Automatic surfaces** as well to make precipitation accumulate and thaw over time.

| Temperature model | What to edit |
|---|---|
| **Legacy** | Retain the earlier temperature profile. Without Dynamic weather this uses standard air. |
| **Manual** | Set the baseline air temperature at sea level and the lapse rate in degrees C per kilometre. With **Day / night** enabled, **Daily range** sets the nominal high-to-low span. |
| **Natural** | Use the local seasonal climate. The source shown at the bottom of the panel is for the camera location. **Local** identifies the source at the pointer. A latitude estimate fills gaps in the climate atlas. |

In Natural mode, **Climate bias C** is the departure from the local climate. Zero follows the climate baseline. The editor shows the same value in Dynamic and Keys, translated from the scenario temperature field where 15 C is neutral. Switching from a manual sequence keeps the stored keys. For example, a manual 10 C key becomes a climate bias of -5 C. **Adjustment C** adds a constant offset to the entire sequence.

**Inversion** can be off, automatic or fixed. Set **Top MSL** to the elevation of the top of the cold pool above mean sea level. **Cooling C** sets the maximum cooling below it. Try a winter morning with light winds and select **Automatic** to compare sheltered valleys with the surrounding mountains. Atmospheric visibility is still configured in Air, Zones and Dynamic.

Select **Surface temperatures** to estimate different temperatures for asphalt, concrete, bridges, runways, soil, snow and water. **Solar heating** includes daylight warming and nighttime cooling. **Local** lists these estimates for the same point so you can compare materials. The list does not imply that each material is present. The freezing and falling snow readings are estimated elevations above mean sea level. Remaining snow can persist below the falling snow level after a storm.

### Placing a warm or cold area

1. In Manual or Natural mode, choose **Moving area**. Enter a negative **Change C** to cool the air or a positive value to warm it.
2. Choose **Draw temperature area**. Drag from its initial center to the outer edge. A single click relocates it. Press Esc to cancel. **Radius 0** applies the change worldwide.
3. Set the start and duration in hours from the sequence origin. Duration zero keeps the area active indefinitely. East and north speeds move the center from that start time. **Copy precipitation track** copies the starting position, radius, fade and velocity once and sets the start to zero.
4. Return to **Temp**. Cycle **Map** through Air, Asphalt, Bridge and Soil. Readings are in degrees C at ground elevation. Blue labels mark temperatures at or below freezing. The solid and dotted circles show the active moving area and its fade. The map is visible in Temp, Moving area and Local. Cycle to **Off** to hide it.

In desktop Sim, press **Ctrl+Shift+F6** to compare air temperature and dew point at the camera with ground conditions below it. The report includes the freezing level and, when the selected model supports them, the falling snow level and individual material estimates.

## Placing regions

Use **Zones > Draw fog area**, **Ground > Draw ground area** or **Dynamic > Draw precipitation area**. Click to relocate the region at the existing radius. Drag to define a new radius. The solid circle marks the outer edge, and the dotted circle shows where the transition begins. Press Esc to cancel. Right-drag remains available to look around. Choose Draw again to change the area.

Drawing a fog area creates a fixed region unless **Basin** is already selected. A basin's circle limits its reach. Its actual shape follows connected terrain below its ceiling. Drawing a ground area sets the footprint only. Select a ground mode and amount to see an effect. Setting the ground or precipitation radius to zero extends that condition worldwide. For precipitation only the rate and its surface history follow the cell. Wind, temperature and the cloud and visibility targets have their own controls.

## Editing a sequence

Up to eight keys can span 720 hours. Create the first key at zero, then append keys. Each new key copies the last conditions and defaults to one hour later. Use **Previous** and **Next** to select a key, then edit its hour and values. **Go to key** sets the preview clock. Times must increase. Before the first key and after the last, the nearest key's values hold.

Enabled keys control sea-level temperature or climate bias, relative humidity, precipitation, cloud cover, prevailing wind and visibility. The editor shows humidity and keyed cover as percentages. Precipitation uses water-equivalent mm/h. Wind direction is measured clockwise from true north and indicates where the wind comes from. Length, distance and speed fields follow the editor's display units.

On **Wind**, select **Dynamic** for the gust peak and the rate, variability, horizontal turbulence and vertical turbulence multipliers. A multiplier of 1 retains the normal scale. Dynamic and Steady wind support up to three layers above 10 m AGL in increasing height order, up to 20,000 m AGL. Uniform wind ignores the layers.

## Reusing conditions

**Dynamic > Presets / Save, load** includes clear training, Wasatch winter, dawn valley fog, gusty crosswind, passing shower, winter front, thaw and refreeze, and low ceiling approach. Use **Save preset** to write a `.weather` file and **Load preset** to restore it. These files include the atmospheric, temperature, wind, region, surface, airport and sequence settings along with the editor's sky preview options. The current location and clock stay unchanged. Use **Start sequence now** if you want to replay from the beginning at your chosen time.
