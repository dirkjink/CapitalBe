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

#include <libngui/clock.hpp>
#include <libngui/error.hpp>
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/window.hpp>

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
constexpr std::size_t index(std::int32_t value) {
  return static_cast<std::size_t>(value);
}

// The number of day name styles _PopulateDayNames() knows (Haiku:
// B_DATE_FORMAT_STYLE_COUNT).
const std::int32_t day_name_style_count = 3;

float view_font_height(const View* view) {
  if (view == nullptr) {
    return 0.0;
  }

  const text::FontHeight fheight = view->font_height();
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

std::int32_t days_in_month(const year_month_day& date) {
  return static_cast<std::int32_t>(
      static_cast<unsigned>((date.year() / date.month() / last).day()));
}

// 1 Monday ... 7 Sunday, as BDate::DayOfWeek()
std::int32_t day_of_week(const year_month_day& date) {
  return static_cast<std::int32_t>(weekday{sys_days{date}}.iso_encoding());
}

// The ISO 8601 week, as BDate::WeekNumber()
std::int32_t week_number(const year_month_day& date) {
  const sys_days day{date};
  const sys_days thursday = day + days{4 - day_of_week(date)};
  const sys_days first_of_year{year_month_day{thursday}.year() / January / 1};
  return static_cast<std::int32_t>(((thursday - first_of_year).count() / 7) +
                                   1);
}

// As BDate::AddMonths(): the day stays within the new month.
year_month_day add_months(const year_month_day& date, std::int32_t count) {
  const year_month_day first = date.year() / date.month() / 1 + months{count};
  const unsigned day_of_month =
      std::min(static_cast<unsigned>(date.day()),
               static_cast<unsigned>(days_in_month(first)));
  return first.year() / first.month() / day{day_of_month};
}

year_month_day add_days(const year_month_day& date, std::int32_t count) {
  return year_month_day{sys_days{date} + days{count}};
}

year_month_day make_date(std::int32_t year, std::int32_t month,
                         std::int32_t day) {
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
                           ResizingMode resize_mask, ViewFlags flags)
    : View(frame, name != nullptr ? name : "", resize_mask, flags),

      selection_message_(nullptr),
      date_(),
      current_date_(current_date()),
      start_of_week_(1),
      day_name_header_visible_(true),
      week_number_header_visible_(true) {
  init_object();
}

CalendarView::CalendarView(const char* name, ViewFlags flags)
    : View(name != nullptr ? name : "", flags),

      selection_message_(nullptr),
      date_(),
      current_date_(current_date()),
      start_of_week_(1),
      day_name_header_visible_(true),
      week_number_header_visible_(true) {
  init_object();
}

CalendarView::~CalendarView() { set_selection_message(nullptr); }

void CalendarView::attached_to_window() {
  View::attached_to_window();

  if (!messenger().is_valid()) {
    std::ignore = set_target(window(), nullptr);
  }

  set_view_color(look::ColorRole::list_background);
}

void CalendarView::frame_resized(float /*width*/, float /*height*/) {
  setup_day_names();
  invalidate();
}

void CalendarView::draw(look::DrawContext& context) {
  // NewGUI port: Haiku drew only the days whose focus, selection or
  // highlight changed; NewGUI records the view whole.
  draw_days(context);
  draw_day_header(context);
  draw_week_header(context);

  const gfx::Color background =
      context.palette.get(look::ColorRole::panel_background);
  context.canvas.stroke_rect(
      bounds(),
      gfx::Paint{.color = look::tint_color(background, look::darken3_tint)});
}

void CalendarView::draw_day(look::DrawContext& context, gfx::Rect frame,
                            const char* text, bool is_selected, bool is_enabled,
                            bool focus, bool highlight) {
  draw_item(context, frame, text, is_selected, is_enabled, focus, highlight);
}

void CalendarView::draw_day_name(look::DrawContext& context, gfx::Rect frame,
                                 const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  draw_item(context, frame.inset_by_copy(-1.0, -1.0), text, true);
}

void CalendarView::draw_week_number(look::DrawContext& context, gfx::Rect frame,
                                    const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  draw_item(context, frame.inset_by_copy(-1.0, -1.0), text, true);
}

std::uint32_t CalendarView::selection_command() const {
  if (selection_message() != nullptr) {
    return selection_message()->what;
  }

  return 0;
}

Message* CalendarView::selection_message() const {
  return selection_message_.get();
}

void CalendarView::set_selection_message(std::unique_ptr<Message> message) {
  selection_message_ = std::move(message);
}

std::uint32_t CalendarView::invocation_command() const {
  return Invoker::command();
}

Message* CalendarView::invocation_message() const { return Invoker::message(); }

void CalendarView::set_invocation_message(std::unique_ptr<Message> message) {
  Invoker::set_message(std::move(message));
}

void CalendarView::make_focus(bool state) {
  if (is_focus() == state) {
    return;
  }

  View::make_focus(state);
  invalidate();
}

std::expected<void, Error> CalendarView::invoke(const Message* to_send) {
  // NewGUI port: no observers (Haiku's InvokeKind() and SendNotices())
  if (to_send == nullptr) {
    to_send = message();
  }
  if (to_send == nullptr) {
    return failure(ErrorCode::invalid_argument, "no message to send");
  }

  Message clone = *to_send;
  std::ignore = clone.add_pointer("source", this);
  std::ignore = clone.add_int64("when", Clock::get_default().now().count());
  std::ignore = clone.add_messenger("be:sender", Messenger(this));

  std::ignore = clone.add_int32("year", year());
  std::ignore = clone.add_int32("month", month());
  std::ignore = clone.add_int32("day", day());

  return Invoker::invoke(&clone);
}

void CalendarView::mouse_down(gfx::Point where) {
  if (!is_focus()) {
    make_focus();
  }

  gfx::Rect frame = bounds();
  const gfx::Rect first = first_calendar_item_frame();
  frame.x0 = first.x0;
  frame.y0 = first.y0;

  if (!frame.contains(where)) {
    return;
  }

  // try to set to new day
  const Selection previous = selected_day_;
  set_new_selected_day(where);

  // on success
  if (selected_day_ != previous) {
    // update focus and selection
    focused_day_ = selected_day_;
    invalidate();

    // notify that selection changed
    if (selection_message() != nullptr) {
      std::ignore = invoke(selection_message());
    }
  }

  // on double click invoke
  Message* message =
      window() != nullptr ? window()->current_message() : nullptr;
  if (message != nullptr && message->get_int32("clicks", 1) > 1) {
    std::ignore = invoke();
  }
}

void CalendarView::key_down(std::string_view bytes) {
  const std::int32_t rows = 6;
  const std::int32_t columns = 7;

  if (bytes.empty()) {
    View::key_down(bytes);
    return;
  }

  std::int32_t row = focused_day_.row;
  std::int32_t column = focused_day_.column;
  bool focus_changed = false;

  switch (bytes[0]) {
    case keys::left_arrow:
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

    case keys::right_arrow:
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

    case keys::up_arrow:
      row -= 1;
      if (row >= 0) {
        focus_changed = true;
      }
      break;

    case keys::down_arrow:
      row += 1;
      if (row < rows) {
        focus_changed = true;
      }
      break;

    case keys::page_up: {
      set_ymd(add_months(date_, -1));
      std::ignore = invoke();
      break;
    }

    case keys::page_down: {
      set_ymd(add_months(date_, 1));
      std::ignore = invoke();
      break;
    }

    case keys::enter:
    case keys::space: {
      const gfx::Point pt = rect_of_day(focused_day_).left_top();
      set_new_selected_day(gfx::Point{pt.x + 4.0F, pt.y + 4.0F});
      invalidate();

      std::ignore = invoke();
      break;
    }

    default:
      View::key_down(bytes);
      break;
  }

  if (focus_changed) {
    focused_day_.set_to(row, column);
    invalidate();
  }
}

void CalendarView::pulse() { update_current_date(); }

void CalendarView::resize_to_preferred() {
  float width = 0.0F;
  float height = 0.0F;

  get_preferred_size(&width, &height);
  View::resize_to(width, height);
}

void CalendarView::get_preferred_size(float* width, float* height) {
  compute_preferred_size(width, height);
}

gfx::Size CalendarView::max_size() {
  return layout::LayoutUtils::compose_size(
      explicit_max_size(),
      gfx::Size{layout::size_unlimited, layout::size_unlimited});
}

gfx::Size CalendarView::min_size() {
  float width = 0.0F;
  float height = 0.0F;
  compute_preferred_size(&width, &height);
  return layout::LayoutUtils::compose_size(explicit_min_size(),
                                           gfx::Size{width, height});
}

gfx::Size CalendarView::preferred_size() {
  return layout::LayoutUtils::compose_size(explicit_preferred_size(),
                                           min_size());
}

std::int32_t CalendarView::day() const {
  return static_cast<std::int32_t>(static_cast<unsigned>(date_.day()));
}

std::int32_t CalendarView::year() const {
  return static_cast<std::int32_t>(date_.year());
}

std::int32_t CalendarView::month() const {
  return static_cast<std::int32_t>(static_cast<unsigned>(date_.month()));
}

bool CalendarView::set_day(std::int32_t day) {
  if (day < 1 || !make_date(year(), month(), day).ok()) {
    return false;
  }
  set_date(year(), month(), day);
  return true;
}

bool CalendarView::set_month(std::int32_t month) {
  if (month < 1 || month > 12) {
    return false;
  }
  std::int32_t old_day = day();

  // We must make sure that the day in month fits inside the new month.
  const year_month_day date = make_date(year(), month, 1);
  old_day = std::min(old_day, days_in_month(date));
  set_date(year(), month, old_day);
  return true;
}

bool CalendarView::set_year(std::int32_t year) {
  std::int32_t day = this->day();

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

bool CalendarView::set_date(std::int32_t year, std::int32_t month,
                            std::int32_t day) {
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
  invalidate();

  return true;
}

std::int32_t CalendarView::start_of_week() const { return start_of_week_; }

void CalendarView::set_start_of_week(std::int32_t start_of_week) {
  if (start_of_week_ == start_of_week || start_of_week < 1 ||
      start_of_week > 7) {
    return;
  }

  start_of_week_ = start_of_week;

  setup_day_names();
  setup_day_numbers();
  setup_week_numbers();

  invalidate();
}

bool CalendarView::is_day_name_header_visible() const {
  return day_name_header_visible_;
}

void CalendarView::set_day_name_header_visible(bool visible) {
  if (day_name_header_visible_ == visible) {
    return;
  }

  day_name_header_visible_ = visible;
  invalidate_layout();
  invalidate();
}

void CalendarView::update_day_name_header() {
  if (!day_name_header_visible_) {
    return;
  }

  setup_day_names();
  invalidate();
}

bool CalendarView::is_week_number_header_visible() const {
  return week_number_header_visible_;
}

void CalendarView::set_week_number_header_visible(bool visible) {
  if (week_number_header_visible_ == visible) {
    return;
  }

  week_number_header_visible_ = visible;
  invalidate_layout();
  invalidate();
}

std::string CalendarView::month_name(std::int32_t month) {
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

std::string CalendarView::day_name(std::int32_t weekday, std::int32_t style) {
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

std::int32_t CalendarView::locale_start_of_week() {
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
  const year_month_day base =
      make_date(static_cast<std::int32_t>(date / 10000),
                static_cast<std::int32_t>((date / 100) % 100),
                static_cast<std::int32_t>(date % 100));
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

  const std::int32_t first_day_offset =
      (7 + day_of_week(date) - start_of_week_) % 7;

  std::int32_t day = 1 - first_day_offset;
  for (std::int32_t row = 0; row < 6; ++row) {
    for (std::int32_t column = 0; column < 7; ++column) {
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
  const std::int32_t first_day_offset =
      (7 + day_of_week(date) - start_of_week_) % 7;

  std::int32_t day = 1 - first_day_offset;
  for (std::int32_t row = 0; row < 6; ++row) {
    for (std::int32_t column = 0; column < 7; ++column) {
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
                                                std::int32_t* year,
                                                std::int32_t* month) const {
  const year_month_day start_of_month = date_.year() / date_.month() / 1;
  const std::int32_t first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;
  const std::int32_t month_days = days_in_month(start_of_month);

  year_month_day date = start_of_month;
  const std::int32_t day_offset = (selection.row * 7) + selection.column;
  if (day_offset < first_day_offset) {
    date = add_months(date, -1);
  } else if (day_offset >= first_day_offset + month_days) {
    date = add_months(date, 1);
  }
  if (year != nullptr) {
    *year = static_cast<std::int32_t>(date.year());
  }
  if (month != nullptr) {
    *month = static_cast<std::int32_t>(static_cast<unsigned>(date.month()));
  }
}

void CalendarView::compute_preferred_size(float* width_out, float* height_out) {
  const float height = view_font_height(this) + 4.0F;

  std::int32_t rows = 7;
  if (!day_name_header_visible_) {
    rows = 6;
  }

  // height = font height * rows + 8 px border
  *height_out = height * static_cast<float>(rows) + 8.0F;

  float width = 0.0;
  for (const auto& day_name : day_names_) {
    const float tmp = string_width(day_name) + 2.0F;
    width = tmp > width ? tmp : width;
  }

  std::int32_t columns = 8;
  if (!week_number_header_visible_) {
    columns = 7;
  }

  // width = max width day name * 8 column + 8 px border
  *width_out = width * static_cast<float>(columns) + 8.0F;
}

void CalendarView::setup_day_names() {
  std::int32_t style = 0;
  float width = 0.0F;
  float height = 0.0F;
  while (style != day_name_style_count) {
    populate_day_names(style);
    get_preferred_size(&width, &height);
    if (width < bounds().width()) {
      return;
    }
    style++;
  }
}

void CalendarView::populate_day_names(std::int32_t style) {
  for (std::int32_t i = 0; i <= 6; ++i) {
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

  const std::int32_t month_days = days_in_month(start_of_month);
  const std::int32_t first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;

  // calc the last day one month before
  const year_month_day last_day_in_month_before = add_days(start_of_month, -1);
  const std::int32_t last_day_before = days_in_month(last_day_in_month_before);

  const bool current_month = date_.month() == current_date_.month() &&
                             date_.year() == current_date_.year();
  const std::int32_t current_day =
      static_cast<std::int32_t>(static_cast<unsigned>(current_date_.day()));

  std::int32_t counter = 0;
  std::int32_t first_day_after = 1;
  for (std::int32_t row = 0; row < 6; ++row) {
    for (std::int32_t column = 0; column < 7; ++column) {
      std::int32_t day = 1 + counter - first_day_offset;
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

void CalendarView::draw_day_cell(look::DrawContext& context,
                                 std::int32_t curr_row,
                                 std::int32_t curr_column, std::int32_t row,
                                 std::int32_t column, std::int32_t counter,
                                 gfx::Rect frame, const char* text, bool focus,
                                 bool highlight) {
  const year_month_day start_of_month = date_.year() / date_.month() / 1;
  const std::int32_t first_day_offset =
      (7 + day_of_week(start_of_month) - start_of_week_) % 7;
  const std::int32_t days_month = days_in_month(start_of_month);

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

void CalendarView::draw_days(look::DrawContext& context) {
  gfx::Rect frame = first_calendar_item_frame();

  const std::int32_t curr_row = selected_day_.row;
  const std::int32_t curr_column = selected_day_.column;

  const bool focused = is_focus();
  const std::int32_t focus_row = focused_day_.row;
  const std::int32_t focus_column = focused_day_.column;

  const std::int32_t highlight_row = current_day_.row;
  const std::int32_t highlight_column = current_day_.column;

  std::int32_t counter = 0;
  for (std::int32_t row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (std::int32_t column = 0; column < 7; ++column) {
      counter++;
      const char* day = day_numbers_.at(index(row)).at(index(column)).c_str();
      const bool focus = focused && focus_row == row && focus_column == column;
      const bool highlight = highlight_row == row && highlight_column == column;
      draw_day_cell(context, curr_row, curr_column, row, column, counter, tmp,
                    day, focus, highlight);

      tmp.offset_by(tmp.width(), 0.0);
    }
    frame.offset_by(0.0, frame.height());
  }
}

void CalendarView::draw_day_header(look::DrawContext& context) {
  if (!day_name_header_visible_) {
    return;
  }

  std::int32_t offset = 1;
  std::int32_t columns = 8;
  if (!week_number_header_visible_) {
    offset = 0;
    columns = 7;
  }

  gfx::Rect frame = gfx::Rect::from_size(gfx::Point{4.0, 4.0}, cell_size());

  for (std::int32_t i = 0; i < columns; ++i) {
    if (i == 0 && week_number_header_visible_) {
      draw_day_name(context, frame, "");
      frame.offset_by(frame.width(), 0.0);
      continue;
    }
    draw_day_name(context, frame, day_names_.at(index(i - offset)).c_str());
    frame.offset_by(frame.width(), 0.0);
  }
}

void CalendarView::draw_week_header(look::DrawContext& context) {
  if (!week_number_header_visible_) {
    return;
  }

  gfx::Rect frame = gfx::Rect::from_size(gfx::Point{4.0, 4.0}, cell_size());
  if (day_name_header_visible_) {
    frame.offset_by(0.0, frame.height());
  }

  for (const auto& week_number : week_numbers_) {
    draw_week_number(context, frame, week_number.c_str());
    frame.offset_by(0.0, frame.height());
  }
}

void CalendarView::draw_item(look::DrawContext& context, gfx::Rect frame,
                             const char* text, bool is_selected,
                             bool is_enabled, bool focus, bool is_highlight) {
  const look::Palette& palette = context.palette;
  gfx::Color text_color = palette.get(look::ColorRole::list_item_text);
  const gfx::Color bg_color = palette.get(look::ColorRole::list_background);
  float tint_disabled = look::lighten2_tint;
  float tint_highlight = look::lighten1_tint;

  if (text_color.r + text_color.g + text_color.b > 125 * 3 / 255.0F) {
    tint_disabled = look::darken2_tint;
  }

  if (bg_color.r + bg_color.g + bg_color.b > 125 * 3 / 255.0F) {
    tint_highlight = look::darken1_tint;
  }

  gfx::Color fill_color = bg_color;
  if (is_selected) {
    fill_color = palette.get(look::ColorRole::list_selected_background);
    text_color = palette.get(look::ColorRole::list_selected_item_text);
  } else if (is_highlight) {
    fill_color = look::tint_color(bg_color, tint_highlight);
  }

  context.canvas.fill_rect(frame.inset_by_copy(1.0, 1.0),
                           gfx::Paint{.color = fill_color});

  if (focus) {
    const gfx::Color focus_color =
        palette.get(look::ColorRole::keyboard_navigation);
    context.canvas.stroke_rect(frame.inset_by_copy(1.0, 1.0),
                               gfx::Paint{.color = focus_color});

    if (!is_selected) {
      text_color = focus_color;
    }
  }

  if (!is_enabled) {
    text_color = look::tint_color(text_color, tint_disabled);
  }

  text::Font font = View::font();
  if (is_highlight) {
    std::ignore = font.set_face(text::FontFace::bold);
  } else {
    std::ignore = font.set_face(text::FontFace::regular);
  }
  look::DrawContext text_context{.canvas = context.canvas,
                                 .caps = context.caps,
                                 .palette = context.palette,
                                 .text = context.text,
                                 .scale = context.scale,
                                 .font = &font};

  const text::FontHeight font_height = font.height();
  const float x = frame.x0 + ((frame.width() - font.string_width(text)) / 2.0F);
  const float baseline =
      frame.y0 +
      ((frame.height() - font_height.ascent - font_height.descent) / 2.0F) +
      font_height.ascent;
  look().draw_label(text_context, text, fill_color, {}, gfx::Point{x, baseline},
                    &text_color);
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
  invalidate();
}

gfx::Size CalendarView::cell_size() const {
  // NewGUI port: Haiku placed the items at fractions of its inclusive
  // bounds, overlapping by a pixel; here the 4 pixel border is taken off,
  // and the rest divided evenly.
  std::int32_t rows = 7;
  std::int32_t columns = 8;

  if (!day_name_header_visible_) {
    rows = 6;
  }

  if (!week_number_header_visible_) {
    columns = 7;
  }

  const gfx::Rect view_bounds = bounds();
  return gfx::Size{
      std::max(0.0F,
               (view_bounds.width() - 8.0F) / static_cast<float>(columns)),
      std::max(0.0F, (view_bounds.height() - 8.0F) / static_cast<float>(rows))};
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

  return gfx::Rect::from_size(gfx::Point{offset_x, offset_y}, size);
}

gfx::Rect CalendarView::set_new_selected_day(const gfx::Point& where) {
  gfx::Rect frame = first_calendar_item_frame();

  for (std::int32_t row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (std::int32_t column = 0; column < 7; ++column) {
      if (tmp.contains(where)) {
        selected_day_.set_to(row, column);
        std::int32_t year = 0;
        std::int32_t month = 0;
        get_year_month_for_selection(selected_day_, &year, &month);
        if (month == this->month()) {
          // only change date if a day in the current month has been
          // selected
          const std::int32_t day =
              atoi(day_numbers_.at(index(row)).at(index(column)).c_str());
          date_ = make_date(year, month, day);
        }
        return tmp;
      }
      tmp.offset_by(tmp.width(), 0.0);
    }
    frame.offset_by(0.0, frame.height());
  }

  return frame;
}

gfx::Rect CalendarView::rect_of_day(const Selection& selection) const {
  gfx::Rect frame = first_calendar_item_frame();

  for (std::int32_t row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (std::int32_t column = 0; column < 7; ++column) {
      if (selection.row == row && selection.column == column) {
        return tmp;
      }
      tmp.offset_by(tmp.width(), 0.0);
    }
    frame.offset_by(0.0, frame.height());
  }

  return frame;
}

}  // namespace capitalbe_app
