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

