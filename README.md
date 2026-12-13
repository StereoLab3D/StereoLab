# StereoLab

A 3D photo gallery and editor for the Nintendo 3DS.

I wanted a reason to use the 3DS cameras more often, so I started making a little app for viewing and editing 3D photos. It grew quite a bit from there.

StereoLab lets you adjust the depth and colors of your photos, watch your old 3DS videos, and share pictures without taking out your SD card. There are also animated wallpapers, a Social Feed for sharing photos with other 3DS users, and a few things to discover along the way.

<p align="center">
  <img src="docs/screenshots/photo-gallery.png" width="260" alt="StereoLab photo gallery">
  <img src="docs/screenshots/image-editor.png" width="260" alt="StereoLab image editor">
  <img src="docs/screenshots/video-player.png" width="260" alt="StereoLab video player">
</p>

## Features

- Browse your 3D photos with adjustable gallery sizes, date filters, favorites and hidden photos.
- Adjust convergence, crop, pan and edit colors without changing the original photo.
- Save presets and export JPEG or MPO files, with a preview before saving.
- Watch compatible 3DS camera videos and capture individual frames.
- Share photos with a phone or computer over local Wi-Fi using a QR code.
- Browse and share photos in the Social Feed, with comments and likes.
- Customize animated stereoscopic wallpapers and the look of the app.
- Check for software updates from within StereoLab.

## Wallpapers

A little extra for the home screen. You can change the colors and settings of the animated wallpapers, or just leave them running in 3D.

<p align="center">
  <img src="docs/screenshots/home-biomes.png" width="250" alt="Biome wallpaper">
  <img src="docs/screenshots/home-bubbles.png" width="250" alt="Bubbles wallpaper">
  <img src="docs/screenshots/home-swirls.png" width="250" alt="Swirls wallpaper">
</p>
<p align="center">
  <img src="docs/screenshots/wallpaper-signal.gif" width="250" alt="Signal wallpaper and settings, alternating left and right eye views">
  <img src="docs/screenshots/home-snowflakes.gif" width="250" alt="Snowflake wallpaper, alternating left and right eye views">
  <img src="docs/screenshots/home-lattice.png" width="250" alt="Lattice wallpaper">
</p>

The GIFs alternate between the two eyes to give an idea of the depth on a regular screen. Some home menu tools shown here are still in development.

## Installation

Download the latest release, then extract it and place `StereoLab.3dsx` in `/3ds/StereoLab/` on your SD card. Open StereoLab from the Homebrew Launcher on a homebrew-enabled 3DS or 2DS. The 2DS can display photos in 2D.

You do not need a Social Feed account to use the gallery or edit your own photos. Online community features require an internet connection.

## A few things to know

- Standard MPO exports retain the cropped aspect ratio. Nintendo Camera-compatible MPO exports use a 640 × 480 canvas, so widescreen photos may have black bars baked in.
- Hidden photos are hidden within StereoLab, not encrypted or removed from the Nintendo Camera app.
- QR sharing uses your local network. Only share on networks you trust; original files can include photo metadata.
- If online features have trouble connecting, check your console's date and time. A timezone-related HTTPS issue is still being investigated.

## Building from source

See [BUILDING.md](BUILDING.md) for the devkitPro build instructions.

## Feedback

If something isn't working or you have an idea for the app, feel free to open an issue. It helps to include your 3DS model, the StereoLab version and what you were doing when it happened. Please don't include account files or other private information.

Thanks for checking it out!

## License

StereoLab's original source code is licensed under the [GNU General Public License, version 3](LICENSE). See [asset and third-party notices](docs/ASSETS.md) for the artwork, rasterized fonts and dependencies. StereoLab is an unofficial homebrew project and is not affiliated with Nintendo.

For details about the online features, see [Privacy](PRIVACY.md). For release history, see [CHANGELOG.md](CHANGELOG.md).
