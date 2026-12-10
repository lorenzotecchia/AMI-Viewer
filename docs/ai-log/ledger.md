# SDD ledger — plan: docs/superpowers/plans/2026-12-08-amip-viewer.md
Spec: docs/superpowers/specs/2026-12-08-amip-viewer-design.md
Branch: final-assignment-viewer (in place, no worktree)
Ruling: execute in the main checkout on branch final-assignment-viewer, no worktree — VM ~/AMIPractical syncs only this folder — if wrong: none, branch is isolated from master.

## Pre-flight scan
| Pair / task | produces vs consumes | finding |
|---|---|---|
| T1→T3 | getMaxtree(levels,conn,method,write_components) → run_maxtree | consistent |
| T1→T2..T5 | selftest.cpp main calls test_*; later tasks append | consistent |
| T1→T3/T4 | imageNd({..}) fixed ctor, getheader, getcomponents | consistent |
| T2→T5 | overlap, voxel_ml, append_csv | consistent |
| T3→T5 | MaxtreeResult holds imageNd; imageNd::operator=(imageNd&) takes non-const lvalue, no move | T5 assigning `x = run_maxtree(...)` won't compile → R2 |
| T4→T5 | Annotation, rasterize, roi_stats, to_rgba, blend, save_png | consistent |
| T1 self | ctor test vs ctor fix; -UNDEBUG with RelWithDebInfo | ok; #undef NDEBUG at top of selftest.cpp also acceptable |
| T2 self | tests vs signatures | ok |
| T3 self | tests vs signatures (temporaries to const&, getdata_ptr on prvalue ok) | ok |
| T4 self | braced int→float in Annotation pts | ok (constant, non-narrowing) |
| T5 self | manual verification needs VM GUI (user) | build verified by agent; GUI checks handed to user |
| T6 self | docs only | ok |

Ruling R2: T5 keeps processed results in std::optional<...> and uses .emplace(...) (or constructs in place) instead of assigning rvalue imageNd/MaxtreeResult — provided operator= takes non-const ref and spec forbids larger header changes — if wrong: compile error, caught by build.
Ruling R3: T5 GUI checklist (Step 2) is run by the user in the VM desktop; agent verifies build + selftest only — agents can't drive a GUI over ssh — if wrong: GUI bugs found later by user.

