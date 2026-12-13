# StereoLab source map (.35.86)

The build remains one application translation unit (`source/main.c`) plus PICA shaders. The internal headers contain implementation and shared static state, not public API headers. They must be included in dependency order; do not add them as separate compilation units. This is an incremental extraction rather than a wholesale linkage rewrite.

| Area | Implementation | Responsibility |
| --- | --- | --- |
| App lifecycle | `main.c`, `sl_lifecycle.h`, `slloading.h` | Main loop, suspend/resume, rendering orchestration and loading |
| Photo catalog | `slphoto_catalog.h` | Photo record layout, bounded allocation, stem index; preserve the serialized Photo layout |
| Gallery marks | `slgallery_marks.h` | Favorites, hidden marks and preferences, photo-color cache; preserve missing-media hidden marks |
| Gallery discovery | `slgallery_scan.h`, `slgallery_dates.h`, `slgallery_inventory.h` | DCIM scan, date index, inventory and gallery entry |
| Gallery browsing | `slgallery_selection.h`, `slgallery_navigation.h`, `slgallery_badges.h` | Cells, paging, density, badge metadata and export registration |
| Gallery textures | `slgallery_preview.h`, `slgallery_thumbs.h`, `slgallery_atlas.h` | Incremental decode, stereo reveal and thumbnail cache |
| Gallery presentation | `slgallery_top.h`, `slgallery_bottom.h`, `slgallery_art.h`, `slgallery_settings.h` | Preview, bottom grid, popup art and settings |
| Editor | `sleditor.h`, `sledit_pixels.h`, `sledit_export.h` | Color processing, sidecars, crop and full-resolution export |
| Video | `slvideo_playback.h`, `slvideo_controls.h`, `slvideo_runtime.h`, `slvideo_library.h`, `slvideo_settings.h`, `slvideo_prefs.h` | AVI index/audio, buffer queue, player input/tick, controls and direct video catalog |
| QR share | `slshare_session.h`, `qr_share.h` | LAN session, request handling and JPEG/SBS preparation |
| Community upload | `slcommunity_upload_picker.h` | Temporary upload catalog, restore gallery state, submit media |
| Wallpaper selection and settings | `slwallpaper_ui.h`, `slwallpaper_rows.h`, `slbiome_ui.h` | Shared controls, ranges, persistence, presets, undo/redo, Help |
| Wallpaper draw | `slwallpaper_draw.h` | One shared eye-composition path; caller owns frame start/end and target clear |
| Smart Battery | `slsmart_profile.h`, `slwallpaper_ui.h` | Learned rate/quality per wallpaper and stereo context; adaptive controller |
| Wallpaper engines | `slswirl*.h`, `slflake*.h`, `slwallfx*.h`, `slbubbles.h`, `slfireworks.h`, `sl_biome*.h` | Engine-specific update and draw logic |
| Social | `slsocial.h`, `slsdetail.h`, `slfeed_*.h`, `slcommunity_*.h`, `slfilmstrip.h` | Social UI, networking, local cache, community controls and 3D scene |
| Shared interface | `slhelp.h`, `slhome.h`, `slnotification_*.h`, `sl_minibox*.h` | UI patterns, context help, popup art and notifications |
| Storage | `slstorage_paths.h`, `slstorage_layout.h` | Stable directories, checked path construction, bundled-art fallback |

## Structural pass notes (.35.86)

The 18 contiguous implementation sections were extracted at their original declaration sites, preserving exact source order. The video input and frame scheduling branches are additionally factored into `slvideo_runtime.h` after all dependent declarations. The main loop still owns input consumption, screen arbitration and application-wide rendering. Shared static state and the biome renderer remain in `main.c`; future separation should establish explicit ownership before changing linkage. Social Feed and Inbox already have their own implementation headers; this pass extracts the community upload adapter and fixes the Social Feed control flow rather than moving those existing modules again.

The host fixtures which extract C routines use `tools/source_view.py` to reconstruct the ordered implementation text. They exercise selected functions, not a complete Nintendo 3DS build. Keep the module list updated when extracting more sections.

## Rules for the next cleanup pass

- Keep UI focus/selection separate from control activation. Update Help and input logic together.
- Both stereo eyes use the same wallpaper rendering order. Keep shared procedural calculations outside per-eye drawing.
- Do not modify persisted artistic settings to implement runtime battery tuning. The profile is only a starting point, not a guarantee of a frame rate.
- Avoid writing settings on every frame or touch movement. Use checked, bounded paths; never truncate media identities.
- Preserve existing SD formats, photo files, hidden hashes, and favorites. No automatic migration or deletion. Historical source snapshots are retained as reference for now.
- Prefer small, host-testable functions and explicit ownership of GPU allocations, buffers and threads. Do not treat a desktop shim test as an ARM build or a hardware benchmark.
- Do not add warning suppressions for project code. Build the normal release target, then use the optional warning gate.

