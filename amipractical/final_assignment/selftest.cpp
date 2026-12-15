#undef NDEBUG // asserts must stay live in every build type
#include "image_final_assignment.hpp"
#include "viewer.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <numeric>
#include <optional>
#include <set>
#include <algorithm>

// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_ctor() { aip::imageNd<int> im({4, 3, 1}); assert(im.getdata_ptr()->size() == 12); assert(im.getsize(0) == 4 && im.getsize(1) == 3); }
void test_maxtree_no_header() {  // slice-like image, NULL header: must not crash
  aip::imageNd<int> im({6, 6, 1}); auto &d = *im.getdata_ptr();
  for (size_t y = 1; y < 3; y++) for (size_t x = 1; x < 3; x++) d[y*6+x] = 10; // one bright 2x2 square
  assert(im.getMaxtree(16, 4, "Berger", false));
  assert(im.getcomponents().size() >= 2);
}
void test_watershed_2d() { aip::imageNd<int> im({5, 5}); (*im.getdata_ptr())[12] = 4; assert(im.GetWatershedImage()); } // 2D: no dimz read past end

// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_overlap() {
  std::vector<uint8_t> s{1,1,0,0}; std::vector<int> r{1,0,1,0};
  auto o = viewer::overlap(s, r); assert(std::abs(o.dice - 0.5) < 1e-9 && std::abs(o.jaccard - 1.0/3) < 1e-9);
  auto e = viewer::overlap({0,0}, {0,0}); assert(e.dice == 0 && e.jaccard == 0); // Review Focus 4: no NaN
  assert(viewer::overlap({1,1}, {1,1}).dice == 1);
  auto m = viewer::overlap({1,1,1}, {1}); assert(m.dice == 0 && m.jaccard == 0 && m.nseg == 0); // size mismatch: zeroed, no OOB read
}
// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_csv() { auto p = "/tmp/amip_selftest.csv"; std::remove(p); assert(viewer::append_csv(p, "a,b", "1,2")); assert(viewer::append_csv(p, "a,b", "3,4"));
  std::ifstream f(p); std::string all((std::istreambuf_iterator<char>(f)), {}); assert(all == "a,b\n1,2\n3,4\n");
  assert(!viewer::append_csv("/nonexistent_dir/x.csv", "a", "1")); } // open failure reported, not silent

// AI-generated (Claude Opus 5.5), see AI_LOG.md
aip::imageNd<int> two_squares() { aip::imageNd<int> im({10,10,1}); auto &d=*im.getdata_ptr();
  for (int y=1;y<4;y++) for (int x=1;x<4;x++) d[y*10+x]=100;   // square A (9 px)
  for (int y=6;y<9;y++) for (int x=6;x<9;x++) d[y*10+x]=50;    // square B (9 px)
  return im; }
void test_slices() { aip::imageNd<int> v({4,3,2}); auto &d=*v.getdata_ptr(); std::iota(d.begin(),d.end(),0);
  auto s = viewer::extract_slice(v, 2, 1); assert(s.getsize(0)==4 && s.getsize(1)==3 && (*s.getdata_ptr())[0]==12);
  auto c = viewer::extract_slice(v, 0, 3); assert(c.getsize(0)==3 && c.getsize(1)==2 && (*c.getdata_ptr())[1]==7);
  viewer::insert_slice(v, 2, 0, std::vector<int>(12, -1)); assert(d[0]==-1 && d[11]==-1 && d[12]==12);
  size_t i; assert(!viewer::slice_index(4,3,-0.5f,1,i) && !viewer::slice_index(4,3,4.0f,0,i) && viewer::slice_index(4,3,1.2f,2.7f,i) && i==9); }
void test_maxtree_select() { auto r = viewer::run_maxtree(two_squares(), {256, 4});
  auto selA = viewer::maxtree_select(r, 2*10+2, r.levels[2*10+2]); assert(std::count(selA.begin(),selA.end(),1)==9);
  auto bg = viewer::maxtree_select(r, 0, 1); assert(std::count(bg.begin(),bg.end(),1)==0); }   // background seed, L above bg -> empty
