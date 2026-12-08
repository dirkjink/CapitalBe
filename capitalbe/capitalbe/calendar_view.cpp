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

#include <ngui/Clock.h>
#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutUtils.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/Window.h>
#include <ngui/gfx/Canvas.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <locale>
#include <sstream>

#if defined(__GLIBC__)
#include <langinfo.h>
#include <locale.h>
#endif

using namespace ngui;
using namespace std::chrono;

namespace {

// The number of day name styles _PopulateDayNames() knows (Haiku:
// B_DATE_FORMAT_STYLE_COUNT).
const int32 kDayNameStyleCount = 3;

float ViewFontHeight(const BView* view) {
  if (!view) {
    return 0.0;
  }

  FontHeight fheight;
  view->GetFontHeight(&fheight);
  return ceilf(fheight.ascent + fheight.descent + fheight.leading);
}

// BDate's arithmetic on std::chrono's dates.

year_month_day LocalDate(time_t time) {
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

year_month_day CurrentDate() { return LocalDate(time(NULL)); }

int32 DaysInMonth(const year_month_day& date) {
  return static_cast<int32>(
      static_cast<unsigned>((date.year() / date.month() / last).day()));
}

// 1 Monday ... 7 Sunday, as BDate::DayOfWeek()
int32 DayOfWeek(const year_month_day& date) {
  return static_cast<int32>(weekday{sys_days{date}}.iso_encoding());
}

// The ISO 8601 week, as BDate::WeekNumber()
int32 WeekNumber(const year_month_day& date) {
  const sys_days day{date};
  const sys_days thursday = day + days{4 - DayOfWeek(date)};
  const sys_days firstOfYear{year_month_day{thursday}.year() / January / 1};
  return static_cast<int32>((thursday - firstOfYear).count() / 7 + 1);
}

// As BDate::AddMonths(): the day stays within the new month.
year_month_day AddMonths(const year_month_day& date, int32 count) {
  const year_month_day first = date.year() / date.month() / 1 + months{count};
  const unsigned dayOfMonth =
      std::min(static_cast<unsigned>(date.day()),
               static_cast<unsigned>(DaysInMonth(first)));
  return first.year() / first.month() / day{dayOfMonth};
}

year_month_day AddDays(const year_month_day& date, int32 count) {
  return year_month_day{sys_days{date} + days{count}};
}

year_month_day MakeDate(int32 year, int32 month, int32 day) {
  return std::chrono::year{year} /
         std::chrono::month{static_cast<unsigned>(month)} /
         std::chrono::day{static_cast<unsigned>(day)};
}

// The user's locale for names, the classic one if the environment names
// none that the C++ library knows.
std::locale UserLocale() {
  try {
    return std::locale("");
  } catch (const std::runtime_error&) {
    return std::locale::classic();
  }
}

std::string FormatTime(const struct tm& time, const char* format) {
  std::ostringstream stream;
  stream.imbue(UserLocale());
  stream << std::put_time(&time, format);
  return stream.str();
}

// The first character of a UTF-8 string.
std::string FirstCharacter(const std::string& string) {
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
                           BResizingMode resizeMask, BViewFlags flags)
    : BView(frame, name != NULL ? name : "", resizeMask, flags),
      BInvoker(),
      fSelectionMessage(nullptr),
      fDate(),
      fCurrentDate(CurrentDate()),
      fStartOfWeek(1),
      fDayNameHeaderVisible(true),
      fWeekNumberHeaderVisible(true) {
  _InitObject();
}

CalendarView::CalendarView(const char* name, BViewFlags flags)
    : BView(name != NULL ? name : "", flags),
      BInvoker(),
      fSelectionMessage(nullptr),
      fDate(),
      fCurrentDate(CurrentDate()),
      fStartOfWeek(1),
      fDayNameHeaderVisible(true),
      fWeekNumberHeaderVisible(true) {
  _InitObject();
}

CalendarView::~CalendarView() { SetSelectionMessage(nullptr); }

void CalendarView::AttachedToWindow() {
  BView::AttachedToWindow();

  if (!Messenger().IsValid()) {
    SetTarget(Window(), NULL);
  }

  SetViewUIColor(BColorWhich::ListBackground);
}

void CalendarView::FrameResized(float /*width*/, float /*height*/) {
  _SetupDayNames();
  Invalidate();
}

void CalendarView::Draw(DrawContext& context) {
  // NewGUI port: Haiku drew only the days whose focus, selection or
  // highlight changed; NewGUI records the view whole.
  _DrawDays(context);
  _DrawDayHeader(context);
  _DrawWeekHeader(context);

  gfx::Color background = context.palette.Get(BColorWhich::PanelBackground);
  context.canvas.StrokeRect(
      Bounds(), gfx::Paint{.color = TintColor(background, kDarken3Tint)});
}

void CalendarView::DrawDay(DrawContext& context, gfx::Rect frame,
                           const char* text, bool isSelected, bool isEnabled,
                           bool focus, bool highlight) {
  _DrawItem(context, frame, text, isSelected, isEnabled, focus, highlight);
}

void CalendarView::DrawDayName(DrawContext& context, gfx::Rect frame,
                               const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  _DrawItem(context, frame.InsetByCopy(-1.0, -1.0), text, true);
}

void CalendarView::DrawWeekNumber(DrawContext& context, gfx::Rect frame,
                                  const char* text) {
  // we get the full rect, fake this as the internal function
  // shrinks the frame to work properly when drawing a day item
  _DrawItem(context, frame.InsetByCopy(-1.0, -1.0), text, true);
}

uint32 CalendarView::SelectionCommand() const {
  if (SelectionMessage()) {
    return SelectionMessage()->what;
  }

  return 0;
}

BMessage* CalendarView::SelectionMessage() const {
  return fSelectionMessage.get();
}

void CalendarView::SetSelectionMessage(std::unique_ptr<BMessage> message) {
  fSelectionMessage = std::move(message);
}

uint32 CalendarView::InvocationCommand() const { return BInvoker::Command(); }

BMessage* CalendarView::InvocationMessage() const {
  return BInvoker::Message();
}

void CalendarView::SetInvocationMessage(std::unique_ptr<BMessage> message) {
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
  (void)clone.AddPointer("source", this);
  (void)clone.AddInt64("when", Clock::Default().Now().count());
  (void)clone.AddMessenger("be:sender", BMessenger(this));

  (void)clone.AddInt32("year", Year());
  (void)clone.AddInt32("month", Month());
  (void)clone.AddInt32("day", Day());

  return BInvoker::Invoke(&clone);
}

void CalendarView::MouseDown(gfx::Point where) {
  if (!IsFocus()) {
    MakeFocus();
  }

  gfx::Rect frame = Bounds();
  gfx::Rect first = _FirstCalendarItemFrame();
  frame.x0 = first.x0;
  frame.y0 = first.y0;

  if (!frame.Contains(where)) {
    return;
  }

  // try to set to new day
  Selection previous = fSelectedDay;
  _SetNewSelectedDay(where);

  // on success
  if (fSelectedDay != previous) {
    // update focus and selection
    fFocusedDay = fSelectedDay;
    Invalidate();

    // notify that selection changed
    if (SelectionMessage() != nullptr) {
      (void)Invoke(SelectionMessage());
    }
  }

  // on double click invoke
  BMessage* message =
      Window() != nullptr ? Window()->CurrentMessage() : nullptr;
  if (message != nullptr && message->GetInt32("clicks", 1) > 1) {
    (void)Invoke();
  }
}

void CalendarView::KeyDown(std::string_view bytes) {
  const int32 kRows = 6;
  const int32 kColumns = 7;

  if (bytes.empty()) {
    BView::KeyDown(bytes);
    return;
  }

  int32 row = fFocusedDay.row;
  int32 column = fFocusedDay.column;
  bool focusChanged = false;

  switch (bytes[0]) {
    case keys::kLeftArrow:
      column -= 1;
      if (column < 0) {
        column = kColumns - 1;
        row -= 1;
        if (row >= 0) {
          focusChanged = true;
        }
      } else {
        focusChanged = true;
      }
      break;

    case keys::kRightArrow:
      column += 1;
      if (column == kColumns) {
        column = 0;
        row += 1;
        if (row < kRows) {
          focusChanged = true;
        }
      } else {
        focusChanged = true;
      }
      break;

    case keys::kUpArrow:
      row -= 1;
      if (row >= 0) {
        focusChanged = true;
      }
      break;

    case keys::kDownArrow:
      row += 1;
      if (row < kRows) {
        focusChanged = true;
      }
      break;

    case keys::kPageUp: {
      _SetDate(AddMonths(fDate, -1));
      (void)Invoke();
      break;
    }

    case keys::kPageDown: {
      _SetDate(AddMonths(fDate, 1));
      (void)Invoke();
      break;
    }

    case keys::kEnter:
    case keys::kSpace: {
      gfx::Point pt = _RectOfDay(fFocusedDay).LeftTop();
      _SetNewSelectedDay(gfx::Point{pt.x + 4.0f, pt.y + 4.0f});
      Invalidate();

      (void)Invoke();
      break;
    }

    default:
      BView::KeyDown(bytes);
      break;
  }

  if (focusChanged) {
    fFocusedDay.SetTo(row, column);
    Invalidate();
  }
}

void CalendarView::Pulse() { _UpdateCurrentDate(); }

void CalendarView::ResizeToPreferred() {
  float width;
  float height;

  GetPreferredSize(&width, &height);
  BView::ResizeTo(width, height);
}

void CalendarView::GetPreferredSize(float* width, float* height) {
  _GetPreferredSize(width, height);
}

gfx::Size CalendarView::MaxSize() {
  return BLayoutUtils::ComposeSize(ExplicitMaxSize(),
                                   gfx::Size{kSizeUnlimited, kSizeUnlimited});
}

gfx::Size CalendarView::MinSize() {
  float width, height;
  _GetPreferredSize(&width, &height);
  return BLayoutUtils::ComposeSize(ExplicitMinSize(), gfx::Size{width, height});
}

gfx::Size CalendarView::PreferredSize() {
  return BLayoutUtils::ComposeSize(ExplicitPreferredSize(), MinSize());
}

int32 CalendarView::Day() const {
  return static_cast<int32>(static_cast<unsigned>(fDate.day()));
}

int32 CalendarView::Year() const { return static_cast<int32>(fDate.year()); }

int32 CalendarView::Month() const {
  return static_cast<int32>(static_cast<unsigned>(fDate.month()));
}

bool CalendarView::SetDay(int32 day) {
  if (day < 1 || !MakeDate(Year(), Month(), day).ok()) {
    return false;
  }
  SetDate(Year(), Month(), day);
  return true;
}

bool CalendarView::SetMonth(int32 month) {
  if (month < 1 || month > 12) {
    return false;
  }
  int32 oldDay = Day();

  // We must make sure that the day in month fits inside the new month.
  year_month_day date = MakeDate(Year(), month, 1);
  if (oldDay > DaysInMonth(date)) {
    oldDay = DaysInMonth(date);
  }
  SetDate(Year(), month, oldDay);
  return true;
}

bool CalendarView::SetYear(int32 year) {
  int32 day = Day();

  // This can fail when going from 29 feb. on a leap year to a non-leap year.
  if (Month() == 2 && day == 29 && !std::chrono::year{year}.is_leap()) {
    day = 28;
  }

  SetDate(year, Month(), day);
  return true;
}

time_t CalendarView::Date() const {
  struct tm local = {};
  local.tm_year = Year() - 1900;
  local.tm_mon = Month() - 1;
  local.tm_mday = Day();
  local.tm_isdst = -1;
  return mktime(&local);
}

bool CalendarView::SetDate(time_t date) { return _SetDate(LocalDate(date)); }

bool CalendarView::SetDate(int32 year, int32 month, int32 day) {
  if (month < 1 || month > 12 || day < 1) {
    return false;
  }
  return _SetDate(MakeDate(year, month, day));
}

bool CalendarView::_SetDate(const year_month_day& date) {
  if (!date.ok()) {
    return false;
  }

  if (fDate == date) {
    return true;
  }

  if (fDate.year() == date.year() && fDate.month() == date.month()) {
    fDate = date;

    // update focus and selection
    _SetToDay();
  } else {
    fDate = date;

    _SetupDayNumbers();
    _SetupWeekNumbers();
  }
  Invalidate();

  return true;
}

int32 CalendarView::StartOfWeek() const { return fStartOfWeek; }

void CalendarView::SetStartOfWeek(int32 startOfWeek) {
  if (fStartOfWeek == startOfWeek || startOfWeek < 1 || startOfWeek > 7) {
    return;
  }

  fStartOfWeek = startOfWeek;

  _SetupDayNames();
  _SetupDayNumbers();
  _SetupWeekNumbers();

  Invalidate();
}

bool CalendarView::IsDayNameHeaderVisible() const {
  return fDayNameHeaderVisible;
}

void CalendarView::SetDayNameHeaderVisible(bool visible) {
  if (fDayNameHeaderVisible == visible) {
    return;
  }

  fDayNameHeaderVisible = visible;
  InvalidateLayout();
  Invalidate();
}

void CalendarView::UpdateDayNameHeader() {
  if (!fDayNameHeaderVisible) {
    return;
  }

  _SetupDayNames();
  Invalidate();
}

bool CalendarView::IsWeekNumberHeaderVisible() const {
  return fWeekNumberHeaderVisible;
}

void CalendarView::SetWeekNumberHeaderVisible(bool visible) {
  if (fWeekNumberHeaderVisible == visible) {
    return;
  }

  fWeekNumberHeaderVisible = visible;
  InvalidateLayout();
  Invalidate();
}

std::string CalendarView::MonthName(int32 month) {
  struct tm time = {};
  time.tm_year = 2000 - 1900;
  time.tm_mon = std::clamp(month, 1, 12) - 1;
  time.tm_mday = 1;
#if defined(__GLIBC__)
  // the name on its own (nominative), not as in a date
  return FormatTime(time, "%OB");
#else
  return FormatTime(time, "%B");
#endif
}

std::string CalendarView::DayName(int32 weekday, int32 style) {
  // 1 January 2024 was a Monday
  struct tm time = {};
  time.tm_year = 2024 - 1900;
  time.tm_mon = 0;
  time.tm_mday = std::clamp(weekday, 1, 7);
  time.tm_wday = time.tm_mday % 7;
  time.tm_yday = time.tm_mday - 1;

  if (style == 0) {
    return FormatTime(time, "%A");
  }
  std::string name = FormatTime(time, "%a");
  if (style == 1) {
    return name;
  }
  return FirstCharacter(name);
}

int32 CalendarView::LocaleStartOfWeek() {
#if defined(__GLIBC__)
  // glibc: _NL_TIME_FIRST_WEEKDAY counts from the day _NL_TIME_WEEK_1STDAY
  // names (19971130, a Sunday, in most locales), 1 for that day
  locale_t locale = newlocale(LC_TIME_MASK, "", (locale_t)0);
  if (locale == (locale_t)0) {
    return 1;
  }
  const int firstWeekday = static_cast<unsigned char>(
      nl_langinfo_l(_NL_TIME_FIRST_WEEKDAY, locale)[0]);
  // a number (yyyymmdd) in place of the string pointer
  const auto date = static_cast<unsigned int>(reinterpret_cast<std::uintptr_t>(
      nl_langinfo_l(_NL_TIME_WEEK_1STDAY, locale)));
  freelocale(locale);

  // the day of _NL_TIME_WEEK_1STDAY: 1 Monday ... 7 Sunday
  const year_month_day base = MakeDate(static_cast<int32>(date / 10000),
                                       static_cast<int32>((date / 100) % 100),
                                       static_cast<int32>(date % 100));
  if (!base.ok() || firstWeekday < 1 || firstWeekday > 7) {
    return 1;
  }
  return (DayOfWeek(base) - 1 + firstWeekday - 1) % 7 + 1;
#else
  return 1;
#endif
}

void CalendarView::_InitObject() {
  fDate = CurrentDate();

  fStartOfWeek = LocaleStartOfWeek();

  _SetupDayNames();
  _SetupDayNumbers();
  _SetupWeekNumbers();
}

void CalendarView::_SetToDay() {
  year_month_day date = fDate.year() / fDate.month() / 1;
  if (!date.ok()) {
    return;
  }

  const int32 firstDayOffset = (7 + DayOfWeek(date) - fStartOfWeek) % 7;

  int32 day = 1 - firstDayOffset;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      if (day == Day()) {
        fFocusedDay.SetTo(row, column);
        fSelectedDay.SetTo(row, column);
        return;
      }
      day++;
    }
  }

