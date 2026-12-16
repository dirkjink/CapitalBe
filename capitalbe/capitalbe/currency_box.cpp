/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia
 */
#include <capitalbe/currency_box.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/interface_defs.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

CurrencyBoxFilter::CurrencyBoxFilter(CurrencyBox* box)
    : NavTextBoxFilter(box) {}

FilterResult CurrencyBoxFilter::key_filter(const std::int32_t& key,
                                           const std::int32_t& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::tab &&
      (dynamic_cast<NavTextBox*>(text_control()))->is_tab_filtering()) {
    if (has_modifier(mod, Modifier::shift)) {
      send_message(Message(m_previous_field));
    } else {
      send_message(Message(m_next_field));
    }
    return FilterResult::skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  return FilterResult::dispatch;
}

CurrencyBox::CurrencyBox(const char* name, const char* label, const char* text,
                         std::unique_ptr<Message> msg, ViewFlags flags)
    : NavTextBox(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<CurrencyBoxFilter>(this));

  constexpr std::string_view amount_disallowed =
      " `~!@#%^&*()_-+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?/qwertyuiopasdfghjklzxcvbnm";
  for (const char c : amount_disallowed) {
    text_view()->disallow_char(static_cast<unsigned char>(c));
  }
  set_character_limit(20);
}

bool CurrencyBox::validate(const bool& alert) {
  if (text().empty()) {
    set_text("0");
  }

  Fixed amount;
  if (current_locale().string_to_currency(std::string(text()).c_str(),
                                          amount) != Status::ok) {
    if (alert) {
      show_alert(LIBNGUI_TRANSLATE_CONTEXT(
                     "CapitalBe didn't understand the amount", "TextInput"),
                 LIBNGUI_TRANSLATE_CONTEXT(
                     "There may be a typo or the wrong kind of currency symbol "
                     "for this account.",
                     "TextInput"));
      make_focus(true);
    }
    return false;
  }

  std::string string;
  current_locale().currency_to_string(amount, string);
  set_text(string);
  return true;
}

}  // namespace capitalbe_app