void test_quant_level() {
  assert(viewer::quant_level(150, 100, 200, 256) == 50);              // range < levels: v - mn
  assert(viewer::quant_level(600, 0, 1000, 100) == 60);               // (v-mn)/(1000/100)
  assert(viewer::quant_level(-5, 0, 1000, 100) == 0 && viewer::quant_level(2000, 0, 1000, 100) == 101);  // below clamped, above = nothing selected
  auto im = two_squares(); for (auto &v : *im.getdata_ptr()) v = v * 10 + 500;   // range 1000 >= levels 64
  auto r = viewer::run_maxtree(im, {64, 4});
  auto selA = viewer::maxtree_select(r, 22, viewer::quant_level(1500, 500, 1500, 64)); assert(std::count(selA.begin(), selA.end(), 1) == 9);
  auto none = viewer::maxtree_select(r, 22, viewer::quant_level(5000, 500, 1500, 64)); assert(std::count(none.begin(), none.end(), 1) == 0);  // T above max
  auto cap = viewer::run_maxtree(im, {1000, 4}), over = viewer::run_maxtree(im, {4096, 4});   // the levels slider ends at the range: more must change nothing
  assert(cap.labels == over.labels && cap.levels == over.levels);
}
void test_maxtree_select_offset() {   // non-zero minimum and range >= levels -> quantisation active
  auto im = two_squares(); for (auto &v : *im.getdata_ptr()) v = v * 10 + 500;   // bg 500, B 1000, A 1500
  auto r = viewer::run_maxtree(im, {64, 4});
  size_t seedA = 2*10+2;
  assert(r.levels[seedA] > r.levels[0]);
  auto selA = viewer::maxtree_select(r, seedA, r.levels[seedA]); assert(std::count(selA.begin(),selA.end(),1)==9);
  auto both = viewer::maxtree_select(r, seedA, r.levels[6*10+6]); assert(std::count(both.begin(),both.end(),1)==9);
  auto all = viewer::maxtree_select(r, seedA, r.levels[0]); assert(std::count(all.begin(),all.end(),1)==100);
}
// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_maxtree_result_copy() {   // main.cpp stores the result via optional::emplace, i.e. a copy: components must survive it
  std::optional<viewer::MaxtreeResult> o;
  o.emplace(viewer::run_maxtree(two_squares(), {256, 4}));
  assert(!o->tree.getcomponents().empty());
  auto selA = viewer::maxtree_select(*o, 22, o->levels[22]); assert(std::count(selA.begin(), selA.end(), 1) == 9);
}
// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_run_volume() {   // the "Run on volume" pipeline shared by the GUI and --eval
  auto im = two_squares(); for (auto &v : *im.getdata_ptr()) v = v * 10 + 500;   // bg 500, B 1000, A 1500
  aip::imageNd<int> mask({10, 10, 1}); for (int y = 1; y < 4; y++) for (int x = 1; x < 4; x++) (*mask.getdata_ptr())[y*10+x] = 1;
  viewer::RunParams p; p.subject = "syn"; p.mt = {64, 6}; p.T = 1500; p.seed[0] = 2; p.seed[1] = 2; p.seed[2] = 0;
  auto r = viewer::run_volume(im, &mask, p);
  assert(std::count(r.sel.begin(), r.sel.end(), 1) == 9 && r.has_ref && r.ov.dice == 1 && r.ref_ml == r.seg_ml);
  std::string row = viewer::csv_row(p, r), header = viewer::kCsvHeader;
  assert(std::count(row.begin(), row.end(), ',') == std::count(header.begin(), header.end(), ','));   // one value per column
  auto nm = viewer::run_volume(im, nullptr, p); assert(!nm.has_ref && viewer::csv_row(p, nm).find("NA") != std::string::npos);
  p.watershed = true; p.ws.sigma = 0; p.lo = 0; p.hi = 2000;   // all basins: basin means mix in flooded background
  auto w = viewer::run_volume(im, &mask, p); assert(w.sel.size() == 100 && w.labels[22] > 0 && w.sel[22] == 1);
  assert(viewer::csv_params(p) != viewer::csv_params(viewer::RunParams{}));
}
void test_watershed() { viewer::WatershedParams p; p.sigma=0; p.gradient=false; p.levels=8;
  auto in = viewer::watershed_input(two_squares(), p); assert(*std::max_element(in.begin(),in.end())==7 && *std::min_element(in.begin(),in.end())==0);
  auto lab = viewer::run_watershed(two_squares(), p); std::set<int> u(lab.begin(),lab.end()); u.erase(0); assert(u.size()>=2);
  auto means = viewer::basin_means(lab, *two_squares().getdata_ptr());
  double m = means[lab[22]];   // basin of square A also holds flooded background, so use its own mean
  auto sel = viewer::select_basins(lab, means, m, m, {}); assert(sel[22] == 1);
  auto off = viewer::select_basins(lab, means, m, m, {lab[22]}); assert(off[22] == 0); }   // click-toggle removes it
// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_watershed_gradient() { viewer::WatershedParams p; p.sigma=0; p.gradient=true; p.levels=16;
  auto lab = viewer::run_watershed(two_squares(), p);
  assert(lab[22] > 0 && lab[77] > 0 && lab[22] != lab[77] && lab[22] == lab[23]); }
