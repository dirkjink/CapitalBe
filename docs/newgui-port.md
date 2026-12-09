# CapitalBe on NewGUI — porting guide

This branch (`newgui`) ports CapitalBe from Haiku's API to
[NewGUI](https://github.com/dirkjink/NewGUI), a cross-platform C++23 toolkit modeled on
Haiku's Interface Kit (Skia for drawing, SDL3 for windows). The port is also a probe of
NewGUI's API: whatever CapitalBe needs and NewGUI lacks is collected in
[Gaps found in NewGUI](#gaps-found-in-newgui).

The code follows the conventions of the template cmake-canonical: the files moved into its
layout and took lower_case names (`src/TransactionView.cpp` became
`capitalbe/capitalbe/transaction_view.cpp`, `src/TransactionView.h` became
`capitalbe/capitalbe/transaction_view.hpp`), and the code lives in the namespace `capitalbe_app`
with the template's names and style. The classes and their structure are the original's, so
the original stays the reference for what a class does. The Haiku build (Makefile, rdef) is not
kept on this branch. The layout, the presets and the checks are described
in [project-structure.md](project-structure.md), the rules for the code in
[CONVENTION.md](https://github.com/dirkjink/CapitalBe/blob/newgui/CONVENTION.md).

## Building

```sh
git submodule update --init          # external/NewGUI at a fixed commit
export VCPKG_ROOT=~/vcpkg
cmake --preset dev && cmake --build --preset dev && ctest --preset dev   # headless, with tests
cmake --preset app && cmake --build --preset app                         # with SDL3 windows
```

The program is `build/<preset>/capitalbe/CapitalBe`, with the translations, the help and Haiku's
icons beside it.

Under Linux, Skia and SDL3 need `libgl1-mesa-dev libegl-dev libx11-dev libxext-dev
libwayland-dev wayland-protocols libxkbcommon-dev`.

The preset `docs` builds with coverage instrumentation and writes the test results as JUnit
(`build/docs/test-results.xml`); the Docs workflow turns them into the site's test-evidence page
and the coverage report.

A single file can be checked without the full build:

```sh
g++ -std=c++23 -Wall -Wextra -fsyntax-only -Iexternal/NewGUI/include -Icapitalbe \
    -Ibuild/dev/vcpkg_installed/x64-linux/include capitalbe/capitalbe/fixed.cpp
```

## Tests

GoogleTest, one executable per unit test `capitalbe/capitalbe/<Name>.test.cpp` next to the code
(`capitalbe_add_unit_test()` in `capitalbe/CMakeLists.txt`). UI tests drive the application
headless with NewGUI's test kit (`app.test.cpp`).

Every test opens with a **rationale block**: three labels, in this order, each followed by its
answer, then a bare `//` line before the first Given/When/Then line, if there is one:

```cpp
TEST(FixedTest, KeepsTwoDecimalPlaces) {
  // What is tested: ...
  // Success criteria: ...
  // Why it matters: ...
  //
  // Given
```

The answers say what the test checks and why that matters for CapitalBe, not how the test is
written. The site's test-evidence page shows them next to the result of each test
(`.github/scripts/generate-test-catalog.py`); `generate-test-catalog.py --check` checks their
shape without a test run, the Build workflow runs it on every pull request.

## Fuzzing

Code that reads data from outside (QIF imports, ledger files) gets a libFuzzer target next to the
code, `capitalbe/capitalbe/<file>.fuzz.cpp` (`capitalbe_add_fuzz_target()`), which defines
libFuzzer's entry point `LLVMFuzzerTestOneInput()`. Its body opens with a rationale block like a
test and checks the code's invariants with a `check()` of its own that aborts on a broken one;
the sanitizers add memory errors and undefined behavior. The targets run
in two ways:

- **Regression mode**, in every test run: the test `capitalbe.<file>.fuzz` runs the empty input
  and every file of `capitalbe/fuzz/corpus/capitalbe.<file>.fuzz/` (`capitalbe/fuzz/regression_main.cpp`).
- **Fuzzing**, nightly in the Fuzz workflow and locally with Clang:

  ```sh
  CC=clang CXX=clang++ cmake --preset fuzz
  cmake --build --preset fuzz --target capitalbe.import.fuzz
  build/fuzz/capitalbe/capitalbe.import.fuzz -max_total_time=60 work/ \
    capitalbe/fuzz/corpus/capitalbe.import.fuzz
  ```

A finding is fixed in the code, and its input is committed to the target's corpus, where it stays
as a regression input. `set_bug_handler()` (`cb_locale.hpp`) lets a target run without an
application: what `show_bug()` would report reaches the target instead of a file and an alert.

## Releases

How a release is made, what it contains and how to check it: [RELEASE.md](RELEASE.md).

## Rules

### Includes and namespaces

- `#include <Foo.h>` of Haiku becomes `#include <ngui/Foo.h>`; NewGUI's classes keep their
  Haiku names in the namespace `ngui` (`ngui::BWindow`, `ngui::BMessage` …).
- Headers spell `ngui::` out. `.cpp` files may say `using namespace ngui;` after the includes.
- CapitalBe's own headers are included with the package prefix, `#include <capitalbe/fixed.hpp>`
  (CONVENTION.md, section 3). `<capitalbe/port_support.hpp>` brings NewGUI's `int32`, `uint32` …
  into `capitalbe_app`, the enum `Status` for Haiku's `status_t` codes (`B_OK` → `Status::ok`,
  `B_ERROR` → `Status::error`, `B_BAD_VALUE` → `Status::bad_value`) and the string helpers.
- **To find NewGUI's name for a Haiku constant, grep its Haiku name in
  `external/NewGUI/include/ngui`**: the headers document it, e.g.
  `kControlOn /*!< B_CONTROL_ON */`, `keys::kEnter /*!< B_ENTER */`,
  `BOrientation::Horizontal /*!< B_HORIZONTAL */`.

### Strings, containers, files, time (app code on std::)

| Haiku | Port |
|---|---|
| `BString` | `std::string`. `const char*` parameters may stay; getters return `const char*` via `c_str()` or `std::string`. |
| `BString::SetToFormat()`, `<<` | `Format("%d", …)` (PortSupport) or `std::to_string` / `+=` |
| `ReplaceAll`, `RemoveAll`, `RemoveFirst`, `ToLower`, `ICompare`, `CountChars`, `Trim` | free functions in `port_support.hpp` |
| `BObjectList<T>` (owning; `ObjectList.h` is removed) | `std::vector<std::unique_ptr<T>>` |
| `BObjectList<T>(n, false)`, `BList` (non-owning) | `std::vector<T*>` |
| `DStringList` (removed) | `std::vector<std::string>` |
| `BPath`, `entry_ref`, `BEntry` | `std::filesystem::path` |
| `BFile`, `TextFile` (removed) | `std::ifstream`/`std::ofstream` (binary), or `FILE*` |
| `find_directory(B_USER_SETTINGS_DIRECTORY)` | `user_settings_directory()` (preferences.hpp) |
| `BDate`, `BDateTime`, `BTime` | `time_t` and `struct tm` (`localtime`/`mktime`), as TimeSupport does |
| `real_time_clock()` | `time(NULL)`; `real_time_clock_usecs()` is in PortSupport |
| `BLocker` | `ngui::BLocker` (or `std::mutex`) |
| `debugger()` / `ShowBug()` | `show_bug()` (it shows an alert) |

### Geometry and colors

- `BRect`/`BPoint`/`BSize`/`rgb_color` → `gfx::Rect`/`gfx::Point`/`gfx::Size`/`gfx::Color`.
- **`gfx::Rect` is half-open** `{x0, y0, x1, y1}` (members `x0 y0 x1 y1`, `Width()`,
  `Height()`): `BRect(0, 0, 99, 19)` is `gfx::Rect{0, 0, 100, 20}`. Check every `+ 1`,
  `- 1`, `right--` … of the original.
- `gfx::Color` has float components in [0, 1]; `gfx::Color::FromRgba8(r, g, b)`.
- `ui_color(B_X_COLOR)` → `ui_color(BColorWhich::X)` (preferences.hpp, from `Palette::Current()`);
  `tint_color()` → `TintColor()`, `B_DARKEN_1_TINT` → `kDarken1Tint` (`<ngui/Palette.h>`);
  `B_FAILURE_COLOR` → `failure_color()` (preferences.hpp); `rgb_color::IsDark()` → `is_dark()`.
- `SetViewColor(B_TRANSPARENT_COLOR)` and other view-color tricks: drop or use `SetViewUIColor()`.

### Ownership (NewGUI's biggest difference)

- Views: `AddChild(std::unique_ptr<BView>)` returns the raw pointer. Haiku's
  `fButton = new BButton(…); …Add(fButton)` becomes
  `auto button = std::make_unique<BButton>(…); fButton = button.get(); …Add(std::move(button))`.
  Members stay raw (non-owning) pointers.
- A view that goes into a layout through a layout item (`CreateLabelLayoutItem()`,
  `CreateTextViewLayoutItem()`, `CreateMenuBarLayoutItem()`) is handed over with
  `item->TakeView(std::move(control))`.
- `be_app` does not exist: `AppMessenger()` (`<ngui/Application.h>`) reaches the application.
- Layout builders: `BLayoutBuilder::Group<>(this, BOrientation::Vertical).Add(std::move(view))…`;
  `B_USE_DEFAULT_SPACING` etc.: grep the Haiku name in `LayoutBuilder.h`/`InterfaceDefs.h`.
- Messages: `BMessage` by value. Controls, menu items and invokers take
  `std::unique_ptr<BMessage>` (`std::make_unique<BMessage>(m_foo)`).
- Lists own their items: `BListView::AddItem(std::unique_ptr<BListItem>)`,
  `RemoveItem()` returns the `unique_ptr` (drop it to delete). `BColumnListView::AddRow(std::unique_ptr<BRow>)`,
  `BRow::SetField(std::unique_ptr<BField>, column)`.
- Menus: `AddItem(std::unique_ptr<BMenuItem>)`; `BMenuItem(std::unique_ptr<BMenu>)` for submenus.
- **Windows belong to their thread** (NewGUI CONVENTIONS G3). Instead of
  `(new FooWindow(…))->Show()`:
  ```cpp
  auto window = std::make_unique<FooWindow>(…);
  window->Show();
  std::ignore = BLooper::Run(std::move(window));  // returns a BMessenger
  ```
  There is no `delete this`, no `Lock()`/`LockLooper()` from another thread; a window
  quits with `Quit()` on its own thread or `kQuitRequested` through its messenger.
  Talk to other windows only through `BMessenger::SendMessage()`. A window whose
  constructor took the window or handler to report to (`TransferWindow(BWindow* target)`,
  `PrefWindow(BRect, BWindow* parent)`) takes a `ngui::BMessenger` instead. MainWindow shows
  the other windows with `show_centered(std::make_unique<FooWindow>(…), Frame())`.

### Messages

- `BMessage::FindX()` returns `std::expected<T, ngui::Error>`:
  `int32 v; if (msg->FindInt32("x", &v) == B_OK)` →
  `if (auto v = msg->FindInt32("x"); v.has_value()) … *v`. `GetX(name, default)` exists for
  every type. `FindString()` returns `std::string_view` (copy it into a `std::string` if it
  must outlive the message).
- `AddX()` returns `std::expected<void, Error>`: write `std::ignore = msg.AddInt32(…);` where
  the result does not matter (CONVENTION.md: discarded results with `std::ignore`).
- `B_QUIT_REQUESTED` → `kQuitRequested`; other `B_…` message codes: grep in `AppDefs.h`.
- Haiku's `'abcd'` message constants become `inline constexpr std::uint32_t` constants made with
  `ngui::FourCharCode("abcd")`, named like other constants (`m_select_account`); the same four
  characters keep messages and stored values compatible.

### Alerts and pop-up menus are asynchronous

`BAlert::Go()` and `BPopUpMenu::Go()` return at once (NewGUI decision "Go() is asynchronous").
- An alert that only informs: `ShowAlert(title, text)` (cb_locale.hpp).
- An alert whose answer matters: give it a `BInvoker` with a message to the window
  (`std::make_unique<BInvoker>(std::make_unique<BMessage>(M_X), BMessenger(this))`);
  the index of the button arrives in the field `"which"`. Move the code after `Go()` into
  the handler of that message.
- `BPopUpMenu::Go(std::move(menu), screenPoint, {.autoInvoke = true})`: the items send their
  own messages.

### Observers (notifier.hpp)

The original called `HandleNotify()` of views from the thread of whoever changed the data
and locked their window from outside. NewGUI forbids that. An observer that lives in a
window calls `set_notify_target(this)` (in `AttachedToWindow()`, or in the window's
constructor for a window); notifications then arrive as `m_observer_notify` messages, and
the handler's `MessageReceived()` starts with

```cpp
if (dispatch_notification(message)) {
  return;
}
```

which calls `handle_notify()` on the window's own thread.

Because the notification arrives later, it must not carry pointers to objects that may be
gone by then. Accounts stay alive (see below). Transactions are not sent as `"item"` any
more: `watch_transaction | watch_create` and `| watch_change` carry `"accountid"` and `"id"`
(int32), and the observer reads the transaction with
`database().get_transaction(id, accountid, data)`. `Window()->Lock()/Unlock()`
around the body of `handle_notify()` is removed. Pointers in a notification (accounts) stay
valid: the Database keeps removed accounts alive until it is destroyed.

### Drawing

- `Draw(BRect update)` → `void Draw(DrawContext& context) override`; draw into
  `context.canvas` (`FillRect(rect, gfx::Paint{color})`, `StrokeRect`, `DrawLines` …) in the
  view's coordinates (`Bounds()`).
- Text: `Look().DrawLabel(context, text, base, flags, gfx::Point{x, baseline}, &color)` or
  `Look().DrawLabel(context, text, rect, base, flags, alignment, &color)`; measure with
  `StringWidth()` and `GetFontHeight()`.
- `BListItem::DrawItem(BView* owner, BRect frame, bool complete)` →
  `DrawItem(BView* owner, DrawContext& context, gfx::Rect frame, const gfx::Color& textColor, bool complete)`;
  `Update(BView*, const BFont*)` → `Update(BView* owner, const TextSystem& text, const BFont* font)`.
  Check the exact signatures in `ListItem.h`.
- There is no `SetHighColor()`/`SetLowColor()` drawing state: pass colors to each call.

### Locale and translations

- `B_TRANSLATE()` and `B_TRANSLATION_CONTEXT` stay (`<ngui/Catalog.h>`); the catalogs become
  gettext files (`locales/po/*.po`, converted from the catkeys).
- `BNumberFormat` (`Format()`, `Parse()`, `DecimalSeparator()`, `GroupingSeparator()`) and
  `BDateFormat::Format(time, style)` exist. Monetary formatting and date parsing do not:
  see `format_monetary()` and `parse_short_date()` in cb_locale.hpp.

### Things without a NewGUI equivalent

| Haiku | Port |
|---|---|
| `BAboutWindow` | a `BAlert` with the text (NewGUI's decision: no app parts) |
| `BScreen` | `CenterOnScreen()` of the window, or leave the frame as it is |
| `BRoster::Launch()`, `BUrl::OpenWithPreferredApplication()` | `open_url()` (port_support.hpp, `xdg-open`/`open`/`ShellExecute`) |
| `BResources`, `BAppFileInfo`, `BTranslationUtils::GetBitmap()` from resources | SVG/PNG files from `data/` beside the executable, or `BIconUtils` |
| `BCalendarView` (Haiku's private shared kit) | `CalendarView` in the app (port of Haiku's, MIT) |
| `BRecentFilesList` | an own list in the settings |
| private headers (`private/interface`, `private/shared`) | NewGUI's public API, or own code |

## Gaps found in NewGUI

Collected while porting; candidates for NewGUI pull requests.

1. ~~**Test kit without NewGUI's tests**~~ — closed in NewGUI #233: `NGUI_BUILD_TESTKIT` builds
   the test kit alone; CapitalBe uses it and no longer registers NewGUI's tests.
2. **No install/export rules**: applications must add NewGUI as a subdirectory (and copy its
   vcpkg dependencies and overlay ports into their own manifest).
3. **`BNumberFormat::FormatMonetary()`** (currency with the locale's symbol and position) is
   missing.
4. **`BDateFormat::Parse()`** (and the date pattern, `GetDateFormat()`) is missing.
5. **`B_FAILURE_COLOR`**: `BColorWhich` has `Success` but no `Failure`.
6. **Opening a URL or a file with the system's application** (`BUrl::OpenWithPreferredApplication()`,
   `BRoster::Launch()` for documents) is missing.
7. **Drawing a plain string in a custom view** needs `Look().DrawLabel()`; NewGUI's own helper
   (`detail::ViewText`) is internal.
8. **`gfx::Color` has no brightness/`IsDark()`** (only `Palette::IsDark()`).
9. ~~`BWindow::AddShortcut()` is missing~~ — wrong: it exists (`Window.h`); MainWindow uses it.
10. **`BRecentFilesList`** (Haiku's recent documents menu) is missing; MainWindow keeps an own
    "Open recent" submenu in the preferences.
11. **File attributes** (Haiku kept window frame, selected account and the "already open" lock
    as attributes of the ledger): no portable equivalent; the port uses the preferences and a
    `<ledger>.lock` file. Not necessarily a NewGUI task.
12. **`BDateFormat`** has no `GetMonthName()`, `GetDayName()`, `GetStartOfWeek()` (CalendarView
    reads them from `std::locale` and glibc).
13. **`icon_size` / `B_MINI_ICON`** and `ComposeIconSize()` are missing (IconMenuItem defines its own).
14. **`B_UTF8_ELLIPSIS`** is missing (port_support.hpp defines it).
15. **The executable's path** is only available through a `BApplication`
    (`detail::ExecutablePath()` is internal).
16. **`B_CLOSE_ON_ESCAPE`** and `mouse_mode()` are missing (CalendarMenuWindow closes when it
    loses activation).
17. **The preferred handler does not follow the focus view**: `BMessenger(nullptr, window)`
    reaches the window, not the focus view as in Haiku.
18. **Key events reach common filters with the window as target**, also while a menu of the
    window tracks; key filters of a view must check `CurrentFocus()` and open menus themselves.
19. **`BWindow::Show()` is not virtual.**
20. **No offscreen drawing of views into a `BBitmap`** (a documented NewGUI "no"); button icons
    are drawn in `Draw()` instead.
21. **Layout items of a `BTextControl`'s parts** (`CreateTextViewLayoutItem()`) need an explicit
    `TakeView()` before they go into a layout; Haiku adopted the view implicitly. Documented, but
    easy to miss.
22. **Mouse buttons**: no public `B_PRIMARY_MOUSE_BUTTON`/`B_SECONDARY_MOUSE_BUTTON` (NewGUI's
    sources define them privately).
23. **`BStringView` has no text color** (`SetHighColor()`/`SetHighUIColor()`); SplitView draws its
    total in a small subclass.
24. **`Canvas` has no single `StrokeLine(p0, p1, paint)`** for Haiku's one-pixel lines.
25. **Drawing text in another font** needs a copy of the `DrawContext` with another `font`
    (extends gap 7).
26. **The bundled fonts lack ≦ ≧ ＝** (U+2266, U+2267, U+FF1D), which FilterView's amount
    comparison shows; with `FontTextSystem::CreateBundled()` (the tests) they are missing glyphs,
    in the app the system's fonts fill in.
27. ~~**Reproducible builds as a subproject**~~ — closed in NewGUI #248: with debug information,
   the objects recorded NewGUI's build directory (the compilation directory, generated sources)
   and vcpkg's headers, which lie outside NewGUI's sources when an application adds it with
   `add_subdirectory()`. NewGUI maps them now, and its reproducibility check builds with debug
   information beside the sources.
28. ~~**A Release build of the SDL3 platform warns with GCC 13**~~ — closed in NewGUI #267: at
   `-O3`, `SdlPlatform.cpp` got `-Wfree-nonheap-object` from `new_allocator.h`, a false positive
   of GCC. `OnMain()` ran `SdlWindow::ReadShownFrame()` through a `std::packaged_task`, which
   destroys the moved-from `std::expected<ShownFrame, Error>`; GCC read the `delete` of its empty
   `std::vector` as one of an object not on the heap. `OnMain()` sets the result through a
   `std::promise` now, with the same behavior.
29. **`End()` on the outermost layout builder** (`BLayoutBuilder::Group<>(...)....End()`, Haiku's
   usual last line) binds a reference to its null parent: undefined behavior, as in Haiku, which
   UBSan reports (preset `asan`). CapitalBe's builders stop before that `End()`; NewGUI could make
   `End()` of a builder without parent ill-formed, or harmless.
30. **A UBSan build of an application does not link NewGUI's Skia backend**: Skia has no RTTI,
   and UBSan's vptr check needs the type information of `SkCanvas` and `GrDirectContext`. NewGUI
   turns the check off for `ngui_skia` in its own fuzz build only (`NGUI_FUZZING`); CapitalBe adds
   `-fno-sanitize=vptr` for NewGUI in the presets `asan` and `fuzz` (`CMakeLists.txt`).
