# AMIP Viewer Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** An ImGui NIfTI viewer with maxtree and watershed modes, Dice evaluation against the `Brain` masks, and slice annotation tools.

**Architecture:**
- Pure, GUI-free processing and evaluation code goes in `viewer.hpp` and is unit-tested by `selftest.cpp`.
- `main.cpp` is only the ImGui/GLFW shell that calls into it.
- The provided `aip::imageNd` in `image_final_assignment.hpp` gets a few minimal, logged fixes and accessors.
- Slices are processed as 3D images of size `{nx, ny, 1}`, so every provided routine sees 3D.

**Tech Stack:** C++17, CMake, imgui (GLFW + OpenGL3 backend), libniftiio, libznz, liblodepng. Nothing else.

**Spec:** `docs/superpowers/specs/2026-12-08-amip-viewer-design.md`

## Global Constraints

- Only libznz, libniftiio, liblodepng, imgui (+ the GLFW/OpenGL that the existing imgui backend already links). Only the C++ standard library besides those. No other languages.
- Must compile and run in the AMIP Vagrant VM.
- **Build and test in the VM over `ssh amip`.** The Mac has no niftiio, lodepng or imgui. The VM's `~/AMIPractical` is live-synced with this repo, so edit on the Mac and build there. The VM is Ubuntu arm64 with imgui 1.90.1 and 3.9 GB RAM.
  - Build: `ssh amip 'cd ~/AMIPractical/amipractical/final_assignment && cmake -S . -B build && cmake --build build -j'`
  - Test: `ssh amip '~/AMIPractical/amipractical/final_assignment/build/selftest'`
  - Don't commit `build/`: add `amipractical/final_assignment/build/` to `.gitignore` in Task 1.
- **Every AI-written function** gets a one-line marker comment `// AI-generated (Claude Opus 5.5), see AI_LOG.md`.
- **Every task appends to `AI_LOG.md`**: the prompt or task text given and the files it touched.
- **Changes to `image_final_assignment.hpp`** are only the ones Task 1 lists. Each is marked `// CHANGED (final assignment): <why>`.
- **Volume type:** all processing uses `aip::imageNd<int>`. Label volumes are saved with `setNIIdatatype(NIFTI_TYPE_INT32)` so label ids > 32767 survive.
- **Data folder:** the default is `argv[1]`, falling back to `../../../amipractical_data/final_assignment` (relative to `final_assignment/build`).
- **Datasets:** `Pat1, Pat2, Subj1..Subj4`. Each has `<name>.nii.gz` (raw), `<name>_AD.nii.gz` and `<name>Brain.nii.gz` (non-zero = brain). All are int16, 256×256×{176 | 86}.

## Review Focus

1. **Volume maxtree on 11.5M voxels can run out of memory in the VM.** "Run on volume" must catch `std::bad_alloc`, show "out of memory, lower levels" and keep the app alive. Test in Task 3.
2. **Clicking outside the image, or before a scan is loaded, does nothing** and doesn't crash (no out-of-range index). Test in Task 3 (`slice_index` bounds) + manual check in Task 5.
3. **A scan with no matching `_AD` or `Brain` file still loads.** The noise view and Dice are then disabled with a message, not a crash. Task 5, manual.
4. **Seed in background, empty selection, or empty mask:** Dice returns 0 (not NaN) when both are empty or one is empty. Test in Task 2.
5. **Freehand ROI with fewer than 3 points, or a circle of radius 0,** rasterises to 0 pixels and the stats show area 0 without dividing by zero. Test in Task 4.

---

### Task 1: Header fixes, accessors, self-test target, AI log

**Files:**
- Modify: `amipractical/final_assignment/image_final_assignment.hpp` (empty-image constructor ~l.344; `getsize` area ~l.654; `getMaxtree` ~l.1200 and l.1415; `GetNNeigbours` ~l.1583)
- Modify: `amipractical/final_assignment/CMakeLists.txt`
- Create: `amipractical/final_assignment/selftest.cpp`, `AI_LOG.md` (repo root)

