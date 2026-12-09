# Project structure at a glance

A CMake workspace in the layout of P1204R0 (Canonical Project Structure),
taken from the template [cmake-canonical](https://github.com/dirkjink/cmake-canonical).
This page is the short version; the reasons and the tests behind every rule
are in the template's
[CMake structure guide](https://github.com/dirkjink/cmake-canonical/blob/main/docs/cmake-project-structure-p1204r0-guide.md),
the rules for the code in
[CONVENTION.md](https://github.com/dirkjink/CapitalBe/blob/newgui/CONVENTION.md).

## Layout

```
CapitalBe/
├── CMakeLists.txt          # the workspace: adds NewGUI and the package
├── CMakePresets.json       # all build policy: warnings, -Werror, sanitizers, coverage
├── vcpkg.json              # the dependencies (Skia, SQLite, SDL3, ...)
├── capitalbe/              # the program package
│   ├── CMakeLists.txt      # lists every source and header
│   ├── capitalbe/          # sources and headers side by side = include prefix
│   │   ├── capitalbe.cpp   # main()
│   │   ├── fixed.hpp       # #include <capitalbe/fixed.hpp>
│   │   ├── fixed.cpp
│   │   ├── fixed.test.cpp  # unit test next to the code
│   │   └── import.fuzz.cpp # fuzz target next to the code
│   ├── data/               # copied next to the program: translations, help
│   └── fuzz/               # the fuzz harness and corpus/<target>/
├── external/NewGUI/        # git submodule: the toolkit, at a fixed commit
├── locales/, tools/        # Haiku's catalogs and the script that makes data/locale from them
└── build/<preset>/         # everything a build creates; ignored
```

CapitalBe is one program, so the workspace has one package. Everything but
`main()` goes into the object library `capitalbe_objects`, which the
program, the unit tests and the fuzz targets link; the executable is named
`CapitalBe`.

## Rules in brief

- **Includes always with the package prefix**, also inside the package:
  `#include <capitalbe/fixed.hpp>`.
- **Build policy lives in presets, never in a package `CMakeLists.txt`:** no
  warning flags, no `-Werror`, no `CMAKE_CXX_STANDARD`
  (`target_compile_features` instead).
- **Tests:**
  - unit tests are `*.test.cpp` next to the code, one executable each, with
    GoogleTest and NewGUI's test kit (headless);
  - there are no functional tests in `tests/`: the program answers only in
    windows, not on the command line, so `app.test.cpp` drives its windows
    headless instead ([CONVENTION.md](https://github.com/dirkjink/CapitalBe/blob/newgui/CONVENTION.md#0-capitalbe-what-applies-here),
    section 0);
  - code that processes outside data gets a `*.fuzz.cpp` target;
  - every test opens with a rationale block (*What is tested*, *Success
    criteria*, *Why it matters*).
- **Dependencies** come from vcpkg (manifest in the root) and reach the
  package only through `find_package`.
- **NewGUI** is the submodule `external/NewGUI`, added only by the workspace
  root ([THIRD_PARTY.md](THIRD_PARTY.md)). No changes inside it; this
  workspace does not check it against the conventions or with its warnings.

## Presets

| Preset | For |
| --- | --- |
| `dev` | daily work, headless (no SDL3), clangd (`.clangd` points here) |
| `app` | the application with SDL3 windows, as it ships |
| `ci` | Release with SDL3, warnings as errors, as a workflow: `cmake --workflow --preset ci` |
| `multi` | Debug and Release in one tree |
| `tidy` | clang-tidy on every file |
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer |
| `docs` | coverage and test report for the docs site |
| `fuzz` | libFuzzer targets (Clang) |

```sh
export VCPKG_ROOT=~/vcpkg
cmake --workflow --preset ci
cmake --preset tidy && cmake --build --preset tidy
```

## Adding code

- **A source or header:** list it in `capitalbe/CMakeLists.txt`; no
  `file(GLOB)`.
- **A unit test or fuzz target:** `capitalbe_add_unit_test()` or
  `capitalbe_add_fuzz_target()` in the same file.
- **A library of its own** (code another program would use): a package
  `lib<name>/` next to `capitalbe/`, following the checklist at the end of
  the template's
  [CMake structure guide](https://github.com/dirkjink/cmake-canonical/blob/main/docs/cmake-project-structure-p1204r0-guide.md#checklist-for-a-new-package).
