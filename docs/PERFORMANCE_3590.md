# .35.90 performance review

Baseline: one completed .35.89 New 3DS benchmark, physical stereo off.
All 24 segments completed. Averages below weight sample windows by elapsed
milliseconds and exclude the first three seconds of each segment (about 58
seconds measured per segment). The engine column is the existing popup's
estimated update rate, not a measurement of LCD refresh.

| Wallpaper | Normal bottom / engine | Smart bottom / engine | Saver bottom / engine |
|---|---:|---:|---:|
| Biomes | 33.9 / 33.2 | 51.3 / 11.9 | 52.1 / 15.0 |
| Swirls | 29.5 / 5.7 | 57.7 / 1.5 | 48.3 / 1.9 |
| Signal | 49.7 / 49.5 | 57.8 / 38.8 | 58.1 / 19.9 |
| Snowflake | 24.4 / 24.1 | 45.3 / 9.5 | 32.0 / 19.1 |
| Bubbles | 31.6 / 32.0 | 57.7 / 37.1 | 56.4 / 19.7 |
| Datamosh | 25.9 / 25.8 | 45.7 / 10.3 | 42.8 / 9.7 |
| Lattice | 57.4 / 41.6 | 57.1 / 37.7 | 57.7 / 19.8 |
| Fireworks | 26.6 / 24.8 | 56.7 / 31.3 | 56.7 / 19.9 |

Saved caps differ by wallpaper. Preserve them for comparison. Signal photo
mode was disabled, so this run does not reproduce the old Signal photo-mode
regression. There is no 3D baseline in this input.

Swirl Smart top submissions averaged 39.0 FPS, but its completed field estimate
was only 1.5 FPS. Do not use submissions alone as the measure of animation.
Normal mode inclusive timings per second: Swirl render 482.5 ms, Snowflake
render 480.9 ms, Datamosh update 539.4 ms (including motion-quality rendering),
Biome fill 411.8 ms. Bubbles and Fireworks photo maintenance took approximately
465 ms/s each; the full segment accumulated approximately 28.5/28.8 seconds
inside dm_tick, but under one second each in the measured JPEG scanline step.
More detailed discovery, JPEG-open and shared-cache timings are now logged to
separate these costs. This is not proof that filesystem discovery is the only
cause. Frame-begin elapsed time includes idle synchronization, not GPU-only time.

Measured linear free memory reached 9.45 MiB in the analyzed windows and
remained steady within each trimmed segment. This excludes the ordinary heap
and does not establish absence of leaks.

## Changes and retest

- Skip right-eye splash submission at a physical slider value of zero; keep
  Gallery, Social Feed and debug rendering unchanged. Force a refresh at the
  mono/stereo boundary.
- Retain a bounded, completed photo discovery reservoir between compatible
  splash effects. Recheck hidden-list contents on reuse and invalidate reuse
  on Gallery/Social entry and suspend/resume. Retire engine buffers as before.
  Filesystem discovery uses smaller batches during active rendering.
- Smart Swirl can use adaptive noise refinement and progress a pending job on
  bottom-only frames while bottom FPS is healthy. Normal FULL mode retains
  its full noise grid. No saved quality or limit is changed.
- Continuous Snowflake avoids unused loop-only noise/pixel field setup;
  deterministic mask parity is tested. This does not eliminate its raster cost.
- Datamosh precomputes motion-field indices and bypasses inactive pixel math.
  High Smart tiers can temporarily use existing Fast smear quality. The exact
  optimized pixel path was compared to .35.89 over 960 deterministic cases.
- Bubbles and Hearts expansion labels share a dark left-hand star.
- Feed GET retry is bounded to the original request time budget and selected
  transport failures; no mutation retry, no relaxed TLS checks. Feed page
  structure is checked before cache commit. Nicknames are JSON-escaped.

Repeat the benchmark at identical settings in 2D, then in 3D. Separately test
Signal with photos enabled. The new stages are CPU timings, not GPU counters.
No measured .35.90 hardware FPS, ARM compile result or network throughput is
available yet. Biome fill, remaining Snowflake raster work, Signal photo mode
and synchronous filesystem stalls still require hardware-guided optimization.
