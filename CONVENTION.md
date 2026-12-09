# C and C++ Coding Conventions

These conventions apply to all C and C++ code in this workspace. They follow
three rules of decision:

1. **Where a measured majority exists, follow it.** Survey data is cited where
   it exists (JetBrains Developer Ecosystem Survey 2025, see References).
2. **Where practice is split, follow the standard library and the
   C++ Core Guidelines.** Every C++ program reads `std::` code all day; looking
   like it costs nothing and surprises nobody.
3. **Everything mechanical is enforced by tools.** Formatting by clang-format,
   naming and most language rules by clang-tidy. Reviews discuss design, not
   whitespace.

Each rule states why it exists. Rules marked *(tested)* were verified on the
workspace template with the tool versions listed in [docs/TOOLSET.md](docs/TOOLSET.md).

Project structure, CMake and test layout are covered by the
[CMake structure guide](https://github.com/dirkjink/cmake-canonical/blob/main/docs/cmake-project-structure-p1204r0-guide.md)
(P1204R0 layout); this document covers the code itself. Code under
`third_party/` keeps its upstream style: compiler warnings, clang-tidy,
clang-format and codespell skip it, sanitizers still instrument it; see
[docs/THIRD_PARTY.md](docs/THIRD_PARTY.md). The same holds for `external/`,
repositories of our own used at a released version: they follow these
conventions, but their own CI checks them.

CapitalBe takes these conventions from the template
[cmake-canonical](https://github.com/dirkjink/cmake-canonical); its examples
name the template's packages `libhello` and `hello`. Section 0 says where
CapitalBe deviates.

---

## 0. CapitalBe: what applies here

CapitalBe is a port of a Haiku application to NewGUI
([docs/newgui-port.md](docs/newgui-port.md)). Its code follows these
conventions as written, with `.clang-format` and `.clang-tidy` taken from the
template unchanged. It deviates only where NewGUI's API, or a program that
answers only in windows, leaves no choice:

| Section | In CapitalBe | Why |
| --- | --- | --- |
| 2, standards | C++23 (`cxx_std_23`); GCC 13 or newer, Clang 19 or newer ([docs/TOOLSET.md](docs/TOOLSET.md#compilers)) | NewGUI's public headers need C++23 |
| 5, naming | Overrides of NewGUI's virtual functions keep NewGUI's names (`MessageReceived()`, `Draw()`), and NewGUI's types keep theirs (`BMessage`, `int32`) | An override has the name of the function it overrides. `readability-identifier-naming` checks the declaration in NewGUI, which is outside the header filter |
| 9, tests | No functional tests in `capitalbe/tests/` against the installed program. Instead, the headless UI tests in `capitalbe/capitalbe/app.test.cpp` start the application, work its windows through NewGUI's test kit and check what the windows show | CapitalBe prints nothing to check: started, with or without a ledger file as its argument, it opens a window and waits for the user, so a test that runs the installed binary has no output to compare. The test kit reaches the windows only from inside the process |
| 10, clang-tidy | Each file that translates text defines the macro `B_TRANSLATION_CONTEXT`, under `NOLINTNEXTLINE(cppcoreguidelines-macro-usage)` | NewGUI's `B_TRANSLATE()` reads the catalog context from this macro, as Haiku's does |
| 10, clang-tidy | `account_from_pointer()` takes the `const` off the account pointer of a `BMessage`, under `NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)`; it is the only `const_cast` | `BMessage` hands stored pointers back as `const void*`, while the receivers of an account notification change the account |

---

## 1. Principles

- **Consistency inside a package beats any individual rule.** Code imported
  from elsewhere keeps its own style (Core Guidelines NL.8).
  *Why:* mixed styles in one file cost more reading time than any single
  style choice saves.
- **The formatter is always right.** Code is formatted with the workspace
  `.clang-format` before every commit; nobody hand-formats around it.
  *Why:* formatting debates end when a tool decides, and diffs stay minimal.
- **Every deviation carries its reason in the code.** A suppressed check uses
  `NOLINT(<check>)` or `NOLINTBEGIN/END(<check>)` with a comment saying why.
  *Why:* a bare suppression is indistinguishable from a forgotten bug.

---

## 2. Language standards, compilers, warnings

| Topic | Rule |
| --- | --- |
| C++ standard | C++20, requested per target with `target_compile_features(<t> PUBLIC cxx_std_20)` |
| C standard | C17, requested with `target_compile_features(<t> PUBLIC c_std_17)` |
| Extensions | Off: `CMAKE_CXX_EXTENSIONS=OFF` in the base preset, so the compiler gets `-std=c++20`, not `-std=gnu++20` *(tested)* |
| Compilers | GCC and Clang on Linux, in the versions listed in [docs/TOOLSET.md](docs/TOOLSET.md#compilers); MSVC must stay possible (no GCC-only builtins without a fallback) |
| Warnings | `-Wall -Wextra -Wpedantic -Wconversion -Wdate-time` (GCC/Clang), set in presets. MSVC would need `/W4 /permissive-` in presets of its own; the template has none, it supports Linux only ([docs/TOOLSET.md](docs/TOOLSET.md#platforms)) |
| Warnings as errors | Only in CI, via `CMAKE_COMPILE_WARNING_AS_ERROR` in the `ci` preset |
| Reproducible builds | The same commit and compiler give byte-identical objects, libraries and programs, wherever the source is checked out and with debug information *(tested)*. The `ci` preset maps the source directory away (`-ffile-prefix-map=${sourceDir}/=`; its build directory and vcpkg's headers lie below it), `-Wdate-time` rejects `__DATE__` and `__TIME__`. The Build workflow checks both (job "Reproducible") |

**Why C++20:** in 2025, 43 % of C++ developers regularly use C++17, 34 %
C++20 and 21 % C++23. C++20 is the newest standard in broad use and brings
concepts, ranges, `std::span` and modules. C++23 features (for example
`std::expected`) may be used once every supported compiler implements them.

**Why C17:** C99 (42 %) and C11 (36 %) dominate C practice; C17 is C11 plus
defect fixes and is supported by every compiler we use. It gives
`_Static_assert`, `_Alignas` and `<stdatomic.h>` over C99.

**Why no GNU extensions:** code that compiles with `-std=c++20` compiles with
every conforming compiler. POSIX APIs in C need an explicit feature macro
(`target_compile_definitions(<t> PRIVATE _POSIX_C_SOURCE=200809L)`).

**Why the prefix map only in `ci`:** with it, debug information holds
relative paths, and a debugger started elsewhere than in the source directory
no longer finds the sources. The development presets keep absolute paths;
what ships is built like `ci`. A build directory outside the sources is not
covered by the map; a project that builds that way adds
`-ffile-prefix-map=<build dir>=build` *(tested)*.

---

## 3. Files

| Rule | Why |
| --- | --- |
| Extensions `.hpp`, `.cpp`, `.test.cpp` (unit test); `.h` and `.c` for C | P1204R0 convention; `.h` signals "C or C-compatible" |
| Module interface units end in `.cppm`, not in P1204R0's `.mpp` | CLion reads module information only from `.ixx`, `.cppm` and `.mxx` files; CMake recognizes `.cppm`, and [GCC 14 and Clang 18](docs/TOOLSET.md#compilers) build and test such a module *(tested)* |
| File names `lower_case` with `_` | Matches identifiers; no case clashes on case-insensitive file systems |
| `#pragma once` in every header | Supported by GCC, Clang and MSVC; no guard names that can collide |
| Every header compiles on its own (Core Guidelines SF.11) | Include order must never matter |
| Include what you use (SF.10); checked by `misc-include-cleaner` *(tested)* | Removing an include elsewhere must not break this file |
| All includes use `<>` with the package prefix: `<libhello/core/text.hpp>` | `""` falls back to system paths and can pick up a foreign header (P1204R0) |
| No `using namespace` at file scope in headers (SF.7) | It leaks into every includer |
| C headers used from C++ wrap declarations in `extern "C"` guards *(tested)* | C++ name mangling otherwise breaks linking |

**Include order** (one blank line between groups; clang-format sorts inside a
group but keeps the groups, `IncludeBlocks: Preserve`):

1. the header this file implements (`<libhello/hello.hpp>` in `hello.cpp`)
2. other headers of the same package
3. headers of other packages and third-party libraries
4. C++ standard library
5. C and system headers (`<unistd.h>`)

*Why:* the own header first proves it is self-contained. Groups are kept by
hand because with `<pkg/...>` includes no pattern can tell an own package
from a third-party one.

---

## 4. Formatting

Formatting is entirely defined by `.clang-format` (Appendix A): the Google
preset with three changes. `.editorconfig` sets editors up the same way
before the formatter runs (indentation, UTF-8, LF, final newline), and for
the files clang-format does not touch.

What this means in practice:

- 2 spaces indentation, no tabs, 80 columns
- opening braces on the same line (functions, classes, control statements)
- braces around every `if`/`else`/`for`/`while` body, inserted by the formatter
- `T* p` and `T& r` in C++; `T *p` in C packages
- namespace bodies are not indented; closing brace gets `// namespace name`

**Why the Google preset:** the Google C++ Style Guide is the most followed
named guideline (31 % of C++ developers in 2025), and ClangFormat is the most
used code-quality tool (29 %). Its preset is therefore the closest thing to a
measured majority layout.

**Changes to the preset and why:**

| Option | Google | Here | Why |
| --- | --- | --- | --- |
| `DerivePointerAlignment` | `true` | `false` | One rule for all files instead of a per-file guess; `T*` as in Core Guidelines NL.18 |
| `IncludeBlocks` | `Regroup` | `Preserve` | Google's regrouping cannot separate own `<pkg/...>` headers from third-party ones |
| `InsertBraces` | `false` | `true` | A body without braces invites the "second statement" bug (SEI CERT EXP19-C); the formatter adds them, so the rule costs nothing |
| `PointerAlignment` (C only) | `Left` | `Right` | `char *p` is how C is written (K&R, Linux kernel, POSIX); set in the C package's own `.clang-format` *(tested)* |

---

## 5. Naming

Naming is where practice is most divided: Google uses `PascalCase`
functions and `kConstant`, LLVM and Qt use `camelBack` functions, the standard
library and Boost use `snake_case`. No survey measures naming directly. This
convention follows the standard library for everything except types, which are
capitalized as the Core Guidelines recommend (NL.10, NL.17).

*Why:* user code sits next to `std::` calls on every line; functions and
variables that look like the standard library read as one language. Capitalized
types stay distinguishable from standard types (`TextBuffer` vs.
`std::string`). All rules below are checked by `readability-identifier-naming`;
the check flagged all 13 deliberately wrong names in a test file *(tested)*.

### C++

| Entity | Convention | Example | Google, for comparison |
| --- | --- | --- | --- |
| Namespace | `lower_case`, short; package name without `lib` | `hello`, `hello::core` | same |
| Internal namespace | `details` | `hello::details` | `internal_<file>`, e.g. `gshoe::internal_widget` |
| Program namespace | program package name + `_app` | `hello_app` | – |
| Class, struct, enum, union, type alias | `PascalCase` | `TextBuffer` | same |
| Type template parameter | `PascalCase` | `T`, `Allocator` | same |
| Concept | `lower_case` | `sortable_range` (like `std::integral`) | – |
| Function, method | `lower_case` | `pick_name()` | `PickName()` |
| Variable, parameter | `lower_case` | `line_count` | same |
| Private/protected data member | `lower_case_` | `size_` | same |
| Public data member (structs) | `lower_case` | `point.x` | same |
| Enumerator (`enum class`) | `lower_case` | `Color::dark_red` (like `std::errc::invalid_argument`) | `kDarkRed` |
| Constant (`constexpr`, `const` global) | `lower_case` | `max_items` (like `std::dynamic_extent`) | `kMaxItems` |
| Macro | `UPPER_CASE` with package prefix | `LIBHELLO_EXPORT` | same |

### Namespaces and directories

The rule runs from namespace to directory: every namespace has one place in
the tree, but not every directory opens a namespace.

1. **The top-level namespace is the package name without `lib`:** `hello` for
   `libhello`, for public and internal names alike. *Why:* P1204R0 asks that
   a library's namespaces, public and implementation detail, start with the
   library name without the `lib` prefix.
2. **A nested namespace exists only for a public part of the API, one level
   deep, and lives in the subdirectory of the same name:** `hello::core` in
   `libhello/core/`, included as `<libhello/core/text.hpp>`. *Why:* the
   include then shows where a declaration lives. One level is the limit
   because unqualified lookup searches every enclosing namespace, so each
   level adds names that a later header can capture (Abseil, Tip of the Week
   #130).
3. **Directories that only sort files open no namespace:** `details/`,
   `private/` and platform directories such as `posix/` and `generic/` use
   `hello::details`. *Why:* they separate by visibility or platform, not by
   API. `private` cannot be mirrored anyway: it is a keyword, and
   `namespace hello::private` does not compile *(tested)*. P1204R0 names the
   `details/` and `private/` directories, but no namespace for them; the
   namespace `details` is this convention's choice.
4. **No nested namespace takes the name of a well-known top-level one:** no
   `hello::std`, `hello::testing`, `hello::util`, `hello::fmt`. *Why:*
   inside `hello`, unqualified `testing::` finds `hello::testing` first and
   stops there *(tested)* (Google C++ Style Guide, Namespace Names).
5. **Programs use a top-level namespace of their own,** the program package
   name plus `_app` (`hello_app`), never the namespace of a library they
   link. *Why:* P1204R0 would allow `hello`, but a function that the program
   and a shared library both define in one namespace silently replaces the
   library's own: in the test, the library's `greet()` called the program's
   `hello::helper()`. A static build stops with "multiple definition"
   instead *(both tested)*.

No tool checks these rules; they are review rules.

### C

| Entity | Convention | Example |
| --- | --- | --- |
| Function | `lower_case` with package prefix | `cfoo_buffer_size()` |
| Struct, union, enum tag | `lower_case` with package prefix, no `_t` suffix | `struct cfoo_buffer` |
| Enumerator, macro | `UPPER_CASE` with package prefix | `CFOO_MODE_READ` |
| File-local function | `static`, no prefix needed | `static int parse_line(...)` |

*Why the prefix:* C has no namespaces; every external name shares one global
space with every library linked in. *Why no `_t`:* POSIX reserves names ending
in `_t`. *Why `UPPER_CASE` enumerators:* C enumerators live in the global
scope like macros, and this is how C libraries and POSIX spell constants.

### Both languages

- No identifiers starting with `_` plus a capital letter or containing `__`:
  they are reserved for the implementation.
- Name length grows with scope: `i` in a three-line loop, `pending_requests`
  for a member (NL.7).
- No type information in names (`str_name`, `p_buffer`) (NL.5).

---

## 6. C++ language rules

Rules with a Core Guidelines ID are checked by clang-tidy's
`cppcoreguidelines-*`, `modernize-*`, `bugprone-*` or `performance-*` checks
where a check exists.

### Resources and ownership

- **RAII for every resource;** no `new`/`delete` in application code (R.11).
  *Why:* a destructor runs on every exit path, including exceptions.
- **Raw pointers and references never own** (R.3). Ownership is
  `std::unique_ptr` (default) or `std::shared_ptr` (only for genuinely shared
  ownership) (R.20, R.21), created with `std::make_unique`/`make_shared` (R.23).
- **Rule of zero:** classes that manage no resource directly define no copy,
  move or destructor (C.20). *Why:* the compiler-generated ones are correct and
  stay correct when members change.

### Interfaces

- Cheap input parameters by value, others by `const&` (F.16); return results
  instead of output parameters (F.20).
- Non-owning views are `std::string_view` and `std::span`, not pointer plus
  length (F.24, SL.str.2). *Why:* the size travels with the pointer, and
  `cppcoreguidelines-pro-bounds-*` stops flagging every index *(tested: the
  template's `argv` handling uses `std::span`)*.
- `[[nodiscard]]` on functions whose result must not be ignored (error codes,
  factory functions).
- **Exports:** a library builds with hidden visibility, and its shared
  variant exports only what carries its export macro (`LIBHELLO_EXPORT` from
  `<libhello/export.hpp>`). Marked are a function of a public header that is
  defined in a source file (`LIBHELLO_EXPORT std::string greet(...);`), and a
  class of a public header with members defined in a source file or with
  virtual functions, as a whole (`class LIBHELLO_EXPORT parser`). Templates,
  inline and `constexpr` functions and classes defined entirely in the header
  stay unmarked. *Why:* only marked symbols are ABI. A polymorphic class is
  marked so that its vtable and type information come from the library
  alone; with libstdc++, `dynamic_cast` and `catch` still work across the
  boundary without the mark *(tested)*, but that depends on the standard
  library. A missing mark shows only in a shared build: the preset `shared`
  links the functional tests against the shared library *(tested)*.

### Classes

- Single-argument constructors are `explicit` (C.46).
- Overriding functions say `override` or `final`, never `virtual` again (C.128).
- A base class destructor is public and virtual, or protected and non-virtual
  (C.35).
- Member order: types, constructors and destructor, functions, data; `public`
  before `protected` before `private` (NL.16).

### Values and types

- `const` by default (Con.1), `constexpr` where the value is known at compile
  time (Con.5).
- `nullptr`, never `0` or `NULL` (ES.47).
- `enum class`, not plain `enum` (Enum.3).
- `{}` initialization (ES.23); `auto` when the type is obvious from the
  right-hand side or irrelevant (ES.11).
- No C-style casts; named casts only where unavoidable (ES.48, ES.49).
- No unexplained literals; name them (ES.45). The clang-tidy magic-number
  checks are off because they also flag obvious values such as `2` in `x / 2`.
- Fixed-width integers (`std::uint32_t`) at binary interfaces and in data
  formats; `std::size_t` for sizes and indices.

### Errors

- Exceptions signal that a function cannot do its job (E.2); expected
  absence is `std::optional`, expected failure with a reason is
  `std::expected` once C++23 is available.
- Destructors, deallocation and `swap` never fail (E.16); move operations
  are `noexcept` (C.66). *Why:* standard containers fall back to copying if
  moving might throw.
- `assert` checks internal invariants in debug builds; it never replaces error
  handling for input.

### Concurrency

- No data races (CP.2); shared mutable state is guarded or atomic.
- Locks only through RAII: `std::scoped_lock`, `std::unique_lock` (CP.20).
- Threads are `std::jthread`. *Why:* it joins in its destructor, so a forgotten
  `join()` cannot terminate the program.

---

## 7. C language rules

- Every allocating function has a documented owner and a matching release
  function: `cfoo_buffer_create()` / `cfoo_buffer_destroy()`. Memory is freed
  by the module that allocated it.
- Check every return value of allocation and I/O functions.
- No variable-length arrays (`-Wvla`). *Why:* stack size is unchecked, and VLAs
  are optional since C11.
- Pointer parameters are `const` unless the function writes through them.
- `<stdint.h>` fixed-width types at interfaces, `<stdbool.h>` for `bool`
  (a keyword since C23).
- Headers shared with C++ use `extern "C"` guards (Section 3).

---

## 8. Comments and documentation

- All identifiers, comments, documentation and commit messages are in
  **US English** (American spelling: `initialization`, `behavior`, `color`).
  *Why:* the C and C++ standards and the standard library already spell this
  way (`std::initializer_list`, "undefined behavior"); a code base that mixes
  both spellings cannot be searched reliably.
- Spelling is checked by codespell ([2.3 or newer](docs/TOOLSET.md#code-quality-tools))
  with the workspace `.codespellrc` (Appendix D). It flags British spellings in comments, documentation and
  standalone identifiers (`colour`), but not inside compound identifiers <!-- codespell:ignore colour -->
  such as `text_colour` or `textColour` *(tested)*; those remain a review
  item. A deliberate British word, such as the example here, is exempted on
  its line with a `codespell:ignore <word>` comment.
- Comments say why, not what (NL.1, NL.2).
- Public API in headers is documented with `///` comments (Doxygen-compatible).
  Implementation comments use `//`.
- **API reference:** every element of a library package's public headers
  gets a `///` comment: the header itself (`/// \file` with `\brief`),
  functions with `\param` and `\return`, macros, types and their members.
  Namespaces and the main page are documented in `<pkg>/docs/<pkg>.dox`.
  Doxygen (target `<pkg>_api_docs`, preset `docs`) fails on an undocumented
  element, so the reference on the docs site stays complete *(tested)*.
  Internal headers (`private/`) and the public-facing details
  (`hello::details`) are left out: they are not part of the supported API.
  *Why:* a reference that silently skips what nobody documented looks
  complete and is not.
- `TODO(<issue or phase>): <next action>`. A TODO without a reference or a
  concrete next step is not accepted.
- Suppressions name the check and give the reason:

  ```cpp
  // Version macros stay macros on purpose: consumers test them with #if.
  // NOLINTBEGIN(cppcoreguidelines-macro-usage,cppcoreguidelines-macro-to-enum,modernize-macro-to-enum)
  ```

---

## 9. Tests

Layout and CMake rules are in the
[CMake structure guide](https://github.com/dirkjink/cmake-canonical/blob/main/docs/cmake-project-structure-p1204r0-guide.md); for
the code:

- Unit tests are `*.test.cpp` next to the code, one executable each; exit code
  0 means success.
- When a framework is needed, use GoogleTest. *Why:* it is the most used C++
  test framework (31 % in 2025, next is CppUnit with 8 %), and also the most
  used in C (13 %).
- Tests are deterministic: no sleeps, no wall-clock time, no network; time and
  randomness are injected.
- **Rationale block:** every test opens with three comments in exactly this
  order: `What is tested:`, `Success criteria:`, `Why it matters:`. A label
  may continue over several lines (indented continuation lines); there is
  no fourth label. If Given/When/Then comments follow, a line holding only
  `//` comes first.

  ```cpp
  int main() {
    // What is tested: hello::greet() builds the greeting around the name.
    // Success criteria: greet("World") returns exactly "Hello, <World>!".
    // Why it matters: the greeting is the library's contract.
    //
    // When / Then
    return hello::greet("World") == "Hello, <World>!" ? 0 : 1;
  }
  ```

  Where it goes: at the top of `main()` of a test executable, at the top of
  the body of a GoogleTest `TEST(Suite, Name)`, or, for a test that only runs
  a program (`add_test` in CMake, no source of its own), as `#` comments
  directly above `add_test(NAME <name> ...)`.
- From the blocks and the test run, `.github/scripts/generate-test-catalog.py`
  generates the **Test evidence** page of the docs site. The Build workflow
  checks the blocks on every pull request (`--check`); a test without a block
  fails it, as does a malformed block. *Why:* the page shows for every test
  why it exists and what it proves, generated from the code and a real run,
  so it cannot drift from the suite.
- The generated pages (`docs/tests/`, `docs/project/`) are **not** checked in
  and not edited by hand.
- **Fuzzing:** code that processes data from outside or computes bounds gets a
  fuzz target: `*.fuzz.cpp` next to the code, like a unit test, registered
  with `<pkg>_add_fuzz_target()`. It defines libFuzzer's entry point
  `LLVMFuzzerTestOneInput`, checks the invariants of the code under test,
  calls `std::abort()` when one breaks, and carries the same rationale block
  as a test. A target runs two ways:
  - **regression, in every test run** and with every compiler, as the test
    `<pkg>.<path>.fuzz`: linked with `<pkg>/fuzz/regression_main.cpp`, it
    replays the empty input and every file in `<pkg>/fuzz/corpus/<target>/`
    *(tested)*;
  - **fuzzing, nightly** in the workflow `fuzz.yml`: libFuzzer with
    AddressSanitizer and UndefinedBehaviorSanitizer (preset `fuzz`, Clang
    only), one job per target *(tested)*. Locally:
    `CXX=clang++-20 cmake --preset fuzz && cmake --build --preset fuzz`, then
    `build/fuzz/<pkg>/<target> <work dir> <pkg>/fuzz/corpus/<target>`.

  A finding (artifact `fuzz-finding-<target>`) goes into the target's corpus
  and is a permanent regression input from then on; then the code is fixed.
  The targets are found by their file name; there is no list of them.
  *Why:* the standard entry point needs no framework, OSS-Fuzz and the
  OpenSSF Scorecard recognize it, and the regression mode keeps every
  finding fixed with any compiler.

---

## 10. Static analysis and sanitizers

| Preset | Runs | Where |
| --- | --- | --- |
| `tidy` | clang-tidy on every compiled file (`CMAKE_CXX_CLANG_TIDY`), every finding is an error | CI, and locally before a pull request |
| `asan` | AddressSanitizer and UndefinedBehaviorSanitizer, unit and functional tests | CI |
| `ci` | Release build with warnings as errors | CI |

All three are clean on the template *(tested)*. Spelling is a further CI
step: `codespell` with `.codespellrc` (Appendix D), also clean *(tested)*.

**Why clang-tidy in the build:** in 2025, 27 % of C++ developers use
Clang-Tidy, and more than a quarter use no analysis tool at all. Running it as
part of a preset makes it impossible to forget. **Why sanitizers:** they find
use-after-free, overflow and undefined behavior at run time, which neither
compiler warnings nor clang-tidy can see.

Disabled clang-tidy checks and why:

| Check | Why off |
| --- | --- |
| `bugprone-easily-swappable-parameters` | Flags every function with two parameters of the same type |
| `cppcoreguidelines-avoid-magic-numbers`, `readability-magic-numbers` | Flags obvious literals; ES.45 is applied in review |
| `modernize-use-trailing-return-type` | Rewrites every function to `auto f() -> T`; not common practice |
| `readability-identifier-length` | Forbids `i`, `x`, `n` even in tiny scopes; NL.7 is applied in review |
| `misc-/cppcoreguidelines-non-private-member-variables-in-classes` | Flags public members of plain structs |
| `portability-avoid-pragma-once` ([clang-tidy 21+](docs/TOOLSET.md#code-quality-tools)) | Contradicts Section 3; flagged every header with clang-tidy 21 *(tested)* |
| `cppcoreguidelines-pro-bounds-avoid-unchecked-container-access` ([clang-tidy 23+](docs/TOOLSET.md#code-quality-tools)) | Flags every `operator[]`, also after an explicit size check *(tested)* |

One check option differs from clang-tidy's default:
`readability-function-cognitive-complexity` ignores macros
(`IgnoreMacros: true`). GoogleTest's `EXPECT_*` and `ASSERT_*` expand to `if`
and `else`, so a test of twenty assertions counts as a deeply nested function
and goes over the limit of 25 while its body is a straight list of steps. In
Beezer, the first project moved onto the template, twelve tests went over the
limit for this reason alone *(tested)*. The project's own code has hardly any
macros to hide behind: `cppcoreguidelines-macro-usage` flags them.

**Tool versions.** IDEs bundle their own clang-tidy, usually newer than the
one in CI, and the wildcard check groups grow with every release. Checks that
contradict this convention are therefore excluded by name; with that, the
template is clean under every clang-tidy version listed in
[docs/TOOLSET.md](docs/TOOLSET.md#code-quality-tools), and every listed clang-format
version produces identical output *(tested)*. Where IDE and CI must agree
exactly, point the IDE to the CI's clang-tidy binary. `clang-tidy
--verify-config` warns about excluded checks an older version does not know
yet; normal runs ignore them.

---

## Appendix A: `.clang-format`

Workspace root:

```yaml
---
BasedOnStyle: Google
DerivePointerAlignment: false
PointerAlignment: Left
IncludeBlocks: Preserve
InsertBraces: true
...
```

C package root (inherits everything else):

```yaml
---
BasedOnStyle: InheritParentConfig
PointerAlignment: Right
...
```

## Appendix B: `.clang-tidy`

Workspace root:

```yaml
---
# Checks from clang-tidy versions newer than the minimum in docs/TOOLSET.md that
# contradict this convention are excluded by name: IDEs bundle newer
# clang-tidy versions than CI.
Checks: >
  -*,
  bugprone-*,
  clang-analyzer-*,
  cppcoreguidelines-*,
  misc-*,
  modernize-*,
  performance-*,
  portability-*,
  readability-*,
  -bugprone-easily-swappable-parameters,
  -cppcoreguidelines-avoid-magic-numbers,
  -readability-magic-numbers,
  -modernize-use-trailing-return-type,
  -readability-identifier-length,
  -misc-non-private-member-variables-in-classes,
  -cppcoreguidelines-non-private-member-variables-in-classes,
  -portability-avoid-pragma-once,
  -cppcoreguidelines-pro-bounds-avoid-unchecked-container-access
WarningsAsErrors: '*'
# P1204R0 layout: sources live in <pkg>/<pkg>/, generated headers in
# <build>/<pkg>/<pkg>/. Headers in other layouts are not analyzed, nor are
# third-party headers: they are included as SYSTEM (docs/THIRD_PARTY.md).
HeaderFilterRegex: '.*/([a-z0-9_]+)/\1/.*'
CheckOptions:
  # GoogleTest's EXPECT_* and ASSERT_* expand to if and else: counted, they
  # make every longer test too complex (CONVENTION.md, section 10).
  readability-function-cognitive-complexity.IgnoreMacros: true
  readability-identifier-naming.NamespaceCase: lower_case
  readability-identifier-naming.ClassCase: CamelCase
  readability-identifier-naming.StructCase: CamelCase
  readability-identifier-naming.UnionCase: CamelCase
  readability-identifier-naming.EnumCase: CamelCase
  readability-identifier-naming.TypeAliasCase: CamelCase
  readability-identifier-naming.TypedefCase: CamelCase
  readability-identifier-naming.TypeTemplateParameterCase: CamelCase
  readability-identifier-naming.ConceptCase: lower_case
  readability-identifier-naming.FunctionCase: lower_case
  readability-identifier-naming.MethodCase: lower_case
  readability-identifier-naming.VariableCase: lower_case
  readability-identifier-naming.ParameterCase: lower_case
  readability-identifier-naming.PublicMemberCase: lower_case
  readability-identifier-naming.PrivateMemberCase: lower_case
  readability-identifier-naming.PrivateMemberSuffix: _
  readability-identifier-naming.ProtectedMemberCase: lower_case
  readability-identifier-naming.ProtectedMemberSuffix: _
  readability-identifier-naming.EnumConstantCase: lower_case
  readability-identifier-naming.ConstexprVariableCase: lower_case
  readability-identifier-naming.MacroDefinitionCase: UPPER_CASE
...
```

C package root (same checks, C naming) *(tested)*:

```yaml
---
InheritParentConfig: true
CheckOptions:
  readability-identifier-naming.StructCase: lower_case
  readability-identifier-naming.UnionCase: lower_case
  readability-identifier-naming.EnumCase: lower_case
  readability-identifier-naming.TypedefCase: lower_case
  readability-identifier-naming.EnumConstantCase: UPPER_CASE
...
```

## Appendix C: presets

```json
{ "name": "tidy", "inherits": ["dev"],
  "cacheVariables": { "CMAKE_CXX_CLANG_TIDY": "clang-tidy" } },
{ "name": "asan", "inherits": ["dev"],
  "cacheVariables": {
    "CMAKE_CXX_FLAGS": "-Wall -Wextra -Wpedantic -Wconversion -Wdate-time -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined",
    "CMAKE_EXE_LINKER_FLAGS": "-fsanitize=address,undefined",
    "CMAKE_SHARED_LINKER_FLAGS": "-fsanitize=address,undefined" } }
```

```json
{ "name": "docs", "inherits": ["dev"],
  "cacheVariables": {
    "CMAKE_CXX_FLAGS": "-Wall -Wextra -Wpedantic -Wconversion -Wdate-time --coverage -fprofile-update=atomic",
    "CMAKE_EXE_LINKER_FLAGS": "--coverage",
    "CMAKE_SHARED_LINKER_FLAGS": "--coverage",
    "CMAKE_COMPILE_WARNING_AS_ERROR": "ON",
    "LIBHELLO_BUILD_API_DOCS": "ON" } }
```

```json
{ "name": "fuzz", "inherits": ["dev"],
  "cacheVariables": {
    "CMAKE_CXX_FLAGS": "-Wall -Wextra -Wpedantic -Wconversion -Wdate-time -fsanitize=address,undefined,fuzzer-no-link -fno-omit-frame-pointer -fno-sanitize-recover=undefined",
    "CMAKE_EXE_LINKER_FLAGS": "-fsanitize=address,undefined",
    "CMAKE_SHARED_LINKER_FLAGS": "-fsanitize=address,undefined",
    "BUILD_TESTING": "OFF",
    "LIBHELLO_FUZZING": "ON" } }
```

`ci`, `asan`, `docs` and `fuzz` repeat the warning flags of the hidden preset
`flags` because a preset cannot append to `CMAKE_CXX_FLAGS`, only replace
it; `ci` adds the prefix map for reproducible builds (section 2). `fuzz` instruments all code
for libFuzzer (`fuzzer-no-link`); only the fuzz targets link libFuzzer's
`main` (`-fsanitize=fuzzer`, in `<pkg>_add_fuzz_target()`). `docs` is the coverage build of the docs
site: `-fprofile-update=atomic` keeps the counters exact when tests run code
on several threads; its test preset writes the JUnit report
(`build/docs/test-results.xml`) the test-evidence page is generated from.

## Appendix D: `.codespellrc`

```ini
[codespell]
builtin = clear,rare,en-GB_to_en-US
check-hidden = true
skip = ./build,./site,./.git,./.cache,./third_party,./external
ignore-words-list = intoto
```

`check-hidden` is needed because codespell skips dot files such as
`.clang-tidy` otherwise *(tested)*. `./third_party` is skipped because
third-party code keeps its upstream spelling; codespell does not stop at
submodule boundaries *(tested)*. `./external` is skipped because its own
repository checks it *(tested)*. `./site` is the locally built docs site,
whose bundled JavaScript is not ours. `intoto` is the file suffix of in-toto
attestations, the format of the SLSA provenance (`docs/RELEASE.md`).

---

## References

- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines),
  Stroustrup and Sutter: sections NL (naming and layout), SF (source files),
  R, F, C, ES, E, CP
- [The State of C++ 2025](https://lp.jetbrains.com/the-state-of-cpp-2025/),
  JetBrains: standards, tools, guidelines, test frameworks (about 1,800
  respondents; may be skewed towards JetBrains users)
- [The State of C 2025](https://lp.jetbrains.com/the-state-of-c-2025/),
  JetBrains: C standards, tools, test frameworks (almost 900 respondents)
- [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html):
  formatting preset, the naming column above, namespace names
- [LLVM Coding Standards](https://llvm.org/docs/CodingStandards.html):
  `camelBack` alternative
- [P1204R0 Canonical Project Structure](https://open-std.org/JTC1/SC22/WG21/docs/papers/2018/p1204r0.html):
  file extensions, include prefix, macro prefix, namespace prefix
- [Abseil Tip of the Week #130: Namespace Naming](https://abseil.io/tips/130):
  why namespaces should not mirror deep directory hierarchies
- [CLion: Support for C++20 Modules](https://www.jetbrains.com/help/clion/support-for-c-20-modules.html):
  module file extensions recognized by the IDE
- [codespell](https://github.com/codespell-project/codespell): spelling check,
  dictionary `en-GB_to_en-US` for American spelling
- [clang-format style options](https://clang.llvm.org/docs/ClangFormatStyleOptions.html),
  [clang-tidy checks](https://clang.llvm.org/extra/clang-tidy/checks/list.html)
