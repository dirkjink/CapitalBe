/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/nav_text_box.hpp>

namespace capitalbe_app {

class CurrencyBox;

class CurrencyBoxFilter : public NavTextBoxFilter {
 public:
  CurrencyBoxFilter(CurrencyBox* box);
  ngui::FilterResult key_filter(const std::int32_t& key,
                                const std::int32_t& mod) override;
};

class CurrencyBox : public NavTextBox {
 public:
  CurrencyBox(const char* name, const char* label, const char* text,
              std::unique_ptr<ngui::Message> msg,
              ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                      ngui::ViewFlag::navigable);

  // NewGUI port: overrides NavTextBox::validate() (was a hiding overload)
  bool validate(const bool& alert = true) override;

 private:
  friend CurrencyBoxFilter;
};

}  // namespace capitalbe_app
