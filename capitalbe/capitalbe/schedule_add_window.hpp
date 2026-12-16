/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/transaction_data.hpp>

#include <libngui/message.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/window.hpp>

namespace capitalbe_app {

class DateBox;
class NumBox;

class ScheduleAddWindow : public ngui::Window {
 public:
  ScheduleAddWindow(const ngui::gfx::Rect& window_frame,
                    const TransactionData& data);

  void message_received(ngui::Message* msg) override;

 private:
  DateBox* start_date_;
  ngui::widgets::RadioButton *repeat_always_, *repeat_limited_;
  ngui::widgets::Menu* interval_menu_;
  NumBox* repeat_count_;

  TransactionData trans_data_;
};

}  // namespace capitalbe_app
