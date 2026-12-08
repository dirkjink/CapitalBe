/*
 * Copyright 2007-2011, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Ported from Haiku: headers/private/shared/CalendarView.h (commit b1d497bb69),
 * Haiku's private BCalendarView, as an application class on NewGUI.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ngui/Invoker.h>
#include <ngui/View.h>

#include <chrono>
#include <memory>
#include <string>

#include <time.h>

/*! A month as a grid of days, with the names of the weekdays above and the
    week numbers on the left (Haiku's BCalendarView).

    A click or the arrow keys move the focus, a click on a day of the month
    selects it and sends the selection message; a double click, Enter or
    Space send the invocation message (the BInvoker's), Page Up and Page
    Down go to the previous or next month and send it too. Both messages
    carry the date in the int32 fields "year", "month" (1 to 12) and "day".

    Differences to Haiku's BCalendarView: BDate gives way to the year, month
    and day as numbers, or a time_t (local midnight of the day); weekdays
    are numbered as BWeekday was (1 Monday ... 7 Sunday). The view draws
    itself whole (NewGUI records every view whole), no archiving, no
    observers (InvokeNotify()); the day names come from the C++ library's
    locale, as NewGUI's BDateFormat has no GetDayName().
*/
class CalendarView : public ngui::BView, public ngui::BInvoker {
 public:
  CalendarView(ngui::gfx::Rect frame, const char* name,
               ngui::BResizingMode resizeMask = ngui::kFollowLeftTop,
               ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                        ngui::BViewFlag::FrameEvents |
                                        ngui::BViewFlag::Navigable |
                                        ngui::BViewFlag::PulseNeeded);

  CalendarView(const char* name,
               ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                        ngui::BViewFlag::FrameEvents |
                                        ngui::BViewFlag::Navigable |
                                        ngui::BViewFlag::PulseNeeded);

  virtual ~CalendarView();

  virtual void AttachedToWindow() override;

  virtual void FrameResized(float width, float height) override;

  virtual void Draw(ngui::DrawContext& context) override;

  virtual void DrawDay(ngui::DrawContext& context, ngui::gfx::Rect frame,
                       const char* text, bool isSelected = false,
                       bool isEnabled = true, bool focus = false,
                       bool highlight = false);
  virtual void DrawDayName(ngui::DrawContext& context, ngui::gfx::Rect frame,
                           const char* text);
  virtual void DrawWeekNumber(ngui::DrawContext& context, ngui::gfx::Rect frame,
                              const char* text);

  uint32 SelectionCommand() const;
  ngui::BMessage* SelectionMessage() const;
  virtual void SetSelectionMessage(std::unique_ptr<ngui::BMessage> message);

  uint32 InvocationCommand() const;
  ngui::BMessage* InvocationMessage() const;
  virtual void SetInvocationMessage(std::unique_ptr<ngui::BMessage> message);

  virtual void MakeFocus(bool state = true) override;
  virtual std::expected<void, ngui::Error> Invoke(
      const ngui::BMessage* message = nullptr) override;

  virtual void MouseDown(ngui::gfx::Point where) override;

  virtual void KeyDown(std::string_view bytes) override;

  virtual void Pulse() override;

  virtual void ResizeToPreferred() override;
  virtual void GetPreferredSize(float* width, float* height) override;

  virtual ngui::gfx::Size MaxSize() override;
  virtual ngui::gfx::Size MinSize() override;
  virtual ngui::gfx::Size PreferredSize() override;

  int32 Day() const;
  int32 Month() const;
  int32 Year() const;

  bool SetDay(int32 day);
  bool SetMonth(int32 month);
  bool SetYear(int32 year);

  // Local midnight of the date.
  time_t Date() const;
  // The local date of \a date.
  bool SetDate(time_t date);
  bool SetDate(int32 year, int32 month, int32 day);

  // 1 Monday ... 7 Sunday (Haiku's BWeekday)
  int32 StartOfWeek() const;
  void SetStartOfWeek(int32 startOfWeek);

  bool IsDayNameHeaderVisible() const;
  void SetDayNameHeaderVisible(bool visible);
  void UpdateDayNameHeader();

  bool IsWeekNumberHeaderVisible() const;
  void SetWeekNumberHeaderVisible(bool visible);

  // NewGUI port: Haiku's BDateFormat::GetMonthName() and GetDayName(), which
  // NewGUI's BDateFormat lacks, from the user's locale. \a month 1 to 12,
  // \a weekday 1 Monday ... 7 Sunday; \a style 0 full ("Monday"), 1
  // abbreviated ("Mon"), 2 one character ("M").
  static std::string MonthName(int32 month);
  static std::string DayName(int32 weekday, int32 style = 0);
  // The locale's first day of the week (BDateFormat::GetStartOfWeek()),
  // Monday where it cannot be told.
  static int32 LocaleStartOfWeek();

 private:
  struct Selection {
    Selection() : row(0), column(0) {}

    void SetTo(int32 _row, int32 _column) {
      row = _row;
      column = _column;
    }

    int32 row;
    int32 column;

    bool operator==(const Selection& s) const = default;
  };

  void _InitObject();

  bool _SetDate(const std::chrono::year_month_day& date);

  void _SetToDay();
  void _SetToCurrentDay();
  void _GetYearMonthForSelection(const Selection& selection, int32* year,
                                 int32* month) const;
  void _GetPreferredSize(float* width, float* height);

  void _SetupDayNames();
  void _SetupDayNumbers();
  void _SetupWeekNumbers();

  void _PopulateDayNames(int32 style);

  void _DrawDays(ngui::DrawContext& context);
  void _DrawDayHeader(ngui::DrawContext& context);
  void _DrawWeekHeader(ngui::DrawContext& context);
  void _DrawDay(ngui::DrawContext& context, int32 curRow, int32 curColumn,
                int32 row, int32 column, int32 counter, ngui::gfx::Rect frame,
                const char* text, bool focus = false, bool highlight = false);
  void _DrawItem(ngui::DrawContext& context, ngui::gfx::Rect frame,
                 const char* text, bool isSelected = false,
                 bool isEnabled = true, bool focus = false,
                 bool highlight = false);

  void _UpdateCurrentDate();

  ngui::gfx::Size _CellSize() const;
  ngui::gfx::Rect _FirstCalendarItemFrame() const;
  ngui::gfx::Rect _SetNewSelectedDay(const ngui::gfx::Point& where);

  ngui::gfx::Rect _RectOfDay(const Selection& selection) const;

 private:
  std::unique_ptr<ngui::BMessage> fSelectionMessage;

  std::chrono::year_month_day fDate;
  std::chrono::year_month_day fCurrentDate;

  Selection fFocusedDay;
  Selection fSelectedDay;
  Selection fCurrentDay;

  int32 fStartOfWeek;
  bool fDayNameHeaderVisible;
  bool fWeekNumberHeaderVisible;

  std::string fDayNames[7];
  std::string fWeekNumbers[6];
  std::string fDayNumbers[6][7];

  // hide copy constructor & assignment
  CalendarView(const CalendarView& view) = delete;
  CalendarView& operator=(const CalendarView& view) = delete;
};
