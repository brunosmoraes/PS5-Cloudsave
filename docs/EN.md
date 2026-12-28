# PS5 CloudSave · Test build

[Português](../README.md) · [Español](ES.md) · [Download v0.2.0-beta.5](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.5)

CloudSave runs on the console. Choose OneDrive or Google Drive per profile. The built-in dashboard works in English, Brazilian Portuguese and Spanish. It uses your browser language and remembers your selection.

> **Experimental.** The ELF and simulated flows have been tested locally. Hardware behavior on firmware 14.42 and uploads to real accounts are unverified. Keep an independent backup. There is no restore function in this build.

**Start with CloudSave.elf.** The service starts independently of the Media tile. To add the tile, run CloudSaveMedia.elf once. It requests registration of only the CloudSave title. If the system does not provide the single-title function, it reports error 111. After a console restart, launch only the service before opening the tile. CloudSaveCheck.elf only tests notifications.

If you encounter error 111 on firmware 14.42, **CloudSaveMediaRescan.elf** provides an optional system-wide scan when individual title registration is unavailable. This may also register other pending applications. Run it only if you accept that effect. The regular service and single-title installer never request a global scan.

1. Close all games and any previous CloudSave process. Check [SHA-256](../dist/SHA256SUMS) and run CloudSave.elf from your homebrew manager.
2. Open **Media → CloudSave**. Choose **Set up on this screen** or scan the TV QR code. You can also open `http://PS5-IP:7079/` on the same trusted network and select **Show code on PS5**. Enter the three groups of four characters from the PS5 notification. The code grants access to all profiles and changes on service restart.
3. Select a profile and test a local backup with a small title. Check `/data/CloudSave/local`. The local test needs no account and is never queued for upload.
4. To test cloud backups, configure an OAuth client for your provider, authorize the player's own account and enable uploads. The first activation records the current saves as the baseline.
5. Change a save and fully close the game. By default, the client waits for five seconds without any file changes before copying. Choose 1–120 seconds in settings. Check the uploaded ZIP in the cloud, then repeat without changing the save to check deduplication.

The service checks pending uploads and missed changes after restart. Start it again after reboot. It requires a local IP address. If the console cannot report the running game reliably, backups wait for a safe reading.

## Credentials

For personal OneDrive, register an app supporting personal accounts, enable [public client flows](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration) and add the delegated Microsoft Graph permission `Files.ReadWrite.AppFolder`. Enter only the public client ID.

For Google Drive, enable the Drive API, configure consent and register a [TV and limited-input device client](https://developers.google.com/identity/protocols/oauth2/limited-input-device) with `drive.file`. Add your test account if required. Enter that dedicated client ID and secret, preferably directly on the PS5. Google backups appear in **PS5 CloudSave**.

Use a trusted network. Local HTTP is unencrypted. Never forward port 7079 or share `/data/CloudSave/state.json`. OAuth credentials are stored there without encryption at rest. Cloud transfers use HTTPS. Unlinking does not erase previous backups or queued files.

## Diagnostics

Check `http://PS5-IP:7079/health` for version `0.2.0-beta.5`. The service reports `READY` separately from the tile. The `media` field shows `REGISTERED` after successful registration or `PRESENT` for previously registered files. For `ERROR`, report only the numeric `mediaError`. You can still request a notification from your phone, once every 30 seconds. Never share the QR code, session code or state file.
