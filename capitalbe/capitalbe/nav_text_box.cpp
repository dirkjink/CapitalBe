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

#include <libngui/interface_defs.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>

#include <cstdint>
#include <memory>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

NavTextBoxFilter::NavTextBoxFilter(NavTextBox* box)
    : AutoTextControlFilter(box) {}

FilterResult NavTextBoxFilter::key_filter(const std::int32_t& key,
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

  return FilterResult::dispatch;
}

NavTextBox::NavTextBox(const char* name, const char* label, const char* text,
                       std::unique_ptr<Message> msg, ViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<NavTextBoxFilter>(this));
}

bool NavTextBox::validate(const bool& /*alert*/) { return true; }

}  // namespace capitalbe_app
