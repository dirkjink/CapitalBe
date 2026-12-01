# CapitalBe on NewGUI: the personal finance manager for Haiku, ported to the
# cross-platform NewGUI toolkit (external/NewGUI, a submodule at a fixed
# commit). The Haiku build (Makefile, rdef) stays on master.

cmake_minimum_required(VERSION 3.27)

if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
endif()

project(CapitalBe
    VERSION 2.3.2
    DESCRIPTION "Personal finance manager"
    HOMEPAGE_URL "https://github.com/dirkjink/CapitalBe"
    LANGUAGES CXX)

option(CAPITALBE_WITH_SDL3 "Real windows through NewGUI's SDL3 platform (vcpkg feature sdl3)" OFF)
option(CAPITALBE_BUILD_TESTS "Build the unit and UI tests (vcpkg feature tests)" OFF)
option(CAPITALBE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(CAPITALBE_COVERAGE "Instrument CapitalBe's code for coverage measurement (GCC and Clang)" OFF)

option(CAPITALBE_FUZZING "Build the libFuzzer executables with sanitizers (Clang, tests)" OFF)

if(CAPITALBE_COVERAGE AND MSVC)
    message(FATAL_ERROR "CAPITALBE_COVERAGE needs GCC or Clang (gcov)")
endif()
if(CAPITALBE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "CAPITALBE_FUZZING needs Clang (libFuzzer)")
    endif()
    if(NOT CAPITALBE_BUILD_TESTS)
        message(FATAL_ERROR "CAPITALBE_FUZZING needs CAPITALBE_BUILD_TESTS (the targets live in tests/fuzz)")
    endif()
    # The sanitizers that turn memory errors and undefined behaviour into
    # findings, for CapitalBe's code and the fuzz executables (as in NewGUI).
    set(CAPITALBE_SANITIZERS -fsanitize=address,undefined -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer)
endif()

# Reproducible builds: no absolute source paths in the objects (__FILE__,
# debug information), for every target; the build directories lie below the
# source directory, so they are covered here. NewGUI maps its own
# directories as well, its build directory and vcpkg's headers included
# (since NewGUI #248, found here: as a subproject they lie below ours). Left
# out for coverage: it also rewrites the paths in the coverage notes, and
# gcovr could no longer find the sources (as in NewGUI).
if(NOT MSVC AND NOT CAPITALBE_COVERAGE)
    add_compile_options("-ffile-prefix-map=${PROJECT_SOURCE_DIR}/=")
endif()

# NewGUI with Skia, its text subsystem and vector icons; SDL3 for windows.
set(NGUI_WITH_SKIA ON CACHE BOOL "" FORCE)
set(NGUI_WITH_TEXT ON CACHE BOOL "" FORCE)
set(NGUI_WITH_SVG ON CACHE BOOL "" FORCE)
set(NGUI_WITH_SDL3 ${CAPITALBE_WITH_SDL3} CACHE BOOL "" FORCE)
# NewGUI's test kit for CapitalBe's tests, without NewGUI's own test suite
# (NGUI_BUILD_TESTKIT, since NewGUI #233).
set(NGUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NGUI_BUILD_TESTKIT ${CAPITALBE_BUILD_TESTS} CACHE BOOL "" FORCE)
add_subdirectory(external/NewGUI EXCLUDE_FROM_ALL SYSTEM)

find_package(unofficial-sqlite3 CONFIG REQUIRED)

# Everything but main(): the tests link it as well.
file(GLOB capitalbeSources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM capitalbeSources "${PROJECT_SOURCE_DIR}/src/main.cpp")
add_library(capitalbe_core STATIC ${capitalbeSources})
target_include_directories(capitalbe_core PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(capitalbe_core
    PUBLIC
        ngui::ngui
        ngui::skia
        ngui::text
        ngui::svg
        unofficial::sqlite3::sqlite3)
target_compile_definitions(capitalbe_core PUBLIC
    CAPITALBE_VERSION="${PROJECT_VERSION}")

add_executable(CapitalBe src/main.cpp)
target_link_libraries(CapitalBe PRIVATE capitalbe_core)
if(CAPITALBE_WITH_SDL3)
    target_link_libraries(CapitalBe PRIVATE ngui::sdl3)
    target_compile_definitions(CapitalBe PRIVATE CAPITALBE_WITH_SDL3=1)
endif()

# Beside the executable, where main() and Help look: the translations
# (locale/, compiled by tools/catkeys2po.py), the HTML documentation and
# Haiku's icons as SVG (for BIconUtils::GetSystemIcon()).
add_custom_command(TARGET CapitalBe POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/locale" "$<TARGET_FILE_DIR:CapitalBe>/locale"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/documentation" "$<TARGET_FILE_DIR:CapitalBe>/documentation"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PROJECT_SOURCE_DIR}/external/NewGUI/data/icons/haiku/svg"
        "$<TARGET_FILE_DIR:CapitalBe>/icons/haiku"
    VERBATIM)

foreach(target capitalbe_core CapitalBe)
    target_compile_features(${target} PUBLIC cxx_std_23)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
        if(CAPITALBE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        # Haiku's four-character message constants ('abcd') are everywhere.
        # -Wdate-time: __DATE__ and __TIME__ would make the build differ from
        # one day to the next (reproducible builds, as in NewGUI).
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-multichar -Wdate-time)
        if(CAPITALBE_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
        if(CAPITALBE_COVERAGE)
            # Instrumented build for the coverage report (gcov/gcovr), never
            # shipped; CapitalBe's code only, not NewGUI's (it has its own
            # report). -fprofile-update=atomic: windows and loopers run on
            # threads of their own; without atomic updates the counters race
            # and gcov reports negative hits, which gcovr rejects (as in
            # NewGUI). The link option reaches whatever links the static
            # capitalbe_core, the tests included.
            target_compile_options(${target} PRIVATE --coverage -fprofile-update=atomic)
            target_link_options(${target} PUBLIC --coverage)
        endif()
        if(CAPITALBE_FUZZING)
            # Coverage feedback for libFuzzer in CapitalBe's code, not only in
            # the fuzz executables, plus the sanitizers; the link options
            # reach whatever links the static capitalbe_core.
            target_compile_options(${target} PRIVATE -fsanitize=fuzzer-no-link
                ${CAPITALBE_SANITIZERS})
            target_link_options(${target} PUBLIC ${CAPITALBE_SANITIZERS})
        endif()
    endif()
endforeach()

if(CAPITALBE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
