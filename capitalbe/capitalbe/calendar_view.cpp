/*
 * Copyright 2007-2011, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *      Julun <host.haiku@gmx.de>
 *
 * Ported from Haiku: src/kits/shared/CalendarView.cpp (commit b1d497bb69).
 */

#include <capitalbe/calendar_view.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/Clock.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Error.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Message.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <algorithm>
#include <chrono>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <expected>
#include <iomanip>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>

#if defined(__GLIBC__)
#include <langinfo.h>
// POSIX declares newlocale(), uselocale() and freelocale() in <locale.h>;
// <clocale> is only C's part of it.
#include <locale.h>  // NOLINT(modernize-deprecated-headers)
#endif

using namespace ngui;
using namespace std::chrono;

namespace capitalbe_app {

namespace {

// A row, column or day as an index of the std::arrays.
constexpr std::size_t index(int32 value) {
  return static_cast<std::size_t>(value);
}

// The number of day name styles _PopulateDayNames() knows (Haiku:
// B_DATE_FORMAT_STYLE_COUNT).
const int32 day_name_style_count = 3;

float view_font_height(const BView* view) {
  if (view == nullptr) {
    return 0.0;
  }

  FontHeight fheight{};
  view->GetFontHeight(&fheight);
  return ceilf(fheight.ascent + fheight.descent + fheight.leading);
}

// BDate's arithmetic on std::chrono's dates.

year_month_day local_date(time_t time) {
  struct tm local = {};
#if defined(_WIN32)
  localtime_s(&local, &time);
#else
  localtime_r(&time, &local);
#endif
  return year{local.tm_year + 1900} /
         month{static_cast<unsigned>(local.tm_mon + 1)} /
         day{static_cast<unsigned>(local.tm_mday)};
}

year_month_day current_date() { return local_date(time(nullptr)); }

int32 days_in_month(const year_month_day& date) {
  return static_cast<int32>(
      static_cast<unsigned>((date.year() / date.month() / last).day()));
}

// 1 Monday ... 7 Sunday, as BDate::DayOfWeek()
int32 day_of_week(const year_month_day& date) {
  return static_cast<int32>(weekday{sys_days{date}}.iso_encoding());
}

// The ISO 8601 week, as BDate::WeekNumber()
int32 week_number(const year_month_day& date) {
  const sys_days day{date};
  const sys_days thursday = day + days{4 - day_of_week(date)};
  const sys_days first_of_year{year_month_day{thursday}.year() / January / 1};
  return static_cast<int32>(((thursday - first_of_year).count() / 7) + 1);
}

// As BDate::AddMonths(): the day stays within the new month.
year_month_day add_months(const year_month_day& date, int32 count) {
  const year_month_day first = date.year() / date.month() / 1 + months{count};
  const unsigned day_of_month =
      std::min(static_cast<unsigned>(date.day()),
               static_cast<unsigned>(days_in_month(first)));
  return first.year() / first.month() / day{day_of_month};
}

year_month_day add_days(const year_month_day& date, int32 count) {
  return year_month_day{sys_days{date} + days{count}};
}

year_month_day make_date(int32 year, int32 month, int32 day) {
  return std::chrono::year{year} /
         std::chrono::month{static_cast<unsigned>(month)} /
         std::chrono::day{static_cast<unsigned>(day)};
}

// The user's locale for names, the classic one if the environment names
// none that the C++ library knows.
std::locale user_locale() {
  try {
    return std::locale("");
  } catch (const std::runtime_error&) {
    return std::locale::classic();
  }
}

std::string format_time(const struct tm& time, const char* format) {
  std::ostringstream stream;
  stream.imbue(user_locale());
  stream << std::put_time(&time, format);
  return stream.str();
}

// The first character of a UTF-8 string.
std::string first_character(const std::string& string) {
  if (string.empty()) {
    return string;
  }
  std::size_t length = 1;
  while (length < string.size() &&
         (static_cast<unsigned char>(string[length]) & 0xc0) == 0x80) {
    length++;
  }
  return string.substr(0, length);
}

}  // namespace

// #pragma mark -

CalendarView::CalendarView(gfx::Rect frame, const char* name,
                           BResizingMode resize_mask, BViewFlags flags)
    : BView(frame, name != nullptr ? name : "", resize_mask, flags),

