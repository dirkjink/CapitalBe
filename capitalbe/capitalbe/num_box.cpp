/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/num_box.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/msg_defs.hpp>

#include <libngui/interface_defs.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

NumBoxFilter::NumBoxFilter(NumBox* box) : AutoTextControlFilter(box) {}

FilterResult NumBoxFilter::key_filter(const std::int32_t& key,
                                      const std::int32_t& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::tab) {
    if (!(dynamic_cast<NumBox*>(text_control()))->is_tab_filtering()) {
      return FilterResult::dispatch;
    }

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

NumBox::NumBox(const char* name, const char* label, const char* text,
               std::unique_ptr<Message> msg, ViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<NumBoxFilter>(this));

  constexpr std::string_view num_disallowed =
      " `~!@#%^&*()_+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?/qwertyuiopasdfghjklzxcvbnm$¥£";
  for (const char c : num_disallowed) {
    text_view()->disallow_char(static_cast<unsigned char>(c));
  }
}

bool NumBox::validate(bool /*alert*/) {
  if (text().empty()) {
    set_text("0");
  }

  return true;
}

void NumBox::allow_negatives(const bool& value) {
  if (allow_negatives_ != value) {
    allow_negatives_ = value;
    if (allow_negatives_) {
      text_view()->allow_char('-');
    } else {
      text_view()->disallow_char('-');
    }
  }
}

}  // namespace capitalbe_app
