# Workspace (superbuild): CapitalBe, the personal finance manager for Haiku,
# ported to the cross-platform NewGUI toolkit. It adds NewGUI from the
# submodule external/NewGUI (a fixed commit, docs/THIRD_PARTY.md) and the
# program package capitalbe/. The Haiku build (Makefile, rdef) stays on
# master.
cmake_minimum_required(VERSION 3.28...4.4)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR)
  message(FATAL_ERROR "In-source builds are not supported. Remove CMakeCache.txt "
                      "and CMakeFiles/, then use a preset: cmake --preset dev")
endif()
# The workspace version is the release version: the tag vX.Y.Z and
# "version-semver" in vcpkg.json must match it (.github/workflows/release.yml,
# docs/RELEASE.md). The package keeps its own version in its project() call.
project(capitalbe-workspace VERSION 3.0.0
  DESCRIPTION "Personal finance manager, on the NewGUI toolkit"
  HOMEPAGE_URL "https://github.com/dirkjink/CapitalBe"
  LANGUAGES CXX)

include(CTest)

# Packages enable their tests by default only when top-level; in the
# workspace we want all of them.
set(CAPITALBE_BUILD_TESTS ON)

option(CAPITALBE_WITH_SDL3 "Real windows through NewGUI's SDL3 platform (vcpkg feature sdl3)" OFF)

# --- NewGUI (external/NewGUI) -----------------------------------------------------
# Once for all submodules: "+" in front means checked out at another commit
# than this checkout records, "U" a merge conflict. A warning, not an error:
# during an update (docs/THIRD_PARTY.md) that is intended.
find_package(Git QUIET)
if(Git_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
  execute_process(COMMAND ${GIT_EXECUTABLE} submodule status --recursive
                  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                  OUTPUT_VARIABLE submodule_status ERROR_QUIET)
  if(submodule_status MATCHES "(^|\n)[+U]")
    message(WARNING "A submodule is not at the recorded commit:\n"
                    "${submodule_status}Unless you are updating it, run: "
                    "git submodule update --init --recursive")
  endif()
endif()
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/NewGUI/libngui/CMakeLists.txt)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
    message(FATAL_ERROR "Submodule external/NewGUI is missing. "
                        "Run: git submodule update --init --recursive")
  else()
    message(FATAL_ERROR "external/NewGUI is empty: this source tree is no git "
                        "checkout but an archive made without submodules. Use "
                        "a clone or a complete archive (docs/THIRD_PARTY.md).")
  endif()
endif()

# NewGUI with Skia, its text subsystem and vector icons; SDL3 for windows.
# NewGUI's test kit for CapitalBe's tests, without NewGUI's own test suite
# (LIBNGUI_BUILD_TESTKIT). The library package only: NewGUI's workspace
# (external/NewGUI) would add its tools, demo and benchmarks and switch its
# tests on.
set(LIBNGUI_WITH_SKIA ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_TEXT ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SVG ON CACHE BOOL "" FORCE)
set(LIBNGUI_WITH_SDL3 ${CAPITALBE_WITH_SDL3} CACHE BOOL "" FORCE)
set(LIBNGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
if(BUILD_TESTING)
  set(LIBNGUI_BUILD_TESTKIT ON CACHE BOOL "" FORCE)
else()
  set(LIBNGUI_BUILD_TESTKIT OFF CACHE BOOL "" FORCE)
endif()
# Code that is not developed here must not fail this build when a new
# compiler warns about it, nor the preset tidy: its own CI checks it
# (docs/THIRD_PARTY.md, rule 7). The sanitizer flags of the presets still
# reach it; the coverage flags of the preset docs do not: the report covers
# CapitalBe's own code (NewGUI has its own), and the instrumentation would
# only slow NewGUI's code down.
block()
  set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
  set(CMAKE_CXX_CLANG_TIDY "")
  string(REPLACE "--coverage" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  string(REPLACE "-fprofile-update=atomic" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  string(APPEND CMAKE_CXX_FLAGS " -w")
  # Skia is built without RTTI: UBSan's vptr check in NewGUI's Skia backend
  # needs the type information of Skia's classes (SkCanvas, GrDirectContext)
  # and does not link. The pinned NewGUI switches the check off in its own
  # fuzz build only; here the presets asan and fuzz need that too.
  if(CMAKE_CXX_FLAGS MATCHES "-fsanitize=[^ ]*undefined")
    string(APPEND CMAKE_CXX_FLAGS " -fno-sanitize=vptr")
  endif()
  add_subdirectory(external/NewGUI/libngui EXCLUDE_FROM_ALL SYSTEM)
endblock()

# --- Packages ---------------------------------------------------------------------
add_subdirectory(capitalbe)
