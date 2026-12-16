/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/messenger.hpp>
#include <libngui/window.hpp>

#include <ctime>
#include <memory>

namespace ngui {
class Message;
}  // namespace ngui

namespace ngui::widgets {
class Button;
class Label;
}  // namespace ngui::widgets

namespace capitalbe_app {

class CalendarView;

/*! NewGUI port: a window of its own thread (Looper::run()); the date the
    user chose goes to \a handler (a messenger to it is made in the
    constructor, on \a handler's thread) as the invocation message with
    "day", "month" and "year".
*/
class CalendarMenuWindow : public ngui::Window {
 public:
  CalendarMenuWindow(ngui::Handler* handler, ngui::gfx::Point where);
  ~CalendarMenuWindow() override;
  CalendarMenuWindow(const CalendarMenuWindow&) = delete;
  CalendarMenuWindow(CalendarMenuWindow&&) = delete;
  CalendarMenuWindow& operator=(const CalendarMenuWindow&) = delete;
  CalendarMenuWindow& operator=(CalendarMenuWindow&&) = delete;

  // NewGUI port: hides Window::show(), which is not virtual
  void show();
  void window_activated(bool active) override;
  void message_received(ngui::Message* message) override;
  void set_date(time_t date);
  void set_invocation_message(std::unique_ptr<ngui::Message> message);

 private:
  void update_date(std::int32_t year, std::int32_t month, std::int32_t day);
  static std::unique_ptr<ngui::widgets::Button> setup_button(const char* label,
                                                             std::uint32_t what,
                                                             float height);

  static constexpr int invokation_message = 1000;
  static const int month_down_message = 1001;
  static const int month_up_message = 1002;
  static const int year_down_message = 1003;
  static const int year_up_message = 1004;

  ngui::widgets::Label* year_label_{nullptr};
  ngui::widgets::Label* month_label_{nullptr};
  CalendarView* calendar_view_{nullptr};
  ngui::Messenger handler_;
  std::unique_ptr<ngui::Message> invocation_message_;
  bool suppress_first_close_{true};
};

}  // namespace capitalbe_app
