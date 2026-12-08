# Final-review fix wave: complete findings list (one fixer, one batch)

Base: 9e47be9 (branch final-assignment-viewer). Code: amipractical/final_assignment/. Build/test ONLY via ssh amip (synced mount ~/AMIPractical).
Keep the AI marker `// AI-generated (Claude Opus 5.5), see AI_LOG.md` on new/changed functions.

## Code fixes

F1 (Important; ruling R10), viewer.hpp `run_watershed` ~l.169-174: the provided GetWatershedImage inverts when data[0] < max/2 (image_final_assignment.hpp ~l.1652). With the gradient input, pixel 0 is background (gradient ≈ 0), so it ALWAYS inverts and floods from edges. Fix: when `p.gradient` is on, set the input's data[0] = p.levels - 1 before calling GetWatershedImage, with a one-line comment explaining why. Test first (RED, then GREEN), in selftest.cpp `test_watershed_gradient`: two_squares() with WatershedParams{sigma=0, gradient=true, levels=16}. Pixels 22 (interior of A) and 77 (interior of B) must get different non-zero labels, and the interior of A must share a label with its neighbour 23 (lab[22] == lab[23]). Before the fix, the interiors are expected to fail one of these. If this exact assertion can't express the intended behaviour, write an equivalent one that fails before and passes after, and explain it.

F2 (Important; ruling R11), main.cpp slice-view aspect ~l.418-421: the header pixdim is (2,1,1) with no qform/sform, which is anatomically implausible. Add a checkbox "square pixels" (default OFF = use header pixdim) that makes the display aspect 1:1. Use it for the slice view only. voxel_ml and roi pixel area stay header-based.

F3 (Important), main.cpp ~l.228/453: "Run on volume" freezes with no feedback. The button sets `a.pending_volume = true` and `a.status = "running on volume..."`. On the NEXT frame (top of the evaluation window), `if (a.pending_volume) { a.pending_volume = false; run_volume(a); }`, so the status is drawn before the freeze.

F4 (Important), main.cpp ~l.449-452: show which parameters the displayed volume result belongs to. Under the volume metrics add `ImGui::TextWrapped("from: %s", a.csv_row.c_str());` (or the equivalent field holding the frozen row).

F5 (Minor → fixing; R13), main.cpp ~l.402-404: dims() is computed before the axis combo, which gives a one-frame glitch on axis change. Move it after the combo.

F6 (Minor → fixing; R13), viewer.hpp `quant_level` ~l.110: T > mx currently clamps to mx, so the seed's top component is still selected. Return `levels + 1` when v > mx, so that nothing is selected (comps' level ≤ levels). Keep the v < mn clamp. Update test_quant_level: the assertion `quant_level(2000,0,1000,100) == 100` becomes `== 101`, and add: maxtree_select with quant_level(T above the max) selects 0 pixels.

F7 (Minor → fixing; R13), main.cpp annotate ~l.383/393: a single click with no drag adds a zero-area circle or a 1-px arrow. Skip circle/arrow annotations whose two points are < 1 px apart.

F8 (Minor → fixing; R13), main.cpp ~l.414: the alpha slider should pass ImGuiSliderFlags_AlwaysClamp.

## AI_LOG.md fixes (R12, R13)

L1: under Tools used, add: "Claude Code (Claude Opus 5.5, plus Sonnet/Haiku subagents) was used. The brief says 'only free AI': compliance is PENDING confirmation by the supervisor (to be asked by the student before submission)." Do NOT claim approval.

L2: make the Process paragraph accurate:
- implementers: Sonnet (T1, T3, T4, T5) and Haiku (T2, T6);
- task reviewers: Sonnet (T1–T5) and Haiku (T6); re-reviewers: Haiku (T2, T3, T4) and Sonnet (T5); the T6 re-review was done by the controller (R9);
- final whole-branch review: Opus; this final fix wave: Sonnet.
- "rulings R1–R13".

L3: add a "Report caveats" section (material for the report's discussion):
- the header pixdim is (2,1,1) with no qform/sform, which is implausible: the Subj1 brain mask spans 135×178×70 voxels → 270 mm along x at 2 mm. ml values = voxel count × header voxel volume (0.002 ml) and can be rescaled.
- gradient-mode watershed uses the corner-pixel workaround (F1).
- the noise view shows raw − AD only; it doesn't show the added Rician noise (spec deviation).
- noise-σ runs are not reproducible (no fixed seed).
- outputs (results.csv, NIfTI, PNG) are written relative to the working directory.
- the provided imageNd destructor frees the header with free(), leaking NIfTI data buffers (about 69 MB per Pat load), so restart between heavy runs.
- volume maxtree on Pat (11.5M voxels) may be killed by the Linux OOM killer instead of raising bad_alloc.

L4: copy .superpowers/sdd/2026-12-08-amip-viewer/task-6-report.md and this file (final-fix-brief.md) into docs/ai-log/, and refresh docs/ai-log/ledger.md from .superpowers/sdd/2026-12-08-amip-viewer/progress.md.

## Finish
Build plus selftest in the VM (0 errors, no new warnings in main.cpp/viewer.hpp, ALL OK). Also run `./build/selftest --real ~/AMIPractical/amipractical_data/final_assignment` and record its output. Commit as one or two commits, e.g. `fix: final review wave (watershed gradient, volume feedback, display aspect, quant clamp)` and `docs: AI log final updates`.
