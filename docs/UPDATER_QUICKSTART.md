# StereoLab .35.93 — release owner quickstart

Use this guide for .35.93 and later. The older SOFTWARE_UPDATER.md sections describe the earlier development shortcuts and are retained as history.

## One-time setup

1. Create a separate **Cloudflare Pages Direct Upload** project (e.g. `stereolab-releases`, if available). Do not replace the existing community Worker. Run `python tools/release_wizard.py bootstrap` to create a harmless placeholder ZIP, then upload it in Workers & Pages > Create application > Pages > Direct Upload / Drag and drop. Use the production HTTPS URL Cloudflare assigns, not the preview deployment URL. Official guide: https://developers.cloudflare.com/pages/get-started/direct-upload/ .
2. In the MSYS terminal from the StereoLab source root, verify `python --version` (Python 3.9+; 3.10+ recommended) and `openssl version`. If unavailable, install Python and OpenSSL for your PC and ensure the executables are on PATH. Run `python tools/release_wizard.py setup`. Enter your production URL and choose `beta` (or stable). OpenSSL will prompt for a PEM passphrase. The private key is generated locally and never uploaded. Back up the key, passphrase and owner folder in a secure location. Do not share these credentials. This is a signing key, NOT your Cloudflare API token.
3. Compile **after** setup: `make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1`. Manually install the configured `StereoLab.3dsx` at `/3ds/StereoLab/StereoLab.3dsx` on your console. This initial trusted install is necessary. Keep an SD card backup before testing the installer.
4. Publish .35.93 itself as optional to establish the initial signed manifest. Run `python tools/release_wizard.py publish`, choose O, confirm, and enter the signing passphrase. Upload ONLY the resulting `StereoLab-Pages-Deploy.zip` in the dedicated Pages project's **Create a new deployment > Production** screen. Verify `https://YOUR-PRODUCTION-HOST/updates/beta/latest.slu` in a browser (or `stable` if using stable). The manifest should be plain ASCII beginning `SLUPDATE1`. The app will report no newer release for the same version. Never upload the source archive or the whole owner directory.

The helper stores your release-owner data in `~/StereoLab-release-owner/` (the actual path is printed). `site/` is the cumulative public staging tree; the deploy ZIP contains only allowed public assets. Preserve the staging folder and the existing private key. Re-running `setup` restores the original public trust header from saved owner data; do this after replacing the full source checkout or if the header was reset. If you already created a signing key using the older manual guide, use that same key; do not rotate it simply to use the wizard. Keep the original source-generated trust header and existing key backups. Never publish a private key, account token, personal data, or a test fixture.

## Every later software release

Apply the source update, ensure the existing public trust header is retained (run `python tools/release_wizard.py setup` if needed), then compile with the new embedded version. Run `python tools/release_wizard.py publish`. It checks the binary magic, source version and configured origin marker, asks O/R and confirms before signing. The marker check is a stale-build guard, not a substitute for an ARM build or console testing. Upload the resulting ZIP to the same project's production deployment. Keep `site/` between releases: Pages replaces the deployed snapshot rather than merging ZIPs. The tool enforces 1,000 files and 25 MiB per individual asset for dashboard drag-and-drop. If publishing succeeds locally but bundling fails, fix the issue and run `python tools/release_wizard.py bundle` without re-publishing that version. Published versions must increase; do not overwrite versioned binaries.

- Optional: minor UI, performance and feature-tuning updates. The original SLUPDATE1 manifest without a required flag is compatible with older clients.
- Required: major feature or compatibility releases. `required=1` is part of the signed manifest. The client supports this flag beginning in .35.93; older clients reject it. A required label is a warning, not a forced install or an offline/gallery lockout. A future backend protocol compatibility gate would need separate server and client changes. Do not publish a required manifest until intended clients have .35.93 or later.

## Console