      selection_message_(nullptr),
      date_(),
      current_date_(current_date()),
      start_of_week_(1),
      day_name_header_visible_(true),
      week_number_header_visible_(true) {
  init_object();
}

CalendarView::CalendarView(const char* name, BViewFlags flags)
    : BView(name != nullptr ? name : "", flags),

      selection_message_(nullptr),
      date_(),
      current_date_(current_date()),
      start_of_week_(1),
      day_name_header_visible_(true),
      week_number_header_visible_(true) {
  init_object();
}

CalendarView::~CalendarView() { set_selection_message(nullptr); }

void CalendarView::AttachedToWindow() {
  BView::AttachedToWindow();

  if (!Messenger().IsValid()) {
    SetTarget(Window(), nullptr);
  }

  SetViewUIColor(BColorWhich::ListBackground);
}

void CalendarView::FrameResized(float /*width*/, float /*height*/) {
  setup_day_names();
  Invalidate();
}

void CalendarView::Draw(DrawContext& context) {
  // NewGUI port: Haiku drew only the days whose focus, selection or
  // highlight changed; NewGUI records the view whole.
  draw_days(context);
  draw_day_header(context);
  draw_week_header(context);

  const gfx::Color background =
      context.palette.Get(BColorWhich::PanelBackground);
  context.canvas.StrokeRect(
      Bounds(), gfx::Paint{.color = TintColor(background, kDarken3Tint)});
}

void CalendarView::draw_day(DrawContext& context, gfx::Rect frame,
                            const char* text, bool is_selected, bool is_enabled,
                            bool focus, bool highlight) {
  draw_item(context, frame, text, is_selected, is_enabled, focus, highlight);
}

void CalendarView::draw_day_name(DrawContext& context, gfx::Rect frame,
                                 const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  draw_item(context, frame.InsetByCopy(-1.0, -1.0), text, true);
}

void CalendarView::draw_week_number(DrawContext& context, gfx::Rect frame,
                                    const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  draw_item(context, frame.InsetByCopy(-1.0, -1.0), text, true);
}

uint32 CalendarView::selection_command() const {
  if (selection_message() != nullptr) {
    return selection_message()->what;
  }

  return 0;
}

BMessage* CalendarView::selection_message() const {
  return selection_message_.get();
}

void CalendarView::set_selection_message(std::unique_ptr<BMessage> message) {
  selection_message_ = std::move(message);
}

uint32 CalendarView::invocation_command() const { return BInvoker::Command(); }

BMessage* CalendarView::invocation_message() const {
  return BInvoker::Message();
}

void CalendarView::set_invocation_message(std::unique_ptr<BMessage> message) {
  BInvoker::SetMessage(std::move(message));
}

void CalendarView::MakeFocus(bool state) {
  if (IsFocus() == state) {
    return;
  }

  BView::MakeFocus(state);
  Invalidate();
}

std::expected<void, Error> CalendarView::Invoke(const BMessage* message) {
  // NewGUI port: no observers (Haiku's InvokeKind() and SendNotices())
  if (message == nullptr) {
    message = Message();
  }
  if (message == nullptr) {
    return Failure(ErrorCode::InvalidArgument, "no message to send");
  }

  BMessage clone = *message;
  std::ignore = clone.AddPointer("source", this);
  std::ignore = clone.AddInt64("when", Clock::Default().Now().count());
  std::ignore = clone.AddMessenger("be:sender", BMessenger(this));

  std::ignore = clone.AddInt32("year", year());
  std::ignore = clone.AddInt32("month", month());
  std::ignore = clone.AddInt32("day", day());

  return BInvoker::Invoke(&clone);
}

void CalendarView::MouseDown(gfx::Point where) {
  if (!IsFocus()) {
    MakeFocus();
  }

  gfx::Rect frame = Bounds();
  const gfx::Rect first = first_calendar_item_frame();
  frame.x0 = first.x0;
  frame.y0 = first.y0;

  if (!frame.Contains(where)) {
    return;
  }

  // try to set to new day
  const Selection previous = selected_day_;
  set_new_selected_day(where);

  // on success
  if (selected_day_ != previous) {
    // update focus and selection
    focused_day_ = selected_day_;
    Invalidate();

    // notify that selection changed
    if (selection_message() != nullptr) {
      std::ignore = Invoke(selection_message());
    }
  }

  // on double click invoke
  BMessage* message =
      Window() != nullptr ? Window()->CurrentMessage() : nullptr;
  if (message != nullptr && message->GetInt32("clicks", 1) > 1) {
    std::ignore = Invoke();
  }
}

void CalendarView::KeyDown(std::string_view bytes) {
  const int32 rows = 6;
  const int32 columns = 7;

  if (bytes.empty()) {
    BView::KeyDown(bytes);
    return;
  }

  int32 row = focused_day_.row;
  int32 column = focused_day_.column;
  bool focus_changed = false;

  switch (bytes[0]) {
    case keys::kLeftArrow:
      column -= 1;
      if (column < 0) {
        column = columns - 1;
        row -= 1;
        if (row >= 0) {
          focus_changed = true;
        }
      } else {
        focus_changed = true;
      }
      break;

    case keys::kRightArrow:
      column += 1;
      if (column == columns) {
        column = 0;
        row += 1;
        if (row < rows) {
          focus_changed = true;
        }
      } else {
        focus_changed = true;
      }
      break;

    case keys::kUpArrow:
      row -= 1;
      if (row >= 0) {
        focus_changed = true;
      }
      break;

    case keys::kDownArrow:
      row += 1;
      if (row < rows) {
        focus_changed = true;
      }
      break;

    case keys::kPageUp: {
      set_ymd(add_months(date_, -1));
      std::ignore = Invoke();
      break;
    }

    case keys::kPageDown: {
      set_ymd(add_months(date_, 1));
      std::ignore = Invoke();
      break;
    }

    case keys::kEnter:
    case keys::kSpace: {
      const gfx::Point pt = rect_of_day(focused_day_).LeftTop();
      set_new_selected_day(gfx::Point{.x = pt.x + 4.0F, .y = pt.y + 4.0F});
      Invalidate();

      std::ignore = Invoke();
      break;
    }

    default:
      BView::KeyDown(bytes);
      break;
  }

  if (focus_changed) {
    focused_day_.set_to(row, column);
    Invalidate();
  }
}

void CalendarView::Pulse() { update_current_date(); }

void CalendarView::ResizeToPreferred() {
  float width = 0.0F;
  float height = 0.0F;

  GetPreferredSize(&width, &height);
  BView::ResizeTo(width, height);
}

void CalendarView::GetPreferredSize(float* width, float* height) {
  get_preferred_size(width, height);
}

gfx::Size CalendarView::MaxSize() {
  return BLayoutUtils::ComposeSize(
      ExplicitMaxSize(), gfx::Size{.w = kSizeUnlimited, .h = kSizeUnlimited});
}

gfx::Size CalendarView::MinSize() {
  float width = 0.0F;
  float height = 0.0F;
  get_preferred_size(&width, &height);
  return BLayoutUtils::ComposeSize(ExplicitMinSize(),
                                   gfx::Size{.w = width, .h = height});
}

gfx::Size CalendarView::PreferredSize() {
  return BLayoutUtils::ComposeSize(ExplicitPreferredSize(), MinSize());
}

int32 CalendarView::day() const {
  return static_cast<int32>(static_cast<unsigned>(date_.day()));
}

int32 CalendarView::year() const { return static_cast<int32>(date_.year()); }

int32 CalendarView::month() const {
  return static_cast<int32>(static_cast<unsigned>(date_.month()));
}

bool CalendarView::set_day(int32 day) {
  if (day < 1 || !make_date(year(), month(), day).ok()) {
    return false;
  }
  set_date(year(), month(), day);
  return true;
}

bool CalendarView::set_month(int32 month) {
  if (month < 1 || month > 12) {
    return false;
  }
  int32 old_day = day();

  // We must make sure that the day in month fits inside the new month.
  const year_month_day date = make_date(year(), month, 1);
  old_day = std::min(old_day, days_in_month(date));
  set_date(year(), month, old_day);
  return true;
}

bool CalendarView::set_year(int32 year) {
  int32 day = this->day();

  // This can fail when going from 29 feb. on a leap year to a non-leap year.
  if (month() == 2 && day == 29 && !std::chrono::year{year}.is_leap()) {
    day = 28;
  }

  set_date(year, month(), day);
  return true;
}

time_t CalendarView::date() const {
  struct tm local = {};
  local.tm_year = year() - 1900;
  local.tm_mon = month() - 1;
  local.tm_mday = day();
  local.tm_isdst = -1;
  return mktime(&local);
}

bool CalendarView::set_date(time_t date) { return set_ymd(local_date(date)); }

bool CalendarView::set_date(int32 year, int32 month, int32 day) {
  if (month < 1 || month > 12 || day < 1) {
    return false;
  }
  return set_ymd(make_date(year, month, day));
}

bool CalendarView::set_ymd(const year_month_day& date) {
  if (!date.ok()) {
    return false;
  }

  if (date_ == date) {
    return true;
  }

  if (date_.year() == date.year() && date_.month() == date.month()) {
    date_ = date;

    // update focus and selection
    set_to_day();
  } else {
    date_ = date;

    setup_day_numbers();
    setup_week_numbers();
  }
  Invalidate();

  return true;
}

int32 CalendarView::start_of_week() const { return start_of_week_; }

void CalendarView::set_start_of_week(int32 start_of_week) {
  if (start_of_week_ == start_of_week || start_of_week < 1 ||
      start_of_week > 7) {
    return;
  }

  start_of_week_ = start_of_week;

  setup_day_names();
  setup_day_numbers();
  setup_week_numbers();

  Invalidate();
}

bool CalendarView::is_day_name_header_visible() const {
  return day_name_header_visible_;
}

void CalendarView::set_day_name_header_visible(bool visible) {
  if (day_name_header_visible_ == visible) {
    return;
  }

  day_name_header_visible_ = visible;
  InvalidateLayout();
  Invalidate();
}

void CalendarView::update_day_name_header() {
  if (!day_name_header_visible_) {
    return;
  }

  setup_day_names();
  Invalidate();
}

bool CalendarView::is_week_number_header_visible() const {
  return week_number_header_visible_;
}

void CalendarView::set_week_number_header_visible(bool visible) {
  if (week_number_header_visible_ == visible) {
    return;
  }

  week_number_header_visible_ = visible;
  InvalidateLayout();
  Invalidate();
}

std::string CalendarView::month_name(int32 month) {
  struct tm time = {};
  time.tm_year = 2000 - 1900;
  time.tm_mon = std::clamp(month, 1, 12) - 1;
  time.tm_mday = 1;
#if defined(__GLIBC__)
  // the name on its own (nominative), not as in a date
  return format_time(time, "%OB");
#else
  return format_time(time, "%B");
#endif
}

std::string CalendarView::day_name(int32 weekday, int32 style) {
  // 1 January 2024 was a Monday
  struct tm time = {};
  time.tm_year = 2024 - 1900;
  time.tm_mon = 0;
  time.tm_mday = std::clamp(weekday, 1, 7);
  time.tm_wday = time.tm_mday % 7;
  time.tm_yday = time.tm_mday - 1;

  if (style == 0) {
    return format_time(time, "%A");
  }
  std::string name = format_time(time, "%a");
  if (style == 1) {
    return name;
  }
  return first_character(name);
}

int32 CalendarView::locale_start_of_week() {
#if defined(__GLIBC__)
  // glibc: _NL_TIME_FIRST_WEEKDAY counts from the day _NL_TIME_WEEK_1STDAY
  // names (19971130, a Sunday, in most locales), 1 for that day
  // locale_t comes from glibc's internal <bits/types/locale_t.h>, which
  // <locale.h> includes.
  // NOLINTNEXTLINE(misc-include-cleaner)
  locale_t locale = newlocale(LC_TIME_MASK, "", nullptr);
  if (locale == nullptr) {
    return 1;
  }
  const int first_weekday = static_cast<unsigned char>(
      *nl_langinfo_l(_NL_TIME_FIRST_WEEKDAY, locale));
  // glibc returns this item as a number (yyyymmdd) in place of the string
  // pointer (langinfo.h).
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  const auto date = static_cast<unsigned int>(reinterpret_cast<std::uintptr_t>(
      nl_langinfo_l(_NL_TIME_WEEK_1STDAY, locale)));
  freelocale(locale);

  // the day of _NL_TIME_WEEK_1STDAY: 1 Monday ... 7 Sunday
  const year_month_day base = make_date(static_cast<int32>(date / 10000),
                                        static_cast<int32>((date / 100) % 100),
                                        static_cast<int32>(date % 100));
  if (!base.ok() || first_weekday < 1 || first_weekday > 7) {
    return 1;
  }
  return ((day_of_week(base) - 1 + first_weekday - 1) % 7) + 1;
#else
  return 1;
#endif
}

void CalendarView::init_object() {
  date_ = current_date();

  start_of_week_ = locale_start_of_week();

  setup_day_names();
  setup_day_numbers();
  setup_week_numbers();
}

void CalendarView::set_to_day() {
  const year_month_day date = date_.year() / date_.month() / 1;
  if (!date.ok()) {
    return;
  }

  const int32 first_day_offset = (7 + day_of_week(date) - start_of_week_) % 7;

  int32 day = 1 - first_day_offset;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      if (day == this->day()) {
        focused_day_.set_to(row, column);
        selected_day_.set_to(row, column);
        return;
      }
      day++;
    }
  }

  focused_day_.set_to(0, 0);
  selected_day_.set_to(0, 0);
}

