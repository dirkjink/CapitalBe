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

class DateBox;
class NumBox;

class ScheduleAddWindow : public ngui::BWindow {
 public:
  ScheduleAddWindow(const ngui::gfx::Rect& frame, const TransactionData& data);

  void MessageReceived(ngui::BMessage* msg) override;

 private:
  DateBox* fStartDate;
  ngui::BRadioButton *fRepeatAlways, *fRepeatLimited;
  ngui::BMenu* fIntervalMenu;
  NumBox* fRepeatCount;

  TransactionData fTransData;
};
