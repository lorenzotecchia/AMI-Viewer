// AMIP NIfTI viewer: maxtree / watershed / Dice evaluation / annotations.
// GLFW + OpenGL3 + Dear ImGui boilerplate is from the stock imgui example; the app is the App struct and the draw_* functions.
#include "image_final_assignment.hpp"
#include "viewer.hpp"
#include <algorithm>
#include <filesystem>
#include <optional>
#include <set>
#include <sstream>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <stdio.h>
#define GL_SILENCE_DEPRECATION
#include <GLFW/glfw3.h> // Will drag system OpenGL headers

using namespace viewer;
namespace fs = std::filesystem;

enum View { V_Orig, V_Labels, V_Levels, V_Noise, V_Sel };
enum Mode { M_Maxtree, M_Watershed, M_Annotate };

// All application state. imageNd has no move ctor and a non-const operator= (R2): volumes live in optionals, filled with emplace().
struct App {
  std::string dir, name, status = "pick a subject in the Data window and press Load";
  std::vector<std::string> files; int file_sel = 0;
  std::optional<aip::imageNd<int>> raw, ad, mask;
  int raw_min = 0, raw_max = 1, ad_min = 0, ad_max = 1;

  int axis = 2, slice = 0, input = 0;   // axis 0 sagittal, 1 coronal, 2 axial; input 0 raw, 1 AD
  View view = V_Orig; Mode mode = M_Maxtree; float alpha = 0.4f;

  MaxtreeParams mtp{256, 4}; int conn3 = 6; int T = 0;   // T: maxtree threshold, raw intensity units
  float ws_sigma = 1.0f, ws_noise = 0.0f; bool ws_grad = true; int ws_levels = 16, lo = 0, hi = 1;
  bool has_seed = false; size_t seed = 0; std::set<int> toggled;

  // slice-level processing results
  std::optional<MaxtreeResult> mt; int mt_max = 1, sl_min = 0, sl_max = 1;   // quantised max level; min/max of the slice input
  std::vector<int> ws_labels, raw_sl, ad_sl;
  std::vector<double> ws_means;
  std::vector<uint8_t> sel; Overlap ov{0, 0, 0, 0, 0}; bool ov_ok = false;
  bool pending_volume = false, square_px = false;   // pending_volume: run next frame so the status text is drawn first
  bool proc_dirty = true, sel_dirty = true, img_dirty = true;

  // volume-level result ("Run on volume")
  std::vector<int> vol_labels, vol_levels; std::vector<uint8_t> vol_sel;
  bool vol_valid = false, vol_has_ref = false; Mode vol_mode = M_Maxtree;
  Overlap vol_ov{0, 0, 0, 0, 0}; double vol_seg_ml = 0, vol_ref_ml = 0; std::string csv_row;

  // display
  std::vector<uint8_t> rgba; unsigned w = 0, h = 0; GLuint tex = 0;

  // annotations
  std::vector<Annotation> anns; std::vector<RoiStats> rois; int tool = 0; bool drawing = false;
  Annotation cur{Annotation::Circle, 0, 0, {}};
  char nii_out[256] = "output.nii.gz", ann_nii[256] = "annotations.nii.gz", png_out[256] = "annotations.png";
};

