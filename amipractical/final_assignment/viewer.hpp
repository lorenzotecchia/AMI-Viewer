#ifndef VIEWER_HPP_INCLUDED
#define VIEWER_HPP_INCLUDED

#include "image_final_assignment.hpp"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace viewer {

struct Overlap { double dice, jaccard; size_t nseg, nref, ninter; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// seg: segmentation (non-zero = inside), ref: reference brain mask (non-zero = brain)
inline Overlap overlap(const std::vector<uint8_t> &seg, const std::vector<int> &ref) {
  Overlap o{0, 0, 0, 0, 0};
  if (seg.size() != ref.size()) return o; // mismatch: zeroed result, no read past end (assert would compile out)
  for (size_t i = 0; i < seg.size(); i++) {
    bool s = seg[i] != 0, r = ref[i] != 0;
    o.nseg += s;
    o.nref += r;
    o.ninter += (s && r);
  }
  size_t sum = o.nseg + o.nref, uni = sum - o.ninter;
  o.dice = sum ? 2.0 * o.ninter / sum : 0;      // empty vs empty: 0, not NaN
  o.jaccard = uni ? double(o.ninter) / uni : 0;
  return o;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// voxel volume in millilitres (pixdim is in mm); 1 mm^3 default when there is no header
inline double voxel_ml(nifti_image *h) {
  if (!h) return 0.001;
  return h->pixdim[1] * h->pixdim[2] * h->pixdim[3] / 1000.0;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// appends one row; header_line is written first only when the file does not exist yet
// returns false if the file cannot be opened or the write fails
inline bool append_csv(const std::string &path, const std::string &header_line, const std::string &row) {
  bool fresh = !std::ifstream(path).good();
  std::ofstream f(path, std::ios::app);
  if (!f) return false;
  if (fresh) f << header_line << '\n';
  f << row << '\n';
  f.close();
  return !f.fail();
}

} // namespace viewer

#endif
