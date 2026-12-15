# AI Log

## Tools used
- Claude Code with Claude Opus 5.5 (brainstorming, plan, and implementation by Claude subagents following the plan).
- Claude Code (Claude Opus 5.5, plus Sonnet/Haiku subagents) was used. The brief says "only free AI": compliance is PENDING confirmation by the supervisor (to be asked by the student before submission).
- Build/test in the AMIP Vagrant VM over `ssh amip`.

## Process
- The design spec and the implementation plan were written by Claude Code (Claude Opus 5.5) from the user's prompt and design answers.
- Each of the six tasks was implemented by a Claude subagent from its brief (plan text plus shared constraints). Implementers: Sonnet (Tasks 1, 3, 4, 5) and Haiku (Tasks 2, 6).
- Task reviewers: Sonnet (Tasks 1-5) and Haiku (Task 6). Re-reviewers after fix rounds: Haiku (Tasks 2, 3, 4) and Sonnet (Task 5); the Task 6 re-review was done by the controller (R9).
- The final whole-branch review was done by Opus; the final fix wave by Sonnet (`docs/ai-log/final-fix-brief.md`).
- The controller (Claude Opus 5.5) wrote the briefs, recorded findings and rulings, and checked builds and selftests in the VM.
- Full briefs, agent reports and the controller ledger (findings, fix rounds, rulings R1-R13) are in `docs/ai-log/`.

## Prompts

### Prompt 1 (brainstorming request)
Files given to AI: Final_assignment_2026.pdf, amipractical/final_assignment/{main.cpp,image_final_assignment.hpp,CMakeLists.txt}, NIfTI headers of the dataset.
> i need to develop a project based on these requirements: /Users/lorenzotecchia/Downloads/Final_assignment_2026.pdf
> I'd like to ideally take inspo from like freesurfer or humanconnectome workbench and use the requirements. So using the watersheds and maxtree rutines that are already in the code @amipractical/final_assignment/ and then maybe add something on top like a 3d reconstruction of the brain with the images provided, or some tool to draw circles and arrows on the images. Please remember that the requirements are strict and we can only use the libraries that are mentioned in the coument for the final assignment.

### Design answers
- Add-on: "1 and 3 plus we're leaving 2 in the plan for further development" (= quantitative evaluation + annotation tools; 3D reconstruction is future work)
- Processing: "A: Slice live + volume" (live 2D slice processing plus a "Run on volume" button)
- Execution: "subagent driven and the vm is at ssh amip"

### Later user messages
- "ok keep going" (sent twice)
- "ok, keep going, and how is it going so far?"
- "what is still running?"
- "where should I run the viewer from? whcih directory?"
- "how can I load the scans from the @amipractical_data/"

### Debugging session (after implementation)
User prompts, verbatim:
- "we need to debug it bc the thing loads fine but after messing up with the GUI the program shuts down. Should we try and make a version we can test on my computer and can run on the vagrant VM?"
- "the vagrant VM is very small and i cannot write > or < characters"
- "try now"
- "i've run the thing again"
- "add the log lines and relaunch it"
- "also there seems to be something wrong with the watershed and matre. For maxtree i only can see a single red dot by clicking on the screen. I was imagining something I can click and run the maxtree building or the watershed with the parameters. I don't understand what is doing right now"
- "looks good like this"

What the AI (Claude Code, Claude Opus 5.5) did: built a sanitizer (ASan/UBSan) copy and temporary step logging (removed afterwards), ran the viewer under gdb on the VM display, and found a segfault in `viewer::maxtree_select` on the first seed click: the maxtree result is stored via `std::optional::emplace` (controller ruling R2), which copies it, and the provided `imageNd` copy constructor did not copy `components`. Fix: header change 5 (copy `components`), a bounds guard in `maxtree_select`, and the regression test `test_maxtree_result_copy` (failed before the fix, passes after). The "single red dot" was the seed marker: results are shown only after switching the view to labels / levels / selection; the user chose to keep this behaviour.

