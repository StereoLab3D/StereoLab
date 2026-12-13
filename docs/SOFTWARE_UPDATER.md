# Current setup: .35.93

Use [UPDATER_QUICKSTART.md](UPDATER_QUICKSTART.md) for the current dashboard ZIP workflow and new Inbox status light. The older phase documentation below is historical.

# Software updater — phase 1 (.35.91)

This version checks a signed release manifest and downloads a verified **full
3DSX** into a separate staging directory. It does not replace the running
binary, reboot, auto-install, migrate settings or deploy a server. A missing
release origin or pinned public key disables checking by design. The existing
community status endpoint is independent from this software version check.

## Release owner setup (desktop)

The tool requires Python 3 and OpenSSL. Generate a production key once in a
private location outside the source checkout and all web/SD directories:

```sh
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -aes-256-cbc -out /private/location/stereolab-release.pem
openssl pkey -in /private/location/stereolab-release.pem -pubout -out /private/location/stereolab-release-public.pem
```

Choose an HTTPS static origin that you control. The following URL is a
placeholder, not an existing StereoLab endpoint. From the source root:

```sh
python tools/updater_release.py configure --public-key /private/location/stereolab-release-public.pem --origin https://YOUR-RELEASE-HOST/ --channel beta
make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1
```

This creates `source/slupdate_trust.h` with the public key only. Keep a copy of
this configured header when applying later source patches. The first trusted
client must be installed manually. Protect and back up the signing key; never
upload it to the release server or embed it in a build. `stable` and `beta`
are separate compiled channels, signed into the manifest. This is not private
beta access control: a public static host is publicly readable. Authenticated
private distribution and key rotation are later work.

For a subsequent, actually compiled release (example version .35.92):

```sh
python tools/updater_release.py publish --version 1.5.9.3.35.92 --image StereoLab.3dsx --private-key /private/location/stereolab-release.pem --public-key /private/location/stereolab-release-public.pem --output release-site --channel beta
```

Upload `release-site/updates/beta/1.5.9.3.35.92.3dsx` first, then
`release-site/updates/beta/latest.slu` last. Serve both at the configured origin,
without redirects. Avoid caching `latest.slu` for long periods. Do not replace
an already published versioned binary. The desktop publisher verifies the
signed manifest against the copied image before exposing it in the output
folder. It does not compile the binary or upload to a server. Ensure that the
binary's actual embedded version matches the declared version before signing.

## Console test

- On ordinary Home (no popup), hold L + R and press Y to check.
- If a signed newer release is found, repeat L + R + Y to download it.
- L + R + B on Home requests cancellation. Network cancellation is cooperative.
- Status uses existing notification ribbons. The network worker is shared with
  community requests; no parallel SOC/curl initialization or community tokens
  are used by updater requests. The existing trusted CA bundle is required.
- Verified files are staged in `/3ds/StereoLab/cache/updates/candidate.3dsx`
  and `candidate.slu`. A previous candidate must be archived manually first;
  no verified candidate is automatically overwritten. Interrupted `.part`
  files can be replaced on a later attempt. If power loss leaves an incomplete
  final pair, archive it and retry. There is no automatic installation.
- Unconfigured builds report `Updater not configured` and make no update request.

## Security boundary

Canonical ASCII manifest: `SLUPDATE1`, channel, six numeric version components,
exact image byte count, SHA-256, and RSA PKCS#1 v1.5 SHA-256 signature (hex).
The signature covers all fields before the signature line. The client accepts
only the pinned key and matching channel. Malformed, same-version and older
releases cannot be staged. No server-supplied URLs or filesystem paths are
accepted. The binary is streamed to disk under a 32 MiB bound and checked for
length, digest and 3DSX magic. HTTPS verification is not disabled. A signature
validates provenance/integrity, not application correctness. The updater does
not assert that the downloaded binary will boot. The eventual installer must
reverify both files from SD immediately before use, preserve a known-good
binary, handle power loss and test rollback with the actual Homebrew Launcher.
This version cannot guarantee rollback because it deliberately never installs.

Desktop tests cover C parser, RSA manifest signing, malformed inputs, wrong
keys, channel tampering, version ordering, streaming with offline transport,
truncated/oversized/corrupted images, HTTP errors, cancellation and refusal to
overwrite existing candidates. The desktop crypto shims use OpenSSL; actual
3DS mbedTLS integration, TLS connections and SD behavior need ARM/hardware tests.

## Phase 2 (.35.92): installation and a single dashboard ZIP

The prior phase-1 limitations above describe .35.91. In .35.92, staged
software can be installed on explicit request; the full executable remains
our fallback. This is not an automatic reboot or delta patch system.

### One-time setup