  fFocusedDay.SetTo(0, 0);
  fSelectedDay.SetTo(0, 0);
}

void CalendarView::_SetToCurrentDay() {
  year_month_day date = fCurrentDate.year() / fCurrentDate.month() / 1;
  if (!date.ok()) {
    return;
  }
  if (fDate.year() != date.year() || fDate.month() != date.month()) {
    fCurrentDay.SetTo(-1, -1);
    return;
  }
  const int32 firstDayOffset = (7 + DayOfWeek(date) - fStartOfWeek) % 7;

  int32 day = 1 - firstDayOffset;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      if (day ==
          static_cast<int32>(static_cast<unsigned>(fCurrentDate.day()))) {
        fCurrentDay.SetTo(row, column);
        return;
      }
      day++;
    }
  }

  fCurrentDay.SetTo(-1, -1);
}

void CalendarView::_GetYearMonthForSelection(const Selection& selection,
                                             int32* year, int32* month) const {
  year_month_day startOfMonth = fDate.year() / fDate.month() / 1;
  const int32 firstDayOffset = (7 + DayOfWeek(startOfMonth) - fStartOfWeek) % 7;
  const int32 daysInMonth = DaysInMonth(startOfMonth);

  year_month_day date = startOfMonth;
  const int32 dayOffset = selection.row * 7 + selection.column;
  if (dayOffset < firstDayOffset) {
    date = AddMonths(date, -1);
  } else if (dayOffset >= firstDayOffset + daysInMonth) {
    date = AddMonths(date, 1);
  }
  if (year != NULL) {
    *year = static_cast<int32>(date.year());
  }
  if (month != NULL) {
    *month = static_cast<int32>(static_cast<unsigned>(date.month()));
  }
}