void CalendarView::set_to_current_day() {
  const year_month_day date = current_date_.year() / current_date_.month() / 1;
  if (!date.ok()) {
    return;
  }
  if (date_.year() != date.year() || date_.month() != date.month()) {
    current_day_.set_to(-1, -1);
    return;
  }
  const int32 first_day_offset = (7 + day_of_week(date) - start_of_week_) % 7;

  int32 day = 1 - first_day_offset;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      if (std::cmp_equal(day, static_cast<unsigned>(current_date_.day()))) {
        current_day_.set_to(row, column);
        return;
      }
      day++;
    }
  }

  current_day_.set_to(-1, -1);
}

void CalendarView::get_year_month_for_selection(const Selection& selection,
                                                int32* year,
                                                int32* month) const {
  const year_month_day start_of_month = date_.year() / date_.month() / 1;
  const int32 first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;
  const int32 month_days = days_in_month(start_of_month);

  year_month_day date = start_of_month;
  const int32 day_offset = (selection.row * 7) + selection.column;
  if (day_offset < first_day_offset) {
    date = add_months(date, -1);
  } else if (day_offset >= first_day_offset + month_days) {
    date = add_months(date, 1);
  }
  if (year != nullptr) {
    *year = static_cast<int32>(date.year());
  }
  if (month != nullptr) {
    *month = static_cast<int32>(static_cast<unsigned>(date.month()));
  }
}

