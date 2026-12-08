# Task 2 report: Evaluation metrics and CSV

Status: DONE
Commit: 238e1b0 feat(viewer): Dice/Jaccard/volume metrics and CSV log (branch final-assignment-viewer)

## What was built
- `amipractical/final_assignment/viewer.hpp` (new, header-only, namespace `viewer`, includes image_final_assignment.hpp):
  - `struct Overlap { double dice, jaccard; size_t nseg, nref, ninter; };`
  - `overlap(seg, ref)`: counts non-zero voxels; dice = 2*inter/(nseg+nref), jaccard = inter/union; returns 0 for both when the denominator is 0 (no NaN). Asserts equal sizes.
  - `voxel_ml(h)`: pixdim[1]*pixdim[2]*pixdim[3]/1000; returns 0.001 when h is NULL.
  - `append_csv(path, header_line, row)`: writes the header only if the file did not exist; appends the row with '\n'. Asserts the stream opened.
  - Each function carries the `// AI-generated (Claude Opus 5.5), see AI_LOG.md` marker.
- `amipractical/final_assignment/selftest.cpp`: added `#include "viewer.hpp"`, `<cmath>`, `<cstdio>`, `<fstream>`; added `test_overlap` and `test_csv` (verbatim from the brief), called from main.
- `amipractical/final_assignment/CMakeLists.txt`: `viewer.hpp` added to the selftest source list.
- `AI_LOG.md`: Task 2 entry (task text, files touched).

## TDD evidence
RED (tests added, viewer.hpp absent), `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake -S . -B build && cmake --build build -j 2>&1 | grep -E "error|warning: .*viewer|selftest"'`:
```
/home/vagrant/AMIPractical/amipractical/final_assignment/selftest.cpp:3:10: fatal error: viewer.hpp: No such file or directory
gmake[2]: *** [CMakeFiles/selftest.dir/build.make:76: CMakeFiles/selftest.dir/selftest.cpp.o] Error 1
```

GREEN (after viewer.hpp), final run:
```
[50%] Built target selftest
[100%] Built target amip_viewer
inverting ...
ALL OK
selftest exit=0
```
amip_viewer builds. No warnings reference viewer.hpp.

## Self-review
- Overlap math checked by hand against the brief's example (s={1,1,0,0}, r={1,0,1,0}: inter=1, dice=0.5, jaccard=1/3).
- Empty-vs-empty returns 0 for both metrics; the code path avoids division by zero.
- `append_csv` checks existence before opening in append mode, so the header is not duplicated on reruns of the same file.
- No changes to image_final_assignment.hpp.
- Build directory not committed (gitignored).

## Concerns / notes
- The one compiler warning seen in selftest ("required from here" at selftest.cpp:15, getNeighbours in image_final_assignment.hpp) is pre-existing provided code, not from this task.
- `voxel_ml` has no test; the brief did not specify one. Its formula is a one-liner.
- `test_csv` writes to /tmp/amip_selftest.csv, as the brief specifies. Non-portable to Windows, not a concern for the VM.
- `append_csv` asserts on open failure instead of returning an error; consistent with the project's assert style, but a read-only path would abort the viewer.

## Fix round 1 (review findings)
Commit: see `git log -1` on final-assignment-viewer (fix(viewer): guard overlap size mismatch, append_csv reports failure)

Changes:
- Finding 1: `overlap` no longer uses `assert` for the size check. On `seg.size() != ref.size()` it returns a zeroed `Overlap` before any read, so the guard holds under NDEBUG (amip_viewer). Note: ruling R4 said keep the assert too; I dropped it because the follow-up note asked for the zeroed return as the guard and a live assert would abort the selftest mismatch test.
- Finding 2: `append_csv` now returns `bool`. Returns false if the file cannot be opened, or if the stream fails after the write (checked after `close()`). No assert.
- Tests (selftest.cpp): `test_overlap` adds `overlap({1,1,1},{1})` expecting dice=0, jaccard=0, nseg=0. `test_csv` asserts both appends return true and adds `!append_csv("/nonexistent_dir/x.csv", ...)`.

Command: `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake -S . -B build && cmake --build build -j 2>&1 | grep -E " error|Error|warning: .*viewer|Built target"; ./build/selftest; cmake --build build --target amip_viewer'`

Output:
```
[ 75%] Built target amip_viewer
[100%] Built target selftest
inverting ...
ALL OK
```
selftest exit=0; amip_viewer build exit=0.
The earlier "append_csv asserts on open failure" concern above is resolved by this fix.