void CalendarView::_GetPreferredSize(float* _width, float* _height) {
  const float height = ViewFontHeight(this) + 4.0f;

  int32 rows = 7;
  if (!fDayNameHeaderVisible) {
    rows = 6;
  }

  // height = font height * rows + 8 px border
  *_height = height * static_cast<float>(rows) + 8.0f;

  float width = 0.0;
  for (int32 column = 0; column < 7; ++column) {
    float tmp = StringWidth(fDayNames[column]) + 2.0f;
    width = tmp > width ? tmp : width;
  }

  int32 columns = 8;
  if (!fWeekNumberHeaderVisible) {
    columns = 7;
  }

  // width = max width day name * 8 column + 8 px border
  *_width = width * static_cast<float>(columns) + 8.0f;
}

void CalendarView::_SetupDayNames() {
  int32 style = 0;
  float width, height;
  while (style != kDayNameStyleCount) {
    _PopulateDayNames(style);
    GetPreferredSize(&width, &height);
    if (width < Bounds().Width()) {
      return;
    }
    style++;
  }
}

void CalendarView::_PopulateDayNames(int32 style) {
  for (int32 i = 0; i <= 6; ++i) {
    fDayNames[i] = DayName(1 + (fStartOfWeek - 1 + i) % 7, style);
  }
}