**Interfaces:**
- Produces, on `aip::imageNd<T>`:
  - `imageNd(std::initializer_list<size_t> dims)`, now correct: sizes == dims, `getdata_ptr()->size()` == product.
  - `nifti_image *getheader()`
  - `std::vector<component> &getcomponents()`
  - `bool getMaxtree(level_t levels, char connectivity, std::string method = "Berger", bool write_components = true)`
- Produces the `selftest` executable; later tasks add test functions to `selftest.cpp` and call them from `main()`.

- [ ] **Step 1: Check the VM build baseline.** Add `amipractical/final_assignment/build/` to `.gitignore`, then run the Build command. Expected: the unchanged `amip_viewer` builds. If it doesn't, report the error before changing anything.
- [ ] **Step 2: Write the failing tests** in `selftest.cpp` (a plain `main` that calls each `test_*` and prints `ALL OK`; use `assert`, and compile with `-UNDEBUG`):

```cpp
void test_ctor() { aip::imageNd<int> im({4, 3, 1}); assert(im.getdata_ptr()->size() == 12); assert(im.getsize(0) == 4 && im.getsize(1) == 3); }
void test_maxtree_no_header() {  // slice-like image, NULL header: must not crash
  aip::imageNd<int> im({6, 6, 1}); auto &d = *im.getdata_ptr();
  for (size_t y = 1; y < 3; y++) for (size_t x = 1; x < 3; x++) d[y*6+x] = 10; // one bright 2x2 square
  assert(im.getMaxtree(16, 4, "Berger", false));
  assert(im.getcomponents().size() >= 2);
}
void test_watershed_2d() { aip::imageNd<int> im({5, 5}); (*im.getdata_ptr())[12] = 4; assert(im.GetWatershedImage()); } // 2D: no dimz read past end
```

- [ ] **Step 3: Add the `selftest` target to CMake.** Add `add_executable(selftest selftest.cpp image_final_assignment.hpp)` with the same include dirs and the nifti/znz/lodepng/z/m links as `amip_viewer`, but no imgui, GLFW or GL. Add `target_compile_options(selftest PRIVATE -UNDEBUG)`. Build. Expected: `test_ctor` fails (size 0, from the off-by-one), or the build fails because `getcomponents` is missing.
- [ ] **Step 4: Apply the header changes,** each marked `// CHANGED (final assignment)`:
  - **Constructor:** set `strides[0] = 1` and use `sizes[i-1] = dims.begin()[i-1]`.
  - **Accessors:** add `getheader()` and `getcomponents()` next to `getsize`.
  - **`getMaxtree`:** add the `write_components` parameter. Write the components file only `if (write_components && header != NULL)`.
  - **`GetNNeigbours`:** `int dimz = ndim > 2 ? dimensions[2] : 1;`, and likewise `dimy` for ndim < 2.