void CalendarView::get_preferred_size(float* width_out, float* height_out) {
  const float height = view_font_height(this) + 4.0F;

  int32 rows = 7;
  if (!day_name_header_visible_) {
    rows = 6;
  }

  // height = font height * rows + 8 px border
  *height_out = height * static_cast<float>(rows) + 8.0F;

  float width = 0.0;
  for (const auto& day_name : day_names_) {
    const float tmp = StringWidth(day_name) + 2.0F;
    width = tmp > width ? tmp : width;
  }

  int32 columns = 8;
  if (!week_number_header_visible_) {
    columns = 7;
  }

  // width = max width day name * 8 column + 8 px border
  *width_out = width * static_cast<float>(columns) + 8.0F;
}

void CalendarView::setup_day_names() {
  int32 style = 0;
  float width = 0.0F;
  float height = 0.0F;
  while (style != day_name_style_count) {
    populate_day_names(style);
    GetPreferredSize(&width, &height);
    if (width < Bounds().Width()) {
      return;
    }
    style++;
  }
}

void CalendarView::populate_day_names(int32 style) {
  for (int32 i = 0; i <= 6; ++i) {
    day_names_.at(index(i)) =
        day_name(1 + ((start_of_week_ - 1 + i) % 7), style);
  }
}

void CalendarView::setup_day_numbers() {
  const year_month_day start_of_month = date_.year() / date_.month() / 1;
  if (!start_of_month.ok()) {
    return;
  }

  focused_day_.set_to(0, 0);
  selected_day_.set_to(0, 0);
  current_day_.set_to(-1, -1);

  const int32 month_days = days_in_month(start_of_month);
  const int32 first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;

  // calc the last day one month before
  const year_month_day last_day_in_month_before = add_days(start_of_month, -1);
  const int32 last_day_before = days_in_month(last_day_in_month_before);

  const bool current_month = date_.month() == current_date_.month() &&
                             date_.year() == current_date_.year();
  const int32 current_day =
      static_cast<int32>(static_cast<unsigned>(current_date_.day()));

  int32 counter = 0;
  int32 first_day_after = 1;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      int32 day = 1 + counter - first_day_offset;
      if (counter < first_day_offset) {
        day += last_day_before;
      } else if (counter >= first_day_offset + month_days) {
        day = first_day_after++;
      } else if (day == this->day()) {
        focused_day_.set_to(row, column);
        selected_day_.set_to(row, column);
      }
      if (day == current_day && counter >= first_day_offset &&
          counter < first_day_offset + month_days && current_month) {
        current_day_.set_to(row, column);
      }

      counter++;
      day_numbers_.at(index(row)).at(index(column)) = std::to_string(day);
    }
  }
}

