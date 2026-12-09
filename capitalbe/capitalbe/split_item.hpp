/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>

#include <ngui/StringItem.h>

#include <string>

namespace capitalbe_app {

class SplitItem : public ngui::BStringItem {
 public:
  SplitItem();
  ~SplitItem() override;
  //  void DrawItem(BView *owner, BRect frame, bool complete = false);

  void set_category(const char* value);
  [[nodiscard]] const char* get_category() const;

  void set_amount(const Fixed& fixed);
  [[nodiscard]] Fixed get_amount() const;

  void set_memo(const char* value);
  [[nodiscard]] const char* get_memo() const;

 private:
  void update_label();
  std::string name_;
  Fixed amount_;
  std::string memo_;
};

}  // namespace capitalbe_app