void CalendarView::_SetupDayNumbers() {
  year_month_day startOfMonth = fDate.year() / fDate.month() / 1;
  if (!startOfMonth.ok()) {
    return;
  }

  fFocusedDay.SetTo(0, 0);
  fSelectedDay.SetTo(0, 0);
  fCurrentDay.SetTo(-1, -1);

  const int32 daysInMonth = DaysInMonth(startOfMonth);
  const int32 firstDayOffset = (7 + DayOfWeek(startOfMonth) - fStartOfWeek) % 7;

  // calc the last day one month before
  year_month_day lastDayInMonthBefore = AddDays(startOfMonth, -1);
  const int32 lastDayBefore = DaysInMonth(lastDayInMonthBefore);

  const bool currentMonth = fDate.month() == fCurrentDate.month() &&
                            fDate.year() == fCurrentDate.year();
  const int32 currentDay =
      static_cast<int32>(static_cast<unsigned>(fCurrentDate.day()));

  int32 counter = 0;
  int32 firstDayAfter = 1;
  for (int32 row = 0; row < 6; ++row) {
    for (int32 column = 0; column < 7; ++column) {
      int32 day = 1 + counter - firstDayOffset;
      if (counter < firstDayOffset) {
        day += lastDayBefore;
      } else if (counter >= firstDayOffset + daysInMonth) {
        day = firstDayAfter++;
      } else if (day == Day()) {
        fFocusedDay.SetTo(row, column);
        fSelectedDay.SetTo(row, column);
      }
      if (day == currentDay && counter >= firstDayOffset &&
          counter < firstDayOffset + daysInMonth && currentMonth) {
        fCurrentDay.SetTo(row, column);
      }

      counter++;
      fDayNumbers[row][column] = std::to_string(day);
    }
  }
}

