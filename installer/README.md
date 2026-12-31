# Windows content installer

See [Content Manager](ContentManager.md) for the signed update channel and migration. Builds without a signing certificate are offline previews.

Download catalog.xml from the [Content Manager release](https://github.com/signific999/Sim2027-Content/releases/tag/scout-001) into build/ContentPreview. Verify its SHA-256 against the release SHA256SUMS.txt. From the source root run `./installer/build.ps1` with Windows PowerShell. The two executables embed this catalog. Compile only with a trusted catalog, which supplies download locations, file paths and upgrade hashes.

The Kestrel option adds the compiled rover and vehicle definition. Setup reuses Earth Starter, aircraft, Hawaii and Truman content. RC7 updates the runtime and tools. Reselect all installed options when upgrading. Use vehicle-P38 for the Lightning and venus for the survey pack. Venus selects solar-terrain and orbit automatically. For offline use, select a local directory containing all required ZIPs identified in the catalog. Select the tools pack to upgrade installed editors. Recognized earlier versions are backed up beside their replacements. An unexpected file hash stops installation.

**Moon and Copernicus** - Select Scenery / Moon and Copernicus (4.47 GiB download, 7.94 GiB installed). Select Kestrel and Armored Car + EV with Moon for Copernicus. Select Explorer with Moon for LunarOrbit. The command-line option is `moon`.

**Mars and Jezero** - Select Scenery / Mars and Jezero (3.78 GiB download, 7.94 GiB installed). Select Kestrel with Mars to explore Meridian House in Jezero. Moon and Orbital Atlas are independent options. The command-line option is `mars`.

**Additional solar system surfaces** - Select Solar System / Surfaces to include the Orbital Atlas and 826 MiB of additional terrain. Explore Mercury, Venus, Io, Europa, Enceladus, Ganymede, Callisto, Mimas, Tethys, Dione and Rhea. On Titan, visit the Huygens channel, equatorial dunes and northern shore. Select Armored Car + EV with Surfaces to install the three Titan rover launch scripts. The command-line option is `solar-terrain`.

Use `vehicle-Scout` for the independent Kestrel Scout. Use `vehicle-Raceta` for both Raceta configurations, Scout and cargo exchange. Add `solar-terrain` for Scout on Titan. Both `mercury` and `venus` select `solar-terrain` and `orbit`. Existing graphics settings are retained. Use `--reassess <installation-folder>` to rerun hardware detection.
