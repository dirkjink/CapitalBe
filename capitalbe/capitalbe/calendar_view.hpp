/*
 * Copyright 2007-2011, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Ported from Haiku: headers/private/shared/CalendarView.h (commit b1d497bb69),
 * Haiku's private BCalendarView, as an application class on NewGUI.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/Invoker.hpp>
#include <libngui/View.hpp>

#include <array>
#include <chrono>
#include <ctime>
#include <memory>
#include <string>

namespace capitalbe_app {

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
               ngui::BResizingMode resize_mask = ngui::kFollowLeftTop,
               ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                        ngui::BViewFlag::FrameEvents |
                                        ngui::BViewFlag::Navigable |
                                        ngui::BViewFlag::PulseNeeded);

  CalendarView(const char* name,
               ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                        ngui::BViewFlag::FrameEvents |
                                        ngui::BViewFlag::Navigable |
                                        ngui::BViewFlag::PulseNeeded);

  ~CalendarView() override;
  CalendarView(const CalendarView&) = delete;
  CalendarView& operator=(const CalendarView&) = delete;
  CalendarView(CalendarView&&) = delete;
  CalendarView& operator=(CalendarView&&) = delete;

  void AttachedToWindow() override;

  void FrameResized(float width, float height) override;

  void Draw(ngui::DrawContext& context) override;

  virtual void draw_day(ngui::DrawContext& context, ngui::gfx::Rect frame,
                        const char* text, bool is_selected = false,
                        bool is_enabled = true, bool focus = false,
                        bool highlight = false);
  virtual void draw_day_name(ngui::DrawContext& context, ngui::gfx::Rect frame,
                             const char* text);
  virtual void draw_week_number(ngui::DrawContext& context,
                                ngui::gfx::Rect frame, const char* text);

  [[nodiscard]] uint32 selection_command() const;
  [[nodiscard]] ngui::BMessage* selection_message() const;
  void set_selection_message(std::unique_ptr<ngui::BMessage> message);

  [[nodiscard]] uint32 invocation_command() const;
  [[nodiscard]] ngui::BMessage* invocation_message() const;
  virtual void set_invocation_message(std::unique_ptr<ngui::BMessage> message);

  void MakeFocus(bool state = true) override;
  std::expected<void, ngui::Error> Invoke(
      const ngui::BMessage* message = nullptr) override;

  void MouseDown(ngui::gfx::Point where) override;

  void KeyDown(std::string_view bytes) override;

  void Pulse() override;

  void ResizeToPreferred() override;
  void GetPreferredSize(float* width, float* height) override;

  ngui::gfx::Size MaxSize() override;
  ngui::gfx::Size MinSize() override;
  ngui::gfx::Size PreferredSize() override;

  [[nodiscard]] int32 day() const;
  [[nodiscard]] int32 month() const;
  [[nodiscard]] int32 year() const;

  bool set_day(int32 day);
  bool set_month(int32 month);
  bool set_year(int32 year);

  // Local midnight of the date.
  [[nodiscard]] time_t date() const;
  // The local date of \a date.
  bool set_date(time_t date);
  bool set_date(int32 year, int32 month, int32 day);

  // 1 Monday ... 7 Sunday (Haiku's BWeekday)
  [[nodiscard]] int32 start_of_week() const;
  void set_start_of_week(int32 start_of_week);

  [[nodiscard]] bool is_day_name_header_visible() const;
  void set_day_name_header_visible(bool visible);
  void update_day_name_header();

  [[nodiscard]] bool is_week_number_header_visible() const;
  void set_week_number_header_visible(bool visible);

  // NewGUI port: Haiku's BDateFormat::GetMonthName() and GetDayName(), which
  // NewGUI's BDateFormat lacks, from the user's locale. \a month 1 to 12,
  // \a weekday 1 Monday ... 7 Sunday; \a style 0 full ("Monday"), 1
  // abbreviated ("Mon"), 2 one character ("M").
  static std::string month_name(int32 month);
  static std::string day_name(int32 weekday, int32 style = 0);
  // The locale's first day of the week (BDateFormat::GetStartOfWeek()),
  // Monday where it cannot be told.
  static int32 locale_start_of_week();

 private:
  struct Selection {
    Selection() = default;

    void set_to(int32 new_row, int32 new_column) {
      row = new_row;
      column = new_column;
    }

    int32 row{0};
    int32 column{0};

    bool operator==(const Selection& s) const = default;
  };

  void init_object();

  bool set_ymd(const std::chrono::year_month_day& date);

  void set_to_day();
  void set_to_current_day();
  void get_year_month_for_selection(const Selection& selection, int32* year,
                                    int32* month) const;
  void get_preferred_size(float* width, float* height);

  void setup_day_names();
  void setup_day_numbers();
  void setup_week_numbers();

  void populate_day_names(int32 style);

  void draw_days(ngui::DrawContext& context);
  void draw_day_header(ngui::DrawContext& context);
  void draw_week_header(ngui::DrawContext& context);
  void draw_day_cell(ngui::DrawContext& context, int32 curr_row,
                     int32 curr_column, int32 row, int32 column, int32 counter,
                     ngui::gfx::Rect frame, const char* text,
                     bool focus = false, bool highlight = false);
  void draw_item(ngui::DrawContext& context, ngui::gfx::Rect frame,
                 const char* text, bool is_selected = false,
                 bool is_enabled = true, bool focus = false,
                 bool highlight = false);

  void update_current_date();

  [[nodiscard]] ngui::gfx::Size cell_size() const;
  [[nodiscard]] ngui::gfx::Rect first_calendar_item_frame() const;
  ngui::gfx::Rect set_new_selected_day(const ngui::gfx::Point& where);

  [[nodiscard]] ngui::gfx::Rect rect_of_day(const Selection& selection) const;

  std::unique_ptr<ngui::BMessage> selection_message_;

  std::chrono::year_month_day date_;
  std::chrono::year_month_day current_date_;

  Selection focused_day_;
  Selection selected_day_;
  Selection current_day_;

  int32 start_of_week_;
  bool day_name_header_visible_;
  bool week_number_header_visible_;

  std::array<std::string, 7> day_names_;
  std::array<std::string, 6> week_numbers_;
  std::array<std::array<std::string, 7>, 6> day_numbers_;
};

}  // namespace capitalbe_app