void CalendarView::_SetupWeekNumbers() {
  year_month_day date = fDate.year() / fDate.month() / 1;
  if (!date.ok()) {
    return;
  }

  for (int32 row = 0; row < 6; ++row) {
    fWeekNumbers[row] = std::to_string(WeekNumber(date));
    date = AddDays(date, 7);
  }
}

void CalendarView::_DrawDay(DrawContext& context, int32 currRow,
                            int32 currColumn, int32 row, int32 column,
                            int32 counter, gfx::Rect frame, const char* text,
                            bool focus, bool highlight) {
  year_month_day startOfMonth = fDate.year() / fDate.month() / 1;
  const int32 firstDayOffset = (7 + DayOfWeek(startOfMonth) - fStartOfWeek) % 7;
  const int32 daysMonth = DaysInMonth(startOfMonth);

  bool enabled = true;
  bool selected = false;
  // check for the current date
  if (currRow == row && currColumn == column) {
    selected = true;  // draw current date selected
    if (counter <= firstDayOffset || counter > firstDayOffset + daysMonth) {
      enabled = false;   // days of month before or after
      selected = false;  // not selected but able to get focus
    }
  } else {
    if (counter <= firstDayOffset || counter > firstDayOffset + daysMonth) {
      enabled = false;  // days of month before or after
    }
  }

  DrawDay(context, frame, text, selected, enabled, focus, highlight);
}

