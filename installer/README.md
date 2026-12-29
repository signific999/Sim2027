# Windows content installer

Download catalog.xml from the [RC4.1 Kestrel release](https://github.com/signific999/Sim2027-Content/releases/tag/vehicles-003) into build/ContentPreview. Verify its SHA-256 against the release SHA256SUMS.txt. From the source root run `./installer/build.ps1` with Windows PowerShell. The two executables embed this catalog. Compile only with a trusted catalog, which supplies download locations, file paths and upgrade hashes.

The Kestrel option adds the compiled rover and vehicle definition. Setup reuses Earth Starter, aircraft, Hawaii and Truman content. RC4.1 supplies the runtime and uses the RC4 tools and compiled vehicle resources. For offline use, select a local directory containing all required ZIPs identified in the catalog. Select the tools pack to upgrade installed editors. Known RC2 and RC3 files are backed up beside their replacements. An unexpected file hash stops installation.
