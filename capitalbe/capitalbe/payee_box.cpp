/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/payee_box.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TextInput"

namespace capitalbe_app {

PayeeBoxFilter::PayeeBoxFilter(PayeeBox* box) : AutoTextControlFilter(box) {}

BFilterResult PayeeBoxFilter::key_filter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
    if (has_modifier(mod, BModifier::Shift)) {
      send_message(BMessage(m_previous_field));
    } else {
      send_message(BMessage(m_next_field));
    }
    return BFilterResult::Skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  if (key < 32 || (has_modifier(mod, BModifier::Command) &&
                   !has_modifier(mod, BModifier::Shift) &&
                   !has_modifier(mod, BModifier::Option) &&
                   !has_modifier(mod, BModifier::Control))) {
    return BFilterResult::Dispatch;
  }

  Account* acc = database().current_account();
  if (acc == nullptr) {
    return BFilterResult::Dispatch;
  }

  int32 start = 0;
  int32 end = 0;
  text_control()->TextView()->GetSelection(&start, &end);
  if (end == text_control()->TextLength()) {
    text_control()->TextView()->Delete(start, end);
    std::string string(get_current_message()->GetString("bytes", ""));
    const auto char_length = static_cast<int32>(string.size());

    string.insert(0, text_control()->Text());

    std::string autocomplete = acc->autocomplete_payee(string.c_str());
    if (count_chars(autocomplete) == 0) {
      autocomplete = string;
    }

    BMessage automsg(m_payee_autocomplete);
    std::ignore =
        automsg.AddInt32("start", text_control()->TextLength() + char_length);
    std::ignore = automsg.AddString("string", autocomplete);
    send_message(automsg);
  }

  return BFilterResult::Dispatch;
}

PayeeBox::PayeeBox(const char* name, const char* label, const char* text,
                   std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<PayeeBoxFilter>(this));
  set_character_limit(32);
}

bool PayeeBox::validate(const bool& showalert) {
  if (showalert && Text().empty()) {
    show_alert(B_TRANSLATE("Payee is missing"),
               B_TRANSLATE("You need to enter a payee."));
    MakeFocus(true);
    return false;
  }

  //  BString text = Text();
  //  CapitalizeEachWord(text);
  //  SetText(text.String());

  return true;
}

}  // namespace capitalbe_app
