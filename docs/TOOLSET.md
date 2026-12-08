# Toolset

Supported versions of the toolchain. *Supported* means: the workspace
configures, builds, tests and passes every check with that version. The
*Tested* column names the versions the CI runs (Ubuntu 24.04) and those used
for the migration to the template cmake-canonical in December 2026. The
template's own [TOOLSET.md](https://github.com/dirkjink/cmake-canonical/blob/main/docs/TOOLSET.md)
gives the lower bounds of its tools and the tests behind them; CapitalBe's
bounds are higher where NewGUI needs it.

## Build tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| CMake | 3.28 or newer (policies up to 4.4) | the runner image's, 4.5.1 | `cmake_minimum_required(VERSION 3.28...4.4)`, as in the template |
| CMake for the `tidy` preset | 3.30 or newer | the runner image's, 4.5.1 | The template's bound (generated headers without `NOLINT` before 3.30) |
| CMake presets schema | 6 | 6 | Workflow presets (`cmake --workflow`) |
| Ninja | 1.11 or newer | 1.11.1 | C++ module scanning needs Ninja 1.11 |
| Git | 2.19 or newer, with current security fixes | 2.43.0 (Ubuntu package 1:2.43.0-1ubuntu7.4) | `.github/scripts/source-archive.sh` uses `$displaypath` of `git submodule foreach` |
| vcpkg | the baseline's tool version | registry baseline `277978a`, NewGUI's | See [VCPKG.md](VCPKG.md) |

Git and submodules: recursive clones had a critical vulnerability
(CVE-2024-32002), fixed upstream in 2.39.4, 2.40.2, 2.41.1, 2.42.2, 2.43.4,
2.44.1 and 2.45.1. Distributions backport such fixes without changing the
upstream version (Ubuntu 24.04: from package 1:2.43.0-1ubuntu7.1), so check
the package version, not only `git --version`. Rules and recipes for the
submodule external/NewGUI: [THIRD_PARTY.md](THIRD_PARTY.md). The source
archive of a release also needs GNU tar (`--concatenate`) and `realpath -m`
from GNU coreutils; Ubuntu ships both.

## Compilers

| Compiler | Supported | Tested | Notes |
| --- | --- | --- | --- |
| GCC | 13, 14 | 13.3.0, 14 of the runner image | C++23, as NewGUI requires |
| Clang | 19, 20 | 19 and 20 of the Ubuntu archive | C++23 as NewGUI uses it needs Clang 19. Needs `clang-scan-deps` (Ubuntu: `clang-tools-<N>`): CMake scans C++20 and newer sources for modules (CMP0155) |
| MSVC | not supported | – | The presets use GCC/Clang flags; NewGUI itself builds with MSVC |

Under Linux, Skia needs the development files of EGL and OpenGL
(`libegl-dev libgl-dev libgles-dev`), SDL3 those of the window systems
(`libx11-dev libxext-dev libwayland-dev wayland-protocols libxkbcommon-dev`).

## Code quality tools

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| clang-format | 19 or newer | 19, 20.1.2, 21.1.8 (the CI's, from apt.llvm.org) | `MainIncludeChar` in `.clang-format` (18 refuses the file); 19 to 21 format the sources identically |
| clang-tidy | 20 or newer | 20.1.2 | The version the CI uses; `.clang-tidy` comes from NewGUI, whose CI uses the same |
| codespell | 2.3 or newer | 2.4.3 | 2.2.6 does not know the inline `codespell:ignore` comment |
| libFuzzer (preset `fuzz`) | Clang 20 | 20 (Ubuntu: `libclang-rt-20-dev`) | The version the Fuzz workflow uses; GCC has no libFuzzer, its test runs replay the corpus instead |

## Documentation tools

The docs site (preset `docs`, `.github/workflows/docs.yml`). The Python tools
are pinned by hash in `.github/docs-requirements.txt` and
`.github/mkdocs-requirements.txt`; CI uses exactly those versions.

| Tool | Supported | Tested | Lower bound because |
| --- | --- | --- | --- |
| gcovr | pinned version | 8.9 | Reads the coverage notes through the `gcov` of the compiler that wrote them (`gcov-13` for GCC 13) |
| Zensical | pinned version | 0.1.5 | Builds and publishes the site from `mkdocs.yml` |
| MkDocs Material | pinned version, until its end of life (2027-05-05) | 9.8.2 | Builds the same `mkdocs.yml` as a check only |

## Platforms

| Platform | Status |
| --- | --- |
| Linux (Ubuntu 24.04 LTS) | tested |
| macOS | not tested |
| Windows | not tested |

## Changing a version

Run every check in README, *How to build* (presets `ci`, `multi`, `dev`,
`app`, `asan`, `tidy`, `docs`, `fuzz`, the formatting check and `codespell`),
then update this file. For Git, also run the recipes in
[THIRD_PARTY.md](THIRD_PARTY.md) against a test server; for vcpkg, the
recipes in [VCPKG.md](VCPKG.md).
