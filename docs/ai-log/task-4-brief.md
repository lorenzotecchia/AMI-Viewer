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

