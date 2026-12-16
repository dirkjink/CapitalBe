/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/date_box.hpp>

#include <libngui/messenger.hpp>
#include <libngui/widgets/button.hpp>

#include <string>

namespace capitalbe_app {

class CalendarButton : public ngui::widgets::Button {
 public:
  CalendarButton(DateBox* box);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;
  // NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
  void draw(ngui::look::DrawContext& context) override;

 private:
  void show_pop_up_calendar();
  void update_icon();
  void draw_icon(ngui::look::DrawContext& context, ngui::gfx::Rect rect);

  DateBox* date_box_;
  ngui::Messenger calendar_window_;
  std::string day_;
};

}  // namespace capitalbe_app