void CalendarView::_DrawDays(DrawContext& context) {
  gfx::Rect frame = _FirstCalendarItemFrame();

  const int32 currRow = fSelectedDay.row;
  const int32 currColumn = fSelectedDay.column;

  const bool isFocus = IsFocus();
  const int32 focusRow = fFocusedDay.row;
  const int32 focusColumn = fFocusedDay.column;

  const int32 highlightRow = fCurrentDay.row;
  const int32 highlightColumn = fCurrentDay.column;

  int32 counter = 0;
  for (int32 row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (int32 column = 0; column < 7; ++column) {
      counter++;
      const char* day = fDayNumbers[row][column].c_str();
      bool focus = isFocus && focusRow == row && focusColumn == column;
      bool highlight = highlightRow == row && highlightColumn == column;
      _DrawDay(context, currRow, currColumn, row, column, counter, tmp, day,
               focus, highlight);

      tmp.OffsetBy(tmp.Width(), 0.0);
    }
    frame.OffsetBy(0.0, frame.Height());
  }
}

void CalendarView::_DrawDayHeader(DrawContext& context) {
  if (!fDayNameHeaderVisible) {
    return;
  }

  int32 offset = 1;
  int32 columns = 8;
  if (!fWeekNumberHeaderVisible) {
    offset = 0;
    columns = 7;
  }

  gfx::Rect frame = gfx::Rect::FromSize(gfx::Point{4.0, 4.0}, _CellSize());

  for (int32 i = 0; i < columns; ++i) {
    if (i == 0 && fWeekNumberHeaderVisible) {
      DrawDayName(context, frame, "");
      frame.OffsetBy(frame.Width(), 0.0);
      continue;
    }
    DrawDayName(context, frame, fDayNames[i - offset].c_str());
    frame.OffsetBy(frame.Width(), 0.0);
  }
}

void CalendarView::_DrawWeekHeader(DrawContext& context) {
  if (!fWeekNumberHeaderVisible) {
    return;
  }

  gfx::Rect frame = gfx::Rect::FromSize(gfx::Point{4.0, 4.0}, _CellSize());
  if (fDayNameHeaderVisible) {
    frame.OffsetBy(0.0, frame.Height());
  }

  for (int32 row = 0; row < 6; ++row) {
    DrawWeekNumber(context, frame, fWeekNumbers[row].c_str());
    frame.OffsetBy(0.0, frame.Height());
  }
}

