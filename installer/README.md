# Windows content installer

Download catalog.xml from the [RC3 release](https://github.com/signific999/Sim2027-Content/releases/tag/earth-002) into build/ContentPreview. Verify its SHA-256 against the release SHA256SUMS.txt. From the source root run `./installer/build.ps1` with Windows PowerShell. The two executables embed this catalog. Compile only with a trusted catalog, which supplies download locations, file paths and upgrade hashes.

Setup downloads the base packs from Earth Starter and the new files from RC3. Point the first field at a local folder of matching archives for offline installation. Select the tools option when upgrading installed editors. A recognized older file is backed up beside its replacement. Files with unexpected hashes stop the install.