static const char *kAxisNames[3] = {"sagittal", "coronal", "axial"};
static const char *kConnNote = "provided valid_neighbours rejects diagonals: 8/26 behave like 4/6 (see AI_LOG)";
static const char *kToolNames[3] = {"Circle", "Arrow", "Freehand"};

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void dirty_all(App &a) { a.proc_dirty = a.sel_dirty = a.img_dirty = true; }

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// in-plane sizes of a slice along ax, and the number of slices; needs a.raw
static void dims(App &a, int ax, size_t &nu, size_t &nv, size_t &ns) {
  nu = a.raw->getsize(ax == 0 ? 1 : 0); nv = a.raw->getsize(ax == 2 ? 1 : 2); ns = a.raw->getsize(ax);
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// pixel area in mm^2 for slices along ax: product of the two in-plane pixdims
static double pixel_mm2(App &a, int ax) {
  nifti_image *h = a.raw->getheader();
  if (!h) return 1.0;
  double p = (double)h->pixdim[ax == 0 ? 2 : 1] * h->pixdim[ax == 2 ? 2 : 3];
  return p > 0 ? p : 1.0;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static bool view_ok(const App &a, View v) {
  if (v == V_Noise) return a.ad.has_value();
  if (v == V_Levels) return a.mode == M_Maxtree;
  if (v == V_Labels || v == V_Sel) return a.mode != M_Annotate;
  return true;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void scan_files(App &a) {
  a.files.clear();
  std::error_code ec;
  for (auto &e : fs::directory_iterator(a.dir, ec)) {
    std::string n = e.path().filename().string();
    if (n.size() > 7 && n.compare(n.size() - 7, 7, ".nii.gz") == 0 && n.find("_AD") == std::string::npos && n.find("Brain") == std::string::npos)
      a.files.push_back(n);
  }
  std::sort(a.files.begin(), a.files.end());
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// loads one optional companion volume; dropped (with a warning) if it is missing or its size differs from raw
static void load_companion(App &a, std::optional<aip::imageNd<int>> &dst, const fs::path &p, const char *what) {
  dst.reset();
  if (!fs::exists(p)) return;   // imageNd(std::string) does not check for NULL, so test first
  dst.emplace(p.string());
  if (dst->getsize() != a.raw->getsize()) { dst.reset(); a.status += std::string(" (") + what + " ignored: size differs)"; }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void load_subject(App &a) {
  if (a.files.empty() || a.file_sel < 0 || a.file_sel >= (int)a.files.size()) { a.status = "no file selected"; return; }
  std::string base = a.files[a.file_sel]; base.erase(base.size() - 7);
  fs::path p = fs::path(a.dir) / (base + ".nii.gz");
  if (!fs::exists(p)) { a.status = "file not found: " + p.string(); return; }
  a.raw.emplace(p.string());
  if (a.raw->getsize().size() < 3) { a.raw.reset(); a.status = "not a 3D volume: " + p.string(); return; }
  a.name = base;
  a.status = "loaded " + base;
  load_companion(a, a.ad, fs::path(a.dir) / (base + "_AD.nii.gz"), "_AD");
  load_companion(a, a.mask, fs::path(a.dir) / (base + "Brain.nii.gz"), "Brain mask");
  a.status += a.ad ? ", AD" : ", no AD"; a.status += a.mask ? ", mask" : ", no mask";
  auto mm = std::minmax_element(a.raw->getdata_ptr()->begin(), a.raw->getdata_ptr()->end());
  a.raw_min = *mm.first; a.raw_max = std::max(*mm.second, a.raw_min + 1);
  a.ad_min = a.raw_min; a.ad_max = a.raw_max;
  if (a.ad) { auto am = std::minmax_element(a.ad->getdata_ptr()->begin(), a.ad->getdata_ptr()->end()); a.ad_min = *am.first; a.ad_max = std::max(*am.second, a.ad_min + 1); }
  a.lo = a.raw_min + (a.raw_max - a.raw_min) / 4; a.hi = a.raw_max;
  a.has_seed = false; a.toggled.clear(); a.mt.reset(); a.ws_labels.clear(); a.vol_valid = false;
  a.anns.clear(); a.rois.clear(); a.drawing = false; a.T = a.lo; a.view = V_Orig; a.input = 0;
  a.slice = (int)a.raw->getsize(a.axis) / 2;
  dirty_all(a);
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void upload_texture(App &a) {
  if (!a.tex) glGenTextures(1, &a.tex);
  glBindTexture(GL_TEXTURE_2D, a.tex);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)a.w, (GLsizei)a.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, a.rgba.data());
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// re-runs only the stages whose dirty flag is set: pipeline (proc) -> selection + slice metrics (sel) -> texture (img)
static void refresh(App &a) {
  if (!a.raw || !(a.proc_dirty || a.sel_dirty || a.img_dirty)) return;
  size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
  a.slice = std::min(std::max(a.slice, 0), (int)ns - 1);
  if (a.input == 1 && !a.ad) a.input = 0;
  if (!view_ok(a, a.view)) a.view = V_Orig;

  if (a.proc_dirty) {
    a.raw_sl = *extract_slice(*a.raw, a.axis, a.slice).getdata_ptr();
    a.ad_sl.clear();
    if (a.ad) a.ad_sl = *extract_slice(*a.ad, a.axis, a.slice).getdata_ptr();
    a.toggled.clear(); a.mt.reset(); a.ws_labels.clear(); a.ws_means.clear();
    std::string err = guarded([&] {
      if (a.mode == M_Annotate) return;
      auto in = extract_slice(a.input == 1 ? *a.ad : *a.raw, a.axis, a.slice);
      if (a.mode == M_Maxtree) {
        a.mt.emplace(run_maxtree(in, a.mtp));
        a.mt_max = std::max(1, *std::max_element(a.mt->levels.begin(), a.mt->levels.end()));
        auto mm = std::minmax_element(in.getdata_ptr()->begin(), in.getdata_ptr()->end());
        a.sl_min = *mm.first; a.sl_max = *mm.second;
      } else {
        WatershedParams p{a.ws_sigma, a.ws_grad, a.ws_levels, a.ws_noise};
        a.ws_labels = run_watershed(in, p);
        a.ws_means = basin_means(a.ws_labels, *in.getdata_ptr());
      }
    });
    if (!err.empty()) a.status = err;
  }

  if (a.proc_dirty || a.sel_dirty) {
    a.sel.assign(nu * nv, 0);
    if (a.mode == M_Maxtree && a.mt && a.has_seed) a.sel = maxtree_select(*a.mt, a.seed, quant_level(a.T, a.sl_min, a.sl_max, a.mtp.levels));
    if (a.mode == M_Watershed && !a.ws_labels.empty()) a.sel = select_basins(a.ws_labels, a.ws_means, a.lo, a.hi, a.toggled);
    a.ov_ok = a.mask && a.mode != M_Annotate;
    if (a.ov_ok) a.ov = overlap(a.sel, *extract_slice(*a.mask, a.axis, a.slice).getdata_ptr());
  }

  a.rgba = to_rgba(a.raw_sl, a.raw_min, a.raw_max);
  if (a.view == V_Labels) blend(a.rgba, a.mode == M_Maxtree ? (a.mt ? a.mt->labels : std::vector<int>()) : a.ws_labels, a.alpha);
  if (a.view == V_Levels && a.mt) a.rgba = to_rgba(a.mt->levels, 0, a.mt_max);
  if (a.view == V_Sel) blend(a.rgba, std::vector<int>(a.sel.begin(), a.sel.end()), a.alpha);
  if (a.view == V_Noise) {
    std::vector<int> n = noise_map(a.raw_sl, a.ad_sl);
    auto mm = std::minmax_element(n.begin(), n.end());
    a.rgba = to_rgba(n, *mm.first, *mm.second);
  }
  a.w = (unsigned)nu; a.h = (unsigned)nv;
  upload_texture(a);
  a.proc_dirty = a.sel_dirty = a.img_dirty = false;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void recompute_rois(App &a) {
  a.rois.clear();
  for (auto &an : a.anns) {   // each ROI on its own scratch mask: overlaps in a shared mask would make earlier counts stale
    size_t nu, nv, ns; dims(a, an.axis, nu, nv, ns);
    std::vector<int> m(nu * nv, 0);
    rasterize(an, nu, nv, 1, m);
    a.rois.push_back(roi_stats(m, 1, *extract_slice(*a.raw, an.axis, an.slice).getdata_ptr(), pixel_mm2(a, an.axis)));
  }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static std::string csv_row_for(const App &a) {
  std::ostringstream s;
  bool mt = a.mode == M_Maxtree;
  s << a.name << ',' << (mt ? "maxtree" : "watershed") << ','
    << (a.input ? "AD" : "raw") << ',' << (mt ? std::to_string(a.mtp.levels) : "") << ',' << (mt ? std::to_string(a.conn3) : "") << ','
    << (mt ? std::to_string(a.T) : "") << ',' << (mt ? "" : std::to_string(a.ws_sigma)) << ',' << (mt ? "" : std::to_string((int)a.ws_grad)) << ','
    << (mt ? "" : std::to_string(a.ws_levels)) << ',' << (mt ? "" : std::to_string(a.ws_noise)) << ','
    << (mt ? "" : std::to_string(a.lo)) << ',' << (mt ? "" : std::to_string(a.hi)) << ',';
  if (a.vol_has_ref) s << a.vol_ov.dice << ',' << a.vol_ov.jaccard << ','; else s << "NA,NA,";
  s << a.vol_seg_ml << ',' << (a.vol_has_ref ? std::to_string(a.vol_ref_ml) : "NA");
  return s.str();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// same pipeline as the slice, on the whole volume
static void run_volume(App &a) {
  if (!a.raw || a.mode == M_Annotate) { a.status = "load a subject and pick Maxtree or Watershed"; return; }
  if (a.mode == M_Maxtree && !a.has_seed) { a.status = "click a seed in the slice first"; return; }
  a.vol_valid = false;
  a.status = "running on volume...";
  std::string err = guarded([&] {
    aip::imageNd<int> &src = (a.input == 1 && a.ad) ? *a.ad : *a.raw;
    std::vector<int> labels, levels; std::vector<uint8_t> sel;
    if (a.mode == M_Maxtree) {
      size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
      size_t c[3], ua = a.axis == 0 ? 1 : 0, vb = a.axis == 2 ? 1 : 2;
      c[a.axis] = a.slice; c[ua] = a.seed % nu; c[vb] = a.seed / nu;
      size_t n0 = a.raw->getsize(0), n1 = a.raw->getsize(1);
      MaxtreeParams p{a.mtp.levels, a.conn3};
      MaxtreeResult r = run_maxtree(src, p);
      auto vm = std::minmax_element(src.getdata_ptr()->begin(), src.getdata_ptr()->end());   // volume's own min/max, as getMaxtree uses
      sel = maxtree_select(r, c[0] + n0 * (c[1] + n1 * c[2]), quant_level(a.T, *vm.first, *vm.second, p.levels));
      labels = r.labels; levels = r.levels;
    } else {
      WatershedParams p{a.ws_sigma, a.ws_grad, a.ws_levels, a.ws_noise};
      labels = run_watershed(src, p);
      sel = select_basins(labels, basin_means(labels, *src.getdata_ptr()), a.lo, a.hi, {});   // toggled basins are slice-local ids
    }
    a.vol_labels.swap(labels); a.vol_levels.swap(levels); a.vol_sel.swap(sel);
  });
  if (!err.empty()) { a.status = err; return; }
  double ml = voxel_ml(a.raw->getheader());
  a.vol_has_ref = a.mask.has_value();
  a.vol_ov = a.vol_has_ref ? overlap(a.vol_sel, *a.mask->getdata_ptr()) : Overlap{0, 0, 0, 0, 0};
  a.vol_seg_ml = std::count(a.vol_sel.begin(), a.vol_sel.end(), 1) * ml;
  a.vol_ref_ml = a.vol_has_ref ? std::count_if(a.mask->getdata_ptr()->begin(), a.mask->getdata_ptr()->end(), [](int v) { return v != 0; }) * ml : 0;
  a.vol_mode = a.mode; a.vol_valid = true;
  a.csv_row = csv_row_for(a);
  a.status = "volume done";
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// copy of raw keeps the header; data replaced; int32 so label ids > 32767 survive
static void save_volume(App &a, const std::vector<int> &d, const std::string &path) {
  if (path.empty()) { a.status = "enter a file name"; return; }
  if (d.size() != a.raw->getdata_ptr()->size()) { a.status = "nothing to save for this view"; return; }
  aip::imageNd<int> out(*a.raw);
  *out.getdata_ptr() = d;
  out.setNIIdatatype(NIFTI_TYPE_INT32);
  std::error_code ec; fs::remove(path, ec);   // so an older file cannot make a failed write look like success
  out.saveNII(path);
  a.status = (fs::exists(path, ec) && fs::file_size(path, ec) > 0) ? "saved " + path : "save failed: " + path;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_data_window(App &a) {
  ImGui::Begin("Data");
  ImGui::TextWrapped("%s", a.dir.c_str());
  ImGui::BeginChild("files", ImVec2(0, 130), true);
  for (int i = 0; i < (int)a.files.size(); i++)
    if (ImGui::Selectable(a.files[i].c_str(), a.file_sel == i)) a.file_sel = i;
  ImGui::EndChild();
  if (ImGui::Button("Load")) load_subject(a);
  ImGui::SameLine(); if (ImGui::Button("Rescan")) scan_files(a);
  ImGui::Separator();
  ImGui::InputText("Save NIfTI as", a.nii_out, sizeof a.nii_out);
  if (ImGui::Button("Save NIfTI") && a.raw) {
    if (!a.vol_valid) a.status = "run on volume first (Evaluation window)";
    else if (a.vol_mode != a.mode) a.status = "the volume result is from the other mode: run on volume again";
    else if (a.view == V_Levels) save_volume(a, a.vol_levels, a.nii_out);
    else if (a.view == V_Labels) save_volume(a, a.vol_labels, a.nii_out);
    else if (a.view == V_Sel) save_volume(a, std::vector<int>(a.vol_sel.begin(), a.vol_sel.end()), a.nii_out);
    else a.status = "choose the levels, labels or selection view to say what to save";
  }
  ImGui::End();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_mode_window(App &a) {
  ImGui::Begin("Mode");
  int m = a.mode;
  bool ch = ImGui::RadioButton("Maxtree", &m, M_Maxtree); ImGui::SameLine();
  ch |= ImGui::RadioButton("Watershed", &m, M_Watershed); ImGui::SameLine();
  ch |= ImGui::RadioButton("Annotate", &m, M_Annotate);
  if (ch) { a.mode = (Mode)m; dirty_all(a); }
  ImGui::Separator();
  if (a.mode != M_Annotate) {
    ImGui::BeginDisabled(!a.ad);
    if (ImGui::Combo("input", &a.input, "raw\0AD\0")) dirty_all(a);
    ImGui::EndDisabled();
  }
  if (a.mode == M_Maxtree) {
    bool c = ImGui::SliderInt("levels", &a.mtp.levels, 2, 4096, "%d", ImGuiSliderFlags_AlwaysClamp);
    int c2 = a.mtp.connectivity == 8, c3 = a.conn3 == 26;
    if (ImGui::Combo("slice connectivity", &c2, "4\0" "8\0")) { a.mtp.connectivity = c2 ? 8 : 4; c = true; }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kConnNote);
    if (ImGui::Combo("volume connectivity", &c3, "6\0" "26\0")) a.conn3 = c3 ? 26 : 6;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kConnNote);
    if (c) dirty_all(a);
    int tmin = a.input == 1 && a.ad ? a.ad_min : a.raw_min, tmax = a.input == 1 && a.ad ? a.ad_max : a.raw_max;
    a.T = std::min(std::max(a.T, tmin), tmax);
    if (ImGui::SliderInt("threshold (intensity)", &a.T, tmin, tmax, "%d", ImGuiSliderFlags_AlwaysClamp)) a.sel_dirty = a.img_dirty = true;
    ImGui::TextWrapped("%s", a.has_seed ? "seed set (click in the slice to move it)" : "click in the slice to set the seed");
  } else if (a.mode == M_Watershed) {
    bool c = ImGui::SliderFloat("sigma", &a.ws_sigma, 0.0f, 3.0f);
    c |= ImGui::Checkbox("gradient", &a.ws_grad);
    c |= ImGui::SliderInt("levels", &a.ws_levels, 2, 64, "%d", ImGuiSliderFlags_AlwaysClamp);
    c |= ImGui::SliderFloat("noise sigma", &a.ws_noise, 0.0f, 200.0f);
    if (c) dirty_all(a);
    bool s = ImGui::SliderInt("lo", &a.lo, a.raw_min, a.raw_max, "%d", ImGuiSliderFlags_AlwaysClamp);
    s |= ImGui::SliderInt("hi", &a.hi, a.raw_min, a.raw_max, "%d", ImGuiSliderFlags_AlwaysClamp);
    if (s) a.sel_dirty = a.img_dirty = true;
    ImGui::TextWrapped("click a basin in the slice to toggle it");
  } else {
    ImGui::Combo("tool", &a.tool, "Circle\0Arrow\0Freehand\0");
    ImGui::TextWrapped("press, drag, release in the slice view");
  }
  ImGui::End();
}

// Maps between continuous pixel coordinates (u,v) and screen positions of the displayed image; v is flipped (up).
struct ImgFrame {
  ImVec2 p0, size; float nu, nv;
  ImVec2 scr(float u, float v) const { return ImVec2(p0.x + u / nu * size.x, p0.y + (1 - v / nv) * size.y); }
  void img(ImVec2 s, float &u, float &v) const { u = (s.x - p0.x) / size.x * nu; v = (1 - (s.y - p0.y) / size.y) * nv; }
};

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_annotation(ImDrawList *dl, const ImgFrame &f, const Annotation &an, ImU32 col) {
  auto &p = an.pts;
  if (an.type == Annotation::Circle && p.size() >= 2) {
    float r = std::hypot(p[1][0] - p[0][0], p[1][1] - p[0][1]);
    std::vector<ImVec2> ring;
    for (int i = 0; i < 64; i++) ring.push_back(f.scr(p[0][0] + r * std::cos(i * 0.098175f), p[0][1] + r * std::sin(i * 0.098175f)));
    dl->AddPolyline(ring.data(), (int)ring.size(), col, ImDrawFlags_Closed, 2.0f);
  } else if (an.type == Annotation::Arrow && p.size() >= 2) {
    dl->AddLine(f.scr(p[0][0], p[0][1]), f.scr(p[1][0], p[1][1]), col, 2.0f);
    float dx = p[0][0] - p[1][0], dy = p[0][1] - p[1][1], len = std::hypot(dx, dy), hl = std::min(10.0f, 0.3f * len);
    if (len > 0) for (float ang : {0.5f, -0.5f}) {
      float c = std::cos(ang), s = std::sin(ang);
      dl->AddLine(f.scr(p[1][0], p[1][1]), f.scr(p[1][0] + hl / len * (dx * c - dy * s), p[1][1] + hl / len * (dx * s + dy * c)), col, 2.0f);
    }
  } else if (an.type == Annotation::Freehand && p.size() >= 2) {
    std::vector<ImVec2> pl;
    for (auto &q : p) pl.push_back(f.scr(q[0], q[1]));
    dl->AddPolyline(pl.data(), (int)pl.size(), col, ImDrawFlags_Closed, 2.0f);
  }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// reacts to a press on the image (maxtree seed, basin toggle, start of an annotation) and to drag / release (annotation)
static void handle_image_input(App &a, const ImgFrame &f) {
  float mu, mv; f.img(ImGui::GetIO().MousePos, mu, mv);
  size_t idx;
  bool inside = slice_index((size_t)f.nu, (size_t)f.nv, mu, mv, idx);
  if (ImGui::IsItemActivated() && inside) {
    if (a.mode == M_Maxtree && a.mt) { a.seed = idx; a.has_seed = true; a.sel_dirty = a.img_dirty = true; }
    else if (a.mode == M_Watershed && idx < a.ws_labels.size() && a.ws_labels[idx] > 0) {
      int l = a.ws_labels[idx];
      if (!a.toggled.erase(l)) a.toggled.insert(l);
      a.sel_dirty = a.img_dirty = true;
    } else if (a.mode == M_Annotate) {
      a.drawing = true;
      a.cur = Annotation{(Annotation::Type)a.tool, a.axis, (size_t)a.slice, {{mu, mv}}};
      if (a.tool != Annotation::Freehand) a.cur.pts.push_back({mu, mv});
    }
  }
  if (a.drawing && ImGui::IsItemActive()) {   // the button stays active while dragging outside the image
    auto &p = a.cur.pts;
    if (a.cur.type == Annotation::Freehand) { if (std::hypot(mu - p.back()[0], mv - p.back()[1]) > 0.5f) p.push_back({mu, mv}); }
    else p[1] = {mu, mv};
  }
  if (a.drawing && ImGui::IsItemDeactivated()) {
    a.drawing = false;
    size_t need = a.cur.type == Annotation::Freehand ? 3 : 2;
    bool tiny = a.cur.type != Annotation::Freehand && a.cur.pts.size() == 2 &&
                std::hypot(a.cur.pts[1][0] - a.cur.pts[0][0], a.cur.pts[1][1] - a.cur.pts[0][1]) < 1.0f;   // plain click, no drag
    if (a.cur.pts.size() >= need && !tiny) { a.anns.push_back(a.cur); recompute_rois(a); }
  }
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_slice_view(App &a) {
  ImGui::Begin("Slice view");
  if (!a.raw) { ImGui::TextUnformatted("no volume loaded"); ImGui::End(); return; }
  if (ImGui::Combo("axis", &a.axis, "sagittal\0coronal\0axial\0")) { a.slice = (int)a.raw->getsize(a.axis) / 2; a.has_seed = false; a.drawing = false; dirty_all(a); }
  size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
  if (ImGui::SliderInt("slice", &a.slice, 0, (int)ns - 1, "%d", ImGuiSliderFlags_AlwaysClamp)) dirty_all(a);
  static const char *vn[5] = {"orig", "labels", "levels", "noise", "selection"};
  for (int v = 0; v < 5; v++) {
    ImGui::BeginDisabled(!view_ok(a, (View)v));
    if (ImGui::RadioButton(vn[v], a.view == v)) { a.view = (View)v; a.img_dirty = true; }
    ImGui::EndDisabled();
    if (v == V_Noise && !a.ad && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("needs the _AD file");
    ImGui::SameLine();
  }
  ImGui::NewLine();
  if (ImGui::SliderFloat("alpha", &a.alpha, 0.0f, 1.0f, "%.3f", ImGuiSliderFlags_AlwaysClamp)) a.img_dirty = true;
  ImGui::SameLine(); ImGui::Checkbox("square pixels", &a.square_px);   // display only; ml and ROI areas stay header-based
  refresh(a);

  // display size keeps the physical aspect ratio of the slice
  nifti_image *h = a.raw->getheader();
  float pu = h && !a.square_px ? std::max(0.001f, (float)h->pixdim[a.axis == 0 ? 2 : 1]) : 1, pv = h && !a.square_px ? std::max(0.001f, (float)h->pixdim[a.axis == 2 ? 2 : 3]) : 1;
  ImVec2 av = ImGui::GetContentRegionAvail();
  float wmm = nu * pu, hmm = nv * pv, k = std::max(1.0f, std::min(av.x / wmm, av.y / hmm));
  ImVec2 size(wmm * k, hmm * k), p0 = ImGui::GetCursorScreenPos();
  ImGui::Image((ImTextureID)(intptr_t)a.tex, size, ImVec2(0, 1), ImVec2(1, 0));
  ImGui::SetCursorScreenPos(p0);
  ImGui::InvisibleButton("##slice_image", size);   // gives the press/drag state and stops the window being dragged by the image
  ImgFrame f{p0, size, (float)nu, (float)nv};
  handle_image_input(a, f);

  ImDrawList *dl = ImGui::GetWindowDrawList();
  dl->PushClipRect(p0, ImVec2(p0.x + size.x, p0.y + size.y), true);
  for (size_t i = 0; i < a.anns.size(); i++)
    if (a.anns[i].axis == a.axis && (int)a.anns[i].slice == a.slice) {
      auto c = label_color((int)i + 1);
      draw_annotation(dl, f, a.anns[i], IM_COL32(c[0], c[1], c[2], 255));
    }
  if (a.drawing) draw_annotation(dl, f, a.cur, IM_COL32(255, 255, 0, 255));
  if (a.mode == M_Maxtree && a.has_seed) dl->AddCircleFilled(f.scr(a.seed % nu + 0.5f, a.seed / nu + 0.5f), 4.0f, IM_COL32(255, 0, 0, 255));
  dl->PopClipRect();
  ImGui::End();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_evaluation_window(App &a) {
  ImGui::Begin("Evaluation");
  if (a.pending_volume) { a.pending_volume = false; run_volume(a); }   // status was drawn last frame
  ImGui::TextWrapped("%s", a.status.c_str());
  ImGui::Separator();
  if (!a.mask) ImGui::TextUnformatted("no Brain mask");
  else if (a.ov_ok) ImGui::Text("slice  Dice %.3f  Jaccard %.3f", a.ov.dice, a.ov.jaccard);
  if (a.vol_valid) {
    if (a.vol_has_ref) ImGui::Text("volume Dice %.3f  Jaccard %.3f", a.vol_ov.dice, a.vol_ov.jaccard);
    ImGui::Text("segmented %.1f ml, reference %.1f ml", a.vol_seg_ml, a.vol_ref_ml);
    ImGui::TextWrapped("from: %s", a.csv_row.c_str());
  }
  if (ImGui::Button("Run on volume")) { a.pending_volume = true; a.status = "running on volume..."; }
  ImGui::SameLine();
  if (ImGui::Button("Append to results.csv")) {
    if (!a.vol_valid) a.status = "run on volume first";
    else if (!append_csv("results.csv", "subject,mode,input,levels,connectivity,L,sigma,gradient,ws_levels,noise_sigma,lo,hi,dice,jaccard,vol_seg_ml,vol_ref_ml", a.csv_row))
      a.status = "could not write results.csv";
    else a.status = "row appended to results.csv";
  }
  ImGui::End();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// the current view with this slice's annotations burnt in, rows flipped to match the on-screen orientation
static void save_png_view(App &a) {
  refresh(a);
  size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
  std::vector<uint8_t> img = a.rgba;
  std::vector<int> m(nu * nv, 0);
  for (size_t i = 0; i < a.anns.size(); i++)
    if (a.anns[i].axis == a.axis && (int)a.anns[i].slice == a.slice) rasterize(a.anns[i], nu, nv, (int)i + 1, m);
  blend(img, m, 1.0f);
  std::vector<uint8_t> flipped(img.size());
  for (size_t v = 0; v < nv; v++) std::copy(img.begin() + 4 * nu * v, img.begin() + 4 * nu * (v + 1), flipped.begin() + 4 * nu * (nv - 1 - v));
  a.status = save_png(a.png_out, flipped, (unsigned)nu, (unsigned)nv) ? std::string("saved ") + a.png_out : std::string("PNG save failed: ") + a.png_out;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void save_annotations(App &a) {
  if (a.anns.empty()) { a.status = "no annotations to save"; return; }
  aip::imageNd<int> out(*a.raw);
  out.getdata_ptr()->assign(out.getdata_ptr()->size(), 0);
  for (size_t i = 0; i < a.anns.size(); i++) {
    size_t nu, nv, ns; dims(a, a.anns[i].axis, nu, nv, ns);
    std::vector<int> m = *extract_slice(out, a.anns[i].axis, a.anns[i].slice).getdata_ptr();
    rasterize(a.anns[i], nu, nv, (int)i + 1, m);
    insert_slice(out, a.anns[i].axis, a.anns[i].slice, m);
  }
  out.setNIIdatatype(NIFTI_TYPE_INT32);
  std::error_code ec; fs::remove(a.ann_nii, ec);
  out.saveNII(a.ann_nii);
  a.status = (fs::exists(a.ann_nii, ec) && fs::file_size(a.ann_nii, ec) > 0) ? std::string("saved ") + a.ann_nii : std::string("save failed: ") + a.ann_nii;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_roi_window(App &a) {
  ImGui::Begin("ROIs");
  if (ImGui::BeginTable("rois", 7, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
    for (const char *c : {"id", "type", "axis", "slice", "area mm2", "mean", "std (pop.)"}) ImGui::TableSetupColumn(c);
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < a.anns.size() && i < a.rois.size(); i++) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn(); ImGui::Text("%d", (int)i + 1);
      ImGui::TableNextColumn(); ImGui::TextUnformatted(kToolNames[a.anns[i].type]);
      ImGui::TableNextColumn(); ImGui::TextUnformatted(kAxisNames[a.anns[i].axis]);
      ImGui::TableNextColumn(); ImGui::Text("%d", (int)a.anns[i].slice);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].area_mm2);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].mean);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].std);
    }
    ImGui::EndTable();
  }
  ImGui::InputText("annotations NIfTI", a.ann_nii, sizeof a.ann_nii);
  if (ImGui::Button("Save annotations") && a.raw) save_annotations(a);
  ImGui::InputText("PNG", a.png_out, sizeof a.png_out);
  if (ImGui::Button("Save PNG") && a.raw) save_png_view(a);
  ImGui::SameLine();
  if (ImGui::Button("Clear")) { a.anns.clear(); a.rois.clear(); a.drawing = false; }
  ImGui::End();
}

static void glfw_error_callback(int error, const char *description) {
  fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// Main code
int main(int argc, char **argv) {
  glfwSetErrorCallback(glfw_error_callback);
  if (!glfwInit())
    return 1;

  // Select GL version + let the backend select a GLSL version
  const char *glsl_version = nullptr;
#if defined(IMGUI_IMPL_OPENGL_ES2)
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#elif defined(IMGUI_IMPL_OPENGL_ES3)
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
  glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
#elif defined(__APPLE__)
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // 3.2+ only
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE); // Required on Mac
#else
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

  // Create window with graphics context
  GLFWwindow *window = glfwCreateWindow(1280, 800, "AMIP NIfTI viewer", nullptr, nullptr);
  if (window == nullptr)
    return 1;
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1); // Enable vsync

  // Setup Dear ImGui context
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  ImGui::StyleColorsDark();
  ImGui::GetStyle().FrameRounding = 3.0f;
  ImGui::GetStyle().GrabRounding = 3.0f;

  // Setup Platform/Renderer backends
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init(glsl_version);

  App app;
  app.dir = argc > 1 ? argv[1] : "../../../amipractical_data/final_assignment";
  scan_files(app);
  if (app.files.empty()) app.status = "no .nii.gz files in " + app.dir;
  ImVec4 clear_color = ImVec4(0.10f, 0.10f, 0.12f, 1.00f);

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
      glfwWaitEventsTimeout(0.01);
      continue;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);   ImGui::SetNextWindowSize(ImVec2(300, 260), ImGuiCond_FirstUseEver);
    draw_data_window(app);
    ImGui::SetNextWindowPos(ImVec2(10, 280), ImGuiCond_FirstUseEver);  ImGui::SetNextWindowSize(ImVec2(300, 400), ImGuiCond_FirstUseEver);
    draw_mode_window(app);
    ImGui::SetNextWindowPos(ImVec2(320, 10), ImGuiCond_FirstUseEver);  ImGui::SetNextWindowSize(ImVec2(620, 700), ImGuiCond_FirstUseEver);
    draw_slice_view(app);
    ImGui::SetNextWindowPos(ImVec2(950, 10), ImGuiCond_FirstUseEver);  ImGui::SetNextWindowSize(ImVec2(320, 230), ImGuiCond_FirstUseEver);
    draw_evaluation_window(app);
    ImGui::SetNextWindowPos(ImVec2(950, 250), ImGuiCond_FirstUseEver); ImGui::SetNextWindowSize(ImVec2(320, 400), ImGuiCond_FirstUseEver);
    draw_roi_window(app);

    // Rendering
    ImGui::Render();
    int display_w, display_h;
    glfwGetFramebufferSize(window, &display_w, &display_h);
    glViewport(0, 0, display_w, display_h);
    glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(window);
  }

  // Cleanup
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();

  glfwDestroyWindow(window);
  glfwTerminate();

  return 0;
}
