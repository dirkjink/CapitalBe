/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/date_box.hpp>

#include <libngui/Button.hpp>
#include <libngui/Messenger.hpp>

#include <string>

namespace capitalbe_app {

class CalendarButton : public ngui::BButton {
 public:
  CalendarButton(DateBox* box);

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;
  // NewGUI port: draws the button and the icon over it (Haiku: an icon bitmap)
  void Draw(ngui::DrawContext& context) override;

 private:
  void show_pop_up_calendar();
  void update_icon();
  void draw_icon(ngui::DrawContext& context, ngui::gfx::Rect rect);

  DateBox* date_box_;
  ngui::BMessenger calendar_window_;
  std::string day_;
};

}  // namespace capitalbe_app
