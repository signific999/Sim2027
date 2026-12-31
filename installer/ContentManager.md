# Sim2027 Content Manager

## Standalone Scout

Select `vehicle-Scout` to drive Kestrel Scout independently. The `vehicle-Raceta` option declares `requires="vehicle-Scout"` to include it automatically. Both choices support the solo start. In the public catalog, add `solar-terrain` to enable the solo Titan start. The original expedition and exchange scripts require Raceta. The manager resolves comma-separated prerequisite option IDs before selecting conditional scenario packs.

## Player workflow

For a pre-manager installation, close the simulator and editors, download the new setup once and choose the existing installation directory. Confirm the installed options and use **Install / verify**. Existing packages initially show **Verify existing**. Setup checks their files before writing a receipt. Modified files stop installation, recognized prior files receive adjacent backups, and unchecking an option leaves it in place.

Open **Sim2027-Content.exe** in the install folder to manage packs. The size next to an option is its full compressed size. The summary covers the entire selection with dependencies. Only packages with missing or recognized outdated files need to transfer. Current means the recorded package version matches and its files have the expected sizes. Install / verify also checks their hashes.

**Run-Sim2027.cmd** starts the simulator immediately and requests a background check at most once per day after a successful check. Starting the native EXE directly bypasses that notification. When notified you can open the manager or dismiss the reminder. Close the simulator before installing. Only the manager can update automatically. All game and content changes require Install / verify or an explicit CLI installation.

- **Check automatically** checks on manager startup and enables launcher checks.
- **Notify at launch** shows new packages, changed installed content and applicable scenarios.
- **Auto-update manager** downloads the signed release's verified setup when a newer manager is available. Disable it for manual approval. An already verified manager can still run from cache.
- **Check for updates** refreshes on demand. Launch with `--offline` to skip automatic network checks and choose a local pack directory for installation. Keep original pack filenames, including reused packs from older releases.

Preferences, verified feeds and downloaded manager versions live per Windows user and signing key under `%LOCALAPPDATA%\Sim2027\channels`. The installation receipt is `.sim2027-content/installed.xml`. The manager uses these local records. It sends no inventory to the publisher. Updates use HTTPS GitHub downloads. A network failure leaves the last trusted catalog available. Keep the installed bootstrap in place.

## Production signing identity

The published public certificate is [Sim2027-Release.cer](Sim2027-Release.cer). Its SHA-256 is `3575B6149B69FED38F40EBB8B471F3D7C980164606EECC1E1D53951398B3B4CD`. Both Windows installers carry the project signature. The certificate is self-signed. Leave the Windows root store unchanged. Compare the first download with the published SHA-256. After installation the manager verifies each release using the embedded public key.

Release manager-001 uses sequence 1 and manager version 1. Release scout-001 uses sequence 2 and manager version 2. Use sequence 3 or higher next. Verify a release offline with `Sim2027-Setup-CLI.exe --verify-feed Sim2027-Update.dat` in the folder with both installers. Keep all previous asset releases available.

## Publisher workflow

Run from the checkout root on Windows. Use `python installer/test_manager.py` for a disposable offline test channel. Test signing keys are ephemeral. Never ship test builds. Building with `installer/build.ps1` and no certificate makes an offline preview with no update feed.

For recovery, use the Windows current-user certificate manager (certmgr.msc). In Personal > Certificates, locate Sim2027 Content Manager Release Signing and confirm the thumbprint `307FCA6CB1A88D766BC471E564E8FAEBDD3EDA25`. Use All Tasks > Export, include the private key in an encrypted PFX, choose a strong unique password privately, and retain the original key in the store. Keep the backup outside the repository on protected offline storage, with the password separate. The public .cer alone cannot sign a release.

For the initial migration, start with a trusted copy of the released catalog and SHA256SUMS.txt. Stage into a **new** directory. Use a dedicated RSA signing certificate (at least 3072 bits) with an accessible private key in CurrentUser/My. Keep the key private and backed up securely. Do not commit a private key, certificate export or credentials. Retain the same signing key across releases. A change of trust key requires manual installation of a new trusted bootstrap.

```powershell
python installer/manager_release.py build/rc7-001 build/manager-candidate --tag manager-001 --sequence 1 --manager-version 1 --certificate $thumbprint
```

The migration stages a new launcher ZIP and preserves the previous pack sources. For later releases build the complete updated catalog, include the current Run-Sim2027.cmd and recognized previous hashes, then run the managed build script.

```powershell
.\installer\build.ps1 -dir build\candidate -Sequence 2 -ManagerVersion 1 -CertificateThumbprint $thumbprint
```

Raise Sequence for **every** release. Raise ManagerVersion whenever manager code or required catalog features change. Never reuse one sequence for different signed data. The publisher signs an envelope containing the catalog, sequence, manager version and SHA-256 of the GUI setup. The stable feed URL is `https://github.com/signific999/Sim2027-Content/releases/latest/download/Sim2027-Update.dat`. Each catalog points at its own immutable release URL. Use the managed build script for future releases. Historical standalone compilation of Setup.cs produces the legacy installer.

Before publication, check both installer binaries, the new packs, catalog.xml and Sim2027-Update.dat against SHA256SUMS.txt. Generate fresh checksums after signing. Test a clean and an upgraded install, the optional scenarios and an offline verify. Upload the two setup binaries, catalog, update envelope, checksums and new packs together to a draft. Keep prior release assets accessible. Exclude channel.xml, which is embedded. Publish as latest only once the files match. Verify the public latest endpoint and run:

```powershell
.\Sim2027-Setup-CLI.exe --check "D:\Games\Sim2027"
.\Sim2027-Setup-CLI.exe --install "D:\OfflinePacks" "D:\Games\Sim2027" vehicle-Raceta solar-terrain
```

The CLI check refreshes the shared signed cache and reports changes without installing. The CLI install uses the embedded or cached catalog. Use the current CLI if a manager upgrade is required. The GUI handles manager handoff. The original downloaded setup is the initial trust anchor. Verify that download independently. The build signs both Windows executables before signing the catalog and installer digest. Verify the certificate and feed before publication.

## Recovery

A newer signed manager runs from a separate hash-named file. The old bootstrap remains available until a successful install using the newer manager. A bad signature, conflicting release, older sequence or bad manager hash blocks adoption. If setup is interrupted, rerun Install / verify. Each replaced file has a backup, but the whole installation is not a single atomic transaction. For manual recovery, preserve the failed install and its receipt, then restore a known-good backup as a unit.