void CalendarView::setup_week_numbers() {
  year_month_day date = date_.year() / date_.month() / 1;
  if (!date.ok()) {
    return;
  }

  for (auto& row : week_numbers_) {
    row = std::to_string(week_number(date));
    date = add_days(date, 7);
  }
}

void CalendarView::draw_day_cell(DrawContext& context, int32 curr_row,
                                 int32 curr_column, int32 row, int32 column,
                                 int32 counter, gfx::Rect frame,
                                 const char* text, bool focus, bool highlight) {
  const year_month_day start_of_month = date_.year() / date_.month() / 1;
  const int32 first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;
  const int32 days_month = days_in_month(start_of_month);

  bool enabled = true;
  bool selected = false;
  // check for the current date
  if (curr_row == row && curr_column == column) {
    selected = true;  // draw current date selected
    if (counter <= first_day_offset ||
        counter > first_day_offset + days_month) {
      enabled = false;   // days of month before or after
      selected = false;  // not selected but able to get focus
    }
  } else {
    if (counter <= first_day_offset ||
        counter > first_day_offset + days_month) {
      enabled = false;  // days of month before or after
    }
  }

  draw_day(context, frame, text, selected, enabled, focus, highlight);
}

void CalendarView::draw_days(DrawContext& context) {
  gfx::Rect frame = first_calendar_item_frame();

  const int32 curr_row = selected_day_.row;
  const int32 curr_column = selected_day_.column;

  const bool is_focus = IsFocus();
  const int32 focus_row = focused_day_.row;
  const int32 focus_column = focused_day_.column;

  const int32 highlight_row = current_day_.row;
  const int32 highlight_column = current_day_.column;

  int32 counter = 0;
  for (int32 row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (int32 column = 0; column < 7; ++column) {
      counter++;
      const char* day = day_numbers_.at(index(row)).at(index(column)).c_str();
      const bool focus = is_focus && focus_row == row && focus_column == column;
      const bool highlight = highlight_row == row && highlight_column == column;
      draw_day_cell(context, curr_row, curr_column, row, column, counter, tmp,
                    day, focus, highlight);

      tmp.OffsetBy(tmp.Width(), 0.0);
    }
    frame.OffsetBy(0.0, frame.Height());
  }
}