void CalendarView::_DrawItem(DrawContext& context, gfx::Rect frame,
                             const char* text, bool isSelected, bool isEnabled,
                             bool focus, bool isHighlight) {
  const Palette& palette = context.palette;
  gfx::Color textColor = palette.Get(BColorWhich::ListItemText);
  gfx::Color bgColor = palette.Get(BColorWhich::ListBackground);
  float tintDisabled = kLighten2Tint;
  float tintHighlight = kLighten1Tint;

  if (textColor.r + textColor.g + textColor.b > 125 * 3 / 255.0f) {
    tintDisabled = kDarken2Tint;
  }

  if (bgColor.r + bgColor.g + bgColor.b > 125 * 3 / 255.0f) {
    tintHighlight = kDarken1Tint;
  }

  gfx::Color fillColor = bgColor;
  if (isSelected) {
    fillColor = palette.Get(BColorWhich::ListSelectedBackground);
    textColor = palette.Get(BColorWhich::ListSelectedItemText);
  } else if (isHighlight) {
    fillColor = TintColor(bgColor, tintHighlight);
  }

  context.canvas.FillRect(frame.InsetByCopy(1.0, 1.0),
                          gfx::Paint{.color = fillColor});

  if (focus) {
    gfx::Color focusColor = palette.Get(BColorWhich::KeyboardNavigation);
    context.canvas.StrokeRect(frame.InsetByCopy(1.0, 1.0),
                              gfx::Paint{.color = focusColor});

    if (!isSelected) {
      textColor = focusColor;
    }
  }

  if (!isEnabled) {
    textColor = TintColor(textColor, tintDisabled);
  }

  BFont font;
  GetFont(&font);
  if (isHighlight) {
    font.SetFace(BFontFace::Bold);
  } else {
    font.SetFace(BFontFace::Regular);
  }
  DrawContext textContext{context.canvas, context.caps,  context.palette,
                          context.text,   context.scale, &font};

  FontHeight fontHeight;
  font.GetHeight(&fontHeight);
  const float x = frame.x0 + (frame.Width() - font.StringWidth(text)) / 2.0f;
  const float baseline =
      frame.y0 +
      (frame.Height() - fontHeight.ascent - fontHeight.descent) / 2.0f +
      fontHeight.ascent;
  Look().DrawLabel(textContext, text, fillColor, {}, gfx::Point{x, baseline},
                   &textColor);
}

void CalendarView::_UpdateCurrentDate() {
  year_month_day date = CurrentDate();

  if (!date.ok()) {
    return;
  }
  if (date == fCurrentDate) {
    return;
  }

  fCurrentDate = date;

  _SetToCurrentDay();
  Invalidate();
}

gfx::Size CalendarView::_CellSize() const {
  // NewGUI port: Haiku placed the items at fractions of its inclusive
  // bounds, overlapping by a pixel; here the 4 pixel border is taken off,
  // and the rest divided evenly.
  int32 rows = 7;
  int32 columns = 8;

  if (!fDayNameHeaderVisible) {
    rows = 6;
  }

  if (!fWeekNumberHeaderVisible) {
    columns = 7;
  }

  const gfx::Rect bounds = Bounds();
  return gfx::Size{
      std::max(0.0f, (bounds.Width() - 8.0f) / static_cast<float>(columns)),
      std::max(0.0f, (bounds.Height() - 8.0f) / static_cast<float>(rows))};
}

gfx::Rect CalendarView::_FirstCalendarItemFrame() const {
  const gfx::Size size = _CellSize();

  float offsetY = 4.0;
  if (fDayNameHeaderVisible) {
    offsetY += size.h;
  }

  float offsetX = 4.0;
  if (fWeekNumberHeaderVisible) {
    offsetX += size.w;
  }

  return gfx::Rect::FromSize(gfx::Point{offsetX, offsetY}, size);
}

gfx::Rect CalendarView::_SetNewSelectedDay(const gfx::Point& where) {
  gfx::Rect frame = _FirstCalendarItemFrame();

  for (int32 row = 0; row < 6; ++row) {
    gfx::Rect tmp = frame;
    for (int32 column = 0; column < 7; ++column) {
      if (tmp.Contains(where)) {
        fSelectedDay.SetTo(row, column);
        int32 year;
        int32 month;
        _GetYearMonthForSelection(fSelectedDay, &year, &month);
        if (month == Month()) {
          // only change date if a day in the current month has been
          // selected
          int32 day = atoi(fDayNumbers[row][column].c_str());
          fDate = MakeDate(year, month, day);
        }
        return tmp;
      }
      tmp.OffsetBy(tmp.Width(), 0.0);
    }
    frame.OffsetBy(0.0, frame.Height());
  }

  return frame;
}

gfx::Rect CalendarView::_RectOfDay(const Selection& selection) const {
  gfx::Rect frame = _FirstCalendarItemFrame();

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
