# Task 1 report
Commit fc6f579 "fix(header): slice-safe maxtree/watershed, accessors; add selftest".
Files: .gitignore, AI_LOG.md, amipractical/final_assignment/{CMakeLists.txt,image_final_assignment.hpp,selftest.cpp}.
Implemented: 4 marked header changes (ctor, getheader/getcomponents, getMaxtree write_components + header!=NULL guard, GetNNeigbours dimy/dimz); selftest target (-UNDEBUG, plus #undef NDEBUG in selftest.cpp); AI_LOG.md.
RED: baseline amip_viewer built; after adding selftest, build failed: no matching getMaxtree(int,int,const char[7],bool) and no member getcomponents (expected).
GREEN: `ssh amip build/selftest` prints `ALL OK`; amip_viewer builds. Asserts verified live: temporarily changing size()==12 to 13 aborted with "Assertion failed"; reverted.
Self-review: header diff limited to the four listed changes. selftest.cpp has one AI marker above the test functions.
Concerns: getMaxtree uses a variable named show_components (kept as is). Build emits pre-existing -Wnarrowing warnings in getNeighbours (not touched). test_ctor fails-by-size-0 was not run separately as RED (build failure came first).
