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

