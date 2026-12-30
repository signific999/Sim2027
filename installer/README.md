# Windows content installer

Download catalog.xml from the [RC4.2 VR release](https://github.com/signific999/Sim2027-Content/releases/tag/vr-001) into build/ContentPreview. Verify its SHA-256 against the release SHA256SUMS.txt. From the source root run `./installer/build.ps1` with Windows PowerShell. The two executables embed this catalog. Compile only with a trusted catalog, which supplies download locations, file paths and upgrade hashes.

The Kestrel option adds the compiled rover and vehicle definition. Setup reuses Earth Starter, aircraft, Hawaii and Truman content. RC4.2 supplies the runtime and uses the RC4 tools and compiled vehicle resources. For offline use, select a local directory containing all required ZIPs identified in the catalog. Select the tools pack to upgrade installed editors. Known files from RC2 through RC4.1 are backed up beside their replacements. An unexpected file hash stops installation.
