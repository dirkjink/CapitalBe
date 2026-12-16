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

class NumBox;

class NumBoxFilter : public AutoTextControlFilter {
 public:
  NumBoxFilter(NumBox* box);
  ngui::FilterResult key_filter(const std::int32_t& key,
                                const std::int32_t& mod) override;
};

class NumBox : public AutoTextControl {
 public:
  NumBox(const char* name, const char* label, const char* text,
         std::unique_ptr<ngui::Message> msg,
         ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                 ngui::ViewFlag::navigable);

  bool validate(bool alert = true);

  void use_tab_filtering(const bool& value) { filter_tab_ = value; }
  [[nodiscard]] bool is_tab_filtering() const { return filter_tab_; }

  void allow_negatives(const bool& value);
  [[nodiscard]] bool allows_negatives() const { return allow_negatives_; }

 private:
  friend NumBoxFilter;
  bool filter_tab_{true};
  bool allow_negatives_{true};
};

}  // namespace capitalbe_app