void CalendarView::draw_day_header(DrawContext& context) {
  if (!day_name_header_visible_) {
    return;
  }

  int32 offset = 1;
  int32 columns = 8;
  if (!week_number_header_visible_) {
    offset = 0;
    columns = 7;
  }

  gfx::Rect frame =
      gfx::Rect::FromSize(gfx::Point{.x = 4.0, .y = 4.0}, cell_size());

  for (int32 i = 0; i < columns; ++i) {
    if (i == 0 && week_number_header_visible_) {
      draw_day_name(context, frame, "");
      frame.OffsetBy(frame.Width(), 0.0);
      continue;
    }
    draw_day_name(context, frame, day_names_.at(index(i - offset)).c_str());
    frame.OffsetBy(frame.Width(), 0.0);
  }
}

void CalendarView::draw_week_header(DrawContext& context) {
  if (!week_number_header_visible_) {
    return;
  }

  gfx::Rect frame =
      gfx::Rect::FromSize(gfx::Point{.x = 4.0, .y = 4.0}, cell_size());
  if (day_name_header_visible_) {
    frame.OffsetBy(0.0, frame.Height());
  }

  for (const auto& week_number : week_numbers_) {
    draw_week_number(context, frame, week_number.c_str());
    frame.OffsetBy(0.0, frame.Height());
  }
}

