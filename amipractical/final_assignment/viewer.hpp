#ifndef VIEWER_HPP_INCLUDED
#define VIEWER_HPP_INCLUDED

#include "image_final_assignment.hpp"
#include <cassert>
#include <cstddef>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>
#include <set>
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

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// axis 0 sagittal (fixed x), 1 coronal (fixed y), 2 axial (fixed z); slice is {nu,nv,1}
inline aip::imageNd<int> extract_slice(aip::imageNd<int> &vol, int axis, size_t index) {
  size_t n[3] = {vol.getsize(0), vol.getsize(1), vol.getsize(2)};
  int a = axis == 0 ? 1 : 0, b = axis == 2 ? 1 : 2;
  aip::imageNd<int> s({n[a], n[b], 1});
  auto &src = *vol.getdata_ptr(); auto &dst = *s.getdata_ptr();
  for (size_t v = 0; v < n[b]; v++) for (size_t u = 0; u < n[a]; u++) {
    size_t c[3]; c[axis] = index; c[a] = u; c[b] = v;
    dst[u + n[a] * v] = src[c[0] + n[0] * (c[1] + n[1] * c[2])];
  }
  return s;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline void insert_slice(aip::imageNd<int> &vol, int axis, size_t index, const std::vector<int> &values) {
  size_t n[3] = {vol.getsize(0), vol.getsize(1), vol.getsize(2)};
  int a = axis == 0 ? 1 : 0, b = axis == 2 ? 1 : 2;
  if (values.size() != n[a] * n[b] || index >= n[axis]) return; // wrong size / index: ignore
  auto &dst = *vol.getdata_ptr();
  for (size_t v = 0; v < n[b]; v++) for (size_t u = 0; u < n[a]; u++) {
    size_t c[3]; c[axis] = index; c[a] = u; c[b] = v;
    dst[c[0] + n[0] * (c[1] + n[1] * c[2])] = values[u + n[a] * v];
  }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// maps a continuous (u,v) position to a pixel index; false if outside [0,n)
inline bool slice_index(size_t nu, size_t nv, float u, float v, size_t &out) {
  if (!(u >= 0 && v >= 0 && u < float(nu) && v < float(nv))) return false;
  out = size_t(u) + nu * size_t(v);
  return true;
}

struct MaxtreeParams { int levels = 256; int connectivity = 4; };
struct MaxtreeResult { aip::imageNd<int> tree; std::vector<int> labels, levels; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// tree: copy holding the components; labels: component id per pixel; levels: quantised component level per pixel (the scale L uses)
inline MaxtreeResult run_maxtree(const aip::imageNd<int> &in, const MaxtreeParams &p) {
  MaxtreeResult r{in, {}, {}};
  r.tree.getMaxtree(p.levels, char(p.connectivity), "Berger", false);
  r.labels = *r.tree.getdata_ptr();
  auto &comps = r.tree.getcomponents();
  r.levels.resize(r.labels.size());
  for (size_t i = 0; i < r.labels.size(); i++) r.levels[i] = int(comps[r.labels[i]].level); // quantised scale, same as maxtree_select's L
  return r;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// climb from the seed's component while the ancestor's level >= L; 0/1 mask of the component
inline std::vector<uint8_t> maxtree_select(MaxtreeResult &r, size_t seed, long L) {
  std::vector<uint8_t> sel(r.labels.size(), 0);
  if (seed >= r.labels.size()) return sel;
  auto &comps = r.tree.getcomponents();
  size_t c = r.labels[seed];
  while (c != 0 && comps[c].parent != c && long(comps[comps[c].parent].level) >= L) c = comps[c].parent;
  if (long(comps[c].level) < L) return sel;
  for (auto q : r.tree.getpoints(c)) sel[q] = 1;
  return sel;
}

struct WatershedParams { double sigma = 1.0; bool gradient = true; int levels = 16; double noise_sigma = 0; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// noise -> gaussian smoothing -> gradient magnitude -> rescale to [0, levels-1]
inline std::vector<int> watershed_input(const aip::imageNd<int> &in, const WatershedParams &p) {
  aip::imageNd<int> im(in);
  size_t n[3] = {im.getsize(0), im.getsize(1), im.getsize(2)};
  if (p.noise_sigma > 0) im.addRicianNoise(0, p.noise_sigma);
  if (p.sigma > 0) {
    std::vector<double> k = aip::gausskernel<double>(p.sigma);
    for (size_t d = 0; d < 3; d++) if (n[d] > 1) im.filter(k, d);
  }
  auto &d = *im.getdata_ptr();
  std::vector<double> f(d.begin(), d.end());
  if (p.gradient) {
    std::vector<double> g(f.size(), 0.0);
    size_t stride[3] = {1, n[0], n[0] * n[1]};
    for (size_t z = 0; z < n[2]; z++) for (size_t y = 0; y < n[1]; y++) for (size_t x = 0; x < n[0]; x++) {
      size_t c[3] = {x, y, z}, i = x + n[0] * (y + n[1] * z);
      double s = 0;
      for (int a = 0; a < 3; a++) {
        if (n[a] < 2) continue;
        size_t lo = c[a] > 0 ? i - stride[a] : i, hi = c[a] + 1 < n[a] ? i + stride[a] : i;
        double df = (f[hi] - f[lo]) / (double(hi - lo) / stride[a]); // central; one-sided at borders
        s += df * df;
      }
      g[i] = std::sqrt(s);
    }
    f.swap(g);
  }
  auto mm = std::minmax_element(f.begin(), f.end());
  double lo = *mm.first, rng = *mm.second - lo;
  std::vector<int> out(f.size(), 0);
  for (size_t i = 0; i < f.size(); i++)
    out[i] = rng > 0 ? int(std::lround((f[i] - lo) / rng * (p.levels - 1))) : 0;
  return out;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// labels per pixel, 0 = watershed line. GetWatershedImage inverts when data[0] < max/2 (kept as provided)
inline std::vector<int> run_watershed(const aip::imageNd<int> &in, const WatershedParams &p) {
  aip::imageNd<int> im(in);
  *im.getdata_ptr() = watershed_input(in, p);
  im.GetWatershedImage();
  return *im.getdata_ptr();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline std::vector<double> basin_means(const std::vector<int> &labels, const std::vector<int> &intensity) {
  int mx = labels.empty() ? 0 : *std::max_element(labels.begin(), labels.end());
  std::vector<double> sum(mx + 1, 0.0), cnt(mx + 1, 0.0);
  for (size_t i = 0; i < labels.size() && i < intensity.size(); i++)
    if (labels[i] >= 0) { sum[labels[i]] += intensity[i]; cnt[labels[i]]++; }
  for (size_t l = 0; l <= size_t(mx); l++) sum[l] = cnt[l] ? sum[l] / cnt[l] : 0;
  return sum;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline std::vector<uint8_t> select_basins(const std::vector<int> &labels, const std::vector<double> &means,
                                          double lo, double hi, const std::set<int> &toggled) {
  std::vector<uint8_t> sel(labels.size(), 0);
  for (size_t i = 0; i < labels.size(); i++) {
    int l = labels[i];
    if (l <= 0 || size_t(l) >= means.size()) continue; // watershed line never selected
    sel[i] = (means[l] >= lo && means[l] <= hi) != (toggled.count(l) > 0);
  }
  return sel;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline std::vector<int> noise_map(const std::vector<int> &raw, const std::vector<int> &ad) {
  std::vector<int> o(std::min(raw.size(), ad.size()));
  for (size_t i = 0; i < o.size(); i++) o[i] = raw[i] - ad[i];
  return o;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
template <class F> std::string guarded(F f) {
  try { f(); } catch (const std::bad_alloc &) { return "out of memory, lower levels"; }
  return "";
}

} // namespace viewer

#endif
