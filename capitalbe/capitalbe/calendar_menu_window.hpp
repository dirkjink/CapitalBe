/*
 * Copyight 2017 Akshay Agarwal, agarwal.akshay.akshay8@gmail.com
 * Copyright 2008 Karsten Heimrich, host.haiku@gmx.de. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/Messenger.hpp>
#include <libngui/Window.hpp>

#include <ctime>
#include <memory>

namespace ngui {
class BButton;
class BMessage;
class BStringView;
}  // namespace ngui

namespace capitalbe_app {

class CalendarView;

/*! NewGUI port: a window of its own thread (BLooper::Run()); the date the
    user chose goes to \a handler (a messenger to it is made in the
    constructor, on \a handler's thread) as the invocation message with
    "day", "month" and "year".
*/
class CalendarMenuWindow : public ngui::BWindow {
 public:
  CalendarMenuWindow(ngui::BHandler* handler, ngui::gfx::Point where);
  ~CalendarMenuWindow() override;
  CalendarMenuWindow(const CalendarMenuWindow&) = delete;
  CalendarMenuWindow(CalendarMenuWindow&&) = delete;
  CalendarMenuWindow& operator=(const CalendarMenuWindow&) = delete;
  CalendarMenuWindow& operator=(CalendarMenuWindow&&) = delete;

  // NewGUI port: hides BWindow::Show(), which is not virtual
  void Show();
  void WindowActivated(bool active) override;
  void MessageReceived(ngui::BMessage* message) override;
  void set_date(time_t date);
  void set_invocation_message(std::unique_ptr<ngui::BMessage> message);

 private:
  void update_date(int32 year, int32 month, int32 day);
  static std::unique_ptr<ngui::BButton> setup_button(const char* label,
                                                     uint32 what, float height);

  static constexpr int invokation_message = 1000;
  static const int month_down_message = 1001;
  static const int month_up_message = 1002;
  static const int year_down_message = 1003;
  static const int year_up_message = 1004;

  ngui::BStringView* year_label_{nullptr};
  ngui::BStringView* month_label_{nullptr};
  CalendarView* calendar_view_{nullptr};
  ngui::BMessenger handler_;
  std::unique_ptr<ngui::BMessage> invocation_message_;
  bool suppress_first_close_{true};
};

}  // namespace capitalbe_app
