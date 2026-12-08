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

class NavTextBox;

class NavTextBoxFilter : public AutoTextControlFilter {
 public:
  NavTextBoxFilter(NavTextBox* box);
  ngui::BFilterResult KeyFilter(const int32& key, const int32& mod) override;
};

class NavTextBox : public AutoTextControl {
 public:
  NavTextBox(const char* name, const char* label, const char* text,
             std::unique_ptr<ngui::BMessage> msg,
             ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                      ngui::BViewFlag::Navigable);

  virtual bool Validate(const bool& alert = true);

  void UseTabFiltering(const bool& value) { fFilterTab = value; }
  bool IsTabFiltering() const { return fFilterTab; }

 private:
  friend NavTextBoxFilter;
  bool fFilterTab;
};
