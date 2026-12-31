# FlightGear credits

Thank you to the [FlightGear project](https://www.flightgear.org/), its aircraft maintainers, artists, sound contributors and data authors. Sim2027 uses separately installed models adapted through the legacy PCFS project, including format conversion, material work, tuning and integration. Sim2027 is an independent project.

This repository contains source code and documentation only. The credits below identify upstream projects and evidence for the separate content packs. Aircraft-level author lists can include contributors whose individual files are absent from a given pack.

## RC6 aircraft and audio

The project owner identifies the P-38 Lightning as a FlightGear adaptation. Credit to Emmanuel Baranger and FlightGear contributors, [Lockheed-P38 project](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/Lockheed-P38/). See the [GPL v2 notice](licenses/FlightGear/Lockheed-P38_COPYING.txt). The exact imported revision is unknown. Sim2027 changes include the native aircraft definition, cockpit, gear and gauges, stereo views, normal maps, livery mapping and material finishes. No endorsement is implied.

Download [P-38 editable inputs](https://github.com/signific999/Sim2027-Content/releases/download/rc6-001/P38-Source.zip). The archive includes the flight definition, editable models, paint inputs, runtime data, processing scripts and upstream notices. RC6 also updates definitions for the five earlier aircraft and Truman. Use their RC6 source archives alongside the original attribution records below.

The new piston sounds and turbine shutdown use FlightGear base data with FGData notices. R44 six.wav is adapted from JLWSound, and Raceta exhaust.wav from qubodup, both CC0. F110 start.wav is a starter proxy from the project owner's legacy recording. See sounds/*/Source.txt in an installation for links, modifications and credits.

## RC3 aircraft

Install the [five aircraft packs](https://github.com/signific999/Sim2027-Content/releases/tag/aircraft-001) individually. Each has a source archive with the distributed definitions, models, textures, audio and available authoring inputs. The original project owner confirms FlightGear lineage for all five. Upstream comparisons establish partial matches. Exact source revisions for some models, airfoils and thrust tables remain unidentified. Legacy Blender projects may predate the final FBX edits. P-51 includes editable FBX and livery scripts.

[F14B source](https://github.com/signific999/Sim2027-Content/releases/download/rc7-001/F14B-Source.zip) · [F15D source](https://github.com/signific999/Sim2027-Content/releases/download/rc7-001/F15D-Source.zip) · [F16 source](https://github.com/signific999/Sim2027-Content/releases/download/rc7-001/F16-Source.zip) · [P51 source](https://github.com/signific999/Sim2027-Content/releases/download/rc6-001/P51-Source.zip) · [R44 source](https://github.com/signific999/Sim2027-Content/releases/download/rc6-001/R44-Source.zip)

## Upstream projects

The following references use [FGAddon](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/) listings observed at revision 22033. Links point to the live upstream tree.

| Project | Credits from upstream metadata | Connection to Sim2027 |
| --- | --- | --- |
| [F-15](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/F-15/f15-common.xml) | Richard Harrison, Enrique Laso, Nikolai V. Chr., Joshua Davidson | F-15D exterior, cockpit and textures |
| [F-14B](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/f-14b/f-14-common.xml) | Richard Harrison, Enrique Laso, Alexis Bory, Nikolai V. Chr. | Exterior model and shared texture evidence |
| [F-16](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/f16/) | Erik Hofman and [the full F-16 contributor list](licenses/FlightGear/f16_authors.txt) | Geometry, textures and shared fighter audio |
| [P-51D](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/p51d/p51d-jsbsim-set.xml) | Jim Wilson, Jon Berndt, Hal V. Engel and onox | Exterior, cockpit and instrument textures |
| [R44](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/R44/clipper-set.xml) | Emmanuel Baranger, Guillaume Bacon and paju1986 | Creator-reported lineage. Exact variant remains unverified |
| [A-10](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/A-10/A-10-set.xml) | Lee Elliott, Alexis Bory and David Bastien | Shared textures also found in the F-15D |
| [BO 105](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/bo105/bo105-set.xml) | Melchior Franz and Maik Justus | R44 rotor and starter samples |
| [Lockheed P-38](https://svn.code.sf.net/p/flightgear/fgaddon/trunk/Aircraft/Lockheed-P38/p38-set.xml) | Emmanuel Baranger | P-51 propeller sample |

FlightGear base data 2020.3.18, `Models/Geometry/Nimitz/truman.xml`, lists Vivian Meazza, Alexis Bory and Michael Habarta. It credits karla for the original model, Michael Habarta for additional modeling and animation, and Thorsten Renk for integration. The note mentions permission for FlightGear use. The separate RC3 carrier package includes the GPL v2 text, credits, and [editable project and export scripts](https://github.com/signific999/Sim2027-Content/releases/download/rc6-001/Truman-Source.zip).

The creator reports FlightGear origins for Kestrel. Exact package, author and license details remain under review. The AH-64 remains excluded.

## Separate vehicle credits

The following records supersede the earlier FlightGear model attribution. FlightGear credits for individual sounds still apply.

- Raceta adapts [spaceship](https://www.cgtrader.com/free-3d-models/space/spaceship/spaceship-960f5f3f-3da4-46a3-bd2d-36240b0d36e4) by robingoh1983 (CGTrader 3434327, December 7, 2021).
- ArmoredCar and its electric variant adapt [armoured car](https://www.cgtrader.com/free-3d-models/military/military-vehicle/armoured-car-ec001508-9445-446f-ad11-94812105e226) by robingoh1983 (CGTrader 3427409, December 4, 2021).
- Bavaria Sport adapts Bavaria_Sport-3 by FANNC from [PolyDrive - FREE](https://assetstore.unity.com/packages/3d/vehicles/land/polydrive-free-379130).

The two CGTrader models are covered by the [Royalty Free License, No AI](https://www.cgtrader.com/pages/terms-and-conditions). Bavaria is covered by the [Unity Asset Store EULA](https://unity.com/legal/as-terms). The compiled resources are for use inside Sim2027 only. The simulator code license does not license these assets for extraction, reuse, redistribution as standalone art, or machine learning.

The Corvette model is excluded pending confirmation of its original source and redistribution rights.

## Recording matches

The following filenames were matched by SHA-256. Shared copies do not establish the first author of a recording.

- F-16 Sounds/engine-int.wav is used by F-14B, F-15D and F-16. Sounds/turbojet_fan.wav is used by F-15D and F-16.
- BO 105 Sounds/rotor.wav and Sounds/starter_loop.wav are used by R44. The starter also matches FlightGear base data.
- Lockheed P-38 Sounds/propeller.wav is used by P-51.
- Base data Sounds/wind.wav is used by F-14B, F-15D, F-16 and Raceta.

## License records

[FlightGear's contribution policy](https://www.flightgear.org/about/policy/) describes FGAddon licensing and attribution. The original package and file notices determine applicable terms. The following GPL version 2 texts and credits are retained as references for separate content.

- [FlightGear base data authors](licenses/FlightGear/FGData-AUTHORS.txt) and [COPYING](licenses/FlightGear/FGData-COPYING.txt)
- [F-16 LICENSE](licenses/FlightGear/f16_LICENSE.txt)
- [BO 105 COPYING](licenses/FlightGear/bo105_COPYING.txt)
- [Lockheed P-38 COPYING](licenses/FlightGear/Lockheed-P38_COPYING.txt)

For a GPL-covered content release, retain the applicable notices, document modifications and dates, and provide corresponding editable sources and relevant export scripts under the applicable terms. The [Sim2027 code license](LICENSE) applies only to original project code.

## RC7 expedition and aircraft updates

Raceta retains the separate CGTrader terms above, including when equipped with the Scout pod. The Scout rover is a Sim2027 design based on the Kestrel drivetrain. RC7 updates the F-14B, F-15D and F-16 cockpits, exterior materials and lighting. Updated sources are linked above.
