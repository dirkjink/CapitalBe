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

#include <libngui/message.hpp>
#include <libngui/window.hpp>

namespace capitalbe_app {

class TransactionData;

class TransactionEditWindow : public ngui::Window {
 public:
  TransactionEditWindow(const TransactionData& trans);
  void message_received(ngui::Message* msg) override;

 private:
  SplitView* split_view_;
};

}  // namespace capitalbe_app
