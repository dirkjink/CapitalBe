/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <capitalbe/auto_text_control.hpp>

namespace capitalbe_app {

class NavTextBox;

class NavTextBoxFilter : public AutoTextControlFilter {
 public:
  NavTextBoxFilter(NavTextBox* box);
  ngui::BFilterResult key_filter(const int32& key, const int32& mod) override;
};

class NavTextBox : public AutoTextControl {
 public:
  NavTextBox(const char* name, const char* label, const char* text,
             std::unique_ptr<ngui::BMessage> msg,
             ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                      ngui::BViewFlag::Navigable);

  virtual bool validate(const bool& alert = true);

  void use_tab_filtering(const bool& value) { filter_tab_ = value; }
  [[nodiscard]] bool is_tab_filtering() const { return filter_tab_; }

 private:
  friend NavTextBoxFilter;
  bool filter_tab_{true};
};

}  // namespace capitalbe_app
