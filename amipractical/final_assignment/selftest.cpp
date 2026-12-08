#undef NDEBUG // asserts must stay live in every build type
#include "image_final_assignment.hpp"
#include "viewer.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>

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

int main() {
  test_ctor();
  test_maxtree_no_header();
  test_watershed_2d();
  test_overlap();
  test_csv();
  std::cout << "ALL OK\n";
}
