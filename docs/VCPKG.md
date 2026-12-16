# vcpkg

The workspace takes third-party libraries from
[vcpkg](https://learn.microsoft.com/vcpkg/) in manifest mode. vcpkg is
enabled: the `base` preset inherits the `vcpkg` preset, so every preset gets
the vcpkg toolchain, and `VCPKG_ROOT` must be set wherever the workspace is
configured. The manifest `vcpkg.json` names the workspace and lists
CapitalBe's dependencies: SQLite, Skia and the libraries of NewGUI's text and
icon subsystems; the feature `sdl3` adds SDL3 for windows, the feature
`tests` GoogleTest and libpng for NewGUI's test kit.

Taken from the template cmake-canonical; its examples name the template's
packages `libhello` and `hello`. Where CapitalBe deviates:

- **The registry baseline is NewGUI's** (`277978a`, in
  `vcpkg-configuration.json`), older than the template's: CapitalBe builds
  NewGUI's ports with NewGUI's versions. NewGUI keeps it because the newer
  baseline asks for Autotools to build `pthread-stubs`.
- **Overlay ports** come from NewGUI: `vcpkg-configuration.json` names
  `external/NewGUI/vcpkg-ports` (lunasvg, plutovg, accesskit-c, libunibreak,
  and skia and dbus, which NewGUI builds without expat).
- **The SBOM** adds NewGUI, which is built from the submodule, with its
  repository and commit, and SQLite by its release tag, so that the scan
  finds advisories for both (`.github/scripts/vcpkg-sbom.py`).

When to use vcpkg rather than installed packages or git submodules:
[THIRD_PARTY.md](THIRD_PARTY.md), *Choosing a source*.

