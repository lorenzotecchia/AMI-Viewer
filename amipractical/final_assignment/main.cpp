// AMIP NIfTI viewer: maxtree / watershed / Dice evaluation / annotations.
// GLFW + OpenGL3 + Dear ImGui boilerplate is from the stock imgui example; the app is the App struct and the draw_* functions.
#include "image_final_assignment.hpp"
#include "viewer.hpp"
#include <algorithm>
#include <cfloat>
#include <filesystem>
#include <optional>
#include <set>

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
  std::string dir, name, status = "pick a scan in the Data panel and press Load";
  std::vector<std::string> files; int file_sel = 0;
  std::optional<aip::imageNd<int>> raw, ad, mask;
  int raw_min = 0, raw_max = 1, ad_min = 0, ad_max = 1;

  int axis = 2, slice = 0, input = 0;   // axis 0 axial, 1 coronal, 2 sagittal (the scans are stored with x head-foot, y back-front, z ear to ear); input 0 raw, 1 AD
  View view = V_Orig; Mode mode = M_Maxtree; float alpha = 0.4f;

  MaxtreeParams mtp{256, 4}; int conn3 = 6; int T = 0;   // T: maxtree threshold, raw intensity units
  float ws_sigma = 1.0f, ws_noise = 0.0f; bool ws_grad = true; int ws_levels = 16, lo = 0, hi = 1;
  bool has_seed = false; size_t seed = 0; std::set<int> toggled;

  // slice-level processing results
  std::optional<MaxtreeResult> mt; int mt_max = 1, sl_min = 0, sl_max = 1;   // quantised max level; min/max of the slice input
  std::vector<int> ws_labels, raw_sl, ad_sl;
  std::vector<double> ws_means;
  std::vector<uint8_t> sel; Overlap ov{0, 0, 0, 0, 0}; bool ov_ok = false;
  bool pending_volume = false; float thick = 2.0f;   // pending_volume: run next frame so the status text is drawn first; thick: slice thickness in mm, display only
  bool proc_dirty = true, sel_dirty = true, img_dirty = true;

  // volume-level result ("Run on volume")
  VolumeResult vol; RunParams vol_p; bool vol_valid = false; std::string vol_row;   // vol_p: the parameters vol was run with

  // display
  std::vector<uint8_t> rgba; unsigned w = 0, h = 0; GLuint tex = 0;

  // annotations
  std::vector<Annotation> anns; std::vector<RoiStats> rois; int tool = 0; bool drawing = false;
  Annotation cur{Annotation::Circle, 0, 0, {}};
  char nii_out[256] = "output.nii.gz", ann_nii[256] = "annotations.nii.gz", png_out[256] = "annotations.png";
};

