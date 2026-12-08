# Task 4 report
Built in viewer.hpp: Annotation, rasterize (circle/freehand/arrow), RoiStats/roi_stats, label_color, to_rgba, blend, save_png. Tests test_raster, test_display_png added to selftest.cpp (brief tests verbatim plus off-image circle, arrow, blend checks). AI_LOG.md appended.
Convention: pixel (i,j) centre at (i+0.5,j+0.5); circle inclusive d^2<=r^2.
RED: build failed "'Annotation' is not a member of 'viewer'", "'rasterize' ..." (missing functions).
GREEN: build clean (no errors/warnings), ./build/selftest -> ALL OK; amip_viewer builds.
Concerns: arrow pixels may be counted twice in return value (commented shortcut); save_png also fails on size mismatch.

## Fix round 1
Changes (viewer.hpp rasterize): set-lambda counts a pixel only when it changes (`px != label`); removed the arrow shortcut comment; circle branch returns 0 when r2 <= 0.
Tests (selftest.cpp test_raster): zero circle at (5,5) and (5.5,5.5) == 0; off-image circle count == std::count of label and < 0.95*pi*100; horizontal arrow (10.5,50.5)->(30.5,50.5) count == std::count and >= 21; zero-length arrow == 1.
RED: `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake --build build -j; ./build/selftest'` -> `Assertion 'viewer::rasterize(zc,100,100,4,m) == 0' failed` (first failing assert; later asserts not reached before the fix).
GREEN: same command -> ALL OK, no build errors/warnings, build/amip_viewer present.
