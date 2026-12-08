#undef NDEBUG // asserts must stay live in every build type
#include "image_final_assignment.hpp"
#include <cassert>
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

int main() {
  test_ctor();
  test_maxtree_no_header();
  test_watershed_2d();
  std::cout << "ALL OK\n";
}
