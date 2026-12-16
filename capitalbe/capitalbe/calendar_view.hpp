/*
 * Copyright 2007-2011, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Ported from Haiku: headers/private/shared/CalendarView.h (commit b1d497bb69),
 * Haiku's private BCalendarView, as an application class on NewGUI.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/invoker.hpp>
#include <libngui/view.hpp>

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
    carry the date in the std::int32_t fields "year", "month" (1 to 12) and
   "day".

    Differences to Haiku's BCalendarView: BDate gives way to the year, month
    and day as numbers, or a time_t (local midnight of the day); weekdays
    are numbered as BWeekday was (1 Monday ... 7 Sunday). The view draws
    itself whole (NewGUI records every view whole), no archiving, no
    observers (InvokeNotify()); the day names come from the C++ library's
    locale, as NewGUI's BDateFormat has no GetDayName().
*/
class CalendarView : public ngui::View, public ngui::Invoker {
 public:
  CalendarView(ngui::gfx::Rect frame, const char* name,
               ngui::ResizingMode resize_mask = ngui::follow_left_top,
               ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                       ngui::ViewFlag::frame_events |
                                       ngui::ViewFlag::navigable |
                                       ngui::ViewFlag::pulse_needed);

  CalendarView(const char* name,
               ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                       ngui::ViewFlag::frame_events |
                                       ngui::ViewFlag::navigable |
                                       ngui::ViewFlag::pulse_needed);

  ~CalendarView() override;
  CalendarView(const CalendarView&) = delete;
  CalendarView& operator=(const CalendarView&) = delete;
  CalendarView(CalendarView&&) = delete;
  CalendarView& operator=(CalendarView&&) = delete;

  void attached_to_window() override;

  void frame_resized(float width, float height) override;

  void draw(ngui::look::DrawContext& context) override;

  virtual void draw_day(ngui::look::DrawContext& context, ngui::gfx::Rect frame,
                        const char* text, bool is_selected = false,
                        bool is_enabled = true, bool focus = false,
                        bool highlight = false);
  virtual void draw_day_name(ngui::look::DrawContext& context,
                             ngui::gfx::Rect frame, const char* text);
  virtual void draw_week_number(ngui::look::DrawContext& context,
                                ngui::gfx::Rect frame, const char* text);

  [[nodiscard]] std::uint32_t selection_command() const;
  [[nodiscard]] ngui::Message* selection_message() const;
  void set_selection_message(std::unique_ptr<ngui::Message> message);

  [[nodiscard]] std::uint32_t invocation_command() const;
  [[nodiscard]] ngui::Message* invocation_message() const;
  virtual void set_invocation_message(std::unique_ptr<ngui::Message> message);

  void make_focus(bool state = true) override;
  std::expected<void, ngui::Error> invoke(
      const ngui::Message* to_send = nullptr) override;

  void mouse_down(ngui::gfx::Point where) override;

  void key_down(std::string_view bytes) override;

  void pulse() override;

  void resize_to_preferred() override;
  void get_preferred_size(float* width, float* height) override;

  ngui::gfx::Size max_size() override;
  ngui::gfx::Size min_size() override;
  ngui::gfx::Size preferred_size() override;

  [[nodiscard]] std::int32_t day() const;
  [[nodiscard]] std::int32_t month() const;
  [[nodiscard]] std::int32_t year() const;

  bool set_day(std::int32_t day);
  bool set_month(std::int32_t month);
  bool set_year(std::int32_t year);

  // Local midnight of the date.
  [[nodiscard]] time_t date() const;
  // The local date of \a date.
  bool set_date(time_t date);
  bool set_date(std::int32_t year, std::int32_t month, std::int32_t day);

  // 1 Monday ... 7 Sunday (Haiku's BWeekday)
  [[nodiscard]] std::int32_t start_of_week() const;
  void set_start_of_week(std::int32_t start_of_week);

  [[nodiscard]] bool is_day_name_header_visible() const;
  void set_day_name_header_visible(bool visible);
  void update_day_name_header();

  [[nodiscard]] bool is_week_number_header_visible() const;
  void set_week_number_header_visible(bool visible);

  // NewGUI port: Haiku's BDateFormat::GetMonthName() and GetDayName(), which
  // NewGUI's DateFormat lacks, from the user's locale. \a month 1 to 12,
  // \a weekday 1 Monday ... 7 Sunday; \a style 0 full ("Monday"), 1
  // abbreviated ("Mon"), 2 one character ("M").
  static std::string month_name(std::int32_t month);
  static std::string day_name(std::int32_t weekday, std::int32_t style = 0);
  // The locale's first day of the week (BDateFormat::GetStartOfWeek()),
  // Monday where it cannot be told.
  static std::int32_t locale_start_of_week();

 private:
  struct Selection {
    Selection() = default;

    void set_to(std::int32_t new_row, std::int32_t new_column) {
      row = new_row;
      column = new_column;
    }

    std::int32_t row{0};
    std::int32_t column{0};

    bool operator==(const Selection& s) const = default;
  };

  void init_object();

  bool set_ymd(const std::chrono::year_month_day& date);

  void set_to_day();
  void set_to_current_day();
  void get_year_month_for_selection(const Selection& selection,
                                    std::int32_t* year,
                                    std::int32_t* month) const;
  void compute_preferred_size(float* width, float* height);

  void setup_day_names();
  void setup_day_numbers();
  void setup_week_numbers();

  void populate_day_names(std::int32_t style);

  void draw_days(ngui::look::DrawContext& context);
  void draw_day_header(ngui::look::DrawContext& context);
  void draw_week_header(ngui::look::DrawContext& context);
  void draw_day_cell(ngui::look::DrawContext& context, std::int32_t curr_row,
                     std::int32_t curr_column, std::int32_t row,
                     std::int32_t column, std::int32_t counter,
                     ngui::gfx::Rect frame, const char* text,
                     bool focus = false, bool highlight = false);
  void draw_item(ngui::look::DrawContext& context, ngui::gfx::Rect frame,
                 const char* text, bool is_selected = false,
                 bool is_enabled = true, bool focus = false,
                 bool highlight = false);

  void update_current_date();

  [[nodiscard]] ngui::gfx::Size cell_size() const;
  [[nodiscard]] ngui::gfx::Rect first_calendar_item_frame() const;
  ngui::gfx::Rect set_new_selected_day(const ngui::gfx::Point& where);

  [[nodiscard]] ngui::gfx::Rect rect_of_day(const Selection& selection) const;

  std::unique_ptr<ngui::Message> selection_message_;

  std::chrono::year_month_day date_;
  std::chrono::year_month_day current_date_;

  Selection focused_day_;
  Selection selected_day_;
  Selection current_day_;

  std::int32_t start_of_week_;
  bool day_name_header_visible_;
  bool week_number_header_visible_;

  std::array<std::string, 7> day_names_;
  std::array<std::string, 6> week_numbers_;
  std::array<std::array<std::string, 7>, 6> day_numbers_;
};

}  // namespace capitalbe_app
