# Windows content installer

Download catalog.xml from the [RC3 Hawaii release](https://github.com/signific999/Sim2027-Content/releases/tag/hawaii-001) into build/ContentPreview. Verify its SHA-256 against the release SHA256SUMS.txt. From the source root run `./installer/build.ps1` with Windows PowerShell. The two executables embed this catalog. Compile only with a trusted catalog, which supplies download locations, file paths and upgrade hashes.

Setup downloads the base packs from Earth Starter and the runtime, editors and carrier from RC3, and the five aircraft and new scenarios from the aircraft release. Hawaii scenery and its four carrier scenarios come from the Hawaii release. Point the first field at a local folder of matching archives for offline installation. Select the tools option when upgrading installed editors. A recognized older file is backed up beside its replacement. Files with unexpected hashes stop the install.
