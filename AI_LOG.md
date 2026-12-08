# AI Log

## Tools used
- Claude Code with Claude Opus 5.5 (brainstorming, plan, and implementation by Claude subagents following the plan).
- Build/test in the AMIP Vagrant VM over `ssh amip`.

## Prompts

### Prompt 1 (brainstorming request)
Files given to AI: Final_assignment_2026.pdf, amipractical/final_assignment/{main.cpp,image_final_assignment.hpp,CMakeLists.txt}, NIfTI headers of the dataset.
> i need to develop a project based on these requirements: /Users/lorenzotecchia/Downloads/Final_assignment_2026.pdf
> I'd like to ideally take inspo from like freesurfer or humanconnectome workbench and use the requirements. So using the watersheds and maxtree rutines that are already in the code @amipractical/final_assignment/ and then maybe add something on top like a 3d reconstruction of the brain with the images provided, or some tool to draw circles and arrows on the images. Please remember that the requirements are strict and we can only use the libraries that are mentioned in the coument for the final assignment.

### Design answers
- Add-on: "1 and 3 plus we're leaving 2 in the plan for further development" (= quantitative evaluation + annotation tools; 3D reconstruction is future work)
- Processing: "A: Slice live + volume" (live 2D slice processing plus a "Run on volume" button)
- Execution: "subagent driven and the vm is at ssh amip"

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
