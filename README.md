# CapitalBe

[![Build](https://github.com/dirkjink/CapitalBe/actions/workflows/build.yml/badge.svg?branch=newgui)](https://github.com/dirkjink/CapitalBe/actions/workflows/build.yml?query=branch%3Anewgui)
[![CodeQL](https://github.com/dirkjink/CapitalBe/actions/workflows/codeql.yml/badge.svg?branch=newgui)](https://github.com/dirkjink/CapitalBe/actions/workflows/codeql.yml?query=branch%3Anewgui)
[![Docs](https://github.com/dirkjink/CapitalBe/actions/workflows/docs.yml/badge.svg?branch=newgui)](https://dirkjink.github.io/CapitalBe/)
[![Coverage](https://dirkjink.github.io/CapitalBe/coverage/badge.svg)](https://dirkjink.github.io/CapitalBe/coverage/)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/dirkjink/CapitalBe/badge)](https://scorecard.dev/viewer/?uri=github.com/dirkjink/CapitalBe)
[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/23)

Personal finance manager, written for Haiku and, on this branch (`newgui`), ported to
[NewGUI](https://github.com/dirkjink/NewGUI), a cross-platform toolkit modeled on Haiku's
Interface Kit for Linux, Windows and macOS. The port is built and tested on Linux so far. The
Haiku version lives on in
[HaikuArchives/CapitalBe](https://github.com/HaikuArchives/CapitalBe).

Documentation of the port, the test evidence and the coverage report:
[dirkjink.github.io/CapitalBe](https://dirkjink.github.io/CapitalBe/).

![screenshot](artwork/Screenshot.png)

## Features

- QuickTracker: Know your net worth at a glance - your total cash minus your total debt. More kinds of calculations (income vs spending, etc.) coming in the first release.
- Quick Balance: Sometimes CapitalBe can balance your checkbook for you. If all the unreconciled transactions before the bank statement date have cleared, CapitalBe will do all the work for you.
- Fast Entry: CapitalBe will automatically complete what you type wherever possible. If you type in the word Split in for the category, it even pops up the Split window for you - no menu work needed.
- Open Format: CapitalBe uses the SQLite database to store its information, so there can be no funny business behind your back. Anyone with some experience in database programming can easily see exactly what is stored.
- Easy Reports: Other programs make finding out information to make financial decisions much harder than it needs to be. Not here.

## Documentation

For more details, see the [User documentation](http://htmlpreview.github.io/?https://github.com/HaikuArchives/CapitalBe/master/documentation/en/start.html).

## Download

Each [release](https://github.com/dirkjink/CapitalBe/releases) has the program for Linux x86-64
(`capitalbe-<version>-linux-x86_64.tar.gz`): unpack it and start `CapitalBe`. It needs glibc 2.38
and the libstdc++ of GCC 13 or newer (Ubuntu 24.04, Debian 13, Fedora 39 or later), libEGL and
libGLESv2, and an X11 or Wayland session. Its SLSA provenance and the reproducible sources are
attached as well, see [docs/RELEASE.md](docs/RELEASE.md).

## How to build

CMake 3.28 or newer, Ninja, a C++23 compiler (GCC 13, Clang 19 or newer) and
[vcpkg](https://github.com/microsoft/vcpkg), which brings SQLite, Skia, SDL3 and the other
dependencies ([docs/TOOLSET.md](docs/TOOLSET.md), [docs/VCPKG.md](docs/VCPKG.md)):

```sh
git clone --recurse-submodules https://github.com/dirkjink/CapitalBe.git
cd CapitalBe
git config submodule.recurse true                      # NewGUI follows git switch and pull
export VCPKG_ROOT=~/vcpkg
cmake --preset app && cmake --build --preset app       # the application, build/app/capitalbe/CapitalBe
cmake --workflow --preset ci                           # with SDL3 and the tests, warnings as errors
```

Under Linux, SDL3 and Skia need the window system's development headers (`libx11-dev libxext-dev
libwayland-dev wayland-protocols libxkbcommon-dev libegl-dev libgl-dev libgles-dev`). The build
copies the translations and the help (the `documentation` folder) next to the executable.

The other checks the CI runs, each locally:

```sh
cmake --preset dev && cmake --build --preset dev && ctest --preset dev    # headless, with tests
cmake --workflow --preset multi                                           # Debug and Release in one tree
cmake --preset asan && cmake --build --preset asan && ctest --preset asan # sanitizers
cmake --preset tidy && cmake --build --preset tidy                        # clang-tidy
cmake --workflow --preset docs                                            # coverage, test report
CC=clang CXX=clang++ cmake --preset fuzz && cmake --build --preset fuzz   # libFuzzer targets
git ls-files -z '*.hpp' '*.cpp' | xargs -0 clang-format-21 --dry-run --Werror
codespell
python3 .github/scripts/generate-test-catalog.py --check                  # rationale blocks
```

## Repository layout

The layout of the template [cmake-canonical](https://github.com/dirkjink/cmake-canonical)
(P1204R0), with one program package:

```
CapitalBe/
├── CMakeLists.txt            # the workspace: adds external/NewGUI and the package
├── CMakePresets.json         # build policy: warnings, -Werror, tidy, asan, docs, fuzz
├── CONVENTION.md             # coding conventions, and where CapitalBe deviates (Haiku's style)
├── SECURITY.md               # how to report a vulnerability; security measures in place
├── capitalbe/                # the program package
│   ├── CMakeLists.txt
│   ├── capitalbe/            # sources and headers side by side: #include <capitalbe/Fixed.hpp>,
│   │                         #   unit tests *.test.cpp and fuzz targets *.fuzz.cpp next to the code
│   ├── data/                 # translations and help, copied next to the program
│   └── fuzz/                 # the fuzz harness and the corpora
├── external/NewGUI/          # the toolkit, a git submodule at a fixed commit
├── docs/                     # project documents, published to GitHub Pages (mkdocs.yml)
├── locales/, tools/          # Haiku's catalogs and the script that makes data/locale from them
├── vcpkg.json                # the dependencies; vcpkg-configuration.json pins the registry
└── .github/                  # CI workflows, Dependabot, issue forms, scripts
```

More in [docs/project-structure.md](docs/project-structure.md) and
[docs/newgui-port.md](docs/newgui-port.md).
