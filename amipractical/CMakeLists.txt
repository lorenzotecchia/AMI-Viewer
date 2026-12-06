cmake_minimum_required(VERSION 3.16)
project(AMIPracticals LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --------------------------------------------------------------------
# Detect system architecture
# --------------------------------------------------------------------
message(STATUS "Detected processor: ${CMAKE_SYSTEM_PROCESSOR}")

if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    set(ARCH_LIB_DIR "/usr/lib/aarch64-linux-gnu")
    message(STATUS "Configuring for ARM64 (aarch64)")
elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
    set(ARCH_LIB_DIR "/usr/lib/x86_64-linux-gnu")
    message(STATUS "Configuring for x86_64/amd64")
else()
    message(WARNING "Unknown architecture: ${CMAKE_SYSTEM_PROCESSOR}")
    set(ARCH_LIB_DIR "/usr/lib")  # fallback
endif()

# --------------------------------------------------------------------
# Common compile definitions
# --------------------------------------------------------------------
add_compile_definitions(ROOTDIR="/home/vagrant/AMIPractical/amipractical")

# --------------------------------------------------------------------
# Library include and link directories
# --------------------------------------------------------------------
set(NIFTI_INCLUDE_DIR "/usr/include/nifti")
set(LODEPNG_INCLUDE_DIR "/usr/include")

set(NIFTI_LIBS
    ${ARCH_LIB_DIR}/libniftiio.so
    ${ARCH_LIB_DIR}/libznz.so
    -lz
)

set(LODEPNG_LIBS
    ${ARCH_LIB_DIR}/liblodepng.so
)

# --------------------------------------------------------------------
# Create easy-to-use INTERFACE targets
# --------------------------------------------------------------------
add_library(nifti INTERFACE)
target_include_directories(nifti INTERFACE ${NIFTI_INCLUDE_DIR})
target_link_libraries(nifti INTERFACE ${NIFTI_LIBS})

add_library(lodepng INTERFACE)
target_include_directories(lodepng INTERFACE ${LODEPNG_INCLUDE_DIR})
target_link_libraries(lodepng INTERFACE ${LODEPNG_LIBS})

# --------------------------------------------------------------------
# Add the week subdirectories
# --------------------------------------------------------------------

add_subdirectory ( hello            )
add_subdirectory ( week1           )
add_subdirectory ( week2            )
add_subdirectory ( week3            )
add_subdirectory ( week_mt          )
add_subdirectory ( week_ws          )
add_subdirectory ( final_assignment )
