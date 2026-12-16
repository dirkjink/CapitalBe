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

inline constexpr std::uint32_t m_payee_autocomplete =
    ngui::four_char_code("acpy");

class PayeeBox;

class PayeeBoxFilter : public AutoTextControlFilter {
 public:
  PayeeBoxFilter(PayeeBox* box);
  ngui::FilterResult key_filter(const std::int32_t& key,
                                const std::int32_t& mod) override;
};

class PayeeBox : public AutoTextControl {
 public:
  PayeeBox(const char* name, const char* label, const char* text,
           std::unique_ptr<ngui::Message> msg,
           ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                   ngui::ViewFlag::navigable);

  bool validate(const bool& showalert = true);

 private:
  friend PayeeBoxFilter;
};

}  // namespace capitalbe_app