### Results and UX session (2026-12-10)
User prompts and answers, verbatim:
- "let's work a bit more on the viewer and the suff we have in the plan, let's look at where we are rn and what is the nexy step for us"
- "I've done GUI checks manually everything seems to be working the intended way."
- "let's do point 1 and 2 " (= report numbers + viewer UX polish), then the choices "Headless sweep" and "You pick, viewer shows" (seeds)
- "should I wait for your shell to finish to reload the VM to include the GUI?"
- "ive clicked AD but nothing is going on the image"
- "no i think it words i just needed to understand"
- "what are these seeds?"
- the six seed voxels (listed in docs/results/summary.md)
- "bro why are we doing this I don't understand"
- "the first check is okay. what does AD stand for?"

What the AI (Claude Code, Claude Opus 5.5) did:
- It moved the volume pipeline from main.cpp into viewer.hpp (`RunParams`, `kCsvHeader`, `csv_params`, `VolumeResult`, `run_volume`, `csv_row`), so the GUI and the new `selftest --eval` mode give the same numbers. Covered by `test_run_volume`, which failed before the code existed and passes after.
- The CSV header changed: `L` is renamed `T` (it always held T), and `seed_x,seed_y,seed_z` are added.
- Viewer UX:
  - a seed click or basin toggle switches the `orig` view to `selection`;
  - the Mode window shows the seed voxel (x,y,z);
  - "slice Dice: click a seed first" replaces 0.000 before a seed;
  - a stale volume result (parameters changed since the run) shows a warning, and Save NIfTI refuses it;
  - `orig` shows the AD slice when AD is the input.
- It ran the train/test experiments in the VM and wrote `docs/results/` (train.csv, test.csv, summary.md). The protocol and findings are in summary.md.

### Viewer refresh session (2026-12-13)
User prompts, verbatim:
- "is there a way to improve the viewer? by adding responsiveness to the window resizing, the image loaded seems stretched and the interface looks old"
- "start the VM and check how's the implementation rn, but the changes look good to me, before though if not done already let's commit the work done so far so we can always come back to it we don't like the changed product"
- "spell the acronym ROI in the GUI"
- "yes" (to swapping the "axial" and "sagittal" names in the viewer and correcting them in the report)
- "the responsiveness, the gui and the centering of the loaded image are good, but could you please make the image not so zoomed bc you can see artifacts when the image is soo zoomed in"
- "the levels sliders for both the watershed and the maxtree are too high there are some values that don't affect any change in the image, so they can be dropped,"
- "make cherrypicked screenshot of the functionalities of the viewer"

What the AI (Claude Code, Claude Opus 5.5) did (design: docs/superpowers/specs/2026-12-13-viewer-refresh-design.md; files: main.cpp, viewer.hpp, selftest.cpp):
- Layout: the five panels are tiled from the window size on every frame (`draw_layout`), with a status line at the bottom. `imgui.ini` is no longer read or written, so the saved file was removed. Minimum window size 1100x640.
- Proportions: the slice is centred and scaled to fit (`viewer::fit_size`, covered by `test_fit_size`, which failed before the code existed). x and y are drawn 1:1 and z by a "slice thickness" slider (default 2 mm, display only). This replaces "square pixels" and the header spacing on screen.
- Zoom: the slice is drawn at no more than 2 screen pixels per mm and smoothed on screen (linear texture filter instead of nearest). Saved PNG and NIfTI files keep the exact voxels.
- Look: flat dark theme, system font, captions above the controls, "Regions of interest" instead of "ROIs".
- Axis names: fixed x is now called axial and fixed z sagittal, which matches all six scans (they were swapped). Only the names changed, not the slices or voxel indices.
- The report and docs/results/summary.md said the max-tree seeds were on the corpus callosum in the mid-sagittal slice x=128. Plotting the seeds on the scans showed x=128 is an axial slice and none is on the corpus callosum; both texts were corrected. The seeds and results are unchanged.
- Levels sliders: the max-tree slider now ends at the intensity range of the loaded input (255 on AD) instead of 4096, because `getMaxtree` gives an identical tree from there on (checked in `test_quant_level` and on Subj1 and Subj4). The watershed slider ends at 32 instead of 64. Values of 33-64 did still change the result, but mostly added over-segmentation, and the train Dice already falls from 8 to 32 levels.
- Screenshots: the viewer was operated in the VM by a click-and-capture script, with the settings from the report; the pictures are in the report folder (figures/viewer). The volume results shown in the GUI for Subj1 (max-tree and watershed) are identical to the `selftest --eval` rows.
- Segmentation, Dice, ml and region areas are unchanged.
- Checked in the VM with screenshots: three window sizes, all three axes, a max-tree seed and volume run, watershed on Pat1, a circle, PNG and annotation export.

