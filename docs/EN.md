# PS5 CloudSave · Test build

[Português](../README.md) · [Español](ES.md) · [Download v0.2.0-beta.3](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.3)

CloudSave runs on the console. Choose OneDrive or Google Drive per profile. The built-in dashboard works in English, Brazilian Portuguese and Spanish. It uses your browser language and remembers your selection.

> **Experimental.** The ELF and simulated flows have been tested locally. Hardware behavior on firmware 14.42 and uploads to real accounts are unverified. Keep an independent backup. There is no restore function in this build.

If the previous build failed to start, run **CloudSaveCheck.elf** first with notifications enabled. It should show `CloudSave Check 3 OK` and exit. This optional check does not open port 7079 or access saves. Start **CloudSave.elf** separately for the dashboard.

1. Close any games, verify the [checksum](../dist/SHA256SUMS) and open CloudSave.elf using your existing homebrew manager.
2. Scan the TV QR code or open `http://PS5-IP:7079` on the same trusted network and enter the 12-character code from the PS5 notification. The code grants access to all profiles and changes on restart.
3. Select a profile and test a local backup with a small title. Check `/data/CloudSave/local`. The local test needs no account and is never queued for upload.
4. To test cloud backups, configure an OAuth client for your provider, authorize the player's own account and enable uploads. The first activation records the current saves as the baseline.
5. Change a save and fully close the game. By default, the client waits for five seconds without any file changes before copying. Choose 1–120 seconds in settings. Check the uploaded ZIP in the cloud, then repeat without changing the save to check deduplication.

The service checks pending uploads and missed changes after restart. Start it again after reboot. It requires a local IP address. If the console cannot report the running game reliably, backups wait for a safe reading.

## Credentials

For personal OneDrive, register an app supporting personal accounts, enable [public client flows](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration) and add the delegated Microsoft Graph permission `Files.ReadWrite.AppFolder`. Enter only the public client ID.

For Google Drive, enable the Drive API, configure consent and register a [TV and limited-input device client](https://developers.google.com/identity/protocols/oauth2/limited-input-device) with `drive.file`. Add your test account if required. Enter that dedicated client ID and secret, preferably directly on the PS5. Google backups appear in **PS5 CloudSave**.

Use a trusted network. Local HTTP is unencrypted. Never forward port 7079 or share `/data/CloudSave/state.json`. OAuth credentials are stored there without encryption at rest. Cloud transfers use HTTPS. Unlinking does not erase previous backups or queued files.

## Connection refused

Look for the `CloudSave beta 3 - Starting / Iniciando` notification. Open `http://PS5-IP:7079/health`. If it reports `READY`, return to the main page and pair. If unreachable, check `/data/CloudSave/startup.log`. Share only the stage and numeric error, never the pairing code or state file.
