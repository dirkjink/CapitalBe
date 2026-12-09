/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <ngui/Menu.h>
#include <ngui/Message.h>
#include <ngui/RadioButton.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <capitalbe/transaction_data.hpp>

namespace capitalbe_app {

class DateBox;
class NumBox;

class ScheduleAddWindow : public ngui::BWindow {
 public:
  ScheduleAddWindow(const ngui::gfx::Rect& frame, const TransactionData& data);

  void MessageReceived(ngui::BMessage* msg) override;

 private:
  DateBox* start_date_;
  ngui::BRadioButton *repeat_always_, *repeat_limited_;
  ngui::BMenu* interval_menu_;
  NumBox* repeat_count_;

  TransactionData trans_data_;
};

}  // namespace capitalbe_app
