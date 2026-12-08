# Task 5 report: ImGui application

Commit 847f732 on final-assignment-viewer. Files: amipractical/final_assignment/main.cpp (rewritten, ~610 lines), AI_LOG.md (Task 5 entry).

## Built
App struct + draw_data_window, draw_mode_window, draw_slice_view, draw_evaluation_window, draw_roi_window, plus helpers (refresh with three dirty flags proc/sel/img, run_volume, save_volume, save_annotations, save_png_view, recompute_rois, handle_image_input, draw_annotation). GLFW/GL init, loop and cleanup kept. Volumes are std::optional with emplace (R2). append_csv failure shows "could not write results.csv" (R5). ROI stats use a fresh scratch mask per annotation, column "std (pop.)".

## Evidence
`ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake -S . -B build && cmake --build build -j ...; ./build/selftest | tail -1'` -> no errors, no main.cpp warnings (only pre-existing narrowing warning in image_final_assignment.hpp:1190); `ALL OK`; build/amip_viewer linked.

## Walk-through of the 7 checks
1. Load + scroll + orig/noise: load_subject emplaces raw (exists-checked), _AD, Brain (size-checked); slice slider/axis combo set proc_dirty -> refresh re-extracts, to_rgba, upload_texture. Noise view = noise_map(raw_sl, ad_sl), radio disabled with tooltip when no AD.
2. Maxtree seed + L: press on InvisibleButton over image -> slice_index -> seed; L slider sets only sel_dirty/img_dirty -> maxtree_select on cached MaxtreeResult, overlap vs extract_slice(mask) shown as slice Dice. L initial = max level/4, range 0..max of quantised levels.
3. Run on volume: run_volume inside guarded (seed -> 3D voxel from axis/slice/u/v); OOM text goes to status line; volume Dice, ml via voxel_ml; Append builds a row at run time (params snapshot) and calls append_csv with the required header; failure -> status.
4. Save NIfTI: copy of raw, data = levels/labels/selection volume by current view, INT32, saveNII; requires a volume run for the same mode; status reports saved/failed. Reload via Data window checks sizes.
5. Watershed: sigma 0-3, levels 2-64, gradient, noise 0-200, lo/hi over raw volume range; labels view blends ws labels; lo/hi -> select_basins; click toggles label in std::set (watershed lines ignored).
6. Annotate: InvisibleButton Activated/Active/Deactivated give press-drag-release (works when dragging outside); circle/arrow keep 2 points, freehand appends points and closes on release (>=3 pts); drawn with ImDrawList (ring polyline, lines+head, closed polyline) only for current axis+slice; ROI table area/mean/std; Save annotations (insert_slice per annotation, label i+1, INT32), Save PNG (view + rasterised annotations, rows flipped to match screen), Clear.
7. Click outside / before load: draw_slice_view returns early without volume; clicks outside never activate the InvisibleButton and slice_index rejects out-of-range; run/save buttons guard a.raw.

## Checklist for the user (VM desktop)
`~/AMIPractical/amipractical/final_assignment/build/amip_viewer ~/AMIPractical/amipractical_data/final_assignment`
1. Load Subj1; scroll slices on all 3 axes; orig and noise views render.
2. Maxtree: click seed in brain, move the "threshold (intensity)" slider: selection changes live, slice Dice > 0.
3. Run on volume: volume Dice or out-of-memory message (app survives); Append adds one row to results.csv (in the working directory).
4. Save NIfTI (in levels/labels/selection view after a volume run), reload it: same dimensions.
5. Watershed levels 16, sigma 1: labels show basins; lo/hi change selection; click toggles a basin.
6. Annotate: one circle, arrow, freehand; ROI table shows area/mean; Save annotations and Save PNG create files.
7. Click outside the image and before loading anything: no crash.

## Concerns
- Not run in the GUI (R3); behaviour verified by reading only.
- Volume maxtree L is on the volume's own quantised scale, which can differ from the slice scale (quantisation uses volume min/max); 11M-voxel maxtree at high levels may be OOM-killed rather than bad_alloc.
- Run on volume blocks the UI while running; toggled basins are not applied to the volume run.
- Annotate mode shows only orig/noise views; results.csv and default output names are relative to the working directory.
- Volume connectivity 26 behaves like 6 (known limitation).

## Fix round 1 (R6, R7, save status)
Commands: `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake --build build -j 2>&1 | grep -E " error|warning: .*main.cpp"; ./build/selftest | tail -1'`
- RED (test_quant_level added to selftest.cpp before the function existed): `selftest.cpp:50:18: error: 'quant_level' is not a member of 'viewer'` (x3).
- GREEN after adding `viewer::quant_level` (viewer.hpp, mirrors getMaxtree integer path, v clamped): 0 errors, no main.cpp warnings, `ALL OK`.
1. R6: maxtree threshold is now T in raw intensity (slider "threshold (intensity)" over the current input's range; ad_min/ad_max added). Slice: L = quant_level(T, slice min, slice max, levels); volume: quant_level(T, volume min, max, levels), so slice and volume select the same intensity threshold. CSV header unchanged; its L column holds T. Covered by selftest test_quant_level.
2. R7: both connectivity combos show tooltip "provided valid_neighbours rejects diagonals: 8/26 behave like 4/6 (see AI_LOG)" (kConnNote, shown on hover via IsItemHovered). CSV still records the connectivity value passed to getMaxtree (a.conn3 / mtp.connectivity in csv_row_for). Walk-through only, no GUI run.
3. Save status: save_volume and save_annotations call fs::remove(path, ec) first, then report "saved" only if the file exists and file_size > 0, else "save failed". Save PNG already used save_png's bool result (unchanged).