## Build and tests

On a configured devkitPro MSYS2 shell:

```sh
make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1
```

If a diagnostic prevents completion, send the full log from a normal `make clean && make -j$(nproc)` so remaining warning sites can be addressed in one pass. The strict build is opt-in; normal builds retain `-Wall -O2`.

Desktop regression tests: run `python3 tools/test_*_host.py` individually, or use the shell loop `for f in tools/test*_host.py; do python3 "$f" || exit 1; done`. These require a desktop C compiler, Python/Pillow, and (for relevant tests) desktop JPEG/curl/crypto development libraries. The community server is maintained separately. The cross-component upload-pair test requires that server source; see BUILDING.md.

.35.87 adds `slsettings_io.h` for common configuration replacement and scene preferences, and `slbiome_storage.h` for versioned biome section loading. The biome state module retains its existing record parsers. Social settings and filter use the shared settings sprite atlas; the metallic frame and fill source layers are kept separately for future artwork changes. See STORAGE_LAYOUT.md for compatibility and explicit archival tooling.

## .35.88 wallpaper lifecycle and profiling

- `slwallpaper_runtime.h`: one shared frame context for cadence, palette and
  simulation clocks, photo preparation, GPU updates and shutdown. The main
  loop owns frame begin/end and screen arbitration; photo discovery/decoding
  runs before a frame is opened. Inactive photo consumers now release their
  allocations on a render frame rather than waiting for Gallery entry.
- `slswirl.h`: runtime wallpaper activation is separated from persistence;
  both the UI and diagnostic runner use the same activation function.
- `slwallpaper_benchmark.h`, `slbenchmark_hooks.h`,
  `slbenchmark_metrics.h`: opt-in per-stage diagnostic measurements, with
  host-tested 60-second segment scheduling and CSV aggregation.
- `slui_filter_button.h`: Gallery and Social Filter share the exact button
  artwork and text renderer rather than maintaining independent styles.

This remains a single translation unit, and engine internals, specialized
photo transitions, and some popup types still have independent interfaces.
The cleanup is intentionally conservative: further engine separation and
GPU lifetime changes should be guided by the new on-device benchmark, not
by desktop tests alone. See WALLPAPER_BENCHMARK.md for measurements.

## .35.89 memory ownership and stability

- `slwallpaper_runtime.h`: inactive engine teardown runs between frames,
  independent of wallpaper cadence. Shared photo storage remains owned by an
  active photo consumer. Gallery and direct video entry retire wallpaper
  working resources before allocating media buffers. The loading-screen
  static artwork is still managed by its own visibility rules.
- Biome shader initialization tracks program ownership independently of full
  GPU readiness; float mesh conversion is now allocated with the biome GPU
  renderer and released with it. The original short mesh fallback remains.
- Completed gallery previews, atlas textures and inventory are retained when
  returning to Home; unfinished preview, thumbnail and verification jobs are
  cancelled. Dirty atlas writer buffers are retained, clean ones released.
- JPEG readers validate scaled dimensions before decompression and abort
  cleanly when header/scanline/finish calls fail. No photo quality changes.
- `slmemory_trace.h`: bounded main-thread session diagnostics, with the
  immediately previous session preserved. Linear heap samples are not total
  system free memory or a complete heap-leak detector.

See MEMORY_STABILITY.md for the on-device verification procedure.

## .35.91 software updater foundation

- `slupdate_manifest.h`: bounded canonical manifest parser and numeric version ordering.
- `slupdate_client.h`: authenticated release verification, bounded HTTPS download and staging, using the existing network worker. No installation.
- `slupdate_trust.h`: pinned public key and release origin configuration; empty in distributed source until configured by the release owner.
- `tools/updater_release.py`: offline desktop signing, verification and publishing-folder construction. See SOFTWARE_UPDATER.md.

### .35.92 updater
`slupdate_install.h` owns bounded local file verification, canonical path
selection, installation and recovery. The main application only requests it
after confirmed input and completed shutdown. `tools/pages_release.py` is the
public static deployment packager; it is separate from the community backend.
The trust header is generated per release owner and must be preserved across
source upgrades. No private signing key is part of the source tree.

## .35.101 public source cleanup
Historical backup copies under `source/` are omitted from the public package; the original .35.99 archive retains them. See `REMOVE_35101.txt`. `slphoto_zoom.h` owns zoom math and aspect-aware default selection; `slgallery_preview.h` owns decoded preview state; `slshare_session.h` owns the local QR share lifecycle and route authorization.
