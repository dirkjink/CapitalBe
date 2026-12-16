/*
 * Copyright 2007-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * A TextField which notifies on each keypress
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/auto_text_control.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

namespace {

// Whether menus of \a window are open: in NewGUI they are popups of the window
// and their keys pass its filters (Haiku: menus had windows of their own).
bool menus_open(const Window* window) {
  // Depth-first over the popups and their children, without recursion.
  std::vector<const View*> pending;
  pending.reserve(static_cast<std::size_t>(window->count_popups()));
  for (std::int32_t i = 0; i < window->count_popups(); i++) {
    pending.push_back(window->popup_at(i));
  }
  while (!pending.empty()) {
    const View* view = pending.back();
    pending.pop_back();
    if (dynamic_cast<const widgets::Menu*>(view) != nullptr) {
      return true;
    }
    for (std::int32_t i = 0; i < view->count_children(); i++) {
      pending.push_back(view->child_at(i));
    }
  }
  return false;
}

}  // namespace

// NewGUI port: the scripting property "CharacterLimit" (only listed by
// GetSupportedSuites(), never handled) and archiving are gone; NewGUI's
// TextField does neither.

AutoTextControl::AutoTextControl(const char* name, const char* label,
                                 const char* text, std::unique_ptr<Message> msg,
                                 ViewFlags flags)
    : widgets::TextField(name != nullptr ? name : "",
                         label != nullptr ? label : "",
                         text != nullptr ? text : "", std::move(msg), flags),
      filter_(nullptr) {
  set_filter(std::make_unique<AutoTextControlFilter>(this));
}

AutoTextControl::~AutoTextControl() { uninstall_filter(); }

void AutoTextControl::attached_to_window() {
  widgets::TextField::attached_to_window();
  if (filter_) {
    install_filter();
    // Haiku: BMessenger(NULL, Window()), the window's preferred handler,
    // its focus view: this control's text view, which passed the messages
    // on to the control and its parents. NewGUI's windows have no such
    // preferred handler, so the messages go to the control.
    filter_->set_messenger(std::make_unique<Messenger>(this));
  }
}

void AutoTextControl::detached_from_window() {
  if (filter_) {
    filter_->set_messenger(nullptr);
    uninstall_filter();
  }
  widgets::TextField::detached_from_window();
}

void AutoTextControl::set_character_limit(const std::uint32_t& limit) {
  char_limit_ = limit;
}

std::uint32_t AutoTextControl::get_character_limit(
    const std::uint32_t& /*limit*/) const {
  return char_limit_;
}

void AutoTextControl::set_filter(
    std::unique_ptr<AutoTextControlFilter> filter) {
  filter_ = std::move(filter);
  if (window() != nullptr && window_filter_ == nullptr) {
    install_filter();
  }
}

void AutoTextControl::install_filter() {
  if (window_filter_ != nullptr || window() == nullptr) {
    return;
  }

  // The window owns this filter; it hands the key-down messages to the
  // control's current filter.
  window_filter_ = window()->add_common_filter(std::make_unique<MessageFilter>(
      msg_key_down, [this](Message* message, Handler** target, MessageFilter*) {
        if (filter_ == nullptr) {
          return FilterResult::dispatch;
        }
        return filter_->filter(message, target);
      }));
}

void AutoTextControl::uninstall_filter() {
  if (window_filter_ != nullptr && window() != nullptr) {
    std::ignore = window()->remove_common_filter(window_filter_);
  }
  window_filter_ = nullptr;
}

AutoTextControlFilter::AutoTextControlFilter(AutoTextControl* box)
    : MessageFilter(MessageDelivery::programmed, MessageSource::any,
                    msg_key_down),
      box_(box),

      messenger_(nullptr) {}

FilterResult AutoTextControlFilter::filter(Message* msg, Handler** /*target*/) {
  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->get_string("bytes", "");
  const std::int32_t rawchar =
      bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);
  const std::int32_t mod = msg->get_int32("modifiers", 0);

  // NewGUI: key-down messages go to the window, which gives them to its
  // focus view (Haiku: the target was the focus view, "_input_")
  Window* window = box_->window();
  if (window == nullptr || window->current_focus() != box_->text_view() ||
      menus_open(window)) {
    return FilterResult::dispatch;
  }

  AutoTextControl* text = box_;

  current_message_ = msg;
  const FilterResult result = key_filter(rawchar, mod);
  current_message_ = nullptr;

  if ((box_->char_limit_ != 0U) && result == FilterResult::dispatch) {
    // See to it that we still allow shortcut keys
    if (has_modifier(mod, Modifier::command)) {
      return FilterResult::dispatch;
    }

    // We don't use strlen() because it is not UTF-8 aware, which can affect
    // how many characters can be typed.
    // NewGUI port: printable is any byte from the space on but Delete,
    // so that UTF-8 characters count as well (isprint() of the first
    // byte rejected them)
    const bool printable = rawchar >= 0x20 && rawchar != keys::del;
    if (printable &&
        std::cmp_equal(count_chars(text->text()), text->char_limit_)) {
      return FilterResult::skip;
    }
  }

  return result;
}

FilterResult AutoTextControlFilter::key_filter(const std::int32_t& /*rawchar*/,
                                               const std::int32_t& /*mod*/) {
  if (box_ != nullptr) {
    std::ignore = box_->invoke();
  }

  return FilterResult::dispatch;
}

void AutoTextControlFilter::send_message(const Message& msg) {
  if (messenger_) {
    std::ignore = messenger_->send_message(msg);
  }
}

void AutoTextControlFilter::set_messenger(std::unique_ptr<Messenger> msgr) {
  messenger_ = std::move(msgr);
}

Messenger* AutoTextControlFilter::get_messenger() { return messenger_.get(); }

}  // namespace capitalbe_app
