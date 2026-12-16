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
g++ -std=c++23 -Wall -Wextra -fsyntax-only -Icapitalbe -Iexternal/NewGUI/libngui \
    -Ibuild/dev/external/NewGUI/libngui -Ibuild/dev/vcpkg_installed/x64-linux/include \
    capitalbe/capitalbe/fixed.cpp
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

- NewGUI follows the names of the template cmake-canonical (its ADR-134): no `B` prefix,
  functions and constants in `lower_case`, and namespaces by subject below `ngui`. `#include
  <Window.h>` of Haiku becomes `#include <libngui/window.hpp>`, `<Button.h>` becomes
  `<libngui/widgets/button.hpp>`; `BWindow` is `ngui::Window`, `BButton` is
  `ngui::widgets::Button`, `MessageReceived()` is `message_received()`.
- **To find NewGUI's name for a Haiku name, look it up in NewGUI's table of names**,
  `external/NewGUI/docs/naming/api-names.json` (every public name, old and new, and the new
  path of every header) or `api-names.md` beside it (the names the rules cannot give, such as
  `BStringView` → `widgets::Label`, `BTextControl` → `widgets::TextField`, `BBox` →
  `widgets::GroupBox`). The "old" names there are NewGUI's names of the port phase, which were
  Haiku's without the `B_` of constants (`kControlOn` for `B_CONTROL_ON`, now
  `widgets::control_on`); the headers name the Haiku constant in their comments.
- Headers spell `ngui::` out. `.cpp` files may say `using namespace ngui;` after the includes
  and then write `widgets::Button`, `layout::Orientation::horizontal`.
- CapitalBe's own headers are included with the package prefix, `#include <capitalbe/fixed.hpp>`
  (CONVENTION.md, section 3). Haiku's `int32`, `uint32` … are the standard's `std::int32_t`,
  `std::uint32_t` …. `<capitalbe/port_support.hpp>` brings the enum `Status` for Haiku's
  `status_t` codes (`B_OK` → `Status::ok`, `B_ERROR` → `Status::error`, `B_BAD_VALUE` →
  `Status::bad_value`) and the string helpers.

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
| `BLocker` | `ngui::Locker` (or `std::mutex`) |
| `debugger()` / `ShowBug()` | `show_bug()` (it shows an alert) |

### Geometry and colors

- `BRect`/`BPoint`/`BSize`/`rgb_color` → `gfx::Rect`/`gfx::Point`/`gfx::Size`/`gfx::Color`.
- **`gfx::Rect` is half-open** `{x0, y0, x1, y1}` (members `x0 y0 x1 y1`, `width()`,
  `height()`): `BRect(0, 0, 99, 19)` is `gfx::Rect{0, 0, 100, 20}`. Check every `+ 1`,
  `- 1`, `right--` … of the original. `gfx::Rect`, `Point`, `Size` and `Color` have
  constructors: initialize them by position (`gfx::Point{x, y}`), not with designated
  initializers.
- `gfx::Color` has float components in [0, 1]; `gfx::Color::from_rgba8(r, g, b)`.
- `ui_color(B_X_COLOR)` → `ui_color(look::ColorRole::x)` (preferences.hpp, from
  `look::Palette::current()`); `tint_color()` → `look::tint_color()`, `B_DARKEN_1_TINT` →
  `look::darken1_tint` (`<libngui/look/palette.hpp>`); `B_FAILURE_COLOR` → `failure_color()`
  (preferences.hpp, `look::ColorRole::failure`); `rgb_color::IsDark()` → `is_dark()`.
- `SetViewColor(B_TRANSPARENT_COLOR)` and other view-color tricks: drop or use
  `set_view_color(look::ColorRole)`.

### Ownership (NewGUI's biggest difference)

- Views: `add_child(std::unique_ptr<View>)` returns the raw pointer. Haiku's
  `fButton = new BButton(…); …Add(fButton)` becomes
  `auto button = std::make_unique<widgets::Button>(…); button_ = button.get(); …add(std::move(button))`.
  Members stay raw (non-owning) pointers.
