# Task 6 report: report hand-off

Commit 0efeac9 `docs: complete AI log` on final-assignment-viewer. Docs only, no code changed.

## Done
- Copied into `docs/ai-log/`: task-1..6 briefs, task-1..5 reports, constraints.md, progress.md renamed to ledger.md. Not copied: *.diff, plan-path, viewer-api.md, ai-log-seed.md.
- AI_LOG.md:
  - Prompts: added "Later user messages" ("subagent driven and the vm is at ssh amip", "ok keep going" x2) and a Task 6 entry.
  - New "Process" section (models, implementers/reviewers, pointer to docs/ai-log/).
  - New "AI-generated code" section: per-file list and the grep counts.
  - New "Future work" section (3D reconstruction with raw OpenGL; Task 5 manual GUI checks pending).
  - New "Known limitations and deferred findings" section listing all deferred minor findings from the ledger.

## Grep counts (run from repo root)
- `grep -n "AI-generated" amipractical/final_assignment/*.cpp amipractical/final_assignment/*.hpp | wc -l` = 48 (viewer.hpp 21, main.cpp 22, selftest.cpp 5, image_final_assignment.hpp 0)
- `grep -n "CHANGED (final assignment)" amipractical/final_assignment/image_final_assignment.hpp` = 7 lines

## Concerns
- The copied ledger and constraints contain absolute local paths with the user's macOS username (e.g. /Users/lorenzotecchia/...). Committed as-is per the controller ruling; redact before submitting if undesired.
- Task 5 GUI checks were never run by an agent (R3); they remain for the user.
- The "subagent driven..." message is listed as a later message and also appears in the design answers (same text); kept both per the brief.
- The brief's Step 1 asks for function-level markers; main.cpp's boilerplate has none, by design (AI-written functions only).

## Fix round 1 (commit 9e47be9 "docs: fix AI log accuracy")
- AI_LOG.md, image_final_assignment.hpp bullet: rewritten from the file's own markers, one line per marked change with line number and marker text (348, 351, 663, 1208, 1421, 1589, 1590). Removed the unmarked "header guard" wording.
- AI_LOG.md, Later user messages: removed the "subagent driven..." bullet (sent once; it is the execution answer under Design answers). Kept "ok keep going" (sent twice).
- docs/ai-log/: no task-6-report.md copy exists, so nothing to update there.
- Grep: `grep -n "CHANGED (final assignment)" amipractical/final_assignment/image_final_assignment.hpp | wc -l` = 7.
