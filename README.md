# Sim2027

**[Download Sim2027 for Windows x64](https://github.com/signific999/Sim2027-Content/releases/download/rc9-001/Sim2027-Setup.exe)** · [Installation instructions and checksums](https://github.com/signific999/Sim2027-Content)

## RC9 highlights

Select **Cars and Trucks / Vesper GT** in Content Manager. The new rear-wheel-drive coupe adds 38.4 MiB. Try the Alpine Loop in Utah with Earth Starter. [Vesper GT guide](https://signific999.github.io/Sim2027/vesper.html)

- Natural temperature uses historical NOAA climate data. Try WasatchWeather and WasatchTemperature with the F-15D. WorldEditor supports airport surface overrides. Tire sounds respond to wet pavement, slush and snow.
- The F-14B, F-15D and F-16 automatically include the shared aircraft stores package. The P-51 and P-38 add failure scenarios. Select the P-51 for ExpertPilot.
- Updated Raceta, controller setup, Vehicle Editor store previews, WorldEditor, FlightLab and the simulator.

Existing users can close the simulator, open Sim2027-Content.exe, check for updates and choose Install / verify. Previous releases supply unchanged packages.

## RC8 highlights

Choose **Zurich and the Swiss Alps** in Content Manager (3.28 GiB download, 5.06 GiB installed). Restart and select Shared. Try `Run-Sim2027.cmd --earth-renderer shared --entry zurichfield` for an airport panorama. [Swiss starts, coverage and credits](https://github.com/signific999/Sim2027/blob/v2027-rc.9/manuals/user/Switzerland.md) | [Gallery](https://signific999.github.io/Sim2027/gallery.html#switzerland)

The F-14B, F-15D, F-16, P-38 and P-51 each include a practice range scenario. Hawaii adds revised streets and lighting. New vegetation adds ground cover and broadleaf trees. RC8 also updates lunar relief, the simulator, FlightLab and both editors.

Already installed? Close the simulator, open Sim2027-Content.exe, check for updates and select Install / verify. The manager retrieves unchanged packages from earlier releases.

## Drive Kestrel Scout independently

Choose **Cars and Trucks / Kestrel Scout 6x6** in Content Manager 2. The rover adds about 397 KiB to Earth Starter. No carrier or other vehicle is required. This is a separate choice from the larger Kestrel Expedition Rover.

- **Utah** — Open `scripts/launch/Run-Scout-Solo.cmd` or select Scout in Free exploration.
- **Titan** — Also select **Solar System / Surfaces** to add `scripts/launch/Run-Scout-Solo-Titan.cmd`.
- **Carrier operations** — Choose **Fictional / Raceta + Scout rover and cargo pods**. The manager includes Scout automatically and keeps the expedition and pod exchange shortcuts.

Already using Content Manager 1? Open `Sim2027-Content.exe` and check for updates. Allow the manager upgrade, then select Scout and click **Install / verify** for the new shortcuts. [Scout guide](https://signific999.github.io/Sim2027/scout.html).

## Content Manager 2

**Using an older installer without Content Manager?** Download the new setup once. Close the simulator and editors, choose the existing installation folder, confirm the selected packs and click **Install / verify**. This release keeps the RC7 simulator, world renderer, editors and assets. It adds a launcher check and installs `Sim2027-Content.exe` in that folder.

Open **Sim2027-Content.exe** to find new content, verify files or change update preferences. **Run-Sim2027.cmd** starts the simulator and checks in the background once a day by default. Launching the simulator executable directly skips the check. The manager can update itself automatically. Simulator and content downloads require your approval.

**Windows signature notice.** The two installers are signed with the project's self-signed certificate. Windows may report an untrusted publisher. Verify the downloaded setup against the SHA-256 below. You do not need to install the certificate or change Windows trust settings.

```text
fd1e577fdbb0d5b7d38bbc9cf7431b3a55c3e547230d657b49e17bea13fbdfb0  Sim2027-Setup.exe
```

[Manager guide and offline instructions](https://github.com/signific999/Sim2027/blob/v2027-rc.9/installer/ContentManager.md) · [Release files and checksums](https://github.com/signific999/Sim2027-Content/releases/tag/rc9-001)

## Raceta and Scout expedition

Select **Fictional / Raceta + Scout rover and cargo pods** in Setup. This one selection installs the updated Raceta, its Scout carrier configuration, the six-wheel Scout rover and both interchangeable cargo pods. Close the simulator and select your existing installation to upgrade. Reselect all installed options together, including tools.

| Start in `scripts/launch` | What to try |
| --- | --- |
| `Run-Scout-Earth.cmd` | Deploy the lift, roll Scout out and drive on Earth. |
| `Run-Cargo-Exchange.cmd` | Swap the standard freight pod for the loaded Scout pod. |
| `Run-Scout-Titan.cmd` | Add **Solar System / Surfaces** in the same install pass to explore the Titan dunes. |

Open **CARGO** with Ctrl+Shift+9. For a loaded rover, choose **DEPLOY**, wait for the ramp, then choose **ROLL OUT**. A scenario restart resets the exchange. [Deployment and recovery guide](https://github.com/signific999/Sim2027/blob/v2027-rc.7/manuals/developer/Scout.md).

RC7 also updates aircraft cockpits, lighting, both editors and hardware detection. Select F-14B, F-15D and F-16 together for FighterLights. The optional [Mercury surveys](https://github.com/signific999/Sim2027/blob/v2027-rc.7/manuals/developer/MercuryTerrain.md) add 182 MiB of downloads plus any missing Surfaces and Orbital Atlas files.

## Other highlights

**P-38 Lightning** adds a FlightGear twin-engine fighter with 18 liveries. Select **World War II / P-38 Lightning**. [Aircraft credits](https://github.com/signific999/Sim2027/blob/v2027-rc.6/licenses/P38/CREDITS.md) and [editable source](https://github.com/signific999/Sim2027-Content/releases/download/rc6-001/P38-Source.zip).

**Venus surveys** adds 332 MiB of radar imagery, stereo elevation and reconstructed terrain. Setup automatically includes Surfaces and Orbital Atlas. Run `scripts/launch/Run-Venus-Surface.cmd` or add Kestrel for `Run-Kestrel-Venus.cmd` at Venera 13. [Survey credits and coverage](https://github.com/signific999/Sim2027/blob/v2027-rc.6/licenses/Venus.md).

**Carrier and radar flights** bring new F-14B instruments and recorded approaches. Select F-14B, Truman and Hawaii together for `Replay-Truman-Recovery.cmd` in `scripts/launch`. Select F-14B and F-15D for RadarFlight.

Allow 42 GiB free for a full installation, with extra room for backups during upgrades.

## Optional planetary packs

| Choose in Setup | Download | What to try |
| --- | ---: | --- |
| [Orbital Atlas](licenses/OrbitalAtlas.md) | 875 MiB | Run `scripts/launch/Run-Solar-System.cmd`. Page Up and Page Down switch between 16 destinations. |
| [Surfaces](licenses/SolarSurfaces.md) | 826 MiB extra | Setup includes Orbital Atlas automatically. Explore 12 worlds, including [Titan](licenses/Titan.md). |
| [Moon and Copernicus](licenses/Moon.md) | 4.47 GiB | Select Kestrel and Armored Car + EV with Moon for Copernicus. Select Explorer with Moon for LunarOrbit. |
| [Mars and Jezero](licenses/Mars.md) | 3.78 GiB | Select Kestrel with Mars to visit Meridian House in Jezero. |

**Titan terrain** adds about 132 MiB to an existing RC5.3 Surfaces installation. Select Surfaces and Armored Car + EV together for the Huygens, Titan Dunes and Titan Shore scripts in `scripts/launch`. You can also select Kestrel in Free exploration.

Select all prerequisites for a scenario together during Install / verify, including any vehicles you already have. See the [Orbital Atlas guide](manuals/user/OrbitalAtlas.md) and [Moon and Mars guide](manuals/user/PlanetarySites.md).

## Simulator and vehicles

**RC4.3** updates the Great Salt Lake shoreline, adjusts Kestrel suspension for low gravity and adds ten manuals to Setup.

**RC4.2 VR switching** — Press **Ctrl+Tab** during a session to switch between desktop and OpenXR without restarting. If the headset uses a different GPU, start with `--vr`. Close Sim2027 before updating and select your existing installation folder.

**[Fly Hawaii](manuals/user/Hawaii.md)** — Select Scenery / Hawaii in setup. Check Truman and F-14B as well for Truman, TrumanLaunch, MauiCarrier and MauiAirWing. The scenery adds a 1.25 GiB download and uses 2.35 GiB on disk.

Choose **Cars and Trucks / [Kestrel 6×6 Expedition Rover](https://signific999.github.io/Sim2027/kestrel.html)** in Setup. The original Sim2027 rover adds a 362 KiB download. Start Free exploration on Earth to drive it. The lunar and Martian habitat scenarios require separate scenery.

RC4 adds Bavaria Sport, Armored Car with its EV variant, and Raceta. The new vehicles use compiled Sim2027 resources. See [model credits and terms](FLIGHTGEAR.md#separate-vehicle-credits). Select Bavaria, Hawaii and Truman together for TrumanElevator.

Setup also offers the F-14B, F-15D, F-16, P-51 and R44 individually. Select F-14B and USS Harry S. Truman together for the TomcatPacific carrier launch. In the vehicle selector, choose Marine for Truman or Demo Vehicles for Trainer and the six optional samples.

Sim2027 is a Windows x64 simulator for flight, driving, marine operations and planetary exploration. It uses Direct3D 12 for desktop rendering and OpenXR for VR. The repository builds the simulator, FlightLab, VehicleEditor and WorldEditor.

**[Simulator overview](https://signific999.github.io/Sim2027/) | [Vehicle guides](https://signific999.github.io/Sim2027/#fleet) | [Planets and moons](https://signific999.github.io/Sim2027/worlds.html) | [Gallery](https://signific999.github.io/Sim2027/gallery.html) | [Interactive tour](https://signific999.github.io/Sim2027/tour.html)** | [Content Manager downloads](https://github.com/signific999/Sim2027-Content/releases/tag/rc9-001)

**This is the source distribution.** It contains no executable downloads, vehicle packs, recordings or scenery. You can compile and run the simulator and FlightLab command-line startup tests without installing any of those packs. A playable installation requires separate compatible content.

## Build on Windows

Install Visual Studio 2022 with Desktop development with C++, a Windows SDK containing the x64 DirectX Shader Compiler (DXC), CMake 3.24 or newer, and Git if cloning. From the repository root in PowerShell, run

```powershell
.\bootstrap.ps1 -BuildOnly
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

The bootstrap script downloads the pinned x64 OpenXR loader package and Astronomy Engine source into `deps`, checks SHA-256 and extracts the loader. It uses Windows curl and tar. Python is only needed for optional authoring and analysis tools. Their individual data inputs and Python dependencies vary.

## Run with content

Keep the applications in `build/Release` and the accompanying OpenXR loader DLL beside Sim2027.exe. Install compatible content at the project root so that folders such as `data`, `catalog`, `vehicles`, `sounds`, `airports`, `actors` and `scenarios` sit beside this README. Then use the matching launcher from the root.

| Launcher | Purpose |
| --- | --- |
| Run-Sim2027.cmd | Desktop simulator. Add `--vr` for a configured OpenXR headset |
| Run-FlightLab.cmd | Vehicle analysis and regression tools |
| Run-VehicleEditor.cmd | Inspect and edit vehicle definitions |
| Run-WorldEditor.cmd | Edit scenery and scenarios |

Scenario shortcuts and examples in the reference manuals assume the corresponding content is installed. Reconfigure CMake after adding content to register applicable tests. The AH-64 is by request only, pending license confirmation. It is excluded from this distribution.

## Explore the project

- [Simulation and rendering](manuals/developer/Rendering.md) Â· [Weather](manuals/user/Weather.md) Â· [Water](manuals/user/Water.md) Â· [Orbital atlas](manuals/user/OrbitalAtlas.md)
- [Vehicle systems](manuals/vehicles/Vehicles.md) Â· [FlightLab](manuals/user/FlightLab.md) Â· [Vehicle editor](manuals/user/VehicleEditor.md) Â· [World editor](manuals/user/WorldEditor.md)
- [Sound](manuals/developer/Sound.md) Â· [Actors](manuals/reference/Actors.md) Â· [Airport scenery](manuals/user/Airports.md)

## Licensing

Original Sim2027 code is available under [0BSD](LICENSE). The [third-party notices](THIRD_PARTY.md) describe separately licensed components. [FlightGear credits](FLIGHTGEAR.md) identify contributors to content used by the simulator. The code license does not grant rights to separately distributed content.

[Architecture](manuals/developer/Architecture.md) Â· [Contributing](CONTRIBUTING.md)
