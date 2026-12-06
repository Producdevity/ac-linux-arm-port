cmake_minimum_required(VERSION 3.25)
project(AnimalCrossingLinuxArm VERSION 0.1.3 LANGUAGES C CXX)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

# The generated, patched Nookery tree. NOOKERY_SOURCE_DIR overrides it with a
# working tree during patch development.
set(NOOKERY_SOURCE_DIR "" CACHE PATH "Use this Nookery tree instead of preparing the pinned one")
if(NOOKERY_SOURCE_DIR)
  set(NOOKERY_TREE "${NOOKERY_SOURCE_DIR}")
else()
  set(NOOKERY_TREE "${CMAKE_BINARY_DIR}/nookery-src")
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/prepare_nookery.py"
            --starlet "${CMAKE_SOURCE_DIR}/third_party/starlet" --output "${NOOKERY_TREE}"
    RESULT_VARIABLE prepare_result)
  if(NOT prepare_result EQUAL 0)
    message(FATAL_ERROR "Could not prepare the pinned Nookery tree")
  endif()
  file(GLOB port_patches CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/patches/*/*.patch")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/third_party/nookery.lock.json"
    "${CMAKE_SOURCE_DIR}/tools/prepare_nookery.py"
    "${CMAKE_SOURCE_DIR}/patches/nookery/series"
    "${CMAKE_SOURCE_DIR}/patches/aurora/series"
    "${CMAKE_SOURCE_DIR}/third_party/starlet/integrations/aurora/aurora-hooks-upstream.patch"
    ${port_patches})
endif()

# Version detection reads the submodule's tags; the generated tree has no history.
set(BOREALIS_APP_SOURCE_DIR "${CMAKE_SOURCE_DIR}/third_party/nookery" CACHE PATH "Source of the version tags")
set(AURORA_STARLET_DIR "${CMAKE_SOURCE_DIR}/third_party/starlet" CACHE PATH "Starlet source tree")
set(STARLET_OVERLAY_DIR "${CMAKE_SOURCE_DIR}/third_party/sbc-port-overlay" CACHE PATH "sbc-port-overlay source tree")
set(STARLET_HOST OFF CACHE BOOL "Build Starlet's host-only tools")
foreach(dir AURORA_STARLET_DIR STARLET_OVERLAY_DIR)
  if(NOT EXISTS "${${dir}}/CMakeLists.txt")
    message(FATAL_ERROR "${dir} is not a checkout: ${${dir}}; run git submodule update --init --recursive")
  endif()
endforeach()

# Profile-guided optimization: ACGC_PROFILE_GENERATE builds the instrumented binary,
# ACGC_PROFILE_USE=FILE.profdata the optimized one.
option(ACGC_PROFILE_GENERATE "Build an instrumented binary for profile-guided optimization" OFF)
set(ACGC_PROFILE_USE "" CACHE FILEPATH "Merged .profdata to optimize with")
if(ACGC_PROFILE_GENERATE AND ACGC_PROFILE_USE)
  message(FATAL_ERROR "ACGC_PROFILE_GENERATE and ACGC_PROFILE_USE exclude each other")
endif()
set(ACGC_PORT_DIR "${CMAKE_SOURCE_DIR}/src")
add_subdirectory("${NOOKERY_TREE}" nookery)

# The profile flags go to the game, Aurora, borealis, Starlet and the overlay, not to the fetched
# dependencies, so all three build modes share one dependency build.
function(acgc_profile_options dir)
  get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(target IN LISTS targets)
    get_target_property(type ${target} TYPE)
    if(type MATCHES "^(STATIC_LIBRARY|OBJECT_LIBRARY|SHARED_LIBRARY|EXECUTABLE)$")
      target_compile_options(${target} PRIVATE ${ARGN})
    endif()
  endforeach()
  get_property(subdirs DIRECTORY "${dir}" PROPERTY SUBDIRECTORIES)
  foreach(subdir IN LISTS subdirs)
    cmake_path(IS_PREFIX FETCHCONTENT_BASE_DIR "${subdir}" NORMALIZE fetched)
    if(NOT fetched)
      acgc_profile_options("${subdir}" ${ARGN})
    endif()
  endforeach()
endfunction()
if(ACGC_PROFILE_GENERATE)
  acgc_profile_options("${NOOKERY_TREE}" -fprofile-instr-generate)
  target_link_options(acgc PRIVATE -fprofile-instr-generate)
elseif(ACGC_PROFILE_USE)
  if(NOT EXISTS "${ACGC_PROFILE_USE}")
    message(FATAL_ERROR "ACGC_PROFILE_USE does not exist: ${ACGC_PROFILE_USE}")
  endif()
  acgc_profile_options("${NOOKERY_TREE}" -fprofile-instr-use=${ACGC_PROFILE_USE}
                       -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date -Wno-backend-plugin)
endif()
