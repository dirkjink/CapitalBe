/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/nav_text_box.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/View.hpp>

#include <memory>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

NavTextBoxFilter::NavTextBoxFilter(NavTextBox* box)
    : AutoTextControlFilter(box) {}

BFilterResult NavTextBoxFilter::key_filter(const int32& key, const int32& mod) {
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

  return BFilterResult::Dispatch;
}

NavTextBox::NavTextBox(const char* name, const char* label, const char* text,
                       std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<NavTextBoxFilter>(this));
}

bool NavTextBox::validate(const bool& /*alert*/) { return true; }

}  // namespace capitalbe_app
