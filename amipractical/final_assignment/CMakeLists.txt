cmake_minimum_required(VERSION 3.16)
project(amip_viewer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# ---- ImGui: set -DIMGUI_DIR=/path/to/imgui to build from source,
#      otherwise use the apt package (libimgui-dev) via pkg-config ----
set(IMGUI_DIR "" CACHE PATH "Path to an ImGui source tree (optional)")

find_package(PkgConfig REQUIRED)
pkg_check_modules(GLFW REQUIRED glfw3)      # libglfw3-dev
find_package(OpenGL REQUIRED)               # libgl-dev

set(APP_SOURCES
  main.cpp
  image_final_assignment.hpp
)

if(IMGUI_DIR AND EXISTS "${IMGUI_DIR}/imgui.h")
  message(STATUS "ImGui: building from source in ${IMGUI_DIR}")
  add_library(imgui_local STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
  )
  target_include_directories(imgui_local PUBLIC
    ${IMGUI_DIR} ${IMGUI_DIR}/backends ${GLFW_INCLUDE_DIRS})
  set(IMGUI_TARGET imgui_local)
else()
  message(STATUS "ImGui: using system package (libimgui-dev)")
  pkg_check_modules(IMGUI REQUIRED imgui)
  add_library(imgui_sys INTERFACE)
  target_include_directories(imgui_sys INTERFACE ${IMGUI_INCLUDE_DIRS}
  /usr/include/imgui/backends)
  target_link_libraries(imgui_sys INTERFACE ${IMGUI_LIBRARIES})
  set(IMGUI_TARGET imgui_sys)
endif()

# ---- NIfTI + lodepng (installed by the Vagrantfile) ----
find_path(NIFTI_INCLUDE_DIR nifti1_io.h PATH_SUFFIXES nifti)
find_library(NIFTIIO_LIB niftiio REQUIRED)
find_library(ZNZ_LIB znz REQUIRED)
find_library(LODEPNG_LIB lodepng)           # optional, only if you use it
find_path(LODEPNG_INCLUDE_DIR lodepng.h PATH_SUFFIXES lodepng)

add_executable(amip_viewer ${APP_SOURCES})

target_include_directories(amip_viewer PRIVATE
  ${GLFW_INCLUDE_DIRS}
  ${NIFTI_INCLUDE_DIR}
  ${LODEPNG_INCLUDE_DIR}
)

target_link_libraries(amip_viewer PRIVATE
  ${IMGUI_TARGET}
  ${GLFW_LIBRARIES}
  OpenGL::GL
  ${NIFTIIO_LIB} ${ZNZ_LIB} ${LODEPNG_LIB}
  z m dl
)

# ---- headless self-test (no imgui/GLFW/GL) ----
add_executable(selftest selftest.cpp image_final_assignment.hpp viewer.hpp)
target_include_directories(selftest PRIVATE ${NIFTI_INCLUDE_DIR} ${LODEPNG_INCLUDE_DIR})
target_link_libraries(selftest PRIVATE ${NIFTIIO_LIB} ${ZNZ_LIB} ${LODEPNG_LIB} z m)
target_compile_options(selftest PRIVATE -UNDEBUG)
