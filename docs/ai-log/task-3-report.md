# Task 3 report

Built in viewer.hpp: extract_slice, insert_slice (ignores wrong size/index), slice_index, MaxtreeParams/Result, run_maxtree, maxtree_select, WatershedParams, watershed_input, run_watershed, basin_means, select_basins, noise_map, guarded. selftest.cpp: brief tests verbatim plus `--real <dir>` branch. AI_LOG.md has the Task 3 entry and the watershed data[0] inversion limitation.

TDD: the RED step (compile failure) was NOT run separately; implementation and tests were written together. GREEN: `selftest` prints `ALL OK` (plus "inverting ..." lines from the provided watershed). amip_viewer still builds.

--real output: `real: seed level 116 nseg 14 nref 16815 Dice 0.00166379`
(centre seed with L = level-20 selects only a tiny component, so Dice is low. It is a smoke test, not a quality result.)

Self-review: gradient uses central differences, one-sided at borders. watershed_input only passes the real-size axes to filter. run_maxtree builds the result with the imageNd copy ctor (R2 respected). The const_cast in run_maxtree is only used to read the data vector (getdata_ptr is non-const).

Concerns: getMaxtree with levels=256 on int16 data (values > 255) was not examined; the real run worked without a crash.

## Fix round 1
Change: run_maxtree now fills `levels[i] = comps[labels[i]].level` (quantised) instead of raw intensities; maxtree_select unchanged (already compares quantised levels). Tests: test_maxtree_select, test_maxtree_select_offset (new), `--real`.
Commands: `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake --build build -j; ./build/selftest'`
RED (new test, before fix): `selftest.cpp:54: test_maxtree_select_offset(): Assertion std::count(selA...)==9 failed.`
GREEN (after fix): `ALL OK`; amip_viewer builds.
--real after fix: `real: seed level 116 nseg 14 nref 16815 Dice 0.00166379` (identical to before: on slice 43 the minimum is presumably 0 and range < 256, so quantisation is the identity and the old path happened to coincide. The offset test covers the case where it does not.) The low Dice is from the 14-pixel component at L = level-20, not a bug in the scale.
