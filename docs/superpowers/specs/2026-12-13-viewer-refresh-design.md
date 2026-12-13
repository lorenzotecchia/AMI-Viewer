# Viewer refresh: resizing, proportions, look (short design, approved 2026-12-13)

**Why.** The panels do not follow the window, the slice is drawn stretched, and the interface looks dated. It is demonstrated and screenshotted for the report (due 18 Dec).

**Findings**
- Every scan header says pixdim (2,1,1). The brain masks span about 140 x 175 voxels in x/y and 65-71 voxels in z (Subj1-4, Pat2), so the 2 mm belongs to z: 140 x 175 x 138 mm. Pat1 (93 slices) fits about 1.5 mm.
- The five windows get a position and size only on first use, and the image never shrinks below 1 screen pixel per mm.

**Approaches**
- **A. Tile the five existing panels from the window size on every frame (chosen).** Smallest change. Panels can no longer be dragged.
- B. Dockable panels: need ImGui's docking branch; the VM package (1.90.1) does not have it.
- C. Another GUI toolkit: not allowed by the assignment.

**Design**
- Data and Mode on the left, Evaluation and ROIs on the right (fixed widths), the slice view takes the rest, status line at the bottom. No `imgui.ini`.
- The slice is centred and as large as fits, up to 2 screen pixels per mm (more shows blocky voxels), smoothed on screen, with its proportions kept: x and y 1:1, z scaled by a "slice thickness" slider (default 2 mm). It replaces "square pixels".
- Flat dark theme, one accent colour, a system sans-serif font (built-in font when none is found), labels above the controls, "Regions of interest" spelled out.
- Display only: segmentation, Dice, ml and ROI mm2 are unchanged.

**Not included:** zoom/pan, scroll-wheel slicing, light theme.

**Checks:** selftest for the fit computation; screenshots in the VM at several window sizes; clicking and drawing still hit the right voxel.