void CalendarView::draw_item(DrawContext& context, gfx::Rect frame,
                             const char* text, bool is_selected,
                             bool is_enabled, bool focus, bool is_highlight) {
  const Palette& palette = context.palette;
  gfx::Color text_color = palette.Get(BColorWhich::ListItemText);
  const gfx::Color bg_color = palette.Get(BColorWhich::ListBackground);
  float tint_disabled = kLighten2Tint;
  float tint_highlight = kLighten1Tint;

  if (text_color.r + text_color.g + text_color.b > 125 * 3 / 255.0F) {
    tint_disabled = kDarken2Tint;
  }

  if (bg_color.r + bg_color.g + bg_color.b > 125 * 3 / 255.0F) {
    tint_highlight = kDarken1Tint;
  }

  gfx::Color fill_color = bg_color;
  if (is_selected) {
    fill_color = palette.Get(BColorWhich::ListSelectedBackground);
    text_color = palette.Get(BColorWhich::ListSelectedItemText);
  } else if (is_highlight) {
    fill_color = TintColor(bg_color, tint_highlight);
  }

  context.canvas.FillRect(frame.InsetByCopy(1.0, 1.0),
                          gfx::Paint{.color = fill_color});

  if (focus) {
    const gfx::Color focus_color = palette.Get(BColorWhich::KeyboardNavigation);
    context.canvas.StrokeRect(frame.InsetByCopy(1.0, 1.0),
                              gfx::Paint{.color = focus_color});

    if (!is_selected) {
      text_color = focus_color;
    }
  }

  if (!is_enabled) {
    text_color = TintColor(text_color, tint_disabled);
  }

  BFont font;
  GetFont(&font);
  if (is_highlight) {
    font.SetFace(BFontFace::Bold);
  } else {
    font.SetFace(BFontFace::Regular);
  }
  DrawContext text_context{.canvas = context.canvas,
                           .caps = context.caps,
                           .palette = context.palette,
                           .text = context.text,
                           .scale = context.scale,
                           .font = &font};

  FontHeight font_height{};
  font.GetHeight(&font_height);
  const float x = frame.x0 + ((frame.Width() - font.StringWidth(text)) / 2.0F);
  const float baseline =
      frame.y0 +
      ((frame.Height() - font_height.ascent - font_height.descent) / 2.0F) +
      font_height.ascent;
  Look().DrawLabel(text_context, text, fill_color, {},
                   gfx::Point{.x = x, .y = baseline}, &text_color);
}