On unobstructed Home, after the first few seconds, the app checks for signed updates automatically when the shared network worker is idle, with a ten-minute interval between attempts. Open Inbox. Tap the status light immediately left of the close button (or hold L and press X inside Inbox when a pending light is visible). Yellow = optional; red = required. No light appears when Inbox is closed or when no pending release is known. The popup uses the existing preparing window (no antenna), standard buttons and shared loading bar. Press YES to download, NO to defer, CANCEL/B to request cancellation while transferring. The next confirmation is for installation. Downloads are streamed to SD, bounded and checked against the signed manifest. Installing exits through the existing shutdown/rollback path. Press START on the completion screen and manually relaunch from Homebrew. The rollback shortcut remains L+R+X twice from unobstructed Home; recovery files remain in `/3ds/`. No forced restart or automatic installation.

Network: the 3DS needs Wi-Fi, a correct date/time, and a trusted CA bundle at `sdmc:/config/ssl/cacert.pem` or `sdmc:/3ds/StereoLabNetTest/cacert.pem` as in previous builds. Do not disable HTTPS verification if checking fails. Partial/corrupt staging pairs may require manual archival from `cache/updates/` before retrying, as in .35.92. A staged manifest is rechecked at restart; the executable's bytes are verified again by the installer. If main boot fails, use the independent rollback file or restore with a PC. Actual FAT interruption recovery, HTTPS and UI appearance need hardware verification.

## Content publishing preview

Example:

```sh
python tools/release_wizard.py content --kind expansion --id hearts --version 1.0.0.0.0.1 --package Hearts.zip
```

This signs and includes the asset ZIP in the same cumulative deployment snapshot. `wallpaper`, `expansion` and `dlc` are accepted kinds. The console content catalog, entitlement checks and safe asset extraction/install are not yet implemented. Static URLs are public, including the beta channel. Separate access control/private distribution is future work. A native wallpaper renderer still requires a software update; don't put executable code into a content package.

## .35.94 incremental binary updates

The publisher automatically tries bounded copy/literal patches against the two most recent versioned 3DSX files in the local staging channel. Patches are included only when less than 85% of the full executable size. Full executable and the existing signed manifest are always retained. No signing key rotation or hosting changes are needed. The .35.93 client ignores patches and downloads the entire .35.94 executable. .35.94 and newer clients try the version-specific patch first; invalid, missing or mismatched patches automatically fall back to the full executable unless cancelled. Patch commands are untrusted, bounded, and reconstruct a separate file; the exact size and signed target SHA-256 must match before staging. The normal shutdown-time installer re-verifies the executable. Progress may show Preparing during patch reconstruction.

For the first OTA test, keep the configured .35.93 on the console, apply .35.94 incremental source on PC, run setup to restore the existing trust header if necessary, compile, publish as optional, then upload the cumulative ZIP to production. The old .35.93 still displays the update light beside Home Inbox; use that light or L+R+Y to check/download. After confirmation, press START at the completion screen and manually relaunch .35.94. The new light is only visible inside Inbox. Keep a backup of the SD card and the known-good .35.93 executable. Do not copy .35.94 to the card manually before the OTA test.

## .35.96 — dismissible Home reminder and OTA test

Home shows a yellow/red reminder only for a known pending signed release. Tap it and decline with NO or B to hide that reminder for the rest of the session. Inbox retains its pending light; a newer release or newly staged executable can show a new reminder. No green or gray light.

On PC, keep the same owner directory and signing key. `python tools/release_wizard.py setup` restores public trust from the saved owner configuration; `python tools/release_wizard.py doctor` checks the compiled version, URL and trusted public key against the owner without publishing. If the old .35.95 publisher failed, first restore its trust and compile/install that configured build (and publish it if not already published). Keep that executable on the console while compiling .35.96 on PC. A published base enables the publisher to try a delta; an absent or nonmatching base falls back to the complete executable.

Patch transfers show bytes received; reconstruction and full downloads show byte-based percentages. Wallpaper updates remain frozen during the worker's download and reconstruction. Inspect `cache/updates/last-download.txt` if a transfer fails.

## .35.97 and newer

See `README_v15933597_UPDATER_SOCIAL.txt` for rollback migration, staged
installation progress, patch-size preflight and beta tester access. Publish
.97 as Optional to preserve compatibility with .96. Later, use B for tester
releases only after .97 and the updated Community Worker are deployed.
`inventory` and `prune` preview obsolete software assets; `prune --apply`
archives them and rebuilds the deployment ZIP. Publishing automatically archives
obsolete software assets. The `archive` folder belongs in your private owner
backup, never in the public ZIP.
