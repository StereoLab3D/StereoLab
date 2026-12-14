<p align="center">
  <img src="docs/screenshots/stereolab-logo.png" width="270" alt="StereoLab">
</p>
<p align="center">
  <a href="https://github.com/StereoLab3D/StereoLab/releases/latest">
    <img src="https://img.shields.io/badge/Download-StereoLab-4285B4?style=for-the-badge&logo=github&logoColor=white" alt="Download StereoLab">
  </a>
</p>

<p align="center">
  <a href="docs/USER_GUIDE.md">User Guide</a> ·
  <a href="BUILDING.md">Build from Source</a> ·
  <a href="https://github.com/StereoLab3D/StereoLab/issues">Report a Bug</a>
</p>

# StereoLab

A 3D photo gallery and editor for the Nintendo 3DS.

I've found myself taking my 3DS places capturing cool stereoscopic shots, but there was nowhere for me to share them, and nowhere for me to appreciate what others have captured.

StereoLab lets you adjust the depth and colors of your photos, watch your old 3DS videos, and share pictures without taking out your SD card. There are also animated wallpapers, a Social Feed for sharing photos with other 3DS users, and a few things to discover along the way.

***AI was used to assist with programming and code. All UI and art are hand-made.***

<p align="center">
  <img src="docs/screenshots/photo-gallery.png" width="260" alt="StereoLab photo gallery">
  <img src="docs/screenshots/image-editor.png" width="260" alt="StereoLab image editor">
  <img src="docs/screenshots/video-player.png" width="260" alt="StereoLab video player">
</p>

## Features

- Browse your 3D photos with adjustable gallery sizes, date filters, favorites and hidden photos.
- Adjust convergence, crop, pan and edit colors without changing the original photo.
- Save presets and export JPEG or MPO files, with a preview before saving.
- Watch compatible 3DS camera videos with playback and frame-by-frame scrubbing.
- Share photos with a phone or computer over local Wi-Fi using a QR code.
- Browse and share photos in the Social Feed, with comments and likes.
- Customize animated stereoscopic wallpapers and the look of the app.
- Check for software updates from within StereoLab, and install them.

## Social Feed

Pull the Social Feed ribbon to browse online galleries of 3D photos, leave likes and comments, or submit your own pictures. Online photos can be viewed and cached for later browsing. There are also community announcements and a few unlockable wallpaper effects.

You can browse without an account; a nickname is needed to post and interact. Submissions and comments are reviewed before they appear publicly. For more on browsing, uploading and offline storage, see the [Social Feed section of the user guide](docs/USER_GUIDE.md#social-feed).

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

Some home menu tools shown here are still in development.

## Installation

Download the latest release, then extract it and place `StereoLab.3dsx` in `/3ds/StereoLab/` on your SD card. Open StereoLab from the Homebrew Launcher on a homebrew-enabled 3DS or 2DS. The 2DS can display photos in 2D.

You do not need a Social Feed account to use the gallery or edit your own photos. Online community features require an internet connection.

## A few things to know

- Some of the Home menu icons are for tools that aren't finished yet, including the camera, lenses, filters and creation studios. (Some icons are missing and haven't been illustrated yet.)
- Video frame capture and video editing are not available yet.
- You can only share one photo at a time through QR sharing.
- StereoLab can't delete original non-StereoLab photos.
- I haven't tested this release on an Old 3DS or Old 2DS yet.

## What's next

Things I want to add: a camera with creative filters and lenses, tools for making 3D images (including cutouts, meshes and depth maps), video frame capture and editing, and sharing more than one photo at a time. I'd also like to add a metadata editor, wiggle GIF tools and improve performance on older 3DS models. I have no idea if some of these ideas are possible, but it gives you an idea of the scope for this project.

## User guide

For a walkthrough of the gallery, editor, exports, video player, wallpapers, Social Feed and settings, see [Using StereoLab](docs/USER_GUIDE.md). The guide also includes button shortcuts and explains the different options.

## Building from source

See [BUILDING.md](BUILDING.md) for the devkitPro build instructions.

## Feedback

If something isn't working or you have an idea for the app, feel free to open an issue. It helps to include your 3DS model, the StereoLab version and what you were doing when it happened. Please don't include account files or other private information.

Thanks for checking it out!

## License

StereoLab's original source code is licensed under the [GNU General Public License, version 3](LICENSE). See [asset and third-party notices](docs/ASSETS.md) for the artwork, rasterized fonts and dependencies. StereoLab is an unofficial homebrew project and is not affiliated with Nintendo.

For details about the online features, see [Privacy](PRIVACY.md). For release history, see [CHANGELOG.md](CHANGELOG.md).
