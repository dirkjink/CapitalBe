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

class NumBox;

class NumBoxFilter : public AutoTextControlFilter {
 public:
  NumBoxFilter(NumBox* box);
  ngui::BFilterResult KeyFilter(const int32& key, const int32& mod) override;
};

class NumBox : public AutoTextControl {
 public:
  NumBox(const char* name, const char* label, const char* text,
         std::unique_ptr<ngui::BMessage> msg,
         ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                  ngui::BViewFlag::Navigable);

  bool Validate(bool alert = true);

  void UseTabFiltering(const bool& value) { fFilterTab = value; }
  bool IsTabFiltering() const { return fFilterTab; }

  void AllowNegatives(const bool& value);
  bool AllowsNegatives() const { return fAllowNegatives; }

 private:
  friend NumBoxFilter;
  bool fFilterTab;
  bool fAllowNegatives;
};