### Generated documents
- Design: docs/superpowers/specs/2026-12-08-amip-viewer-design.md
- Plan: docs/superpowers/plans/2026-12-08-amip-viewer.md (each task is implemented by a Claude subagent from that plan text)

### Task 1 (header fixes, accessors, selftest)
Task text: plan Task 1. Files touched: amipractical/final_assignment/image_final_assignment.hpp, CMakeLists.txt, selftest.cpp, AI_LOG.md, .gitignore.

## Changes to provided code (image_final_assignment.hpp, each marked `CHANGED (final assignment)`)
1. `imageNd(std::initializer_list<size_t>)`: `strides[0] = 1` and `dims.begin()[i-1]`; the original left strides[0] unset and read dims off by one, giving wrong sizes and empty data.
2. Added `getheader()` and `getcomponents()`: the viewer needs the header and maxtree components.
3. `getMaxtree(..., bool write_components = true)`: the components file is written only if `write_components && header != NULL`; slice images have no header and previously crashed on `header->fname`.
4. `GetNNeigbours`: `dimy`/`dimz` default to 1 when `ndim` is lower; the original read `dimensions[2]` past the end for 2D images.
5. Copy constructor and assignment operator now also copy `components`. The originals dropped the maxtree, so the GUI (which stores a copy of the maxtree result) crashed with a segfault in `maxtree_select` on the first seed click. Found with gdb during the post-implementation debugging session; covered by `test_maxtree_result_copy`.

## Known limitations of provided code
- `valid_neighbours(..., delta=1)` rejects diagonal offsets, so connectivity 8 / 26 behave like 4 / 6. Reported, not fixed.

### Task 2 (evaluation metrics and CSV)
Task text: plan Task 2 (Dice/Jaccard overlap, voxel volume in ml, append-only CSV log; TDD tests in selftest). Files touched: amipractical/final_assignment/viewer.hpp (new), selftest.cpp, CMakeLists.txt (viewer.hpp added to selftest sources), AI_LOG.md.

### Task 3 (slice I/O, maxtree and watershed pipelines)
Task text: plan Task 3 (extract/insert slice, slice_index, run_maxtree + maxtree_select, watershed_input/run_watershed, basin_means/select_basins, noise_map, guarded; `selftest --real <datadir>` branch). Files touched: amipractical/final_assignment/viewer.hpp, selftest.cpp, AI_LOG.md.
Limitation: `GetWatershedImage` inverts the data whenever `data[0] < max/2`, so which intensities form basins depends on the pixel at index 0 (a bright corner pixel suppresses the inversion). Kept as provided, not changed.

Task 3 fix: `MaxtreeResult::levels` now holds the quantised component level (`components[label].level`), the scale `maxtree_select` compares L with. Added test_maxtree_select_offset. Files: viewer.hpp, selftest.cpp.

### Task 4 (annotations, display helpers, PNG)
Task text: plan Task 4 (Annotation + rasterize circle/freehand/arrow, roi_stats, label_color, to_rgba, blend, save_png; TDD tests test_raster/test_display_png). Files touched: amipractical/final_assignment/viewer.hpp, selftest.cpp, AI_LOG.md.

