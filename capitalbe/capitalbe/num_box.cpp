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
#include <capitalbe/port_support.hpp>

#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <memory>
#include <string_view>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

NumBoxFilter::NumBoxFilter(NumBox* box) : AutoTextControlFilter(box) {}

BFilterResult NumBoxFilter::key_filter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
    if (!(dynamic_cast<NumBox*>(text_control()))->is_tab_filtering()) {
      return BFilterResult::Dispatch;
    }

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

NumBox::NumBox(const char* name, const char* label, const char* text,
               std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<NumBoxFilter>(this));

  constexpr std::string_view num_disallowed =
      " `~!@#%^&*()_+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?/qwertyuiopasdfghjklzxcvbnm$¥£";
  for (const char c : num_disallowed) {
    TextView()->DisallowChar(static_cast<unsigned char>(c));
  }
}

bool NumBox::validate(bool /*alert*/) {
  if (Text().empty()) {
    SetText("0");
  }

  return true;
}

void NumBox::allow_negatives(const bool& value) {
  if (allow_negatives_ != value) {
    allow_negatives_ = value;
    if (allow_negatives_) {
      TextView()->AllowChar('-');
    } else {
      TextView()->DisallowChar('-');
    }
  }
}

}  // namespace capitalbe_app
