# On-device wallpaper benchmark (.35.90)

Open the Wallpaper popup or one of its settings pages. Hold **L + R** and
press **X** once. The test runs one 60-second segment in Normal, Smart and
Saver mode for each available wallpaper in carousel order. With all eight
unlocked, this is 24 minutes (slightly longer for logging and slow frames).
Locked rewards are skipped and recorded; no unlock or visual settings are
changed. Observatory is an experimental debug-only scene and is not included.

Leave the stereo slider fixed and avoid moving the Circle Pad or C-Stick.
The run uses the current saved visual settings, photo availability, CPU
mode and learned Smart Battery starting profiles. It does not force photos
or otherwise modify the intended animation. Long photo display intervals
may exceed the segment duration. Smart adaptation continues during its
segment but does not overwrite the learned profiles. The previous wallpaper,
battery mode and settings page are restored on completion or cancellation.
The live animation phase itself is not restored. Press **B** or **START**
to cancel. Suspend/resume aborts the run instead of counting sleep time.

The CSV is saved to:

```
/3ds/StereoLab/cache/diagnostics/wallpaper-benchmark.csv
```

Starting another benchmark overwrites this file. Copy or rename it first if
you want separate 2D and 3D results. The header and segment-start markers are
flushed to disk, followed by one aggregate row about every second. A crash
can leave an incomplete final row; the last flushed data should survive.
No photos, paths to individual photos, or nicknames are included.

## Interpreting the columns

- `bottom_submitted_fps` and `top_submitted_fps`: completed application
  frames and top composition submissions per second, respectively. Neither
  measures LCD refresh or proves every submitted image reached the screen.
- `reported_top_fps`: the existing popup's engine estimate, separate from
  submission FPS. Engine counters can be stale during the first second.
- `linear_free_bytes` (since .35.89): free bytes in the linear allocator at
  the end of each sample; excludes ordinary malloc heap and does not report
  the largest contiguous allocation.
- `max_frame_ms`: longest observed inter-frame gap in that window.
- `quality_tier`, `smart_rate`, `normal_limit`, `saver_limit`: runtime tuning
  context. Smart rate is meaningful only in Smart mode.
- `signal_status`, `photo_current`, `photo_pending`, `photo_age`,
  `photo_blend_age`, `biome`, and Swirl phase timings: engine context; values
  for inactive engines may be stale and should not be interpreted as active work.
- Each named function/stage has `_calls`, `_total_ms`, `_peak_ms` columns.
  They measure CPU elapsed system ticks (not GPU execution timestamps).
  Nested timings are inclusive; do not add child and parent totals together.
  A long `frame_begin` may indicate GPU backpressure or VBlank wait, not
  necessarily a slow CPU function. A high `top_left`/`top_right` value
  includes render submission and any texture preparation within drawing.

There is no per-call SD write. Only the per-second aggregate is written;
its flush cost can still affect the following measurement window. Timers
are disabled outside benchmark runs. This is selective instrumentation,
not a profiler that can enumerate arbitrary call stacks or measure GPU
shader time.

Optional desktop summary:

```
python tools/benchmark_summary.py wallpaper-benchmark.csv
python tools/benchmark_summary.py wallpaper-benchmark.csv --warmup 5
```

Keep the untrimmed log too: initial texture allocation and photo loading
spikes are useful evidence. Hardware measurements are required before
making further quality/performance tradeoffs.

Since .35.90, dm_discoverStep, dm_startEye and dm_storeShared also have
separate counters; these are nested within photo maintenance. The desktop
summary now includes the reported engine estimate next to submissions.