static const char *kAxisNames[3] = {"axial", "coronal", "sagittal"};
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
  a.has_seed = false; a.toggled.clear(); a.mt.reset(); a.ws_labels.clear(); a.vol_valid = false; a.vol = VolumeResult();
  a.anns.clear(); a.rois.clear(); a.drawing = false; a.T = a.lo; a.view = V_Orig; a.input = 0;
  a.slice = (int)a.raw->getsize(a.axis) / 2;
  dirty_all(a);
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void upload_texture(App &a) {
  if (!a.tex) glGenTextures(1, &a.tex);
  glBindTexture(GL_TEXTURE_2D, a.tex);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);   // smooth on screen only, saved files keep the exact voxels
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);   // no blending with the opposite border
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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

  bool show_ad = a.input == 1 && !a.ad_sl.empty() && a.mode != M_Annotate;   // show the slice being processed; ROI stats use raw
  a.rgba = show_ad ? to_rgba(a.ad_sl, a.ad_min, a.ad_max) : to_rgba(a.raw_sl, a.raw_min, a.raw_max);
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
// the current settings as a volume run would use them; the seed voxel (x,y,z) comes from axis, slice and the in-slice seed
static RunParams params_of(App &a) {
  RunParams p;
  p.subject = a.name; p.watershed = a.mode == M_Watershed; p.input = a.input == 1 && a.ad;
  p.mt = {a.mtp.levels, a.conn3}; p.T = a.T;
  if (a.has_seed && a.raw) {
    size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
    p.seed[a.axis] = a.slice; p.seed[a.axis == 0 ? 1 : 0] = a.seed % nu; p.seed[a.axis == 2 ? 1 : 2] = a.seed / nu;
  }
  p.ws = {a.ws_sigma, a.ws_grad, a.ws_levels, a.ws_noise}; p.lo = a.lo; p.hi = a.hi;
  return p;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// same pipeline as the slice, on the whole volume (viewer::run_volume, shared with selftest --eval)
static void run_volume(App &a) {
  if (!a.raw || a.mode == M_Annotate) { a.status = "load a subject and pick Maxtree or Watershed"; return; }
  if (a.mode == M_Maxtree && !a.has_seed) { a.status = "click a seed in the slice first"; return; }
  a.vol_valid = false;
  a.vol = VolumeResult();   // free the old result before the new run
  RunParams p = params_of(a);
  std::string err = guarded([&] { a.vol = viewer::run_volume(p.input ? *a.ad : *a.raw, a.mask ? &*a.mask : nullptr, p); });
  if (!err.empty()) { a.status = err; return; }
  a.vol_p = p; a.vol_row = csv_row(p, a.vol); a.vol_valid = true;
  a.status = "volume done";
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static bool vol_stale(App &a) { return a.vol_valid && csv_params(params_of(a)) != csv_params(a.vol_p); }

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

static const ImVec4 kAccent(0.23f, 0.45f, 0.84f, 1.0f), kAccentHover(0.30f, 0.52f, 0.90f, 1.0f);
static const ImGuiWindowFlags kPanel = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;   // placed by draw_layout

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void apply_style() {
  ImGui::StyleColorsDark();
  ImGuiStyle &s = ImGui::GetStyle();
  s.WindowPadding = ImVec2(8, 10); s.FramePadding = ImVec2(8, 5); s.ItemSpacing = ImVec2(8, 7); s.CellPadding = ImVec2(4, 3);
  s.WindowRounding = 6; s.ChildRounding = s.FrameRounding = s.PopupRounding = s.GrabRounding = 4;
  s.WindowBorderSize = s.ChildBorderSize = 0; s.ScrollbarSize = 10;
  ImVec4 *c = s.Colors;
  const ImVec4 panel(0.11f, 0.12f, 0.14f, 1), frame(0.18f, 0.19f, 0.23f, 1), hover(0.23f, 0.25f, 0.30f, 1);
  c[ImGuiCol_Text] = ImVec4(0.90f, 0.91f, 0.93f, 1); c[ImGuiCol_TextDisabled] = ImVec4(0.62f, 0.65f, 0.70f, 1);
  c[ImGuiCol_WindowBg] = c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = panel;
  c[ImGuiCol_ChildBg] = ImVec4(0.08f, 0.09f, 0.10f, 1); c[ImGuiCol_PopupBg] = ImVec4(0.14f, 0.15f, 0.18f, 1);
  c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = c[ImGuiCol_TableHeaderBg] = frame;
  c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = hover;
  c[ImGuiCol_Header] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_ButtonActive] = c[ImGuiCol_SliderGrab] = kAccent;
  c[ImGuiCol_SliderGrabActive] = c[ImGuiCol_CheckMark] = kAccentHover;
  c[ImGuiCol_Separator] = frame;
  for (const char *f : {"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"})
    if (fs::exists(f)) { ImGui::GetIO().Fonts->AddFontFromFileTTF(f, 16.0f); break; }   // none found: ImGui's built-in font
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// accent colour when on: the selected option of a row, or the main action of a panel
static bool accent_button(const char *label, bool on, ImVec2 size = ImVec2(0, 0)) {
  if (on) { ImGui::PushStyleColor(ImGuiCol_Button, kAccent); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kAccentHover); }
  bool pressed = ImGui::Button(label, size);
  if (on) ImGui::PopStyleColor(2);
  return pressed;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// width of one of n equal buttons that fill a row
static float row_width(int n) { return (ImGui::GetContentRegionAvail().x - (n - 1) * ImGui::GetStyle().ItemSpacing.x) / n; }

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// caption above a control that fills the panel width
static void caption(const char *text) { ImGui::TextDisabled("%s", text); ImGui::SetNextItemWidth(-FLT_MIN); }

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// caption, file name field and Save button; true when Save is pressed
static bool save_row(const char *text, char *buf, size_t n) {
  ImGui::PushID(text);
  ImGui::TextDisabled("%s", text);
  const ImGuiStyle &s = ImGui::GetStyle();
  ImGui::SetNextItemWidth(-(ImGui::CalcTextSize("Save").x + 2 * s.FramePadding.x + s.ItemSpacing.x));
  ImGui::InputText("##file", buf, n);
  ImGui::SameLine();
  bool save = ImGui::Button("Save");
  ImGui::PopID();
  return save;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_data_window(App &a) {
  ImGui::Begin("Data", nullptr, kPanel);
  // the list takes the height left over by the two button rows and the caption below it
  ImGui::BeginChild("files", ImVec2(0, -(2 * ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing())), ImGuiChildFlags_AlwaysUseWindowPadding);
  for (int i = 0; i < (int)a.files.size(); i++)
    if (ImGui::Selectable(a.files[i].c_str(), a.file_sel == i)) a.file_sel = i;
  ImGui::EndChild();
  float w = row_width(2);
  if (accent_button("Load", true, ImVec2(w, 0))) load_subject(a);
  ImGui::SameLine(); if (ImGui::Button("Rescan", ImVec2(w, 0))) scan_files(a);
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("folder: %s", a.dir.c_str());
  if (save_row("save this view's volume as NIfTI", a.nii_out, sizeof a.nii_out) && a.raw) {
    if (!a.vol_valid) a.status = "run on volume first (Evaluation panel)";
    else if (vol_stale(a)) a.status = "parameters changed since the volume run: run on volume again";
    else if (a.view == V_Levels) save_volume(a, a.vol.levels, a.nii_out);
    else if (a.view == V_Labels) save_volume(a, a.vol.labels, a.nii_out);
    else if (a.view == V_Sel) save_volume(a, std::vector<int>(a.vol.sel.begin(), a.vol.sel.end()), a.nii_out);
    else a.status = "choose the levels, labels or selection view to say what to save";
  }
  ImGui::End();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
static void draw_mode_window(App &a) {
  ImGui::Begin("Mode", nullptr, kPanel);
  static const char *mn[3] = {"Maxtree", "Watershed", "Annotate"};
  float w = row_width(3);
  for (int m = 0; m < 3; m++) {
    if (m) ImGui::SameLine();
    if (accent_button(mn[m], a.mode == m, ImVec2(w, 0))) { a.mode = (Mode)m; dirty_all(a); }
  }
  if (a.mode != M_Annotate) {
    ImGui::BeginDisabled(!a.ad);
    caption("input"); if (ImGui::Combo("##input", &a.input, "raw\0AD\0")) dirty_all(a);
    ImGui::EndDisabled();
  }
  if (a.mode == M_Maxtree) {
    int tmin = a.input == 1 && a.ad ? a.ad_min : a.raw_min, tmax = a.input == 1 && a.ad ? a.ad_max : a.raw_max;
    int lmax = a.raw ? std::max(2, tmax - tmin) : 256;   // from the intensity range on, getMaxtree keeps every intensity: more levels change nothing
    caption("levels"); bool c = ImGui::SliderInt("##levels", &a.mtp.levels, 2, lmax, "%d", ImGuiSliderFlags_AlwaysClamp);
    int c2 = a.mtp.connectivity == 8, c3 = a.conn3 == 26;
    caption("slice connectivity"); if (ImGui::Combo("##conn2", &c2, "4\0" "8\0")) { a.mtp.connectivity = c2 ? 8 : 4; c = true; }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kConnNote);
    caption("volume connectivity"); if (ImGui::Combo("##conn3", &c3, "6\0" "26\0")) a.conn3 = c3 ? 26 : 6;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", kConnNote);
    if (c) dirty_all(a);
    a.T = std::min(std::max(a.T, tmin), tmax);
    caption("threshold (intensity)"); if (ImGui::SliderInt("##T", &a.T, tmin, tmax, "%d", ImGuiSliderFlags_AlwaysClamp)) a.sel_dirty = a.img_dirty = true;
    if (!a.has_seed) ImGui::TextWrapped("click in the slice to set the seed");
    else { RunParams p = params_of(a); ImGui::TextWrapped("seed voxel (%zu, %zu, %zu): click in the slice to move it", p.seed[0], p.seed[1], p.seed[2]); }
  } else if (a.mode == M_Watershed) {
    caption("smoothing sigma"); bool c = ImGui::SliderFloat("##sigma", &a.ws_sigma, 0.0f, 3.0f);
    c |= ImGui::Checkbox("gradient", &a.ws_grad);
    caption("levels"); c |= ImGui::SliderInt("##ws_levels", &a.ws_levels, 2, 32, "%d", ImGuiSliderFlags_AlwaysClamp);
    caption("added noise sigma"); c |= ImGui::SliderFloat("##noise", &a.ws_noise, 0.0f, 200.0f);
    if (c) dirty_all(a);
    float sw = row_width(2);
    ImGui::TextDisabled("select basins with mean intensity");
    ImGui::SetNextItemWidth(sw); bool s = ImGui::SliderInt("##lo", &a.lo, a.raw_min, a.raw_max, "from %d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SameLine(); ImGui::SetNextItemWidth(sw); s |= ImGui::SliderInt("##hi", &a.hi, a.raw_min, a.raw_max, "to %d", ImGuiSliderFlags_AlwaysClamp);
    if (s) a.sel_dirty = a.img_dirty = true;
    ImGui::TextWrapped("click a basin in the slice to toggle it");
  } else {
    caption("tool"); ImGui::Combo("##tool", &a.tool, "Circle\0Arrow\0Freehand\0");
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
    if (a.mode == M_Maxtree && a.mt) { a.seed = idx; a.has_seed = true; a.sel_dirty = a.img_dirty = true; if (a.view == V_Orig) a.view = V_Sel; }   // show the result, not just the seed dot
    else if (a.mode == M_Watershed && idx < a.ws_labels.size() && a.ws_labels[idx] > 0) {
      int l = a.ws_labels[idx];
      if (!a.toggled.erase(l)) a.toggled.insert(l);
      a.sel_dirty = a.img_dirty = true;
      if (a.view == V_Orig) a.view = V_Sel;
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
  ImGui::Begin("Slice view", nullptr, kPanel | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  if (!a.raw) { ImGui::TextDisabled("no scan loaded"); ImGui::End(); return; }
  ImGui::SetNextItemWidth(110);
  if (ImGui::Combo("##axis", &a.axis, "axial\0coronal\0sagittal\0")) { a.slice = (int)a.raw->getsize(a.axis) / 2; a.has_seed = false; a.drawing = false; dirty_all(a); }
  size_t nu, nv, ns; dims(a, a.axis, nu, nv, ns);
  ImGui::SameLine(); ImGui::SetNextItemWidth(-FLT_MIN);
  if (ImGui::SliderInt("##slice", &a.slice, 0, (int)ns - 1, "slice %d", ImGuiSliderFlags_AlwaysClamp)) dirty_all(a);
  static const char *vn[5] = {"orig", "labels", "levels", "noise", "selection"};
  float w = row_width(5);
  for (int v = 0; v < 5; v++) {
    if (v) ImGui::SameLine();
    ImGui::BeginDisabled(!view_ok(a, (View)v));
    if (accent_button(vn[v], a.view == v, ImVec2(w, 0))) { a.view = (View)v; a.img_dirty = true; }
    ImGui::EndDisabled();
    if (v == V_Noise && !a.ad && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("needs the _AD file");
  }
  w = row_width(2);
  ImGui::SetNextItemWidth(w);
  if (ImGui::SliderFloat("##alpha", &a.alpha, 0.0f, 1.0f, "overlay opacity %.2f", ImGuiSliderFlags_AlwaysClamp)) a.img_dirty = true;
  ImGui::SameLine(); ImGui::SetNextItemWidth(w);
  ImGui::BeginDisabled(a.axis == 2);   // z is not in the plane of these slices
  ImGui::SliderFloat("##thick", &a.thick, 0.5f, 4.0f, "slice thickness %.1f mm", ImGuiSliderFlags_AlwaysClamp);
  ImGui::EndDisabled();
  if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("proportions on screen only: ml and region of interest areas keep using the file header");
  refresh(a);

  // shortcut: ignores the header spacing, all provided scans claim 2x1x1 mm with the 2 on the wrong axis; read pixdim here when scans with a valid qform/sform are used
  ImVec2 av = ImGui::GetContentRegionAvail(), cur = ImGui::GetCursorScreenPos();
  auto fit = fit_size((float)nu, nv * (a.axis == 2 ? 1.0f : a.thick), av.x, av.y, 2.0f);   // above 2x a 256x256 slice looks blocky or blurred
  ImVec2 size(fit[0], fit[1]), p0(cur.x + (av.x - size.x) / 2, cur.y + (av.y - size.y) / 2);
  ImGui::SetCursorScreenPos(p0);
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
  ImGui::Begin("Evaluation", nullptr, kPanel);
  if (a.pending_volume) { a.pending_volume = false; run_volume(a); }   // status was drawn last frame
  float w = row_width(2);
  if (accent_button("Run on volume", true, ImVec2(w, 0))) { a.pending_volume = true; a.status = "running on volume..."; }
  ImGui::SameLine();
  if (ImGui::Button("Append to CSV", ImVec2(w, 0))) {
    if (!a.vol_valid) a.status = "run on volume first";
    else if (!append_csv("results.csv", kCsvHeader, a.vol_row))
      a.status = "could not write results.csv";
    else a.status = "row appended to results.csv";
  }
  if (ImGui::IsItemHovered()) ImGui::SetTooltip("adds the volume result to results.csv");
  if (!a.mask) ImGui::TextUnformatted("no Brain mask");
  else if (a.mode == M_Maxtree && !a.has_seed) ImGui::TextUnformatted("slice Dice: click a seed first");
  else if (a.ov_ok) ImGui::Text("slice: Dice %.3f, Jaccard %.3f", a.ov.dice, a.ov.jaccard);
  if (a.vol_valid) {
    if (a.vol.has_ref) ImGui::Text("volume: Dice %.3f, Jaccard %.3f", a.vol.ov.dice, a.vol.ov.jaccard);
    ImGui::Text("segmented %.1f ml, reference %.1f ml", a.vol.seg_ml, a.vol.ref_ml);
    if (vol_stale(a)) { ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.8f, 0.2f, 1.0f)); ImGui::TextWrapped("parameters changed since this run: run on volume again"); ImGui::PopStyleColor(); }
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); ImGui::TextWrapped("from: %s", a.vol_row.c_str()); ImGui::PopStyleColor();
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
  ImGui::Begin("Regions of interest", nullptr, kPanel);
  if (ImGui::BeginTable("rois", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
    for (const char *c : {"id", "type", "slice", "mm\xC2\xB2", "mean", "std"}) ImGui::TableSetupColumn(c);
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < a.anns.size() && i < a.rois.size(); i++) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn(); ImGui::Text("%d", (int)i + 1);
      ImGui::TableNextColumn(); ImGui::TextUnformatted(kToolNames[a.anns[i].type]);
      ImGui::TableNextColumn(); ImGui::Text("%s %d", kAxisNames[a.anns[i].axis], (int)a.anns[i].slice);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].area_mm2);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].mean);
      ImGui::TableNextColumn(); ImGui::Text("%.1f", a.rois[i].std);
    }
    ImGui::EndTable();
  }
  if (save_row("annotations as NIfTI", a.ann_nii, sizeof a.ann_nii) && a.raw) save_annotations(a);
  if (save_row("this view as PNG", a.png_out, sizeof a.png_out) && a.raw) save_png_view(a);
  if (ImGui::Button("Clear annotations")) { a.anns.clear(); a.rois.clear(); a.drawing = false; }
  ImGui::End();
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// tiles the panels over the window on every frame: side columns keep their width, the slice view takes the rest
static void draw_layout(App &a) {
  const float gap = 8, left = 300, right = 350, bar = ImGui::GetTextLineHeight() + 12;
  const ImVec2 ws = ImGui::GetIO().DisplaySize;
  const float h = ws.y - bar - 3 * gap, data_h = std::min(330.0f, 0.42f * h), eval_h = std::min(270.0f, 0.42f * h), rx = ws.x - right - gap;
  auto place = [](float x, float y, float w, float ht) { ImGui::SetNextWindowPos(ImVec2(x, y)); ImGui::SetNextWindowSize(ImVec2(w, ht)); };
  place(gap, gap, left, data_h);                                   draw_data_window(a);
  place(gap, 2 * gap + data_h, left, h - data_h - gap);            draw_mode_window(a);
  place(2 * gap + left, gap, rx - left - 3 * gap, h);              draw_slice_view(a);
  place(rx, gap, right, eval_h);                                   draw_evaluation_window(a);
  place(rx, 2 * gap + eval_h, right, h - eval_h - gap);            draw_roi_window(a);
  place(gap, ws.y - bar - gap, ws.x - 2 * gap, bar);               // last, so it shows what the panels just reported
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 6));
  ImGui::Begin("Status", nullptr, kPanel | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
  ImGui::TextUnformatted(a.status.c_str());
  ImGui::End();
  ImGui::PopStyleVar();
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
  glfwSetWindowSizeLimits(window, 1100, 640, GLFW_DONT_CARE, GLFW_DONT_CARE);
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1); // Enable vsync

  // Setup Dear ImGui context
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.IniFilename = nullptr;   // the layout follows the window, nothing to remember
  apply_style();

  // Setup Platform/Renderer backends
  ImGui_ImplGlfw_InitForOpenGL(window, true);
  ImGui_ImplOpenGL3_Init(glsl_version);

  App app;
  app.dir = argc > 1 ? argv[1] : "../../../amipractical_data/final_assignment";
  scan_files(app);
  if (app.files.empty()) app.status = "no .nii.gz files in " + app.dir;
  ImVec4 clear_color = ImVec4(0.06f, 0.06f, 0.07f, 1.00f);

  while (!glfwWindowShouldClose(window)) {
    glfwPollEvents();
    if (glfwGetWindowAttrib(window, GLFW_ICONIFIED) != 0) {
      glfwWaitEventsTimeout(0.01);
      continue;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    draw_layout(app);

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
