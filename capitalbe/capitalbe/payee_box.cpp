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

#include <libngui/interface_defs.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "TextInput";

namespace capitalbe_app {

PayeeBoxFilter::PayeeBoxFilter(PayeeBox* box) : AutoTextControlFilter(box) {}

FilterResult PayeeBoxFilter::key_filter(const std::int32_t& key,
                                        const std::int32_t& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::tab) {
    if (has_modifier(mod, Modifier::shift)) {
      send_message(Message(m_previous_field));
    } else {
      send_message(Message(m_next_field));
    }
    return FilterResult::skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  if (key < 32 || (has_modifier(mod, Modifier::command) &&
                   !has_modifier(mod, Modifier::shift) &&
                   !has_modifier(mod, Modifier::option) &&
                   !has_modifier(mod, Modifier::control))) {
    return FilterResult::dispatch;
  }

  Account* acc = database().current_account();
  if (acc == nullptr) {
    return FilterResult::dispatch;
  }

  std::int32_t start = 0;
  std::int32_t end = 0;
  text_control()->text_view()->get_selection(&start, &end);
  if (end == text_control()->text_length()) {
    text_control()->text_view()->erase(start, end);
    std::string string(get_current_message()->get_string("bytes", ""));
    const auto char_length = static_cast<std::int32_t>(string.size());

    string.insert(0, text_control()->text());

    std::string autocomplete = acc->autocomplete_payee(string.c_str());
    if (count_chars(autocomplete) == 0) {
      autocomplete = string;
    }

    Message automsg(m_payee_autocomplete);
    std::ignore =
        automsg.add_int32("start", text_control()->text_length() + char_length);
    std::ignore = automsg.add_string("string", autocomplete);
    send_message(automsg);
  }

  return FilterResult::dispatch;
}

PayeeBox::PayeeBox(const char* name, const char* label, const char* text,
                   std::unique_ptr<Message> msg, ViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<PayeeBoxFilter>(this));
  set_character_limit(32);
}

bool PayeeBox::validate(const bool& showalert) {
  if (showalert && text().empty()) {
    show_alert(LIBNGUI_TRANSLATE("Payee is missing"),
               LIBNGUI_TRANSLATE("You need to enter a payee."));
    make_focus(true);
    return false;
  }

  //  BString text = Text();
  //  CapitalizeEachWord(text);
  //  SetText(text.String());

  return true;
}

}  // namespace capitalbe_app
