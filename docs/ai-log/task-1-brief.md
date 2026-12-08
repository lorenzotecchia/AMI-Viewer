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