void test_noise_and_oom() { assert((viewer::noise_map({5,3},{4,3}) == std::vector<int>{1,0}));
  assert(viewer::guarded([]{ throw std::bad_alloc(); }) == "out of memory, lower levels"); assert(viewer::guarded([]{}).empty()); }

void test_raster() { std::vector<int> m(100*100, 0);
  viewer::Annotation c{viewer::Annotation::Circle, 2, 0, {{50,50},{60,50}}};
  size_t n = viewer::rasterize(c, 100, 100, 1, m); assert(std::abs((double)n - M_PI*100) < 0.05*M_PI*100);
  viewer::Annotation sq{viewer::Annotation::Freehand, 2, 0, {{10,10},{20,10},{20,20},{10,20}}}; assert(std::abs((int)viewer::rasterize(sq,100,100,2,m) - 100) <= 10);
  viewer::Annotation bad{viewer::Annotation::Freehand, 2, 0, {{1,1},{5,5}}}; assert(viewer::rasterize(bad,100,100,3,m) == 0);   // Review Focus 5
  viewer::Annotation zero{viewer::Annotation::Circle, 2, 0, {{5,5},{5,5}}}; assert(viewer::rasterize(zero,100,100,4,m) == 0);
  viewer::Annotation zc{viewer::Annotation::Circle, 2, 0, {{5.5f,5.5f},{5.5f,5.5f}}}; assert(viewer::rasterize(zc,100,100,4,m) == 0);
  auto st = viewer::roi_stats(m, 9, std::vector<int>(m.size(), 7), 1.0); assert(st.n == 0 && st.area_mm2 == 0 && st.mean == 0);
  auto s1 = viewer::roi_stats(m, 1, std::vector<int>(m.size(), 7), 0.5); assert(s1.mean == 7 && s1.std == 0 && s1.area_mm2 == 0.5*s1.n);
  { std::vector<int> f(100*100, 0); viewer::Annotation off{viewer::Annotation::Circle, 2, 0, {{-5,-5},{5,-5}}};   // partly outside: counts only in-image pixels
    size_t k = viewer::rasterize(off, 100, 100, 5, f); assert(k > 0 && k == (size_t)std::count(f.begin(), f.end(), 5) && k < M_PI*100*0.95); }
  { std::vector<int> f(100*100, 0); viewer::Annotation ar{viewer::Annotation::Arrow, 2, 0, {{10.5f,50.5f},{30.5f,50.5f}}};
    size_t k = viewer::rasterize(ar, 100, 100, 6, f); assert(k == (size_t)std::count(f.begin(), f.end(), 6) && k >= 21); }
  { std::vector<int> f(100*100, 0); viewer::Annotation z{viewer::Annotation::Arrow, 2, 0, {{7.5f,7.5f},{7.5f,7.5f}}}; assert(viewer::rasterize(z, 100, 100, 6, f) == 1); } }
