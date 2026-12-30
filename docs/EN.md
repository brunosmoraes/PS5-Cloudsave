# PS5 CloudSave · Test build

[Português](../README.md) · [Español](ES.md) · [Download v0.2.0-beta.6](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.6)

CloudSave runs on the console. Choose OneDrive or Google Drive per profile. The built-in dashboard works in English, Brazilian Portuguese and Spanish. It uses your browser language and remembers your selection.

> **Experimental.** On firmware 14.42, beta.5 displayed the Media tile and the TV page with a QR code and access code. The beta.6 connectivity check was tested separately on a PS5. Full authorization and upload tests used simulated data. Game closure detection, account linking and uploads to real accounts still need verification on the console. Keep an independent backup. There is no restore function in this build.

**Already have the Media tile?** Stop the previous service and update only [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSave.elf). Keep the data folder and tile files. See [Credentials](#credentials) if you need help linking an account.

**Start with CloudSave.elf.** The service starts independently of the Media tile. To add the tile, run CloudSaveMedia.elf once. It requests registration of only the CloudSave title. If the system does not provide the single-title function, it reports error 111. After a console restart, launch only the service before opening the tile. CloudSaveCheck.elf only tests notifications.

If you encounter error 111 on firmware 14.42, **CloudSaveMediaRescan.elf** provides an optional system-wide scan when individual title registration is unavailable. This may also register other pending applications. Run it only if you accept that effect. The regular service and single-title installer never request a global scan.

1. Close all games and any previous CloudSave process. Check [SHA-256](../dist/SHA256SUMS) and run CloudSave.elf from your homebrew manager.
2. Open **Media → CloudSave**. Choose **Set up on this screen** or scan the TV QR code. You can also open `http://PS5-IP:7079/` on the same trusted network and select **Show code on PS5**. Enter the three groups of four characters shown on the TV. The code grants access to all profiles and changes on service restart.
3. Select a profile and test a local backup with a small title. Check `/data/CloudSave/local`. The local test needs no account and is never queued for upload.
4. To test cloud backups, configure an OAuth client for your provider, authorize the player's own account and enable uploads. The first activation records the current saves as the baseline.
5. Change a save and fully close the game. By default, the client waits for five seconds without any file changes before copying. Choose 1–120 seconds in settings. Check the uploaded ZIP in the cloud, then repeat without changing the save to check deduplication.

The service checks pending uploads and missed changes after restart. Start it again after reboot. It requires a local IP address. If the console cannot report the running game reliably, backups wait for a safe reading.

## Credentials

> **Local HTTP is unencrypted.** When you use a phone or PC, the access code and app credentials, including the Google client secret, travel over the local network without encryption. Prefer **Set up on this screen** on the PS5. Use a trusted private network. Enter your password only on the official Google or Microsoft website.

1. In **Settings**, choose **Set up Google Drive** or **Set up OneDrive**. Enter the app details below. **Save** checks their format and stores them on the console. You still need to link each player's account.
2. Select the player's profile, choose **Link Google Drive** or **Link OneDrive** and select **Generate code**. The PS5 now contacts the provider for a temporary code.
3. Open the provider's website, enter the temporary code and authorize the account that will receive the saves. The TV access code is only for the CloudSave dashboard.
4. Return to CloudSave, check that the account is linked and enable uploads for the profile. Check that **Automatic backups** is on in **Settings**.

**Personal OneDrive.** In [Microsoft Entra](https://entra.microsoft.com/), register an app supporting personal Microsoft accounts. Under **Authentication**, enable [Allow public client flows](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration#enable-public-client-flow). Add the delegated Microsoft Graph permission `Files.ReadWrite.AppFolder`. From **Overview**, copy only the **Application (client) ID**. CloudSave requests `offline_access` to renew access. No Microsoft client secret is required.

**Google Drive.** In [Google Cloud](https://console.cloud.google.com/), enable the Drive API, configure consent and create an OAuth client for [TVs and Limited Input devices](https://developers.google.com/identity/protocols/oauth2/limited-input-device). In testing mode, add the player's account as a test user. Enter the **OAuth client ID** ending in `.apps.googleusercontent.com` and the **secret from the same client**. An API key starting with `AIza` cannot authorize an account. CloudSave requests `drive.file` and saves backups in **PS5 CloudSave**.

### Check the PS5 connection

In **Settings**, run the connection test. It checks HTTPS from the console without using your account. Success shows that the service responded. You still need to link the account. A DNS answer of `0.0.0.0` gives the PS5 no usable destination. Check DNS filtering for `oauth2.googleapis.com` and `www.googleapis.com` for Google Drive, or `login.microsoftonline.com` and `graph.microsoft.com` for OneDrive. Then repeat the test.

Closing the QR window keeps your request active. Cancel the pending request to edit credentials before the code expires. This does not disconnect a linked account.

### Account linking errors

| When you see the error | What to check |
| --- | --- |
| Saving app details | Check the fields above. Microsoft object and directory IDs can look like the client ID. Copy **Application (client) ID**. |
| Client rejected during code generation or sign-in | Check the Google client type and matching ID and secret. For Microsoft, check personal accounts and public client flows. Use **Edit app** in **Settings** before requesting another code. Editing is available while no profile is linked to that provider. |
| Permission error or access denied | Check app permissions, the account you selected and the Google test user list if applicable. |
| Expired code or too many attempts | Generate a new code if it expired. If asked to slow down, wait a few minutes before trying again. |
| DNS, connection failure or interrupted request | Check the console's internet connection, DNS and network filters. Port 7079 works locally even if the PS5 cannot reach the internet. |
| Time, TLS or certificate error | Check the PS5 date, time, time zone and any HTTPS filters. Keep certificate verification enabled. |

Never forward port 7079 or share `/data/CloudSave/state.json`. OAuth credentials are stored there without encryption at rest. Cloud transfers use HTTPS with certificate verification. Unlinking does not erase previous backups or queued files.

## Diagnostics

Check `http://PS5-IP:7079/health` for version `0.2.0-beta.6`. The service reports `READY` separately from the tile. The `media` field shows `REGISTERED` after successful registration or `PRESENT` for previously registered files. For `ERROR`, report only the numeric `mediaError`. You can still request a notification from your phone, once every 30 seconds. Never share QR codes, access codes, credentials or the state file.
