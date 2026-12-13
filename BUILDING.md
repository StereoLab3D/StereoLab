# Building StereoLab

## Requirements

Install [devkitPro](https://devkitpro.org/) with the Nintendo 3DS development environment (devkitARM, libctru and the 3DS graphics tools). On Windows, use the devkitPro MSYS2 shell.

The Makefile links against Citro2D, Citro3D, libjpeg-turbo, libcurl, mbedTLS (including mbedx509 and mbedcrypto), zlib and libctru. Install the corresponding Nintendo 3DS portlibs using devkitPro's package manager; desktop versions of these libraries will not work.

## Compile

Open the devkitPro shell in the `StereoLab` directory (the directory containing the Makefile):

```sh
make clean
make -j$(nproc)
```

For a strict build that treats warnings as errors:

```sh
make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1
```

With the source directory named `StereoLab`, the output is `StereoLab.3dsx`. Copy it to `/3ds/StereoLab/` on the SD card and launch it using the Homebrew Launcher. The runtime UI assets are included in RomFS; no separate SD-card UI folder is required.

The distributed source contains an empty updater trust configuration. It builds and runs without an updater key; in that configuration signed update discovery is disabled. The official release maintainer restores the existing public update origin and public verification key before compiling official binaries. A private signing key is only needed to sign official releases, not to build or run the app. For a matching official source release, the maintainer should include the exact public-only `source/slupdate_trust.h` used to build the released executable (origin, channel, public verification key). Never include the private signing key.

The prepacked assets are included. No font files or asset generation steps are required for the normal build. The separate optional artwork-source companion contains editable art and packing scripts; see [asset notes](docs/ASSETS.md).

## Desktop regression tests

The source includes selected host regression tests. On a configured desktop development environment, run:

```sh
for f in tools/test*_host.py; do
    # This integration test also needs the separately maintained server.
    [ "$f" = tools/test_upload_pair_host.py ] && continue
    python3 "$f" || exit 1
done
```

The tests require a desktop C compiler, Python, Pillow and, where applicable, desktop JPEG, curl and cryptography development libraries. They do not replace a native ARM build or on-console testing.