### Task 5 (ImGui application)
Task text: plan Task 5 (replace the stock imgui demo in main.cpp with the viewer app: Data, Slice view, Mode, Evaluation, ROIs windows; maxtree / watershed / annotate modes; volume run, CSV, NIfTI/PNG export). Files touched: amipractical/final_assignment/main.cpp, AI_LOG.md. GUI checks are manual (run by the user in the VM desktop).

Task 5 fix round 1: maxtree threshold is now an intensity T (raw units) converted per image with viewer::quant_level (mirrors getMaxtree integer quantisation), so slice and volume agree; the CSV `L` column holds T. Connectivity combos carry a tooltip: provided valid_neighbours rejects diagonals, so 8/26 behave like 4/6. Save NIfTI / annotations remove any older file first and check size > 0. Files: viewer.hpp, selftest.cpp, main.cpp.

### Task 6 (report hand-off)
Task text: plan Task 6 (complete this log: AI-generated code list with markers, full prompt history, future work; commit `docs: complete AI log`). Files touched: AI_LOG.md, docs/ai-log/ (new: task briefs 1-6, agent reports 1-5, shared constraints and the controller ledger, copied from the git-ignored AI workspace so the prompts given to the agents are in the repo).

## AI-generated code
Files produced or changed by AI, with the grep counts used to check the markers:
- `amipractical/final_assignment/main.cpp`: entirely rewritten by AI. The GLFW/OpenGL/ImGui init, main loop and cleanup boilerplate comes from the ImGui example. AI-written functions are marked.
- `amipractical/final_assignment/viewer.hpp`: entirely AI-written (new file).
- `amipractical/final_assignment/selftest.cpp`: entirely AI-written (new file).
- `amipractical/final_assignment/CMakeLists.txt`: only the selftest target (`add_executable(selftest ...)`, its include, link and `-UNDEBUG` lines, about 6 lines). The rest is the provided file.
- `amipractical/final_assignment/image_final_assignment.hpp`: only the 9 lines marked `CHANGED (final assignment)` (checked with grep). The rest is the provided file:
  - line 348: `strides[0] = 1; // strides[0] was uninitialised/0, so data size was 0`
  - line 351: `sizes[i - 1] = dims.begin()[i - 1]; // off-by-one read past dims`
  - line 374: `components = rhs.components;` in the copy constructor (copies lost the maxtree)
  - line 403: `components = rhs.components;` in the assignment operator (same)
  - line 665: `// accessors needed by the viewer` (introduces the `getheader()` and `getcomponents()` accessors below it)
  - line 1210: `const bool write_components = true` parameter of `getMaxtree`, marked `// optional components file`
  - line 1423: `// header is NULL for slice images; file writing optional` (the components file is written only when `write_components && header != NULL`)
  - lines 1591, 1592: `dimy`/`dimz` defaults in `GetNNeigbours`, `// avoid reading past dimensions[] for 1D/2D` and `// same, for 2D`
- `.gitignore`: the `amipractical/final_assignment/build/` entry.
- Documents: `docs/superpowers/specs/2026-12-08-amip-viewer-design.md`, `docs/superpowers/specs/2026-12-13-viewer-refresh-design.md`, `docs/superpowers/plans/2026-12-08-amip-viewer.md`, `AI_LOG.md`, `docs/ai-log/`.

Checks (run from the repo root):
- `grep -n "AI-generated" amipractical/final_assignment/*.cpp amipractical/final_assignment/*.hpp | wc -l` gives **64** (viewer.hpp 25, main.cpp 29, selftest.cpp 10, image_final_assignment.hpp 0).
- `grep -n "CHANGED (final assignment)" amipractical/final_assignment/image_final_assignment.hpp` gives **9** lines (no other AI changes to that header).

