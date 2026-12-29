# License boundaries and third-party notices

The [Zero-Clause BSD license](LICENSE) applies to original Sim2027 source. Existing copyright notices and licenses govern third-party contributions, including adaptations. The original code grant does not relicense artwork, recordings, maps, aircraft definitions or other data.

| Component | Where it is used | License and notices |
| --- | --- | --- |
| [ufbx](https://github.com/ufbx/ufbx) | FBX reader compiled into SimulationEngine | [Upstream dual license](third_party/ufbx/LICENSE), MIT or public-domain alternative |
| [HeliSharp](https://github.com/minsulander/helisharp) | Rotor calculations adapted through PCFS into C++ in third_party/helisharp | [Apache 2.0](third_party/helisharp/LICENSE), changes described in the files and [NOTICE.txt](NOTICE.txt) |
| [Khronos OpenXR loader 1.1.65](https://github.com/KhronosGroup/OpenXR-SDK-Source/releases/tag/release-1.1.65) | Downloaded by bootstrap, DLL copied beside the simulator | MIT notice in [NOTICE.txt](NOTICE.txt) |
| [Astronomy Engine 2.1.19](https://github.com/cosinekitty/astronomy/tree/v2.1.19/source/c) | Downloaded C source compiled into VehicleRendering | MIT notice for Don Cross in [NOTICE.txt](NOTICE.txt) |

Keep the applicable notices, copyright statements and license texts with downstream distributions. Windows, Visual Studio and SDK components are provided separately by Microsoft.

## Content references

No FlightGear model, sound recording or scenery pack is included. The following records document sources used with separately installed content. They do not grant a blanket license for those files.

- [FlightGear aircraft, ship and recording credits](FLIGHTGEAR.md)
- [Airport databases and OSM attribution](licenses/airports-NOTICE.md) and [HYG star catalog](licenses/catalog-NOTICE.md)
- [Terrain, imagery and water credits](NOTICE.txt) and [orbital textures](manuals/user/OrbitalAtlas.md)
- [Legacy recordings](licenses/LegacyRecordings.txt) and [additional recording credits](licenses/audio/)

Paths in imported notices refer to the original content layout. Each content release needs its own applicable attribution, license terms and editable sources where required.
