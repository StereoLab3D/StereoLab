# Memory and stability checks (.35.89)

This is a conservative resource-lifetime pass; no new visual quality or FPS
limits, settings changes, migrations, or backend changes are intended.

## Diagnostics on the SD card

Under `/3ds/StereoLab/cache/diagnostics/`:

- `memory-session.csv`: current session, up to 512 event rows. Each row
  contains time, event and free linear allocator bytes. Events include startup,
  screen/wallpaper/battery switches, retirement, gallery job cancellation,
  resume and orderly shutdown. There are no per-frame writes. The logger is
  best effort and stops on I/O failure or after the row limit.
- `memory-session.previous.csv`: previous session retained when the app starts
  again (one generation only). Copy it before restarting again after a crash.
- `wallpaper-benchmark.csv`: existing L+R+X benchmark, now with one
  `linear_free_bytes` sample per aggregate timing window.
- `shutdown.txt`: existing orderly-exit stage log. A stale shutdown log does
  not prove the current session closed normally.

Memory samples cover the libctru linear allocator, not all malloc allocations,
VRAM, the largest available contiguous block, or system-wide free memory.
Normal cache allocation can lower free memory; a continuing decline across
identical repeated transitions is a reason to investigate, not proof of a leak.
No user IDs, photo filenames, image data or network credentials are logged.

## Suggested on-device checks

1. Compile with `make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1`.
2. Enter Gallery from Signal with photo effects active. Scroll rapidly, then
   exit while a preview or thumbnail is decoding. Return to Gallery; check
   that unfinished thumbnails and stereo previews resume and selection and
   completed warm thumbnails are retained. Repeat 10 times.
3. Switch Biomes -> Signal -> Vector Swirl -> raster Swirl -> Bubbles ->
   Gallery, then repeat. Try 2D/3D and red Saver with a 1 FPS limit.
4. Enter and exit Social Feed, play a video, return to Gallery. Suspend and
   resume. Exit with the existing double START confirmation.
5. Run the wallpaper benchmark twice, keeping stereo fixed within each run.
   Copy the CSV between runs. Include the memory-session CSVs when reporting
   a crash or freeze; if the app unexpectedly exits, keep the previous log.

Desktop tests cover selected ownership paths and simulated logs, not actual
PICA GPU synchronization, libctru allocation behavior or console FPS. The
real ARM compile and repeated hardware transitions remain required.
