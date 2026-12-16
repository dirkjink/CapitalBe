/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/auto_text_control.hpp>

#include <ctime>

namespace capitalbe_app {

class DateBox;

class DateBoxFilter : public AutoTextControlFilter {
 public:
  DateBoxFilter(DateBox* box);
  ngui::FilterResult key_filter(const std::int32_t& key,
                                const std::int32_t& mod) override;
};

class DateBox : public AutoTextControl {
 public:
  DateBox(const char* name, const char* label, const char* text,
          std::unique_ptr<ngui::Message> msg,
          ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                  ngui::ViewFlag::navigable);

  void set_date(const time_t& date) { current_date_ = date; }
  [[nodiscard]] time_t get_date() const { return current_date_; }
  bool validate(const bool& alert = true);
  void use_tab_filtering(const bool& value) { filter_tab_ = value; }
  [[nodiscard]] bool is_tab_filtering() const { return filter_tab_; }

 private:
  friend DateBoxFilter;
  time_t current_date_;
  bool filter_tab_{true};
};

}  // namespace capitalbe_app