void test_display_png() { assert(viewer::label_color(0)[3] == 0 && viewer::label_color(5) == viewer::label_color(5));
  auto rgba = viewer::to_rgba({0, 50, 100}, 0, 100); assert(rgba.size() == 12 && rgba[0] == 0 && rgba[8] == 255 && rgba[3] == 255);
  std::vector<uint8_t> px = {10, 20, 30, 255}; viewer::blend(px, {0}, 0.5f); assert(px[0] == 10);   // label 0 leaves pixel unchanged
  viewer::blend(px, {5}, 1.0f); assert(px[0] == viewer::label_color(5)[0]);
  assert(viewer::save_png("/tmp/amip_selftest.png", rgba, 3, 1));
  std::vector<unsigned char> out; unsigned w, h; assert(lodepng::decode(out, w, h, "/tmp/amip_selftest.png") == 0 && w == 3 && h == 1); }

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// selftest --real <datadir>: maxtree on sagittal slice 43 of Subj1, centre seed, L = level-20, Dice vs Subj1Brain
int real_run(const std::string &dir) {
  aip::imageNd<int> v(dir + "/Subj1.nii.gz"), b(dir + "/Subj1Brain.nii.gz");
  auto s = viewer::extract_slice(v, 2, 43), m = viewer::extract_slice(b, 2, 43);
  auto r = viewer::run_maxtree(s, {256, 4});
  size_t seed = s.getsize(0) / 2 + s.getsize(0) * (s.getsize(1) / 2);
  auto sel = viewer::maxtree_select(r, seed, long(r.levels[seed]) - 20);
  auto o = viewer::overlap(sel, *m.getdata_ptr());
  std::cout << "real: seed level " << r.levels[seed] << " nseg " << o.nseg << " nref " << o.nref << " Dice " << o.dice << "\n";
  return 0;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
// selftest --eval: the GUI's "Run on volume" + "Append" from the command line (viewer::run_volume, same CSV row)
int eval_run(int argc, char **argv) {
  bool mt = argc == 13 && std::string(argv[5]) == "maxtree", ws = argc == 13 && std::string(argv[5]) == "watershed";
  if (!mt && !ws) {
    std::cerr << "usage: selftest --eval DATADIR CSV SUBJECT maxtree   raw|AD LEVELS CONN T X Y Z\n"
                 "       selftest --eval DATADIR CSV SUBJECT watershed raw|AD SIGMA GRAD WSLEVELS NOISE LO HI\n";
    return 2;
  }
  std::string dir = argv[2], csv = argv[3];
  viewer::RunParams p; p.subject = argv[4]; p.watershed = ws; p.input = std::string(argv[6]) == "AD";
  auto num = [&](int i) { return std::stod(argv[i]); };
  if (mt) { p.mt = {int(num(7)), int(num(8))}; p.T = long(num(9)); for (int k = 0; k < 3; k++) p.seed[k] = size_t(num(10 + k)); }
  else { p.ws = {num(7), num(8) != 0, int(num(9)), num(10)}; p.lo = long(num(11)); p.hi = long(num(12)); }
  std::string base = dir + "/" + p.subject, src_path = base + (p.input ? "_AD" : "") + ".nii.gz", mask_path = base + "Brain.nii.gz";
  if (!std::ifstream(src_path).good()) { std::cerr << "missing " << src_path << "\n"; return 1; }   // imageNd(filename) does not check
  aip::imageNd<int> src(src_path);
  std::optional<aip::imageNd<int>> mask;
  if (std::ifstream(mask_path).good()) mask.emplace(mask_path);
  if (mask && mask->getsize() != src.getsize()) mask.reset();
  for (int k = 0; mt && k < 3; k++) if (p.seed[k] >= src.getsize(k)) { std::cerr << "seed outside the volume\n"; return 2; }   // would wrap to another voxel
  auto mm = std::minmax_element(src.getdata_ptr()->begin(), src.getdata_ptr()->end());
  double bsum = 0; size_t bn = 0;   // mean intensity inside the Brain mask: shows intensity-scale shifts between scans
  if (mask) for (size_t i = 0; i < src.getdata_ptr()->size(); i++) if ((*mask->getdata_ptr())[i]) { bsum += (*src.getdata_ptr())[i]; bn++; }
  std::cerr << p.subject << (p.input ? "_AD" : "") << " min " << *mm.first << " max " << *mm.second << " brain mean " << (bn ? bsum / bn : 0) << (mask ? "" : " (no mask)");
  size_t si = p.seed[0] + src.getsize(0) * (p.seed[1] + src.getsize(1) * p.seed[2]);
  if (mt) std::cerr << " seed value " << (*src.getdata_ptr())[si] << " in mask " << (mask ? (*mask->getdata_ptr())[si] != 0 : 0);
  std::cerr << "\n";
  viewer::VolumeResult v;
  std::string err = viewer::guarded([&] { v = viewer::run_volume(src, mask ? &*mask : nullptr, p); });
  if (!err.empty()) { std::cerr << err << "\n"; return 1; }
  std::string row = viewer::csv_row(p, v);
  std::cout << row << "\n";
  return viewer::append_csv(csv, viewer::kCsvHeader, row) ? 0 : 1;
}

// AI-generated (Claude Opus 5.5), see AI_LOG.md
void test_fit_size() {
  auto near = [](float a, float b) { return std::fabs(a - b) < 1e-3f; };
  auto s = viewer::fit_size(256, 172, 1024, 300, 2); assert(near(s[1], 300) && near(s[0] / s[1], 256.f / 172));   // height limits
  s = viewer::fit_size(256, 172, 128, 900, 2); assert(near(s[0], 128) && near(s[1], 86));                          // width limits, shrinks below 1:1
  s = viewer::fit_size(256, 256, -5, 0, 2); assert(s[0] > 0 && s[1] > 0);                                          // no room: never an empty item
  s = viewer::fit_size(256, 172, 2000, 2000, 2); assert(near(s[0], 512) && near(s[1], 344));                     // large window: stops at the maximum zoom
}

int main(int argc, char **argv) {
  if (argc > 1 && std::string(argv[1]) == "--eval") return eval_run(argc, argv);
  if (argc > 2 && std::string(argv[1]) == "--real") return real_run(argv[2]);
  test_ctor();
  test_maxtree_no_header();
  test_watershed_2d();
  test_overlap();
  test_csv();
  test_slices();
  test_maxtree_select();
  test_maxtree_select_offset();
  test_maxtree_result_copy();
  test_quant_level();
  test_watershed();
  test_watershed_gradient();
  test_run_volume();
  test_noise_and_oom();
  test_raster();
  test_display_png();
  test_fit_size();
  std::cout << "ALL OK\n";
}
