/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/split_view.hpp>

#include <libngui/Message.hpp>
#include <libngui/Window.hpp>

namespace capitalbe_app {

class TransactionData;

class TransactionEditWindow : public ngui::BWindow {
 public:
  TransactionEditWindow(const TransactionData& trans);
  void MessageReceived(ngui::BMessage* msg) override;

 private:
  SplitView* split_view_;
};

}  // namespace capitalbe_app
