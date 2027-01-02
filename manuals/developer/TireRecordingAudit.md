# Wet and winter tire recordings

The audition reel includes candidates beyond the five selected runtime recordings. All seven selected Freesound recordings were marked [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) on their individual pages. These edits use HQ MP3 previews, converted to 48 kHz mono 16-bit PCM, high-pass filtered twice at the listed Hz, low-pass filtered at 13 kHz and level matched with peak protection. The comparison plays each loop three times. No synthetic sound was added.

| Reel start (s) | Clip | Source and excerpt (s) | Hz | Assessment |
|---|---|---|---|---|
| 0.00 | 01 Wet brake | [Ermens](https://freesound.org/people/Ermens/sounds/199525/) 10.86–12.58 | 230 | Strong short brake chirp trailing into hiss. Phone recording. |
| 2.32 | 02 Wet scrub | [Ermens](https://freesound.org/people/Ermens/sounds/199525/) 3.80–5.13 | 360 | Rougher braking onset. Some engine coloration. |
| 4.25 | 03 Spray loop | [Breviceps](https://freesound.org/people/Breviceps/sounds/462862/) 0.58–2.12 | 1650 | Thin high-speed spray layer. 230 ms crossfade. Residual sweep. |
| 8.78 | 04 Puddle | [TRP](https://freesound.org/people/TRP/sounds/616807/) 25.31–27.95 | 470 | Distinct splash sequence, use as a single event. |
| 12.02 | 05 Slush | [icemonkey67](https://freesound.org/people/icemonkey67/sounds/886791/) 1.03–3.98 | 180 | Strongest slush pass, some vehicle noise. |
| 15.57 | 06 Slush loop | [icemonkey67](https://freesound.org/people/icemonkey67/sounds/886792/) 1.81–3.54 | 620 | 270 ms crossfade. Obvious repeated surge, hold back from continuous use. |
| 20.55 | 07 Snow crunch | [kyles](https://freesound.org/people/kyles/sounds/450715/) 4.34–8.38 | 220 | Coarse rolling crunch with audible departure. |
| 25.19 | 08 Ice crackle | [dunebuggy](https://freesound.org/people/dunebuggy/sounds/71099/) 3.97–6.07 | 160 | Short discrete cracks, useful at low speed. |

Also auditioned Freesound 713619 and 886788–886790, 886793. Wind, engine noise or passing motion limited their usefulness.

## Significant gaps

- No isolated wet lateral slide, sustained locked-wheel skid or driven wheelspin. Both brake clips come from the same wet stop recording. Repeating either would retrigger the braking onset.
- No steady wheel-well or cabin recordings at multiple speeds. The spray loop lacks low-frequency road noise. Both loop trials use level smoothing and equal-power crossfades, but the passing vehicles remain audible.
- No steady packed snow rolling, snow skid or slush wheelspin. The winter clips capture passing vehicles or isolated crunches.
- The renderer's cosmetic pools do not currently provide a wheel-contact splash trigger. General pavement wetness alone cannot identify discrete puddle impacts.

## Runtime selection

The tire bank loads 01 and 02 as wet brake onsets (above and below approximately 14.4 m/s respectively), 03 as the speed-dependent spray loop, and shortened 05 and 07 as slush and snow entry sounds. Clips 04, 06 and 08 remain audition-only. See sounds/Tires/Source.txt for the exact edits.

On Earth pavement the solver passes each loaded wheel's wetness and snow cover to the mixer after local fade, snowline, melt and plowing. Rolling levels use the wheel's share of the vehicle, load and motion. Exposed wet pavement produces spray. Wet snow contributes slush, and the remaining snow contributes crunch. Separate attack and release thresholds prevent repeating the one-shots under continuous contact. The dry spin, slide and scrub layers retain up to 18% at full wetness and 4% on full dry snow, applied per contact before mixing. Marine immersion stays independent.

Run Sim2027.exe --tire-test with an unused WAV path to append four matched three-second mixer examples after the original 40 seconds of driving. The order is dry, wet, snow and slush. These controlled samples use one representative contact with a braking interval.
