#ifndef VIEWER_HPP_INCLUDED
#define VIEWER_HPP_INCLUDED

#include "image_final_assignment.hpp"
#include <cassert>
#include <cstddef>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <new>
#include <set>
#include <fstream>
#include <sstream>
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
// axis 0 axial (fixed x), 1 coronal (fixed y), 2 sagittal (fixed z) for the provided scans; slice is {nu,nv,1}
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
// quantised level of intensity v, mirroring getMaxtree's integer path (v clamped up to mn; v > mx returns levels+1 = nothing selected)
inline long quant_level(long v, long mn, long mx, long levels) {
  if (v > mx) return levels + 1;
  v = std::max(v, mn);
  if (mx - mn < levels) return v - mn;
  float factor = static_cast<float>(mx - mn) / levels;
  return (long)((v - mn) / factor);
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// climb from the seed's component while the ancestor's level >= L; 0/1 mask of the component
inline std::vector<uint8_t> maxtree_select(MaxtreeResult &r, size_t seed, long L) {
  std::vector<uint8_t> sel(r.labels.size(), 0);
  if (seed >= r.labels.size()) return sel;
  auto &comps = r.tree.getcomponents();
  size_t c = r.labels[seed];
  if (c >= comps.size()) return sel;   // labels without their tree (e.g. a lossy copy): never index past comps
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
  if (p.gradient) (*im.getdata_ptr())[0] = p.levels - 1;  // gradient bg is ~0 at pixel 0, which would make GetWatershedImage invert (data[0] < max/2)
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

// everything a "Run on volume" depends on; one results.csv row without its metrics
struct RunParams {
  std::string subject; bool watershed = false; int input = 0;   // input 0 raw, 1 AD
  MaxtreeParams mt{256, 6}; long T = 0; size_t seed[3] = {0, 0, 0};   // maxtree: threshold in raw intensity, seed voxel (x,y,z)
  WatershedParams ws; long lo = 0, hi = 0;                            // watershed: basins with mean intensity in [lo, hi]
};
inline const char *kCsvHeader = "subject,mode,input,levels,connectivity,T,seed_x,seed_y,seed_z,sigma,gradient,ws_levels,noise_sigma,lo,hi,dice,jaccard,vol_seg_ml,vol_ref_ml";

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// parameter columns of kCsvHeader, each followed by ','; columns of the other mode stay empty
inline std::string csv_params(const RunParams &p) {
  std::ostringstream s;
  bool mt = !p.watershed;
  auto col = [&](bool on, auto v) { if (on) s << v; s << ','; };
  s << p.subject << ',' << (mt ? "maxtree" : "watershed") << ',' << (p.input ? "AD" : "raw") << ',';
  col(mt, p.mt.levels); col(mt, p.mt.connectivity); col(mt, p.T); col(mt, p.seed[0]); col(mt, p.seed[1]); col(mt, p.seed[2]);
  col(!mt, p.ws.sigma); col(!mt, int(p.ws.gradient)); col(!mt, p.ws.levels); col(!mt, p.ws.noise_sigma); col(!mt, p.lo); col(!mt, p.hi);
  return s.str();
}

struct VolumeResult { std::vector<int> labels, levels; std::vector<uint8_t> sel; bool has_ref = false; Overlap ov{0, 0, 0, 0, 0}; double seg_ml = 0, ref_ml = 0; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// the slice pipeline on the whole volume, scored against mask (may be null). Toggled basins are slice-local ids, so not applied
inline VolumeResult run_volume(aip::imageNd<int> &src, aip::imageNd<int> *mask, const RunParams &p) {
  VolumeResult v;
  if (!p.watershed) {
    MaxtreeResult r = run_maxtree(src, p.mt);
    auto mm = std::minmax_element(src.getdata_ptr()->begin(), src.getdata_ptr()->end());   // volume's own min/max, as getMaxtree uses
    size_t seed = p.seed[0] + src.getsize(0) * (p.seed[1] + src.getsize(1) * p.seed[2]);
    v.sel = maxtree_select(r, seed, quant_level(p.T, *mm.first, *mm.second, p.mt.levels));
    v.labels.swap(r.labels); v.levels.swap(r.levels);
  } else {
    v.labels = run_watershed(src, p.ws);
    v.sel = select_basins(v.labels, basin_means(v.labels, *src.getdata_ptr()), p.lo, p.hi, {});
  }
  double ml = voxel_ml(src.getheader());
  v.has_ref = mask != nullptr;
  if (mask) v.ov = overlap(v.sel, *mask->getdata_ptr());
  v.seg_ml = std::count(v.sel.begin(), v.sel.end(), 1) * ml;
  v.ref_ml = v.ov.nref * ml;
  return v;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline std::string csv_row(const RunParams &p, const VolumeResult &v) {
  std::ostringstream s;
  s << csv_params(p);
  if (v.has_ref) s << v.ov.dice << ',' << v.ov.jaccard << ','; else s << "NA,NA,";
  s << v.seg_ml << ',';
  if (v.has_ref) s << v.ref_ml; else s << "NA";
  return s.str();
}

struct Annotation { enum Type { Circle, Arrow, Freehand } type; int axis; size_t slice; std::vector<std::array<float,2>> pts; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// Pixel (i,j) has its centre at (i+0.5, j+0.5); pixels outside the image are skipped. Returns pixels set.
inline size_t rasterize(const Annotation &a, size_t nu, size_t nv, int label, std::vector<int> &mask) {
  if (mask.size() < nu * nv) return 0;
  size_t n = 0;
  auto set = [&](long i, long j) { if (i >= 0 && j >= 0 && (size_t)i < nu && (size_t)j < nv) { int &px = mask[i + nu * j]; if (px != label) { px = label; n++; } } };
  auto &p = a.pts;
  if (a.type == Annotation::Circle && p.size() >= 2) {
    float r2 = (p[1][0]-p[0][0])*(p[1][0]-p[0][0]) + (p[1][1]-p[0][1])*(p[1][1]-p[0][1]);
    if (r2 <= 0) return 0;   // radius 0: empty
    long r = (long)std::ceil(std::sqrt(r2));
    for (long j = (long)std::floor(p[0][1]) - r; j <= (long)std::floor(p[0][1]) + r; j++)
      for (long i = (long)std::floor(p[0][0]) - r; i <= (long)std::floor(p[0][0]) + r; i++) {
        float dx = i + 0.5f - p[0][0], dy = j + 0.5f - p[0][1];
        if (dx*dx + dy*dy <= r2) set(i, j);
      }
  } else if (a.type == Annotation::Freehand && p.size() >= 3) {
    float x0 = p[0][0], x1 = x0, y0 = p[0][1], y1 = y0;
    for (auto &q : p) { x0 = std::min(x0, q[0]); x1 = std::max(x1, q[0]); y0 = std::min(y0, q[1]); y1 = std::max(y1, q[1]); }
    for (long j = std::max(0L, (long)std::floor(y0)); j <= std::min((long)nv - 1, (long)std::ceil(y1)); j++)
      for (long i = std::max(0L, (long)std::floor(x0)); i <= std::min((long)nu - 1, (long)std::ceil(x1)); i++) {
        float x = i + 0.5f, y = j + 0.5f; bool in = false;   // even-odd crossing test
        for (size_t k = 0, m = p.size() - 1; k < p.size(); m = k++)
          if ((p[k][1] > y) != (p[m][1] > y) && x < (p[m][0]-p[k][0]) * (y-p[k][1]) / (p[m][1]-p[k][1]) + p[k][0]) in = !in;
        if (in) set(i, j);
      }
  } else if (a.type == Annotation::Arrow && p.size() >= 2) {
    auto line = [&](float ax, float ay, float bx, float by) {
      int steps = (int)std::ceil(std::max(std::fabs(bx-ax), std::fabs(by-ay))) * 2 + 1;
      for (int s = 0; s <= steps; s++) { float t = (float)s / steps; set((long)std::floor(ax + t*(bx-ax)), (long)std::floor(ay + t*(by-ay))); }
    };
    float dx = p[0][0]-p[1][0], dy = p[0][1]-p[1][1], len = std::sqrt(dx*dx + dy*dy), hl = std::min(10.0f, 0.3f*len);
    line(p[0][0], p[0][1], p[1][0], p[1][1]);
    if (len > 0) for (float ang : {0.5f, -0.5f}) {   // head strokes: tail direction rotated by +-0.5 rad
      float c = std::cos(ang), s = std::sin(ang);
      line(p[1][0], p[1][1], p[1][0] + hl/len*(dx*c - dy*s), p[1][1] + hl/len*(dx*s + dy*c));
    }
  }
  return n;
}

struct RoiStats { double area_mm2, mean, std; size_t n; };

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline RoiStats roi_stats(const std::vector<int> &mask, int label, const std::vector<int> &intensity, double pixel_mm2) {
  RoiStats r{0, 0, 0, 0};
  size_t N = std::min(mask.size(), intensity.size());
  double s = 0, s2 = 0;
  for (size_t i = 0; i < N; i++) if (mask[i] == label) { r.n++; s += intensity[i]; s2 += (double)intensity[i] * intensity[i]; }
  if (!r.n) return r;
  r.area_mm2 = pixel_mm2 * r.n; r.mean = s / r.n;
  r.std = std::sqrt(std::max(0.0, s2 / r.n - r.mean * r.mean));
  return r;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline std::array<uint8_t,4> label_color(int label) {
  if (label <= 0) return {0, 0, 0, 0};
  uint32_t h = (uint32_t)label * 2654435761u;   // Knuth multiplicative hash
  return {(uint8_t)(64 + (h >> 24) % 192), (uint8_t)(64 + (h >> 16 & 255) % 192), (uint8_t)(64 + (h >> 8 & 255) % 192), 255};
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// grey window: lo -> black, hi -> white
inline std::vector<uint8_t> to_rgba(const std::vector<int> &v, int lo, int hi) {
  std::vector<uint8_t> o(v.size() * 4);
  double span = hi > lo ? hi - lo : 1;
  for (size_t i = 0; i < v.size(); i++) {
    uint8_t g = (uint8_t)std::lround(255 * std::min(1.0, std::max(0.0, (v[i] - lo) / span)));
    o[4*i] = o[4*i+1] = o[4*i+2] = g; o[4*i+3] = 255;
  }
  return o;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// alpha-blends label colours over rgba in place; label <= 0 untouched
inline void blend(std::vector<uint8_t> &rgba, const std::vector<int> &labels, float alpha) {
  for (size_t i = 0; i < labels.size() && 4*i+3 < rgba.size(); i++) {
    if (labels[i] <= 0) continue;
    auto c = label_color(labels[i]);
    for (int k = 0; k < 3; k++) rgba[4*i+k] = (uint8_t)std::lround((1 - alpha) * rgba[4*i+k] + alpha * c[k]);
  }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// on-screen size of a w x h slice: as large as fits in the available area, at most max_zoom screen pixels per unit, proportions kept
inline std::array<float,2> fit_size(float w, float h, float avail_w, float avail_h, float max_zoom) {
  float k = std::max(0.01f, std::min({avail_w / w, avail_h / h, max_zoom}));   // never 0: ImGui asserts on empty items
  return {w * k, h * k};
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
inline bool save_png(const std::string &path, const std::vector<uint8_t> &rgba, unsigned w, unsigned h) {
  return rgba.size() == (size_t)w * h * 4 && lodepng::encode(path, rgba, w, h, LCT_RGBA, 8) == 0;
}

} // namespace viewer

#endif