## Report caveats
- The header pixdim is (2,1,1) with no qform/sform, which is implausible: the Subj1 brain mask spans 135x178x70 voxels, i.e. 270 mm along x at 2 mm. ml values = voxel count x header voxel volume (0.002 ml) and can be rescaled. The slice view ignores the header and uses a slice thickness slider (display only).
- The 2 mm most likely belongs to z: at 1x1x2 mm the Subj1-4 and Pat2 brain masks measure about 133-147 x 162-182 x 130-142 mm. The voxel volume is then the same 2 mm^3, so their ml values hold. Pat1 has 176 slices and fits about 1.5 mm, so its ml values would be about 1/3 too high.
- Region areas use the header too: on sagittal slices (fixed z, the default view) they are 2x too large if x is really 1 mm, and on axial slices (fixed x) 2x too small.
- The axis names fit the provided scans only; the viewer does not read the orientation from the header (it has no qform/sform). Documents from before 2026-12-13 in docs/ use the old, swapped names.
- Gradient-mode watershed uses the corner-pixel workaround (data[0] set to levels-1 so the provided GetWatershedImage does not invert).
- The noise view shows raw - AD only; it does not show the added Rician noise (spec deviation).
- Noise-sigma runs are not reproducible (no fixed seed).
- Outputs (results.csv, NIfTI, PNG) are written relative to the working directory.
- The provided imageNd destructor frees the header with free(), leaking NIfTI data buffers (about 69 MB per Pat load), so restart between heavy runs.
- Volume maxtree on Pat (11.5M voxels) may be killed by the Linux OOM killer instead of raising bad_alloc.

## Future work
- 3D surface reconstruction with raw OpenGL, in the spirit of HCP Workbench (surface meshes from the segmentation, rendered and viewable in 3D). Out of scope per the design spec; the delivered scope is the 2D slice viewer, maxtree/watershed processing, evaluation and annotation.
- Manual GUI checks for Task 5 (seven checks, listed in `docs/ai-log/task-5-report.md`) were not run by the agents. The user ran them in the VM desktop, and all passed (2026-12-10).
- Noise-robustness curves (watershed with added Rician noise) were not run, because the noise has no fixed seed.

## Known limitations and deferred findings
Recorded in `docs/ai-log/ledger.md` as deferred minor findings (not fixed):
- Task 2: CSV header is skipped if the file exists but is empty; `voxel_ml` ignores `xyzt_units` and `pixdim <= 0` and has no test; the one-empty overlap case is untested; the test uses a /tmp path.
- Task 3: `extract_slice` has no index bounds check (out-of-bounds read under NDEBUG); `guarded` does not catch `std::length_error`; `real_run` does not check that the files loaded; `insert_slice` silently ignores a bad size or index.
- Task 4: `roi_stats` standard deviation is population std (the table labels it "std"); the circle loop is not clipped to the image and huge float-to-long casts are undefined on NaN; `blend` does not clamp alpha; no tests for a too-small mask, `to_rgba` with hi == lo, or a PNG pixel round-trip; `save_png` loses the failure reason. The shared-mask ROI staleness was handled in Task 5 (per-annotation scratch mask).
- Task 5: (fixed 2026-12-10: a stale volume result is flagged and Save refuses it; the slice-Dice hint appears before a seed) `guarded` only catches `bad_alloc`, and unguarded copies remain; a corrupt `.nii.gz` still dereferences NULL, and the old ad/mask are kept after a failed load; the noise sigma redraws on every refresh (no fixed seed); the GL texture is not deleted; output paths (`results.csv`, default output names) are relative to the working directory; toggled basins are slice-local (the status should say so); `fs::remove` error code ignored on save; threshold T is kept (clamped) on input switch. Still open: the CSV header changed on 2026-12-10, so an older results.csv gets mixed headers (rename it first).
- Volume maxtree at high levels can be killed by the OOM killer rather than raising `bad_alloc`, and the volume run blocks the UI while it runs.
- Known limitations of the provided code (diagonal connectivity, watershed inversion depending on `data[0]`) are listed above under "Changes to provided code" and "Task 3".
