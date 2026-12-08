# AMIP Final Assignment: Brain viewer with maxtree/watershed, evaluation and annotation (design)

On approval, this file is saved to `docs/superpowers/specs/2026-12-08-amip-viewer-design.md` and committed. Then the implementation plan is written (superpowers:writing-plans).

## Context / why
This is the AMIP 2026 final assignment, due **Fri 18 Dec 23:59**, the same day as the exam. The deliverable is a C++ interactive NIfTI viewer, demonstrated on the 6 provided datasets, plus a technical report of at most 8 pages. The report needs "quantitative measures", a discussion of strengths and weaknesses, a train/test set, and a log of all AI prompts and generated code. The look is inspired by FreeSurfer and HCP Workbench, but kept small.

## Goals
1. **Maxtree viewer** using the provided `getMaxtree`, with live parameters. Views: original, maxtree labels, levels, selection.
2. **Watershed viewer** using the provided `GetWatershedImage`, with live parameters. Views: original, noise level, watershed labels, selection.
3. **Load and save NIfTI** from every viewer.
4. **Quantitative evaluation**: Dice, Jaccard and volume (ml) of the segmentation compared with `*Brain.nii.gz`, per slice and per volume, appended to `results.csv` together with the parameters used.
5. **Annotation tools**: circle, arrow and freehand ROI on slices, with ROI stats (area in mm², mean and std intensity), saved as a NIfTI label volume, plus a PNG snapshot through lodepng.

## Non-goals (future work, described in the report)
- 3D surface reconstruction or volume rendering (Workbench-style). Keep it in the report's "further development" section.
- Re-editable vector annotations after saving (they are saved only as a rasterised mask), a file-picker dialog, batch auto-segmentation of all subjects.

## Anti-goals
- Any library beyond libznz, libniftiio, liblodepng and imgui. GLFW/OpenGL come only through the existing ImGui backend in `CMakeLists.txt`. No other languages.
- Code that doesn't compile in the AMIP Vagrant VM.
- AI-written code that isn't marked and logged.

## Constraints and findings
- Data: 6 sets (Pat1–2, Subj1–4) × {raw, `_AD` (anisotropic diffusion), `Brain` mask}. All are int16 (datatype 4), 256×256×176 (Pat) or 256×256×86 (Subj). A voxel counts as brain if its `Brain` value is non-zero.
- `image_final_assignment.hpp` (`aip::imageNd<T>`) already provides: NIfTI load (`imageNd(filename)`) and `saveNII`, `getSlice`/`setSlice` (+ PNG via lodepng), `filter` + `gausskernel`, `addNormalNoise`/`addRicianNoise`, `getMaxtree(levels, connectivity)` + `components` + `getpoints`/`setpoints`, `GetWatershedImage()`.
- **Bugs in the provided routines that slice processing will trigger** (minimal fixes, each logged in the report as a change):
  - `getMaxtree` writes `header->fname`, but slices from `getSlice` have a NULL header, so it crashes. Fix: skip writing the components file when there is no header, and add a flag so 3D runs don't write a huge text file.
  - `GetNNeigbours` reads `dimensions[2]` on 2D images, past the end of `sizes`. Fix: treat dimz as 1 when ndim < 3.
  - `GetWatershedImage` needs non-negative integers. `Hist(max_value+2)` assumes min ≥ 0, and it inverts the image based on `data[0]`. Fix: feed it a quantised copy in [0, N−1].
  - Both routines overwrite `data` with labels, so they always run on a copy.
- `main.cpp` is currently the stock ImGui demo and will be replaced.
- ⚠ The brief says "only **free** AI". Check with the supervisor that Claude Code/Opus is acceptable, or record it in the AI log.
- The brief also says "discuss your idea with the supervisor". Confirm the add-on scope with them.

## Approaches considered (user picked A)
- **A. Live on the current 2D slice + "Run on volume" button (chosen).** Sliders re-run the algorithm on the 256×256 slice instantly. The volume run gives the 3D Dice result and the NIfTI export. Trade-off: 2D and 3D connectivity can give different results, which is discussed in the report.
- B. Full volume only: consistent results, but every change takes seconds, and maxtree on 11M voxels uses a lot of memory. Rejected.
- C. Slice only: the least code, but the Dice score and the NIfTI export cover one slice, so the report numbers are weak. Rejected.

