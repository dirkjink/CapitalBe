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

#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TextInput"

namespace capitalbe_app {

CurrencyBoxFilter::CurrencyBoxFilter(CurrencyBox* box)
    : NavTextBoxFilter(box) {}

BFilterResult CurrencyBoxFilter::key_filter(const int32& key,
                                            const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab &&
      (dynamic_cast<NavTextBox*>(text_control()))->is_tab_filtering()) {
    if (has_modifier(mod, BModifier::Shift)) {
      send_message(BMessage(m_previous_field));
    } else {
      send_message(BMessage(m_next_field));
    }
    return BFilterResult::Skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  return BFilterResult::Dispatch;
}

CurrencyBox::CurrencyBox(const char* name, const char* label, const char* text,
                         std::unique_ptr<BMessage> msg, BViewFlags flags)
    : NavTextBox(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<CurrencyBoxFilter>(this));

  constexpr std::string_view amount_disallowed =
      " `~!@#%^&*()_-+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?/qwertyuiopasdfghjklzxcvbnm";
  for (const char c : amount_disallowed) {
    TextView()->DisallowChar(static_cast<unsigned char>(c));
  }
  set_character_limit(20);
}

bool CurrencyBox::validate(const bool& alert) {
  if (Text().empty()) {
    SetText("0");
  }

  Fixed amount;
  if (current_locale().string_to_currency(std::string(Text()).c_str(),
                                          amount) != Status::ok) {
    if (alert) {
      show_alert(B_TRANSLATE_CONTEXT("CapitalBe didn't understand the amount",
                                     "TextInput"),
                 B_TRANSLATE_CONTEXT(
                     "There may be a typo or the wrong kind of currency symbol "
                     "for this account.",
                     "TextInput"));
      MakeFocus(true);
    }
    return false;
  }

  std::string string;
  current_locale().currency_to_string(amount, string);
  SetText(string);
  return true;
}

}  // namespace capitalbe_app