- A view that goes into a layout through a layout item (`create_label_layout_item()`,
  `create_text_view_layout_item()`, `create_menu_bar_layout_item()`) is handed over with
  `item->take_view(std::move(control))`.
- `be_app` does not exist: `app_messenger()` (`<libngui/application.hpp>`) reaches the
  application.
- Layout builders: `layout::builder::Group<>(this, layout::Orientation::vertical).add(std::move(view))…`;
  `B_USE_DEFAULT_SPACING` etc.: look the Haiku name up in `layout/layout_builder.hpp` and
  `interface_defs.hpp`.
- Messages: `Message` by value. Controls, menu items and invokers take
  `std::unique_ptr<Message>` (`std::make_unique<Message>(m_foo)`).
- Lists own their items: `widgets::ListView::add_item(std::unique_ptr<widgets::ListItem>)`,
  `remove_item()` returns the `unique_ptr` (drop it to delete).
  `widgets::ColumnListView::add_row(std::unique_ptr<widgets::Row>)`,
  `widgets::Row::set_field(std::unique_ptr<widgets::Field>, column)`.
- Menus: `add_item(std::unique_ptr<widgets::MenuItem>)`;
  `widgets::MenuItem(std::unique_ptr<widgets::Menu>)` for submenus.
- **Windows belong to their thread** (NewGUI's CONVENTION.md, section N2.4). Instead of
  `(new FooWindow(…))->Show()`:
  ```cpp
  auto window = std::make_unique<FooWindow>(…);
  window->show();
  std::ignore = Looper::run(std::move(window));  // returns a Messenger
  ```
  There is no `delete this`, no `lock()` of a window from another thread; a window
  quits with `quit()` on its own thread or `msg_quit_requested` through its messenger.
  Talk to other windows only through `Messenger::send_message()`. A window whose
  constructor took the window or handler to report to (`TransferWindow(BWindow* target)`,
  `PrefWindow(BRect, BWindow* parent)`) takes an `ngui::Messenger` instead. MainWindow shows
  the other windows with `show_centered(std::make_unique<FooWindow>(…), frame())`.

### Messages

- Haiku's `BMessage::FindX()` is `Message::find_x()`, which returns
  `std::expected<T, ngui::Error>`: `int32 v; if (msg->FindInt32("x", &v) == B_OK)` →
  `if (auto v = msg->find_int32("x"); v.has_value()) … *v`. `get_x(name, default)` exists for
  every type. `find_string()` returns `std::string_view` (copy it into a `std::string` if it
  must outlive the message).
- `add_x()` returns `std::expected<void, Error>`: write `std::ignore = msg.add_int32(…);` where
  the result does not matter (CONVENTION.md: discarded results with `std::ignore`).
- `B_QUIT_REQUESTED` → `msg_quit_requested`; other `B_…` message codes: look them up in
  `app_defs.hpp` (`msg_` and the name in `lower_case`).
- Haiku's `'abcd'` message constants become `inline constexpr std::uint32_t` constants made with
  `ngui::four_char_code("abcd")`, named like other constants (`m_select_account`); the same four
  characters keep messages and stored values compatible.

### Alerts and pop-up menus are asynchronous

`widgets::Alert::go()` and `widgets::PopUpMenu::go()` return at once (NewGUI's ADR-059, "go()
is asynchronous"), unlike Haiku's `Go()`.
- An alert that only informs: `show_alert(title, text)` (cb_locale.hpp).
- An alert whose answer matters: give it an `Invoker` with a message to the window
  (`std::make_unique<Invoker>(std::make_unique<Message>(m_x), Messenger(this))`);
  the index of the button arrives in the field `"which"`. Move the code after Haiku's `Go()`
  into the handler of that message.
- `widgets::PopUpMenu::go(std::move(menu), screen_point, {.auto_invoke = true})`: the items send
  their own messages.

### Observers (notifier.hpp)

The original called `HandleNotify()` of views from the thread of whoever changed the data
and locked their window from outside. NewGUI forbids that. An observer that lives in a
window calls `set_notify_target(this)` (in `attached_to_window()`, or in the window's
constructor for a window); notifications then arrive as `m_observer_notify` messages, and
the handler's `message_received()` starts with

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
`database().get_transaction(id, accountid, data)`. Haiku's `Window()->Lock()/Unlock()`
around the body of `handle_notify()` is removed. Pointers in a notification (accounts) stay
valid: the Database keeps removed accounts alive until it is destroyed.

### Drawing

- `Draw(BRect update)` → `void draw(look::DrawContext& context) override`; draw into
  `context.canvas` (`fill_rect(rect, gfx::Paint{.color = color})`, `stroke_rect`, `draw_lines`
  …) in the view's coordinates (`bounds()`).
- Text: `look().draw_label(context, text, base, flags, gfx::Point{x, baseline}, &color)` or
  `look().draw_label(context, text, rect, base, flags, alignment, &color)`; measure with
  `string_width()` and `get_font_height()`.
- `BListItem::DrawItem(BView* owner, BRect frame, bool complete)` →
  `draw_item(View* owner, look::DrawContext& context, gfx::Rect frame, const gfx::Color& text_color, bool complete)`;
  `Update(BView*, const BFont*)` → `update(View* owner, const text::TextSystem& text, const text::Font* font)`.
  Check the exact signatures in `widgets/list_item.hpp`.
- There is no `SetHighColor()`/`SetLowColor()` drawing state: pass colors to each call.

### Locale and translations

- `B_TRANSLATE()` is `LIBNGUI_TRANSLATE()` (`<libngui/locale/catalog.hpp>`), and so on for
  its kin (`LIBNGUI_TRANSLATE_CONTEXT()` …). Instead of Haiku's macro
  `B_TRANSLATION_CONTEXT`, a file that translates declares the constant the macros read:
  `constexpr const char* translation_context = "MainWindow";`. The catalogs become gettext
  files (`locales/po/*.po`, converted from the catkeys).
- `locale::NumberFormat` (`format()`, `parse()`, `decimal_separator()`,
  `grouping_separator()`) and `locale::DateFormat::format(time, style)` exist. Monetary
  formatting and date parsing do not: see `format_monetary()` and `parse_short_date()` in
  cb_locale.hpp.

### Things without a NewGUI equivalent

| Haiku | Port |
|---|---|
| `BAboutWindow` | a `widgets::Alert` with the text (NewGUI's decision: no app parts) |
| `BScreen` | `center_on_screen()` of the window, or leave the frame as it is |
| `BRoster::Launch()`, `BUrl::OpenWithPreferredApplication()` | `open_url()` (port_support.hpp, `xdg-open`/`open`/`ShellExecute`) |
| `BResources`, `BAppFileInfo`, `BTranslationUtils::GetBitmap()` from resources | SVG/PNG files from `data/` beside the executable, or `gfx::IconUtils` |
| `BCalendarView` (Haiku's private shared kit) | `CalendarView` in the app (port of Haiku's, MIT) |
| `BRecentFilesList` | an own list in the settings |
| private headers (`private/interface`, `private/shared`) | NewGUI's public API, or own code |

## Gaps found in NewGUI

Collected while porting; candidates for NewGUI pull requests.

1. ~~**Test kit without NewGUI's tests**~~ — closed in NewGUI #233: `NGUI_BUILD_TESTKIT` (now `LIBNGUI_BUILD_TESTKIT`) builds
   the test kit alone; CapitalBe uses it and no longer registers NewGUI's tests.
2. **No install/export rules** — partly closed with NewGUI's move to the P1204R0 layout
   (NewGUI #352): it installs and exports its libraries and headers
   (`find_package(libngui CONFIG)`), but not Haiku's icons (`libngui/data/icons/haiku/svg`)
   that `gfx::IconUtils::get_system_icon()` reads and CapitalBe ships, so CapitalBe still adds
   NewGUI as a subdirectory. Applications still copy its vcpkg dependencies into their own
   manifest; the overlay ports they name in place (`external/NewGUI/vcpkg-ports`).
3. **Haiku's `BNumberFormat::FormatMonetary()`** (currency with the locale's symbol and position) is
   missing from `locale::NumberFormat`.
4. **Haiku's `BDateFormat::Parse()`** (and the date pattern, `GetDateFormat()`) is missing from
   `locale::DateFormat`.
5. ~~**`B_FAILURE_COLOR`**: `BColorWhich` has `Success` but no `Failure`~~ — wrong: it has
   (`look::ColorRole::failure`), which `failure_color()` (preferences.hpp) returns.
6. **Opening a URL or a file with the system's application** (`BUrl::OpenWithPreferredApplication()`,
   `BRoster::Launch()` for documents) is missing.
7. **Drawing a plain string in a custom view** needs `look().draw_label()`; NewGUI's own helper
   (`private/view_text.hpp`) is internal.
8. **`gfx::Color` has no brightness/`is_dark()`** (only `look::Palette::is_dark()`).
9. ~~`BWindow::AddShortcut()` is missing~~ — wrong: it exists (`Window::add_shortcut()`,
   `window.hpp`); MainWindow uses it.
10. **`BRecentFilesList`** (Haiku's recent documents menu) is missing; MainWindow keeps an own
    "Open recent" submenu in the preferences.
11. **File attributes** (Haiku kept window frame, selected account and the "already open" lock
    as attributes of the ledger): no portable equivalent; the port uses the preferences and a
    `<ledger>.lock` file. Not necessarily a NewGUI task.
12. **`locale::DateFormat`** has no `GetMonthName()`, `GetDayName()`, `GetStartOfWeek()` of Haiku (CalendarView
    reads them from `std::locale` and glibc).
13. **`icon_size` / `B_MINI_ICON`** and `ComposeIconSize()` are missing (IconMenuItem defines its own).
14. **`B_UTF8_ELLIPSIS`** is missing (port_support.hpp defines it).
15. **The executable's path** is only available through an `Application`
    (`executable_path()` of `private/process_info.hpp` is internal).
16. **`B_CLOSE_ON_ESCAPE`** and `mouse_mode()` are missing (CalendarMenuWindow closes when it
    loses activation).
17. **The preferred handler does not follow the focus view**: `Messenger(nullptr, window)`
    reaches the window, not the focus view as in Haiku.
18. **Key events reach common filters with the window as target**, also while a menu of the
    window tracks; key filters of a view must check `current_focus()` and open menus themselves.
19. **`Window::show()` is not virtual.**
20. **No offscreen drawing of views into a `gfx::Bitmap`** (a documented NewGUI "no"); button icons
    are drawn in `draw()` instead.
21. **Layout items of a `widgets::TextField`'s parts** (`create_text_view_layout_item()`) need an explicit
    `take_view()` before they go into a layout; Haiku adopted the view implicitly. Documented, but
    easy to miss.
22. **Mouse buttons**: no public `B_PRIMARY_MOUSE_BUTTON`/`B_SECONDARY_MOUSE_BUTTON` (NewGUI's
    sources define them privately).
23. **`widgets::Label` has no text color** (Haiku's `SetHighColor()`/`SetHighUIColor()`); SplitView draws its
    total in a small subclass.
24. **`gfx::Canvas` has no single `stroke_line(p0, p1, paint)`** for Haiku's one-pixel lines.
25. **Drawing text in another font** needs a copy of the `DrawContext` with another `font`
    (extends gap 7).
26. **The bundled fonts lack ≦ ≧ ＝** (U+2266, U+2267, U+FF1D), which FilterView's amount
    comparison shows; with `text::FontTextSystem::create_bundled()` (the tests) they are missing glyphs,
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
29. **`end()` on the outermost layout builder** (`layout::builder::Group<>(...)....end()`, Haiku's
   usual last line `End()`) binds a reference to its null parent: undefined behavior, as in Haiku, which
   UBSan reports (preset `asan`). CapitalBe's builders stop before that `end()`; NewGUI could make
   `end()` of a builder without parent ill-formed, or harmless.
30. **A UBSan build of an application does not link NewGUI's Skia backend**: Skia has no RTTI,
   and UBSan's vptr check needs the type information of `SkCanvas` and `GrDirectContext`. NewGUI
   turns the check off for `libngui_skia` in its own fuzz build only (`LIBNGUI_FUZZING`); CapitalBe adds
   `-fno-sanitize=vptr` for NewGUI in the presets `asan` and `fuzz` (`CMakeLists.txt`).