## Design
**Files** (all in `amipractical/final_assignment/`)
- `main.cpp`: GLFW/ImGui setup (kept from the current file) + the app loop and panels.
- `viewer.hpp` (new): display helpers (slice → RGBA texture, label colour map, overlay blend), Dice/Jaccard/volume, annotation types + rasterisation, CSV append.
- `selftest.cpp` (new) + a second `add_executable` in CMake: assert-based checks of Dice, rasterisation, and maxtree/watershed on a tiny synthetic image (also covers the 2D bug fixes).
- `image_final_assignment.hpp`: only the minimal bug fixes listed above.
- `AI_LOG.md` (repo root): every prompt and file given to AI, and which code was AI-generated. Each AI-written function gets a one-line marker comment.

**UI layout** (ImGui windows)
```
+-- Data ----------+  +-- Slice view (texture + overlay + annotation layer) --+
| file list (data/)|  |                                                        |
| Load raw/_AD/mask|  |   axis: [axial|coronal|sagittal]   slice: [====o===]   |
| Save NIfTI as... |  |   view: [orig|labels|levels|noise|selection] alpha [o]|
+-- Mode ----------+  +--------------------------------------------------------+
| (•) Maxtree      |  +-- Evaluation ---------------------------------------+
| ( ) Watershed    |  | slice Dice 0.91  Jacc 0.83 | volume Dice 0.89  ...  |
| ( ) Annotate     |  | [Run on volume]  [Append to results.csv]            |
| params...        |  +-----------------------------------------------------+
+------------------+  +-- ROIs: id | type | slice | area mm² | mean | std ---+
```

**Maxtree mode**
- Parameters: input (raw / `_AD`), levels (quantisation, 2–4096), connectivity (2D: 4/8, 3D: 6/26), threshold level L.
- Click a voxel to choose the seed. The selection is the connected component of voxels with quantised level ≥ L that contains the seed: walk up the parent chain from the seed's component to the ancestor with level ≤ L, then take `getpoints(ancestor)`.
- Views: original, labels (component id, hashed colours), levels (`components[label].level`), selection overlay.

**Watershed mode**
- Parameters: input (raw / `_AD`), Gaussian σ (pre-smoothing via `filter`), gradient-magnitude on/off, quantisation levels N (the main control for over-segmentation), added noise σ (Rician, through `addRicianNoise`, for robustness curves).
- Selection = basins whose mean intensity lies in [lo, hi] (sliders); clicking a basin toggles it.
- Views: original, noise level (raw − `_AD`, i.e. what the diffusion removed; also shows the added noise), labels, selection.

**Evaluation**
- Slice metrics are recomputed live against the same slice of the mask.
- "Run on volume" runs the current mode with the current parameters on the 3D volume, synchronously; the UI pauses during the run. Volume-level metrics come from that run.
- "Append" writes `subject, mode, params…, dice, jaccard, vol_seg_ml, vol_ref_ml` to `results.csv`. Voxel volume comes from `pixdim` in the NIfTI header.
- The report's train/test split: tune parameters on Subj1–4 (train), then report them fixed on Pat1–2 (test). *(my call; easy to swap)*

**Annotate mode**
- Tools: circle (drag to set the radius), arrow (line + head), freehand closed ROI. Each is stored in image coordinates per slice and drawn with ImGui `ImDrawList`.
- ROI table: area in mm², mean and std intensity of the underlying slice (circle and freehand only).
- "Save annotations": rasterises them into an int16 label volume (ROI id per voxel; arrows as 1-px lines) and saves it with the source header via `saveNII`.
- "Save PNG": the current slice + overlay + annotations, rasterised on the CPU and written with lodepng.

**Save NIfTI** (every mode): the current processed volume (labels, levels or selection mask), saved with the loaded file's header so the geometry is preserved.

## Left to the builder
Label colour hash, exact slider ranges, the texture upload path (RGBA8 + `ImGui::Image`), the point-in-polygon method for rasterising freehand ROIs, how to orient and flip the slices for display, and the CSV column order.

## Verification
1. `cmake -S amipractical/final_assignment -B build && cmake --build build`, both on macOS and in the Vagrant VM.
2. `./build/selftest`: all asserts pass (Dice on known masks, a circle's rasterised area ≈ πr², maxtree and watershed on a synthetic 2D image without crashing).
3. Manual demo on Subj1:
   - maxtree, seed in the brain → slice Dice shows a value > 0;
   - "Run on volume" → volume Dice; save NIfTI → reopen it in the viewer;
   - watershed with N = 16, σ = 1 → labels view;
   - annotate a circle → ROI stats; save annotations + PNG.
4. Check that `results.csv` gets one row per append.