Every statement marked *(tested)* was verified on a copy of this workspace
with vcpkg 2026-11-30 and fmt 12.0.0 as the dependency
([TOOLSET.md](TOOLSET.md#build-tools)).

## Setup on a new machine

```sh
git clone --filter=blob:none https://github.com/microsoft/vcpkg.git ~/vcpkg
~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg PATH=~/vcpkg:$PATH
```

Keep `~/vcpkg` at the tool version of [TOOLSET.md](TOOLSET.md#build-tools):
`git -C ~/vcpkg pull && ~/vcpkg/bootstrap-vcpkg.sh -disableMetrics`. The
registry baseline does not depend on this checkout (rule V2).

`-disableMetrics` turns off vcpkg's telemetry, which is on by default; in CI,
the environment variable `VCPKG_DISABLE_METRICS` does the same
([vcpkg privacy](https://learn.microsoft.com/vcpkg/about/privacy)).

## How it was enabled

`vcpkg new --application` in the workspace root wrote an empty `vcpkg.json`
and a `vcpkg-configuration.json` that pins the vcpkg registry to a commit.
The `base` preset in `CMakePresets.json` then inherits the `vcpkg` preset:

```json
{
  "name": "base",
  "hidden": true,
  "inherits": ["vcpkg"],
  ...
}
```

To turn vcpkg off again, remove that inheritance and the two files, the
`setup-vcpkg` and `save-vcpkg` steps of every workflow that configures
(`build.yml`, `codeql.yml`, `docs.yml`, `fuzz.yml`, `release.yml` in
`.github/workflows/`), the SBOM steps of `build.yml` and `release.yml`
(section *SBOM and vulnerability scan*) and the `vcpkg` entry of
`.github/dependabot.yml`.

## Rules

**V1. One manifest, in the workspace root.** The packages have no manifest of
their own. Besides the dependencies, the manifest names the workspace:
`name`, `version-semver` (the release version, equal to the top-level
`project()`, checked by the release workflow, RELEASE.md), `description`,
`homepage` and `license`. *Why:* the workspace then uses one version of each
dependency, as with submodules (THIRD_PARTY.md, rule 1).
A package built on its own uses the same manifest through
`-DVCPKG_MANIFEST_DIR=<workspace root>`; without it, `find_package` does not
find the dependency *(tested)*.

**V2. Pin the registry in `vcpkg-configuration.json`, not with
`builtin-baseline`.** Update the baseline with `vcpkg x-update-baseline`, in a
commit of its own; pin single versions with `overrides` in `vcpkg.json` only
when a dependency must differ from the baseline. *Why:* with a `git` default
registry, vcpkg fetches the registry itself, so any vcpkg checkout works, also
a shallow one *(tested)*. `builtin-baseline` instead reads the history of the
checkout in `VCPKG_ROOT`; a shallow checkout then fails with "failed to
`git show` versions/baseline.json" *(tested)*.

**V3. Packages know only `find_package` and export names.** No vcpkg-specific
CMake code in a package. *Why:* vcpkg stays a workspace decision in
`CMakePresets.json` and the manifest; the same package builds against
distribution packages or an installation. Enabling vcpkg changes no package
file; adding a dependency changes only `find_package`,
`target_link_libraries` and `find_dependency` *(tested)*. Dependencies arrive
as imported targets with system include
directories, so the `block()` and `SYSTEM` measures for source dependencies
are not needed: `ci` with `-Werror`, `tidy`, `asan`, `shared` and `multi` are
clean *(tested)*.

**V4. An exported library that links a vcpkg dependency calls
`find_dependency` in its package config.** Consumers of the installation need
the dependency themselves: from their own vcpkg, or through
`CMAKE_PREFIX_PATH` *(tested)*.

**V5. `VCPKG_ROOT` comes from the environment, never from
`CMakePresets.json`.** Shell and CI export it; an IDE that does not inherit the
shell environment gets it from a user preset (recipe below). *Why:* the path
differs per machine. Without it, configuring stops with "Could not find
toolchain file: /scripts/buildsystems/vcpkg.cmake" *(tested)*.

**V6. Own or internal libraries are overlay ports** in `vcpkg-ports/<name>/`,
listed in `vcpkg-configuration.json` as `"overlay-ports": ["./vcpkg-ports"]`.
Each port's `vcpkg.json` sets `license`. *Why:* an overlay port takes
precedence over the registry and can fetch with `vcpkg_from_git` *(tested)*.
Without `license`, the generated SPDX file says `NOASSERTION` *(tested)*.

**V7. CI keeps vcpkg's caches between runs:** the binary cache
(`VCPKG_BINARY_SOURCES`, recipe below) and the registry cache
`~/.cache/vcpkg/registries`. *Why:* a cached build restores each dependency
instead of building it *(tested)*; the first registry fetch took 19 s and
142 MB in the test.

## What changes in the workspace

- **Transient files** stay below `build/`: each preset installs its
  dependencies into `build/<preset>/vcpkg_installed/` *(tested)*. vcpkg's own
  work directories live in `VCPKG_ROOT`, its caches in `~/.cache/vcpkg/`.
  `/vcpkg_installed/` is ignored in case someone runs `vcpkg install` by hand
  in the workspace root, which creates it there *(tested)*.
- **Presets reuse binaries:** the first `ci` workflow, which built fmt, took
  12 s; configuring each further preset, restore from the binary cache
  included, took 4 to 4.5 s *(tested)*. FetchContent builds a dependency again
  in every preset.
- **Multi-config** links the debug library in Debug and the release library
  in Release (`libfmtd.a`, `libfmt.a`) *(tested)*.
- **Sanitizers** do not reach the dependencies: vcpkg builds them with its
  triplet's flags, not with the `asan` preset. The fmt library in the `asan`
  tree contained no ASan symbols, `libhello` 53 *(tested)*. A custom triplet
  with `-fsanitize` would change that (not tested).
- **Inventory:** direct dependencies are in `vcpkg.json`, their versions
  follow from the baseline. vcpkg writes an SPDX file and the copyright for
  every installed port, transitive ones included:
  `build/<preset>/vcpkg_installed/<triplet>/share/<port>/vcpkg.spdx.json`
  *(tested)*.

## SBOM and vulnerability scan

`.github/scripts/vcpkg-sbom.py` folds vcpkg's SPDX files into one SPDX 2.3
document: the workspace (version from the top-level `CMakeLists.txt`)
contains its packages (each with the version of its `project()` call) and
depends on every vcpkg port. vcpkg's helper ports (`vcpkg-cmake` ...) and
host-only build tools are left out, and so are test-only features: install
the manifest without them. The SBOM is deterministic: the same commit gives
the same bytes *(tested)*.

`.github/scripts/osv-scan.py` queries the [OSV](https://osv.dev/) database for
the upstream source of every port (its git repository and tag or commit, as
vcpkg records it) and fails on a known advisory *(tested with zlib)*. The
Build workflow runs both on every pull request, on `newgui` and weekly (job
"Dependency vulnerability scan", outside the required check: a new advisory
must not block unrelated pull requests); the release attaches the SBOM to
every release (`RELEASE.md`).

An exception goes into `osv-scanner.toml` only for an advisory that cannot be
fixed yet and is provably not exploitable here, with its reason and an
expiry date; the gate itself is never removed.

```sh
vcpkg install --triplet x64-linux --x-install-root=build/sbom/vcpkg_installed
python3 .github/scripts/vcpkg-sbom.py build/sbom/vcpkg_installed/x64-linux build/sbom/cmake-canonical.spdx.json
python3 .github/scripts/osv-scan.py build/sbom/cmake-canonical.spdx.json
```

## Recipes

**Add a dependency:**

```sh
vcpkg add port fmt
```

Then, in the package that uses it:

```cmake
if(NOT TARGET fmt::fmt)
  find_package(fmt CONFIG REQUIRED)
endif()
target_link_libraries(libhello PRIVATE fmt::fmt)
```

The `if(NOT TARGET …)` guard is the form of THIRD_PARTY.md, rule 8: the
package then also builds when the workspace provides `fmt::fmt` another way.

and in `libhello-config.cmake.in`: `find_dependency(fmt)` (rule V4).

**Update the baseline:**

```sh
vcpkg x-update-baseline
git add vcpkg-configuration.json
git commit -m "build: update vcpkg baseline"
```

**Build a package on its own, then its functional tests against the
installation:**

```sh
TC=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
cmake -S libhello -B build/libhello -G Ninja --toolchain $TC -DVCPKG_MANIFEST_DIR=$PWD
cmake --build build/libhello && cmake --install build/libhello --prefix /opt/hello
cmake -S libhello/tests -B build/libhello-tests -G Ninja --toolchain $TC \
      -DVCPKG_MANIFEST_DIR=$PWD -DCMAKE_PREFIX_PATH=/opt/hello
cmake --build build/libhello-tests && ctest --test-dir build/libhello-tests
```

**CI** (keep the cache directory between runs):

```sh
export VCPKG_BINARY_SOURCES="clear;files,$HOME/.cache/vcpkg-ci,readwrite"
cmake --workflow --preset ci
```

In this repository, `.github/actions/setup-vcpkg` does this: it checks out
vcpkg at the registry baseline of `vcpkg-configuration.json`, so CI uses the
tool version that baseline pins, and restores the binary cache;
`.github/actions/save-vcpkg` saves it. Dependabot proposes baseline updates.

**`VCPKG_ROOT` for an IDE** (`CMakeUserPresets.json`, not committed):

```json
{
  "version": 6,
  "configurePresets": [
    { "name": "dev-local", "inherits": "dev",
      "environment": { "VCPKG_ROOT": "/home/me/vcpkg" } }
  ]
}
```

## Why not Conan

Conan 2 also works with this workspace, but against three of its conventions,
each tested:

- The auto-detected profile sets `compiler.cppstd=gnu17`; Conan's toolchain
  then sets `CMAKE_CXX_EXTENSIONS ON` and overrides the presets: the build
  uses `-std=gnu++20`. Fix: `compiler.cppstd=20` in the profile.
- Conan installs one build type per call. With only Release installed, the
  Debug presets do not find the dependency's headers. Fix: install both.
- Conan writes `CMakeUserPresets.json` into the workspace root and includes
  its generated presets from `build/`. After `rm -rf build`, every preset
  fails ("Could not read presets"). Fix:
  `-c tools.cmake.cmaketoolchain:user_presets=` (experimental).

With all three fixes the presets pass, but `conan install` stays a step
before every configure. vcpkg runs inside the configure step.

## References

- [vcpkg: CMake integration](https://learn.microsoft.com/vcpkg/users/buildsystems/cmake-integration)
- [vcpkg: manifest mode](https://learn.microsoft.com/vcpkg/concepts/manifest-mode)
- [vcpkg.json reference](https://learn.microsoft.com/vcpkg/reference/vcpkg-json)
- [vcpkg: privacy](https://learn.microsoft.com/vcpkg/about/privacy)
- [Conan: CMakeToolchain](https://docs.conan.io/2/reference/tools/cmake/cmaketoolchain.html)
