# Quantitative results (train Subj1–4, test Pat1–2)

Raw data: `train.csv` (1700 runs) and `test.csv` (6 runs), both in this folder. Every row was made by `selftest --eval`. That mode calls `viewer::run_volume`, the same code as the viewer's "Run on volume", and writes the same CSV row as "Append".

## Protocol
- **Reference:** the `*Brain.nii.gz` mask (non-zero = brain). The metrics are Dice and Jaccard over the whole volume, plus volumes in ml. The volumes use the header pixdim (2,1,1); see the caveats.
- **Input:** `_AD`, the anisotropic-diffusion-filtered scan. The raw scans are not on a common intensity scale, while `_AD` is rescaled to 0–255 for every scan. Mean intensity inside the Brain mask:

  | scan | Subj1 | Subj2 | Subj3 | Subj4 | Pat1 | Pat2 |
  |---|---|---|---|---|---|---|
  | raw | 61 | 64 | 60 | **240** | **229** | 63 |
  | AD | 119 | 110 | 109 | 100 | 131 | 115 |

- **Maxtree seeds:** one click per scan in the middle axial slice (x = 128), made by the user in the viewer. They are in different brain structures, none on the corpus callosum. Each seed is inside the Brain mask, with AD values 141–171.

  | Subj1 | Subj2 | Subj3 | Subj4 | Pat1 | Pat2 |
  |---|---|---|---|---|---|
  | 128,103,40 | 128,79,23 | 128,115,37 | 128,117,67 | 128,108,100 | 128,70,25 |

- **Grids (train):**
  - Maxtree: levels 256, connectivity 6, T = 10…250 step 10 on AD and T = 20…800 step 20 on raw.
  - Watershed (AD): sigma {0,1,2} × gradient {off,on} × levels {8,16,32} × lo {40…160 step 20} × hi {160,200,255}, no added noise.
- **Selection:** the setting with the best **mean train Dice**, then run unchanged on Pat1–2.

## Chosen settings
- **Watershed:** AD, sigma 0, gradient off, 8 levels, lo 80, hi 255. hi made no difference in the grid. Mean train Dice 0.722. The best gradient-on setting reached only 0.641.
- **Maxtree:** AD, levels 256, conn 6, T = 60. Mean train Dice 0.546, on a flat plateau over T = 40–70.

Maxtree mean train Dice against T (AD):

| T | 10 | 20 | 30 | 40 | 50 | 60 | 70 | 80 | 90 | 100 | 110 | 120 | 130 | 140 | 150 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Dice | .267 | .507 | .535 | .543 | .546 | **.546** | .543 | .536 | .521 | .489 | .491 | .407 | .341 | .218 | .005 |

## Results
Sensitivity is overlap/reference and precision is overlap/segmentation; both are derived from Dice and the two volumes.

| set | scan | method | Dice | Jaccard | seg ml | ref ml | sens. | prec. |
|---|---|---|---|---|---|---|---|---|
| train | Subj1 | watershed | 0.686 | 0.522 | 2910 | 1705 | 0.93 | 0.54 |
| train | Subj2 | watershed | 0.686 | 0.522 | 3060 | 1738 | 0.95 | 0.54 |
| train | Subj3 | watershed | 0.768 | 0.624 | 2197 | 1502 | 0.95 | 0.65 |
| train | Subj4 | watershed | 0.747 | 0.597 | 2634 | 1768 | 0.93 | 0.62 |
| **test** | Pat1 | watershed | **0.713** | 0.554 | 3690 | 2282 | 0.93 | 0.58 |
| **test** | Pat2 | watershed | **0.640** | 0.470 | 2906 | 1460 | 0.96 | 0.48 |
| train | Subj1 | maxtree | 0.533 | 0.364 | 4382 | 1705 | 0.95 | 0.37 |
| train | Subj2 | maxtree | 0.522 | 0.353 | 4333 | 1738 | 0.91 | 0.37 |
| train | Subj3 | maxtree | 0.576 | 0.405 | 3319 | 1502 | 0.92 | 0.42 |
| train | Subj4 | maxtree | 0.551 | 0.380 | 3885 | 1768 | 0.88 | 0.40 |
| **test** | Pat1 | maxtree | **0.547** | 0.376 | 5644 | 2282 | 0.95 | 0.38 |
| **test** | Pat2 | maxtree | **0.548** | 0.377 | 3594 | 1460 | 0.95 | 0.39 |

Extra test rows with raw input and maxtree T = 40 (the best raw T on train): Pat1 0.528, Pat2 0.562.

## Observations (strengths / weaknesses)
- **Both methods find the brain but over-segment.** Sensitivity is 0.88–0.96 everywhere, but precision is only 0.37–0.65. The segmentation also takes in tissue outside the brain mask.
- **Maxtree leaks.** The seed's connected component at level ≥ T stays joined to scalp and neck tissue through thin bridges, so it is 2.2–2.5× the brain volume. Raising T doesn't cut the bridges before the brain itself breaks apart (Dice drops to 0 at T ≥ 150). Diagonal connectivity is ignored by the provided `valid_neighbours`, so 26 behaves like 6. A morphological opening before the maxtree, or an area attribute, would be the obvious fix (future work).
- **Watershed is better here (0.72 against 0.55 on train).** Selecting basins by mean intensity drops more of the dark and mid-grey non-brain tissue. The gradient mode is worse (0.64), probably because gradient basins follow edges rather than tissue intensity, so their means mix brain and non-brain (not verified).
- **Generalisation:** maxtree transfers exactly (train 0.546, test 0.547/0.548). Watershed holds on Pat1 (0.713) and drops on Pat2 (0.640).
- **Intensity scale:** with raw input, any T ≥ 100 gives Dice 0 on Subj1–3 (at T = 80 they are already at 0.00 / 0.31 / 0.20) but 0.55 on the 4× brighter Subj4. Raw thresholds don't transfer between scans; the normalised `_AD` input avoids this.

## Caveats
- The voxel volume comes from the header pixdim (2,1,1) with no qform/sform, which is implausible (see AI_LOG). The ml values scale linearly; Dice, Jaccard, sensitivity and precision are unaffected.
- Noise robustness (the watershed's added Rician noise) was not swept: the noise has no fixed seed, so such runs are not reproducible.
- Each maxtree seed is a single user click; how much the seed position matters was not tested.
