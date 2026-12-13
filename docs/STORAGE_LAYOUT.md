# SD card storage and compatibility

Current root: `/3ds/StereoLab/` on SD (`sdmc:/3ds/StereoLab` in code).

- `data/settings/`: preferences including wallpaper-ui.cfg, swirl.cfg, gallery and video preferences and biome preset banks.
- `data/gallery/`: favorites and hidden mark records.
- `data/edits/`: non-destructive edit data.
- `data/social/`: social/community state.
- `cache/`: reconstructible gallery, thumbnails, video frames, share and diagnostics data. Preserve backups and account data; do not indiscriminately delete files.
- `exports/`: user-generated exports, never treated as disposable cache.
- UI art is primarily bundled in RomFS, with the pre-existing legacy UI fallback.

.35.85 introduces no new SD file and moves no existing file. The learned Smart Battery profile uses an optional tagged tail in the existing `wallpaper-ui.cfg` (tag 85, eight wallpapers times two stereo modes, rate/tier pairs). Missing or invalid profiles use default 40 FPS/tier 0 starting values. The existing prefix and presets are retained. This tuning history is not part of visual presets. It is written only after three acceptable sampling windows, with a 30-second write throttle. Normal and Saver do not use the profile. Retired date accent and gallery priority preferences are no longer read/written by active code; any old SD files are left untouched.

Future physical consolidation of settings needs a deliberate compatibility design and backup/restore tests. It is not performed by this checkpoint. The historical per-engine and biome files still exist because moving them would risk losing calibrated values or breaking older builds. Back up `data/settings` and `data/gallery` before upgrading. No account token, photo cache or hidden media needs to be uploaded for ordinary build diagnostics.

## .35.87 consolidation

- `biomes.cfg` (`SLBIOMEPACK1`) replaces the twelve separate biome preference records on the next explicit biome save. Each section retains its existing parser and format. The loader first tries a complete bundle, then its recovery copy, then the original legacy file. The source's existing parsing/clamping behavior is retained. No old file is automatically moved or deleted.
- `social_scene.cfg` (`SLSCENE1`) holds dust amount, opacity, blow speed, depth, idle speed and autoload. Legacy `social_scene.txt` and `social_autoload.txt` remain readable until the first save.
- `slsettings_io.h` centralizes temporary-file writes, identical-content checks and replacement/rollback for the two consolidated files, Gallery Settings and wallpaper settings. The temporary file is still written; identical contents avoid replacing the current configuration. FAT rename/rollback is not a guarantee against power loss.
- Preset banks, terrain/scenery/transform configuration, caches and account state remain separate. Older versions read legacy files rather than the new bundle: back up before upgrading and keep old files if you may downgrade. New edits are not synchronized back into legacy files.
- `python tools/sd_settings_cleanup.py PATH_TO_STEREOLAB` lists archival candidates without modifying anything. After hardware validation and a separate backup, `--archive` moves eligible legacy/retired files into a timestamped `settings-backups/` directory. It does not delete files. Restore original relative paths for older releases. This tool is optional; the application never invokes it.