Use a dedicated **Cloudflare Pages Direct Upload** project for releases. Do not
replace your existing community Worker with this static site. In Cloudflare's
Workers & Pages dashboard, create a Pages project using direct upload and
choose its HTTPS origin for the `configure` command above. Install a trusted
.35.92 build manually once, in `/3ds/StereoLab/StereoLab.3dsx`. Keep the public
trust header when applying future source ZIPs; the private signing key remains
outside the project, SD card, and all published folders. Do not publish test
keys. A source archive is not an update package.

### Each software release

Compile the new release with its correct embedded version, then run (Python
3.9+ and OpenSSL on desktop; replace paths with yours):

```sh
python tools/pages_release.py software --version 1.5.9.3.35.93 --image StereoLab.3dsx --private-key /private/location/stereolab-release.pem --public-key /private/location/stereolab-release-public.pem --channel beta --site /public-staging/stereolab-releases --zip StereoLab-Pages-Deploy.zip
```

Drag **StereoLab-Pages-Deploy.zip** into your dedicated Pages project's new
production deployment in the dashboard. This ZIP is a complete site snapshot,
not a source ZIP and not an incremental upload. Preserve the local staging
folder across publications so previous releases, the other channel, and content
files are not lost when deploying a new snapshot. Do not put unrelated files or
private keys there. The publisher refuses unexpected files, path traversal,
symlinks, assets over 25 MiB, or more than 1,000 site files. If the executable
exceeds 25 MiB, use another HTTPS origin (e.g. R2) and the previous publisher;
the current console client accepts up to 32 MiB. The staging snapshot can be
rebundled with `pages_release.py bundle --site ... --zip ...` without signing
again. The Pages tool does not deploy, compile, create a Cloudflare account or
configure production keys for you. See Cloudflare's official direct upload
instructions: https://developers.cloudflare.com/pages/get-started/direct-upload/ .

### Console install and rollback

1. On Home, L+R+Y checks the signed manifest; repeat L+R+Y to download. L+R+B
   cancels network work.
2. Once staged, hold L+R and press A twice within five seconds. The second
   press confirms installation and exits the normal application loop.
3. The network worker is stopped, GPU resources are released, and ROMFS is
   closed before filesystem replacement. The candidate's manifest signature,
   version, length, magic and SHA-256 are verified again from disk. The copy
   on the target filesystem is also verified before moving the original.
4. The original executable is renamed to `/3ds/StereoLab-rollback.3dsx`.
   A previous rollback is rotated to `/3ds/StereoLab-previous.3dsx` on later
   installations. The third-oldest managed copy can be discarded only after
   both the current and newer rollback files pass structural/read checks. The
   old copies are local recovery artifacts, not remotely signed candidates.
5. A successful transaction shows a message. Press START and relaunch from
   Homebrew Launcher. Automatic relaunch is intentionally not used yet.
6. To undo an update on a working Home screen, press L+R+X twice within five
   seconds. The current executable is retained as `StereoLab-rejected.3dsx`.
   If the main app will not boot, launch `StereoLab-rollback.3dsx` (or
   `StereoLab-previous.3dsx`) directly from Homebrew Launcher and repeat the
   rollback shortcut. Older recovery versions may not implement the shortcut;
   you can always restore by copying the backup to the standard path on a PC.

Only the exact standard installation path (with or without `sdmc:` prefix) is
accepted; arbitrary paths and alternative loaders are not overwritten.
A rejected executable requires manual archival before another install. A
partial candidate pair left by power loss may likewise need manual archival.
An interrupted rename restores the old executable when possible; if the main
path is missing, the independent rollback executable can still be launched.
FAT/power-loss behavior cannot be guaranteed by desktop tests: the SD card or
filesystem itself may be damaged. Keep a PC backup before first testing. The
updater does not alter photo data, presets, settings or server credentials.

### Wallpaper/DLC publishing preview (publisher only)

The same site can host signed, versioned asset ZIPs. Example:

```sh
python tools/pages_release.py content --kind expansion --id hearts --version 1.0.0.0.0.1 --package Hearts.zip --private-key /private/location/stereolab-release.pem --public-key /private/location/stereolab-release-public.pem --site /public-staging/stereolab-releases --zip StereoLab-Pages-Deploy.zip
```

Kinds are `wallpaper`, `expansion`, and `dlc`. This signs an SLCONTENT1 manifest
with kind, ID, version, byte length and SHA-256, and puts the ZIP and manifest
in a separate content namespace. Archive names are restricted, executable
extensions and path traversal are rejected, and unpacked size is bounded.
This is **not** a console content installer, entitlement catalog, downloadable
native renderer, or finalized asset schema. Those remain later work. A new
wallpaper engine written in C still requires a software update. Static content
hosting is public; private beta and paid/locked entitlement enforcement are
not provided by Pages. Do not include non-public material in the site.