- [ ] **Step 5: Build and run selftest in the VM.** Expected: `ALL OK`. `amip_viewer` still builds.
- [ ] **Step 6: Create `AI_LOG.md`.** Add sections "Tools used", "Prompts" (paste the user's original brainstorming request and both design answers), and "Changes to provided code" (the 4 changes above, one line each, with why). Add a "Known limitations of provided code" section with one finding: `valid_neighbours(…, delta=1)` rejects diagonal offsets, so connectivity 8/26 behave like 4/6. That's a report point; don't fix it.
- [ ] **Step 7: Commit:** `git commit -m "fix(header): slice-safe maxtree/watershed, accessors; add selftest"`

### Task 2: Evaluation metrics and CSV

**Files:** Create `amipractical/final_assignment/viewer.hpp` (namespace `viewer`, header-only, includes `image_final_assignment.hpp`); modify `selftest.cpp`.

**Interfaces:**
- Produces:
  - `struct Overlap { double dice, jaccard; size_t nseg, nref, ninter; };`
  - `Overlap overlap(const std::vector<uint8_t> &seg, const std::vector<int> &ref);` (ref non-zero = brain; sizes must match, else assert)
  - `double voxel_ml(nifti_image *h);` (`pixdim[1]*pixdim[2]*pixdim[3] / 1000`; returns 0.001 when `h` is NULL)
  - `void append_csv(const std::string &path, const std::string &header_line, const std::string &row);` (writes `header_line` first only if the file doesn't exist yet)

- [ ] **Step 1: Failing tests:**

```cpp
void test_overlap() {
  std::vector<uint8_t> s{1,1,0,0}; std::vector<int> r{1,0,1,0};
  auto o = viewer::overlap(s, r); assert(std::abs(o.dice - 0.5) < 1e-9 && std::abs(o.jaccard - 1.0/3) < 1e-9);
  auto e = viewer::overlap({0,0}, {0,0}); assert(e.dice == 0 && e.jaccard == 0); // Review Focus 4: no NaN
  assert(viewer::overlap({1,1}, {1,1}).dice == 1);
}
void test_csv() { auto p = "/tmp/amip_selftest.csv"; std::remove(p); viewer::append_csv(p, "a,b", "1,2"); viewer::append_csv(p, "a,b", "3,4");
  std::ifstream f(p); std::string all((std::istreambuf_iterator<char>(f)), {}); assert(all == "a,b\n1,2\n3,4\n"); }
```

- [ ] **Step 2: Run.** Expected: compile failure (no `viewer.hpp`).
- [ ] **Step 3: Implement** the signatures above in `viewer.hpp`.
- [ ] **Step 4: Run.** Expected: `ALL OK`.
- [ ] **Step 5: Append to the AI log and commit:** `feat(viewer): Dice/Jaccard/volume metrics and CSV log`

### Task 3: Slice I/O and the maxtree and watershed pipelines

**Files:** Modify `viewer.hpp`, `selftest.cpp`.

**Interfaces:**
- Consumes: Task 1 accessors; `overlap` from Task 2.
- Produces (axis 0 = sagittal (fixed x), 1 = coronal (fixed y), 2 = axial (fixed z)):
  - `aip::imageNd<int> extract_slice(aip::imageNd<int> &vol, int axis, size_t index);`: returns `{nu, nv, 1}`, where (u, v) are the two remaining axes in increasing order.
  - `void insert_slice(aip::imageNd<int> &vol, int axis, size_t index, const std::vector<int> &values);`
  - `bool slice_index(size_t nu, size_t nv, float u, float v, size_t &out);`: false if u or v is outside `[0, n)`.
  - `struct MaxtreeParams { int levels = 256; int connectivity = 4; };`
  - `struct MaxtreeResult { aip::imageNd<int> tree; std::vector<int> labels, levels; };`, where `tree` holds the components.
  - `MaxtreeResult run_maxtree(const aip::imageNd<int> &in, const MaxtreeParams &p);`: works on a copy and passes `write_components = false`.
  - `std::vector<uint8_t> maxtree_select(MaxtreeResult &r, size_t seed, long L);`
  - `struct WatershedParams { double sigma = 1.0; bool gradient = true; int levels = 16; double noise_sigma = 0; };`
  - `std::vector<int> watershed_input(const aip::imageNd<int> &in, const WatershedParams &p);`: returns a quantised copy in `[0, levels-1]`.
  - `std::vector<int> run_watershed(const aip::imageNd<int> &in, const WatershedParams &p);`: returns labels.
  - `std::vector<double> basin_means(const std::vector<int> &labels, const std::vector<int> &intensity);`: indexed by label.
  - `std::vector<uint8_t> select_basins(const std::vector<int> &labels, const std::vector<double> &means, double lo, double hi, const std::set<int> &toggled);`: keep a basin if its mean is in `[lo, hi]`, then XOR with the toggled set. Label 0 (the watershed line) is never selected.
  - `std::vector<int> noise_map(const std::vector<int> &raw, const std::vector<int> &ad);`: returns `raw - ad`.
  - `template <class F> std::string guarded(F f);`: runs `f()` and returns `""`, or `"out of memory, lower levels"` on `std::bad_alloc`.

**Algorithm notes** (the parts the signatures don't settle):
- **`maxtree_select`:** let `c = labels[seed]`. While `c != 0`, the parent `p = comps[c].parent` differs from `c`, and `comps[p].level >= L`, set `c = p`. If `comps[c].level < L`, return all zeros. Otherwise mark `tree.getpoints(c)`.
- **`watershed_input` order:**
  1. Copy the input.
  2. If `noise_sigma > 0`, call `addRicianNoise(0, noise_sigma)`.
  3. If `sigma > 0`, call `filter(gausskernel(sigma), d)` for each d whose size is > 1. This works because slices are `{nu, nv, 1}`, i.e. 3D.
  4. If `gradient`, take the central-difference gradient magnitude over the axes whose size is > 1.
  5. Linearly rescale to `[0, levels-1]`.
- **`run_watershed`:** run `GetWatershedImage()` on an image holding the `watershed_input` data. The routine's `data[0] < max/2` inversion still applies. Record its effect in the AI log's limitations section, and don't change it.

- [ ] **Step 1: Failing tests:**

```cpp
aip::imageNd<int> two_squares() { aip::imageNd<int> im({10,10,1}); auto &d=*im.getdata_ptr();
  for (int y=1;y<4;y++) for (int x=1;x<4;x++) d[y*10+x]=100;   // square A (9 px)
  for (int y=6;y<9;y++) for (int x=6;x<9;x++) d[y*10+x]=50;    // square B (9 px)
  return im; }
void test_slices() { aip::imageNd<int> v({4,3,2}); auto &d=*v.getdata_ptr(); std::iota(d.begin(),d.end(),0);
  auto s = viewer::extract_slice(v, 2, 1); assert(s.getsize(0)==4 && s.getsize(1)==3 && (*s.getdata_ptr())[0]==12);
  auto c = viewer::extract_slice(v, 0, 3); assert(c.getsize(0)==3 && c.getsize(1)==2 && (*c.getdata_ptr())[1]==7);
  viewer::insert_slice(v, 2, 0, std::vector<int>(12, -1)); assert(d[0]==-1 && d[11]==-1 && d[12]==12);
  size_t i; assert(!viewer::slice_index(4,3,-0.5f,1,i) && !viewer::slice_index(4,3,4.0f,0,i) && viewer::slice_index(4,3,1.2f,2.7f,i) && i==9); }
void test_maxtree_select() { auto r = viewer::run_maxtree(two_squares(), {256, 4});
  auto selA = viewer::maxtree_select(r, 2*10+2, r.levels[2*10+2]); assert(std::count(selA.begin(),selA.end(),1)==9);
  auto bg = viewer::maxtree_select(r, 0, 1); assert(std::count(bg.begin(),bg.end(),1)==0); }   // background seed, L above bg -> empty
void test_watershed() { viewer::WatershedParams p; p.sigma=0; p.gradient=false; p.levels=8;
  auto in = viewer::watershed_input(two_squares(), p); assert(*std::max_element(in.begin(),in.end())==7 && *std::min_element(in.begin(),in.end())==0);
  auto lab = viewer::run_watershed(two_squares(), p); std::set<int> u(lab.begin(),lab.end()); u.erase(0); assert(u.size()>=2);
  auto means = viewer::basin_means(lab, *two_squares().getdata_ptr());
  double m = means[lab[22]];   // basin of square A also holds flooded background, so use its own mean
  auto sel = viewer::select_basins(lab, means, m, m, {}); assert(sel[22] == 1);
  auto off = viewer::select_basins(lab, means, m, m, {lab[22]}); assert(off[22] == 0); }   // click-toggle removes it
void test_noise_and_oom() { assert((viewer::noise_map({5,3},{4,3}) == std::vector<int>{1,0}));
  assert(viewer::guarded([]{ throw std::bad_alloc(); }) == "out of memory, lower levels"); assert(viewer::guarded([]{}).empty()); }
```

- [ ] **Step 2: Run.** Expected: compile failure on the missing functions.
- [ ] **Step 3: Implement** in `viewer.hpp`, following the algorithm notes above.
- [ ] **Step 4: Run.** Expected: `ALL OK`. Also run once on real data: add a temporary `selftest --real <datadir>` branch that runs `run_maxtree` on the axial slice 43 of Subj1, seeds at the image centre with L = the seed's level − 20, and prints the Dice score against Subj1Brain. Expected: a value is printed and nothing crashes. Keep this branch; it's useful for the report.
- [ ] **Step 5: Append to the AI log and commit:** `feat(viewer): slice I/O, maxtree and watershed pipelines with selection`

### Task 4: Annotations, display helpers and PNG

**Files:** Modify `viewer.hpp`, `selftest.cpp`.

**Interfaces:**
- Produces:
  - `struct Annotation { enum Type { Circle, Arrow, Freehand } type; int axis; size_t slice; std::vector<std::array<float,2>> pts; };`
    - Circle: `pts = {centre, rim point}`
    - Arrow: `{tail, head}`
    - Freehand: the polygon
  - `size_t rasterize(const Annotation &a, size_t nu, size_t nv, int label, std::vector<int> &mask);`: returns the number of pixels set.
    - Circle: filled disc.
    - Freehand: filled polygon (even-odd test at pixel centres); fewer than 3 points gives 0.
    - Arrow: 1-px line plus two 1-px head strokes.
  - `struct RoiStats { double area_mm2, mean, std; size_t n; };`
  - `RoiStats roi_stats(const std::vector<int> &mask, int label, const std::vector<int> &intensity, double pixel_mm2);`: n = 0 gives all zeros.
  - `std::array<uint8_t,4> label_color(int label);`: deterministic hash colour; label ≤ 0 gives alpha 0.
  - `std::vector<uint8_t> to_rgba(const std::vector<int> &v, int lo, int hi);`: grey window.
  - `void blend(std::vector<uint8_t> &rgba, const std::vector<int> &labels, float alpha);`
  - `bool save_png(const std::string &path, const std::vector<uint8_t> &rgba, unsigned w, unsigned h);`: uses `lodepng::encode` with `LCT_RGBA`.

- [ ] **Step 1: Failing tests:**

```cpp
void test_raster() { std::vector<int> m(100*100, 0);
  viewer::Annotation c{viewer::Annotation::Circle, 2, 0, {{50,50},{60,50}}};
  size_t n = viewer::rasterize(c, 100, 100, 1, m); assert(std::abs((double)n - M_PI*100) < 0.05*M_PI*100);
  viewer::Annotation sq{viewer::Annotation::Freehand, 2, 0, {{10,10},{20,10},{20,20},{10,20}}}; assert(std::abs((int)viewer::rasterize(sq,100,100,2,m) - 100) <= 10);
  viewer::Annotation bad{viewer::Annotation::Freehand, 2, 0, {{1,1},{5,5}}}; assert(viewer::rasterize(bad,100,100,3,m) == 0);   // Review Focus 5
  viewer::Annotation zero{viewer::Annotation::Circle, 2, 0, {{5,5},{5,5}}}; assert(viewer::rasterize(zero,100,100,4,m) <= 1);
  auto st = viewer::roi_stats(m, 9, std::vector<int>(m.size(), 7), 1.0); assert(st.n == 0 && st.area_mm2 == 0 && st.mean == 0);
  auto s1 = viewer::roi_stats(m, 1, std::vector<int>(m.size(), 7), 0.5); assert(s1.mean == 7 && s1.std == 0 && s1.area_mm2 == 0.5*s1.n); }
void test_display_png() { assert(viewer::label_color(0)[3] == 0 && viewer::label_color(5) == viewer::label_color(5));
  auto rgba = viewer::to_rgba({0, 50, 100}, 0, 100); assert(rgba.size() == 12 && rgba[0] == 0 && rgba[8] == 255 && rgba[3] == 255);
  assert(viewer::save_png("/tmp/amip_selftest.png", rgba, 3, 1));
  std::vector<unsigned char> out; unsigned w, h; assert(lodepng::decode(out, w, h, "/tmp/amip_selftest.png") == 0 && w == 3 && h == 1); }
```

- [ ] **Step 2: Run.** Expected: compile failure.
- [ ] **Step 3: Implement** the signatures above in `viewer.hpp`.
- [ ] **Step 4: Run.** Expected: `ALL OK`.
- [ ] **Step 5: Append to the AI log and commit:** `feat(viewer): annotations, ROI stats, display helpers, PNG export`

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

### Task 6: Report hand-off

**Files:** Modify `AI_LOG.md`.

- [ ] **Step 1:** Make sure `AI_LOG.md` lists every file the AI produced, with the function-level markers, and the full prompt history. Add a "Future work" note: 3D surface reconstruction with raw OpenGL (in the spirit of HCP Workbench); per the spec it's out of scope.
- [ ] **Step 2: Commit:** `docs: complete AI log`
