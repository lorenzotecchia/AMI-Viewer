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


## Rulings from the controller
- R2: aip::imageNd::operator= takes a NON-const lvalue ref and there is no move ctor. Never write `x = f()` for imageNd or structs holding one; use std::optional<...>::emplace(...) or construct in place.
- Working tree: the main checkout, branch final-assignment-viewer (no worktree). Repo root on the Mac: /Users/lorenzotecchia/Documents/UNI/SecondYear/Lectures/SemOne/AMI/ami-programming/AMIP/AMIPractical . Edit files on the Mac; build/run in the VM via `ssh amip` (synced live). Commit on the Mac.
- R5: `bool viewer::append_csv(...)` returns false on open/write failure (deviation from plan's void). Callers must surface the failure to the user.
- R4: `viewer::overlap` returns a zeroed Overlap on size mismatch (no assert).