## Progress
BASE T1: 9aea869
T1 implementer agent: a0a0afb80ef7774ea (sonnet)
T1 implementer DONE fc6f579; reviewer agent ad8fad9c09611e3cb (sonnet) on review-9aea869..fc6f579.diff
Task 1: complete (commits 9aea869..fc6f579, review clean; selftest ALL OK re-checked by controller)
BASE T2: fc6f579
T2 implementer agent: ac6171dc2a3663ca3 (haiku)
T2 implementer DONE 238e1b0; reviewer a8b8541b41f033d90 (sonnet) on review-fc6f579..238e1b0.diff
Ruling R4 (T2 plan-mandated #1): overlap() drops the assert (it would abort the mismatch test) and returns a zeroed Overlap when seg.size()!=ref.size() — assert compiles out in amip_viewer (NDEBUG) → OOB read — cost if wrong: none, mismatch is never valid input.
Ruling R5 (T2 plan-mandated #2): append_csv returns bool (false if the file can't be opened/written) instead of void; T5 must show an error in the status line when it returns false — silent loss of report data contradicts the spec's quantitative-evaluation goal — cost if wrong: one changed signature, T5 consumes it.
Task 2: minor (deferred): CSV header skipped if file exists but empty; voxel_ml ignores xyzt_units and pixdim<=0; voxel_ml untested; one-empty overlap case untested; /tmp path in test.
T2 fix round 1 dispatched to ac6171dc2a3663ca3 (FIX_BASE 238e1b0)
T2 fix round 1 commit bc9e159; re-reviewer a762f6dd072b7c41c (haiku)
Task 2: fix round 1/5 (2 addressed, 0 open; commits 238e1b0..bc9e159)
Task 2: complete (commits fc6f579..bc9e159, review clean)
BASE T3: bc9e159
T3 implementer agent: a6ad4bb8cad43c6e7 (sonnet)
T3 implementer DONE_WITH_CONCERNS 51fd047 (concerns observational: no RED run, smoke Dice tiny, levels quantisation doubt → passed to reviewer as named risk); reviewer a9eed015966da3f82 (sonnet)
T3 review: Needs fixes — Important: maxtree_select compares raw vs quantised levels (+ --real smoke invalid, no RED). Fix round 1 dispatched to a6ad4bb8cad43c6e7 (FIX_BASE 51fd047).
Task 3: minor (deferred): extract_slice no index bounds check (NDEBUG OOB); guarded doesn't catch std::length_error; real_run doesn't check files loaded; insert_slice silently ignores bad size/index.
T3 fix round 1 commit 5c13196; re-reviewer ab30b6c759f272258 (haiku)
T3 re-review: finding 1 ADDRESSED; findings 2/3 open only on evidence. Controller verified: real_run reads r.levels (quantised) at selftest.cpp:73-77; re-ran `ssh amip '... ./build/selftest --real ~/AMIPractical/amipractical_data/final_assignment'` → "real: seed level 116 nseg 14 nref 16815 Dice 0.00166379"; unchanged output with the quantised path ⇒ slice min 0 and range < 256 (quant = identity). Ruling: evidence gap closed by controller check, no code change — cost if wrong: none, the offset unit test covers the quantised case.
Task 3: fix round 1/5 (3 addressed, 0 open; commits 51fd047..5c13196)
Task 3: complete (commits bc9e159..5c13196, review clean)
BASE T4: 5c13196
T4 implementer agent: a00ec8afc69889314 (sonnet)
T4 implementer DONE 3347ab7
T4 reviewer ad319d12554478068 (sonnet) on review-5c13196..3347ab7.diff
T4 review: Needs fixes — Important: arrow return count double-counts; radius-0 circle at pixel centre sets 1 px (Review Focus 5). Fix round 1 dispatched to a00ec8afc69889314 (FIX_BASE 3347ab7); also asked to make off-image circle test assert.
Task 4: minor (deferred): roi_stats std is population std, undocumented (label in ROI table); circle loop not clipped to image / huge float→long casts UB on NaN; blend doesn't clamp alpha; no tests for mask too small, to_rgba hi==lo, PNG pixel round-trip, /tmp path; save_png loses failure reason.
T4 fix round 1 commit 5f14dd9
T4 re-reviewer a209d2bae6bf563ed (haiku)
Task 4: fix round 1/5 (2 addressed, 0 open; commits 3347ab7..5f14dd9)
Task 4: complete (commits 5c13196..5f14dd9, review clean)
Task 4: minor (deferred): overwritten annotation pixels make earlier ROI counts stale in a shared mask → T5 computes roi_stats per annotation on its own scratch mask.
BASE T5: 5f14dd9
T5 implementer agent: a3a0fdd011d7009b5 (sonnet); told: roi_stats per-annotation scratch mask, label std (pop.), check file exists before imageNd(path), GUI checks → user (R3)
T5 implementer DONE_WITH_CONCERNS 847f732 (volume L scale ≠ slice scale; OOM-kill risk; toggles not applied to volume; relative paths)
T5 reviewer aa0d3719367545f53 (sonnet) on review-5f14dd9..847f732.diff; controller confirmed VM build 0 errors, selftest ALL OK
T5 review: Needs fixes — (1) volume L applied on volume's quantised scale ≠ slice scale; (2) connectivity 26 recorded though it runs as 6; (3) false "saved" when an old file exists.
Ruling R6 (T5 #1): the maxtree threshold becomes an INTENSITY threshold T (raw units) in the UI; each image (slice, volume) derives its own L = viewer::quant_level(T, mn, mx, levels), mirroring getMaxtree's integer quantisation; CSV header stays verbatim and its L column holds T (raw intensity), documented in AI_LOG — spec goal: volume Dice must match the user's slice selection — cost if wrong: one helper + slider semantics.
Ruling R7 (T5 #2, spec-mandated option): keep 8/26 options (spec lists them) but add a tooltip "provided valid_neighbours rejects diagonals: 8/26 behave like 4/6 (AI_LOG)"; CSV records the parameter passed to getMaxtree — spec mandates the option; the limitation is a report finding — cost if wrong: reader confusion, mitigated by tooltip + report.
Task 5: minor (deferred): vol_valid not cleared on param change (stale volume Dice/Save); "running on volume..." never shown; guarded only catches bad_alloc, unguarded copies; corrupt .nii.gz still NULL-derefs, old ad/mask kept after failed load; noise σ redraws each refresh (no fixed seed); GL texture not deleted; slice Dice 0.000 before seed (add hint); relative output paths; toggled basins slice-local (say so in status).
T5 fix round 1 dispatched to a3a0fdd011d7009b5 (FIX_BASE 847f732): R6 quant_level + intensity threshold, R7 tooltip, honest save status
T5 fix round 1 commit c828b2a
T5 re-reviewer a982be3b893851206 (sonnet)
Task 5: fix round 1/5 (3 addressed, 0 open; commits 847f732..c828b2a)
Task 5: complete (commits 5f14dd9..c828b2a, review clean; manual GUI checks pending — user, R3)
Task 5: minor (deferred): fs::remove ec ignored in save; T kept (clamped) on input switch; vol result not invalidated when T moves.
BASE T6: c828b2a
Ruling R8 (T6): commit task briefs, reports, constraints and ledger into docs/ai-log/ — assignment requires reporting all prompts/files given to AI and the workspace is git-ignored — cost if wrong: extra docs in repo, removable. T6 implementer a80705016a0cea89a (haiku)
T6 implementer DONE 0efeac9 (concern: docs/ai-log contains absolute local paths with macOS username → tell user)
T6 reviewer a8165616401670dfe (haiku)
T6 review: Needs fixes — Important: AI_LOG header-change description doesn't match the 7 CHANGED markers. Controller check: prompt text verbatim OK; but "sent again" bullet is wrong (user sent ssh amip message once). Fix round 1 → a80705016a0cea89a (FIX_BASE 0efeac9).
Task 6: minor (deferred): "(not fixed)" heading vs per-annotation scratch mask already handled in T5; near-duplicate limitation headings; absolute paths with macOS username in docs/ai-log and AI_LOG (user decides); OOM/UI-block items listed though not ledger minors.
Ruling R9 (T6 fix round 1 re-review): controller verified the 9-line docs-only diff directly (both findings addressed: duplicate bullet removed; 7 CHANGED lines listed by line+marker) instead of dispatching a re-reviewer — diff is two doc bullets, no code — cost if wrong: a doc inaccuracy, caught by the final review.
Task 6: fix round 1/5 (2 addressed, 0 open; commits 0efeac9..9e47be9)
Task 6: complete (commits c828b2a..9e47be9, review clean)
Final review: a9dec77ac834552dc (opus) on review-final-code-3bf4a46..9e47be9.diff
Final review: With fixes — I1 gradient watershed always inverted; I2 header pixdim (2,1,1) implausible (display aspect + ml); I3 Run on volume freezes w/o feedback; I4 volume numbers don't show their params; I5 "free AI" compliance not recorded. Minors triaged (see fix wave list).
Ruling R10 (I1): in run_watershed with gradient on, set data[0] = levels-1 before GetWatershedImage so the provided data[0]<max/2 inversion doesn't fire; logged as a workaround of provided-code behaviour, with a test — the gradient checkbox must mean "flood from low gradient" — cost if wrong: one corner pixel altered.
Ruling R11 (I2): no change to voxel_ml (spec: from pixdim); add a "square pixels" display checkbox (default off = header pixdim) and document the pixdim caveat + ml = voxels × header voxel volume in AI_LOG for the report — spec silent on display aspect; data headers lack qform/sform — cost if wrong: report caveat wording.
Ruling R12 (I5): AI_LOG records "Claude Code (Claude Opus 5.5) used; compliance with the brief's 'free AI' rule pending supervisor confirmation" — never claim approval that hasn't happened; the user must ask the supervisor — cost if wrong: none.
Ruling R13 (minors pulled into the fix wave because they are cheap and demo-visible): dims() after axis combo; quant_level returns levels+1 when T>mx (select nothing); skip zero-size annotations from single clicks; alpha slider AlwaysClamp; AI_LOG process/model/R-list accuracy + add final review + copy task-6 report and refreshed ledger. Left as report caveats: noise view doesn't show added noise, relative output paths, provided-code destructor leak, non-reproducible noise rows.
FIX_BASE final: 9e47be9
Final fix wave agent a20f6dea8a3f5f014 (sonnet), brief final-fix-brief.md
Session 2026-12-10 (controller Opus 5.5, inline, no subagents): user ran the 7 Task 5 GUI checks, all passed (R3 closed). Fixed deferred T5 minors: stale volume result (vol_stale warning + Save refuses), slice Dice hint before seed. Volume pipeline moved to viewer::run_volume (shared with selftest --eval); CSV header L->T + seed_x/y/z. Results in docs/results/.
