### Task 5: The ImGui application

**Files:** Replace `amipractical/final_assignment/main.cpp`. Keep its GLFW/ImGui init, main loop and cleanup; remove the demo windows.

**Interfaces:**
- Consumes everything from `viewer.hpp`.
- Produces no API; this task ends with manual verification only.

**What the app does** (the spec's UI layout applies; the windows are Data, Slice view, Mode, Evaluation, ROIs):
- **State:**
  - volumes: `raw`, `ad`, `mask` (each a `std::optional<aip::imageNd<int>>`)
  - a processed volume: `vol_labels` plus `vol_sel`
  - axis, slice, view enum, overlay alpha, mode enum, `MaxtreeParams` / `WatershedParams`, seed, L, lo/hi, toggled basins, `std::vector<Annotation>`, status string
- **Data window:**
  - The list of `*.nii.gz` files in the data folder, excluding `_AD` and `Brain` (`std::filesystem`).
  - Load picks up `<name>_AD` and `<name>Brain` if they exist (Review Focus 3).
  - A "Save NIfTI as" text field + button. It saves the current processed volume: maxtree levels or labels, watershed labels, or the selection, depending on the view. Use a copy of `raw` (which keeps the header), `setNIIdatatype(NIFTI_TYPE_INT32)`, then `saveNII`.
- **Slice view:**
  - One GL texture (RGBA8; `glTexImage2D` on each change) shown with `ImGui::Image((ImTextureID)(intptr_t)tex, …)`. Flip v for display.
  - The mouse position goes through `slice_index`; clicks outside the image are ignored (Review Focus 2).
  - The image is re-processed only when a parameter, slice or axis changes (cache via a dirty flag), not every frame.
- **Views:**
  - orig
  - labels (`blend` the labels)
  - levels (grey `to_rgba` of `levels`)
  - noise: `noise_map(raw, ad)`; disabled with a tooltip if there's no `_AD`
  - selection: `blend` the selection with label 1
- **Maxtree mode:**
  - input combo raw / AD
  - levels `SliderInt` 2–4096
  - connectivity combo 4/8 (slice) and 6/26 (volume)
  - L slider over the levels range
  - click to set the seed
- **Watershed mode:**
  - input combo
  - σ 0–3
  - gradient checkbox
  - levels 2–64
  - noise σ 0–200
  - lo/hi sliders over the intensity range
  - click to toggle a basin
- **Evaluation:**
  - Slice Dice/Jaccard is computed live against `extract_slice(mask)`; it shows "no Brain mask" if there's no mask file.
  - "Run on volume": runs the same pipeline on the whole volume inside `guarded`, then computes volume metrics and volumes in ml via `voxel_ml`. The seed for volume maxtree is the 3D voxel of the current slice seed.
  - "Append to results.csv" header: `subject,mode,input,levels,connectivity,L,sigma,gradient,ws_levels,noise_sigma,lo,hi,dice,jaccard,vol_seg_ml,vol_ref_ml`
- **Annotate mode:**
  - tool combo Circle/Arrow/Freehand
  - press-drag-release makes a circle or arrow; freehand collects points while the button is held and closes on release
  - draw with `ImDrawList` (`AddCircle`, `AddLine` + head, `AddPolyline` closed) for the annotations on the current axis and slice
  - ROI table via `roi_stats`, with pixel area = the two in-plane pixdims
  - "Save annotations": rasterise each annotation into a zero int volume with `insert_slice`, label = index+1, then save as NIfTI
  - "Save PNG": `to_rgba` + `blend` + rasterised annotations → `save_png`
  - "Clear"

- [ ] **Step 1: Implement `main.cpp` as described.** Build in the VM. Expected: `amip_viewer` and `selftest` build with no new warnings, and selftest prints `ALL OK`.
- [ ] **Step 2: Manual run in the VM GUI.** The user runs this on the VM desktop; an agent can't drive it over ssh: `~/AMIPractical/amipractical/final_assignment/build/amip_viewer ~/AMIPractical/amipractical_data/final_assignment`. Check each of these and note pass/fail in the commit message:
  1. Load Subj1; scroll the slices on all 3 axes; the orig and noise views render.
  2. Maxtree with a seed in the brain, then adjust L: the selection overlay changes live and slice Dice is > 0.
  3. Run on volume: a volume Dice appears, or the out-of-memory message (the app survives); Append adds one row to `results.csv`.
  4. Save NIfTI, then load the saved file in the viewer: same dimensions.
  5. Watershed with levels = 16, σ = 1: the labels view shows basins; adjusting lo/hi changes the selection; clicking toggles a basin.
  6. Annotate: one circle, one arrow, one freehand; the ROI table shows area and mean; Save annotations + Save PNG create the files.
  7. Click outside the image and before loading anything: no crash.
- [ ] **Step 3: Append to the AI log and commit:** `feat: AMIP viewer app (maxtree, watershed, evaluation, annotation)`