void CalendarView::update_current_date() {
  const year_month_day date = current_date();

  if (!date.ok()) {
    return;
  }
  if (date == current_date_) {
    return;
  }

  current_date_ = date;

  set_to_current_day();
  Invalidate();
}

gfx::Size CalendarView::cell_size() const {
  // NewGUI port: Haiku placed the items at fractions of its inclusive
  // bounds, overlapping by a pixel; here the 4 pixel border is taken off,
  // and the rest divided evenly.
  int32 rows = 7;
  int32 columns = 8;

  if (!day_name_header_visible_) {
    rows = 6;
  }

  if (!week_number_header_visible_) {
    columns = 7;
  }

  const gfx::Rect bounds = Bounds();
  return gfx::Size{
      .w =
          std::max(0.0F, (bounds.Width() - 8.0F) / static_cast<float>(columns)),
      .h = std::max(0.0F, (bounds.Height() - 8.0F) / static_cast<float>(rows))};
}

gfx::Rect CalendarView::first_calendar_item_frame() const {
  const gfx::Size size = cell_size();

  float offset_y = 4.0;
  if (day_name_header_visible_) {
    offset_y += size.h;
  }

  float offset_x = 4.0;
  if (week_number_header_visible_) {
    offset_x += size.w;
  }

  return gfx::Rect::FromSize(gfx::Point{.x = offset_x, .y = offset_y}, size);
}

gfx::Rect CalendarView::set_new_selected_day(const gfx::Point& where) {
  gfx::Rect frame = first_calendar_item_frame();

  for (int32 row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (int32 column = 0; column < 7; ++column) {
      if (tmp.Contains(where)) {
        selected_day_.set_to(row, column);
        int32 year = 0;
        int32 month = 0;
        get_year_month_for_selection(selected_day_, &year, &month);
        if (month == this->month()) {
          // only change date if a day in the current month has been
          // selected
          const int32 day =
              atoi(day_numbers_.at(index(row)).at(index(column)).c_str());
          date_ = make_date(year, month, day);
        }
        return tmp;
      }
      tmp.OffsetBy(tmp.Width(), 0.0);
    }
    frame.OffsetBy(0.0, frame.Height());
  }

  return frame;
}

gfx::Rect CalendarView::rect_of_day(const Selection& selection) const {
  gfx::Rect frame = first_calendar_item_frame();

  for (int32 row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (int32 column = 0; column < 7; ++column) {
      if (selection.row == row && selection.column == column) {
        return tmp;
      }
      tmp.OffsetBy(tmp.Width(), 0.0);
    }
    frame.OffsetBy(0.0, frame.Height());
  }

  return frame;
}

}  // namespace capitalbe_app
