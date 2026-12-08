/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/auto_text_control.hpp>

#include <time.h>

class DateBox;

class DateBoxFilter : public AutoTextControlFilter {
 public:
  DateBoxFilter(DateBox* box);
  ngui::BFilterResult KeyFilter(const int32& key, const int32& mod) override;
};

class DateBox : public AutoTextControl {
 public:
  DateBox(const char* name, const char* label, const char* text,
          std::unique_ptr<ngui::BMessage> msg,
          ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                   ngui::BViewFlag::Navigable);

  void SetDate(const time_t& date) { fCurrentDate = date; }
  time_t GetDate() const { return fCurrentDate; }
  bool Validate(const bool& alert = true);
  void UseTabFiltering(const bool& value) { fFilterTab = value; }
  bool IsTabFiltering() const { return fFilterTab; }

 private:
  friend DateBoxFilter;
  time_t fCurrentDate;
  bool fFilterTab;
};
