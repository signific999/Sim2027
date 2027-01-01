# Airport light visibility

The simulator submits runway fixtures and approach aids up to a slant
distance of 32 km from the eye. The shader fades them from 22 to 32 km
(about 12 to 17 nautical miles). Terrain, daylight adaptation, fog, beam
direction and flash phase can reduce the visible distance. The same cutoff
applies to the additive clear-air path and the separate atmospheric pass.
In clear daylight, approach aids stay active and runway edge lamps stay
off. Taxi lights retain their 2.8 km cutoff and signs retain 420 m.

For each airport batch, the CPU computes a conservative distance to the
fixture bounds including approach bars. The CPU allowance of 80 m covers
projection and rounding differences. Keep `runwayLightRange` in
`src/world/airports/fixture_range.h` aligned with `runwayLightFade` in
`shaders/terrain/airfield_lights.hlsli`. The shader evaluates the optical
path to the lamp itself, skipping fixtures outside the beam or range.
The optical intensity and adaptation model is illustrative.

In `Airport.xml`, each `Runway` accepts `Lights="on"` (default) or
`Lights="off"`. The loader rejects other values. Turning lights off omits
the edge, threshold, end and centreline fixtures from that strip. Approach
systems, PAPI, VASI and taxi lights are independent. Closed strips already
omit runway and approach fixtures. Restart the simulator or editor after
changing the definition.

Run `build\Release\Sim2027.exe --airport-test lighting` for the KSLC
16L approach at 19.5 km, beyond the previous cutoff. Each view compares
the same frame with the selected lamps enabled and disabled. The test
records 1440 by 900 RGBA captures in `build/runway-range-*`, checks
daytime approach aids, night runway and approach lights, light haze
and dense fog, and prints individual frame timings for diagnostics.
Run `ResidencyTests` for CPU range boundaries and longitude wrapping.
