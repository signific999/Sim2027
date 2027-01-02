# Airport surface rules

Use **WorldEditor > Weather > Ground > Airport surfaces** to prepare different runway conditions along the same flight. Airport pavement normally follows the surrounding ground, including automatic weather. An override fixes the selected surfaces until you edit or disable it.

## Fly from a wet runway to a snowy runway

1. Turn on **Override ground**. Enter `KSLC` in **Airport ID** and press Enter. The initial `*` applies to every airport, so change this first to leave other airports alone.
2. Set **Water (mm)** to 3. Leave **Taxi + apron** at **Match runway**.
3. Move the editor camera above Provo Municipal Airport and choose **Add airport / KPVU**. The new rule copies the current settings. You can also add the suggested airport from anywhere and change its ID to `KPVU`.
4. Set **Water (mm)** and **Wetness** to 0, **Snow** to 0.8 and **Treatment** to **Plowed**. Set **Taxi + apron** to **Ground**. Provo's taxiways now respond to local weather while its runway retains a thin layer of snow.
5. Use **Next** to review the rules. **Remove rule** deletes the selected rule when several exist. Turn off **Override ground** to suspend all rules. Save your scenario and launch with **Run**.

**Use airport below** retargets the selected rule. **Add airport** keeps the existing rule and creates another one. **Edit airport below** selects an existing local rule.

## Scenario example

This example starts with ground weather off. The same airport rules also work with calendar, fixed or automatic ground weather.

```xml
<surfaceWeather mode="0" airportOverride="1" airport="KSLC" runwayWaterMm="3">
    <airportSurface airport="KPVU" runwaySnow="0.8" runwayTreatment="1" taxiMode="1"/>
</surfaceWeather>
```

The first rule uses the original `surfaceWeather` attributes. Add up to seven `airportSurface` children, each with a distinct case-sensitive airport ID and its own [pavement fields](Weather.md#airport-surfaces). Omitted fields use their defaults independently. Duplicate IDs, missing child IDs and more than eight rules are rejected.

A named airport always takes priority over `*`, regardless of list order. The wildcard applies only to other airports. Without a wildcard, unlisted airports follow ground weather. **Ground** on a named airport's taxiways uses local ground conditions even when a wildcard exists. Unknown IDs are retained for later use, skipped during simulation and reported at launch.
