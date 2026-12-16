/*
 * Copyright 2007-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * A BTextControl which notifies on each keypress
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/auto_text_control.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Menu.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

#include <cstddef>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

namespace {

// Whether menus of \a window are open: in NewGUI they are popups of the window
// and their keys pass its filters (Haiku: menus had windows of their own).
bool menus_open(const BWindow* window) {
  // Depth-first over the popups and their children, without recursion.
  std::vector<const BView*> pending;
  pending.reserve(static_cast<std::size_t>(window->CountPopups()));
  for (int32 i = 0; i < window->CountPopups(); i++) {
    pending.push_back(window->PopupAt(i));
  }
  while (!pending.empty()) {
    const BView* view = pending.back();
    pending.pop_back();
    if (dynamic_cast<const BMenu*>(view) != nullptr) {
      return true;
    }
    for (int32 i = 0; i < view->CountChildren(); i++) {
      pending.push_back(view->ChildAt(i));
    }
  }
  return false;
}

}  // namespace

// NewGUI port: the scripting property "CharacterLimit" (only listed by
// GetSupportedSuites(), never handled) and archiving are gone; NewGUI's
// BTextControl does neither.

AutoTextControl::AutoTextControl(const char* name, const char* label,
                                 const char* text,
                                 std::unique_ptr<BMessage> msg,
                                 BViewFlags flags)
    : BTextControl(name != nullptr ? name : "", label != nullptr ? label : "",
                   text != nullptr ? text : "", std::move(msg), flags),
      filter_(nullptr) {
  set_filter(std::make_unique<AutoTextControlFilter>(this));
}

AutoTextControl::~AutoTextControl() { remove_filter(); }

void AutoTextControl::AttachedToWindow() {
  BTextControl::AttachedToWindow();
  if (filter_) {
    install_filter();
    // Haiku: BMessenger(NULL, Window()), the window's preferred handler,
    // its focus view: this control's text view, which passed the messages
    // on to the control and its parents. NewGUI's windows have no such
    // preferred handler, so the messages go to the control.
    filter_->set_messenger(std::make_unique<BMessenger>(this));
  }
}

void AutoTextControl::DetachedFromWindow() {
  if (filter_) {
    filter_->set_messenger(nullptr);
    remove_filter();
  }
  BTextControl::DetachedFromWindow();
}

void AutoTextControl::set_character_limit(const uint32& limit) {
  char_limit_ = limit;
}

uint32 AutoTextControl::get_character_limit(const uint32& /*limit*/) const {
  return char_limit_;
}

void AutoTextControl::set_filter(
    std::unique_ptr<AutoTextControlFilter> filter) {
  filter_ = std::move(filter);
  if (Window() != nullptr && window_filter_ == nullptr) {
    install_filter();
  }
}

void AutoTextControl::install_filter() {
  if (window_filter_ != nullptr || Window() == nullptr) {
    return;
  }

  // The window owns this filter; it hands the key-down messages to the
  // control's current filter.
  window_filter_ = Window()->AddCommonFilter(std::make_unique<BMessageFilter>(
      kKeyDown, [this](BMessage* message, BHandler** target, BMessageFilter*) {
        if (filter_ == nullptr) {
          return BFilterResult::Dispatch;
        }
        return filter_->Filter(message, target);
      }));
}

void AutoTextControl::remove_filter() {
  if (window_filter_ != nullptr && Window() != nullptr) {
    std::ignore = Window()->RemoveCommonFilter(window_filter_);
  }
  window_filter_ = nullptr;
}

AutoTextControlFilter::AutoTextControlFilter(AutoTextControl* box)
    : BMessageFilter(BMessageDelivery::Programmed, BMessageSource::Any,
                     kKeyDown),
      box_(box),

      messenger_(nullptr) {}

BFilterResult AutoTextControlFilter::Filter(BMessage* msg,
                                            BHandler** /*target*/) {
  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->GetString("bytes", "");
  const int32 rawchar =
      bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);
  const int32 mod = msg->GetInt32("modifiers", 0);

  // NewGUI: key-down messages go to the window, which gives them to its
  // focus view (Haiku: the target was the focus view, "_input_")
  BWindow* window = box_->Window();
  if (window == nullptr || window->CurrentFocus() != box_->TextView() ||
      menus_open(window)) {
    return BFilterResult::Dispatch;
  }

  AutoTextControl* text = box_;

  current_message_ = msg;
  const BFilterResult result = key_filter(rawchar, mod);
  current_message_ = nullptr;

  if ((box_->char_limit_ != 0U) && result == BFilterResult::Dispatch) {
    // See to it that we still allow shortcut keys
    if (has_modifier(mod, BModifier::Command)) {
      return BFilterResult::Dispatch;
    }

    // We don't use strlen() because it is not UTF-8 aware, which can affect
    // how many characters can be typed.
    // NewGUI port: printable is any byte from the space on but Delete,
    // so that UTF-8 characters count as well (isprint() of the first
    // byte rejected them)
    const bool printable = rawchar >= 0x20 && rawchar != keys::kDelete;
    if (printable &&
        std::cmp_equal(count_chars(text->Text()), text->char_limit_)) {
      return BFilterResult::Skip;
    }
  }

  return result;
}

BFilterResult AutoTextControlFilter::key_filter(const int32& /*rawchar*/,
                                                const int32& /*mod*/) {
  if (box_ != nullptr) {
    std::ignore = box_->Invoke();
  }

  return BFilterResult::Dispatch;
}

void AutoTextControlFilter::send_message(const BMessage& msg) {
  if (messenger_) {
    std::ignore = messenger_->SendMessage(msg);
  }
}

void AutoTextControlFilter::set_messenger(std::unique_ptr<BMessenger> msgr) {
  messenger_ = std::move(msgr);
}

BMessenger* AutoTextControlFilter::get_messenger() { return messenger_.get(); }

}  // namespace capitalbe_app
