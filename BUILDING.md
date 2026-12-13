# Building StereoLab from source

You only need these steps if you want to compile or modify the app yourself. If you just want to use it, download the ready-made build from Releases instead.

## 1. Install devkitPro (Windows)

Download the Windows installer from [devkitPro's official getting started page](https://devkitpro.org/wiki/Getting_Started). Run it and select the Nintendo 3DS development tools. Once installed, open **MSYS2** from the devkitPro program folder in your Start menu. Use that terminal for all commands below, not PowerShell or Command Prompt.

Update its packages:

```sh
pacman -Syu
```

If it asks you to close and reopen the terminal, do that and run the command again. Install the tools and libraries StereoLab uses:

```sh
pacman -S --needed 3ds-dev 3ds-libjpeg-turbo 3ds-curl 3ds-mbedtls 3ds-zlib
```

Press Enter to accept the default group selection and `Y` if asked to confirm. The 3DS development group includes devkitARM, libctru, Citro2D, Citro3D and packaging tools. You can check that the compiler is available with:

```sh
arm-none-eabi-gcc --version
```

## 2. Download the source

On GitHub, click **Code → Download ZIP**, or download the source archive from the release you want. Extract it to a folder called `StereoLab`, for example `C:\Projects\StereoLab`. The folder should directly contain `Makefile`, `source` and `romfs` (not another nested project folder).

## 3. Compile

In the devkitPro MSYS2 terminal, go to the extracted folder. For the example above:

```sh
cd /c/Projects/StereoLab
ls
```

If your folder is elsewhere, change the path to match. `C:\` becomes `/c/` in MSYS2; quote paths that contain spaces. You should see the `Makefile` in the listing.

Run:

```sh
make -j$(nproc)
```

When it finishes, you should find `StereoLab.3dsx` in that folder. The output takes its name from the folder, so if you used a different folder name, rename the resulting `.3dsx` to `StereoLab.3dsx` for installation.

## 4. Run it on your 3DS

Copy `StereoLab.3dsx` to your SD card:

```text
SD card/
└── 3ds/
    └── StereoLab/
        └── StereoLab.3dsx
```

Eject the SD card safely, put it back in your console and open StereoLab in the Homebrew Launcher. The necessary artwork is embedded in the executable; no additional UI folders or font downloads are required.

If you build again after changing the source, run `make clean` followed by `make -j$(nproc)`, then replace the `.3dsx` on the card. Your saved data and exports can stay where they are.

## If something goes wrong

| Error or symptom | What to check |
| --- | --- |
| `DEVKITARM` not set / compiler not found | Open the devkitPro MSYS2 terminal, not a normal Windows shell. Check that the 3DS tools are installed. |
| `No makefile found` | Use `ls` to check that you are in the folder containing `Makefile`. |
| Missing JPEG, curl, mbedTLS or other headers/libraries | Run the package installation command from step 1 again. Use the 3DS packages rather than desktop libraries. |
| Build appears to use old changes | Run `make clean` before rebuilding. |
| No update available in a self-built copy | The signed updater needs the official public update origin and verification key. A blank trust configuration disables signed update discovery. You do not need private signing keys to compile. |

Linux and macOS users can follow the [devkitPro installation guide](https://devkitpro.org/wiki/Getting_Started), install the same packages with `dkp-pacman` (using `sudo` if required), and run the same make commands from a terminal in the source folder.

## For contributors

Use `make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1` for a strict build. The host tests in `tools/` are optional and need Python, a desktop C compiler and any relevant desktop libraries. They do not replace testing on a console. The official release maintainer uses the public trust header matching the release binary; private signing keys and release-owner configuration are not part of this repository.
