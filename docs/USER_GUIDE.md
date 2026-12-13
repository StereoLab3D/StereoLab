# Using StereoLab

This guide covers the features in StereoLab 1.6.0. You can use the touch screen or physical buttons for most things. You don't need an internet connection or an account to work with your own photos.

[Back to the project page](../README.md) · [Building from source](../BUILDING.md)

## Contents

- [Getting started and Home](#getting-started-and-home)
- [Photo Gallery](#photo-gallery)
- [Gallery Settings](#gallery-settings)
- [Image Editor](#image-editor)
- [Exporting photos](#exporting-photos)
- [Sharing over Wi-Fi](#sharing-over-wi-fi)
- [Video Player](#video-player)
- [Wallpapers](#wallpapers)
- [Social Feed](#social-feed)
- [Inbox and updates](#inbox-and-updates)
- [What's not finished yet](#whats-not-finished-yet)

## Getting started and Home

Put `StereoLab.3dsx` in `/3ds/StereoLab/` on your SD card and open it from the Homebrew Launcher. The app uses the photos and compatible videos already on your SD card. The first launch includes a welcome guide and cache preferences. Preparing a large gallery for the first time can take a while.

On Home, use L/R, the category dots or swipe across the application list to switch categories. Choose Gallery or Video Player to get started. The wallpaper, sound and Inbox icons are along the top; pull the Social Feed ribbon to the left to go online. Some of the other application icons are placeholders for future tools.

**Help:** Press SELECT to bring up the floating question mark. Move it over a control for an explanation, or use SELECT again for the physical controls guide. In the editor, you can also drag the question mark from its toolbar. On Home, press L + R while Help is floating to replay the welcome pages without resetting your preferences.

## Photo Gallery

<p align="center"><img src="screenshots/photo-gallery.png" width="300" alt="Photo Gallery"><img src="screenshots/gallery-filters.png" width="300" alt="Gallery date and media filters"></p>

Select a photo on the bottom screen to see it on the top screen. MPO photos contain two views of the same scene; raise the 3D slider to view them in stereo. Paired camera JPG and MPO files appear together as one item.

| Control | What it does |
| --- | --- |
| D-pad / touch | Browse and select media |
| L / R | Previous or next gallery page |
| + / − on screen | Change between the 2×3, 3×4 and 4×5 grids |
| Scroll bar / drag the gallery | Browse larger collections |
| Circle Pad left/right | Adjust convergence (where the two views meet) |
| Circle Pad up/down | Zoom out or in using your chosen zoom mode |
| A / photo options | Open the selected item's options |
| B | Go back |

The filter button in the top-right lets you choose media types, favorites or hidden photos, and months or years. Apply the filter to see the matching items; clear it to restore the full selection.

Drag the heart onto a photo to mark or unmark it. In Hidden mode, the eye icon takes its place. Hidden items are filtered within StereoLab; they are not encrypted or hidden from Nintendo 3DS Camera.

### Photo and video options

Open an item's options to save its current view, lock it against editing/deletion, reset the view, edit a photo or share it. The saved view remembers convergence and zoom for that item. For a video, choose Play. Delete is limited to eligible StereoLab-created media; the app does not currently delete original non-StereoLab photos. Creation tools and video editing are not available yet.

## Gallery Settings

Tap Settings at the bottom of the gallery. There are six pages; use L/R or the page dots. The folder button lets you save and apply gallery presets.

| Page | What's there |
| --- | --- |
| 1. Export | JPEG and MPO formats, quality, preview loading and whether exports keep the original date or use the current time |
| 2. Labels | Filename or date/time labels, date and clock formats, album date box layout |
| 3. Framing | Export crop mode, feathering, scroll speed, heart movement and zoom steps |
| 4. 3D reveal | Stereo reveal animation, timing, rendering quality and black or photo-colored borders |
| 5. Storage | Rebuild the photo date index, refresh the newest DCIM folder and choose the thumbnail cache |
| 6. Hidden media | Favorites/Hidden mode, whether hidden items appear in Favorites, and an optional directional lock for these settings |

The thumbnail cache saves gallery previews to the SD card to make future browsing quicker. Choose a recent or full-library cache (atlas or individual thumbnails), or disable it. Swipe the Apply control all the way across to start. Refreshing dates rebuilds the app's index rather than changing the original files. The directional lock protects access to the Hidden settings, not the actual files on the SD card.

## Image Editor

<p align="center"><img src="screenshots/image-editor.png" width="300" alt="Image Editor"><img src="screenshots/editor-presets.png" width="300" alt="Editor color presets"></p>

Open a photo's options and select **Edit**. Changes in the editor do not overwrite your original image. Use L/R or the page dots to move between its five pages. Tap or drag a slider, or use the D-pad and A to adjust controls.

| Page | Adjustments |
| --- | --- |
| 1. Framing | Crop, horizontal/vertical mirror, pan and eye movement mode |
| 2. Light and color | Brightness, contrast, exposure, shadows, highlights and vibrance |
| 3. Color and detail | Hue, saturation, sharpen, gamma and invert |
| 4. Alignment | White and black levels, grid, ghost comparison, horizontal/vertical alignment and vertical crop |
| 5. Export settings | JPEG/MPO selection, crop mode, feathered edges, zoom behavior and save time |

Use the Circle Pad for convergence and zoom; the C-stick on New 3DS pans or adjusts alignment on page 4. Hold A with the D-pad to move a selected adjustment pad. The grid (X) and other-eye ghost overlay (L + X) help with alignment and are not exported. L + SELECT provides before/after comparison. Use the physical controls guide if you forget a shortcut.

The top toolbar contains Export, color presets, Help, Undo and Redo. The folder icon opens saved color presets: name your current adjustments, apply them to another photo, or delete a preset. Undo/Redo lets you go back through edits. When leaving with B, confirm whether to keep or discard changes when prompted.

## Exporting photos

Press Y or select Export in the editor. The top screen shows the expected output on a checkerboard before you confirm. The checkerboard is only a preview background; any black bars inside the image itself are part of the export.

- **JPEG:** save the left eye, right eye, both eyes as separate JPEGs, or no standalone JPEGs.
- **Standard MPO:** saves both eyes together while preserving the cropped aspect ratio. A good choice for widescreen photos and sharing.
- **3DS Camera MPO:** saves to the camera's DCIM folder on a fixed 640 × 480 canvas. Widescreen framing may have black bars baked in.

The crop setting controls what happens where convergence exposes the image edges:

| Mode | Result |
| --- | --- |
| Flush | Crops to the area shared by both eyes |
| Black bars | Keeps the framing and fills uncovered areas with black |
| Smear | Extends the edge pixels into uncovered areas |

Feathering can soften the selected edges or be turned off. Choose the output date and JPEG quality in settings. If standalone JPEG and Camera MPO outputs are both enabled, L/R switches previews; X changes the eye in 2D. Select Yes to save or B/No to cancel. Standard exports are stored in `/3ds/StereoLab/exports/`; Camera-compatible files go into the camera folder. Your original stays intact.

## Sharing over Wi-Fi

<p align="center"><img src="screenshots/qr-share-redacted.png" width="300" alt="QR sharing popup; address and QR code concealed in documentation"></p>

Open a photo's options and choose **Share** (or L + Y from the gallery). Connect your phone or computer to the same Wi-Fi network as the 3DS, then scan the QR code or enter the displayed address in a browser. Select a download option on the page. MPO keeps the stereo photo; SBS is a side-by-side JPEG.

The sharing popup lets you prepare MPO/SBS and stop or resume the transfer session. Close it when you're finished. Sharing currently works with one photo at a time; Add More is not implemented. Use a trusted local network. The original file can include its original photo metadata.

## Video Player

<p align="center"><img src="screenshots/video-player.png" width="300" alt="Video Player"></p>

Open Video Player from Home or choose Play on a compatible camera video in the gallery. Use the 3D slider to watch compatible stereo footage.

| Control | What it does |
| --- | --- |
| A / Play button | Play or pause |
| Timeline | Drag to seek |
| Scrub wheels | Move through frames at coarse or fine speed |
| L / R while paused | Step backward or forward a frame |
| D-pad left/right | Seek backward or forward |
| X | Change playback resolution |
| ZL / ZR (New 3DS) or on-screen arrows | Previous or next video |
| Circle Pad | Adjust convergence and zoom |
| B | Return |

Tap the volume control to adjust playback loudness without modifying the file. Video Settings has two pages for resolution, preview quality, file info, aspect ratio, performance counters, repeat/shuffle, scrub speed, crop, feathering and zoom. Lower playback resolutions can help when decoding is slow. Save preferred settings using the folder icon. Frame capture and video editing are not implemented yet.

## Wallpapers

<p align="center"><img src="screenshots/home-biomes.png" width="260" alt="Biome wallpaper"><img src="screenshots/home-bubbles.png" width="260" alt="Bubbles wallpaper"></p>

Tap the wallpaper button on Home. Browse the available wallpapers, then choose Load to make one active. Settings opens the options for the selected wallpaper. You can change colors, movement and other appearance settings, save presets where supported, and adjust rendering performance. Try the physical 3D slider and C-stick on supported models to see how the scenes respond.

The selection includes Biomes, Swirls, Signal, Snowflakes, Bubbles and Lattice; some wallpaper effects or expansions are unlocked through community rewards. A star marks an unlocked expansion, not merely an available wallpaper. Logo and frame visibility can also be changed. More demanding wallpapers can run at lower frame rates; use their performance options if needed.

## Social Feed

Pull the Social Feed ribbon left on Home while connected to the internet. Social Feed is a set of online photo galleries with a little 3D viewing room. You can browse published photos without registering; to interact or submit, create a nickname when prompted or through Settings.

### Browse galleries and photos

Choose a gallery with the touch screen or D-pad and A. In an album, select a photo and load it with A. The top screen displays the downloaded picture in stereo when available, with your own convergence and zoom. The lower screen shows the photo title, author and interactions. The filmstrip and previews may load before the full image.

Use L/R to move through rows and X/Y to change available server pages. The filter button allows you to show favorites, liked or commented photos and choose a sort order. Tap the heart for a local favorite, the comment control to read or write comments, and the like control to send a like. Comments are moderated before appearing publicly. B returns to the gallery list; Refresh (X on the list) checks for new content when its cooldown permits.

### Submit a photo

1. Open the gallery you want to submit to and tap **Upload**.
2. Choose a photo from your local gallery and confirm the selection.
3. Enter a title and optional first comment when prompted. Review the upload confirmation, including the selected framing.
4. Submit and wait for moderation. Approved photos appear when the gallery is published. Submission limits may apply.

The upload picker uses your local gallery. Standard widescreen exports preserve their framing; black bars already baked into a Camera MPO will remain part of that file. Upload only photos you have permission to share.

### Social Feed Settings

<p align="center"><img src="screenshots/social-feed-settings.png" width="320" alt="Social Feed scene controls in an earlier build"></p>

Tap Settings on the library list. Use the dots on the left or L/R to switch between three pages:

| Page | What's there |
| --- | --- |
| 1. Account | Nickname and photo cache amount, including saved and estimated target storage |
| 2. Offline cache | Whether to cache atlas pages as viewed or preload them, how many recent galleries to keep, and full-photo cache size. Apply Cache commits the proposed settings. |
| 3. Scene | Dust amount and opacity, blow and idle speed, room depth and automatic photo loading |

Cached items can be browsed where available without downloading them again. More cache takes additional SD space. Offline browsing does not support submitting, liking or commenting. For details on what the service stores, see [Privacy](../PRIVACY.md).

## Inbox and updates

Open Inbox from the envelope on Home. Read announcements, community notices and rewards. On a replyable announcement, choose Write to submit a reply for moderation. Other notices may not accept replies. If you receive a gift, open its message to claim the available reward.

When the official updater finds a new version, a yellow light indicates an optional update and a red light indicates a required update. Open the light inside Inbox (or hold L and press X there) and follow the download and installation prompts. Keep the SD card inserted and do not turn off the console while an update is being installed. Self-built copies need the official public updater trust configuration to receive signed updates.

## What's not finished yet

- Some Home icons and tools are placeholders: the camera, filters/lenses, camcorder/movie maker, mesh and cutout studios, depth maker, metadata editor, wigglegram studio and general settings are not available as full tools yet.
- Video frame capture and video editing are not implemented.
- QR sharing is limited to one photo at a time.
- Deletion of original non-StereoLab photos is not supported.
- Old 3DS/Old 2DS hardware has not been tested by the developer for this release. Performance and compatibility are not confirmed on those systems. 2DS hardware cannot display stereoscopic 3D.

If you run into an issue, include the console model, StereoLab version and steps to reproduce it when reporting a bug. If online connections fail, check your console clock; local-time/UTC handling is a known issue. Never post account credentials or private updater keys in an issue.
