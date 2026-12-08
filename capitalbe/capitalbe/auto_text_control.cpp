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

#include <ngui/AppDefs.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/Menu.h>
#include <ngui/Message.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

using namespace ngui;

namespace {

// Whether menus of \a window are open: in NewGUI they are popups of the window
// and their keys pass its filters (Haiku: menus had windows of their own).
bool MenusOpen(const BWindow* window) {
  const auto containsMenu = [](const auto& self, const BView* view) -> bool {
    if (dynamic_cast<const BMenu*>(view) != nullptr) {
      return true;
    }
    for (int32 i = 0; i < view->CountChildren(); i++) {
      if (self(self, view->ChildAt(i))) {
        return true;
      }
    }
    return false;
  };
  for (int32 i = 0; i < window->CountPopups(); i++) {
    if (containsMenu(containsMenu, window->PopupAt(i))) {
      return true;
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
    : BTextControl(name != NULL ? name : "", label != NULL ? label : "",
                   text != NULL ? text : "", std::move(msg), flags),
      fFilter(nullptr),
      fWindowFilter(nullptr),
      fCharLimit(0) {
  SetFilter(std::make_unique<AutoTextControlFilter>(this));
}

AutoTextControl::~AutoTextControl() { _RemoveFilter(); }

void AutoTextControl::AttachedToWindow() {
  BTextControl::AttachedToWindow();
  if (fFilter) {
    _InstallFilter();
    // Haiku: BMessenger(NULL, Window()), the window's preferred handler,
    // its focus view: this control's text view, which passed the messages
    // on to the control and its parents. NewGUI's windows have no such
    // preferred handler, so the messages go to the control.
    fFilter->SetMessenger(std::make_unique<BMessenger>(this));
  }
}

void AutoTextControl::DetachedFromWindow() {
  if (fFilter) {
    fFilter->SetMessenger(nullptr);
    _RemoveFilter();
  }
  BTextControl::DetachedFromWindow();
}

void AutoTextControl::SetCharacterLimit(const uint32& limit) {
  fCharLimit = limit;
}

uint32 AutoTextControl::GetCharacterLimit(const uint32& /*limit*/) {
  return fCharLimit;
}

void AutoTextControl::SetFilter(std::unique_ptr<AutoTextControlFilter> filter) {
  fFilter = std::move(filter);
  if (Window() != nullptr && fWindowFilter == nullptr) {
    _InstallFilter();
  }
}

void AutoTextControl::_InstallFilter() {
  if (fWindowFilter != nullptr || Window() == nullptr) {
    return;
  }

  // The window owns this filter; it hands the key-down messages to the
  // control's current filter.
  fWindowFilter = Window()->AddCommonFilter(std::make_unique<BMessageFilter>(
      kKeyDown, [this](BMessage* message, BHandler** target, BMessageFilter*) {
        if (fFilter == nullptr) {
          return BFilterResult::Dispatch;
        }
        return fFilter->Filter(message, target);
      }));
}

void AutoTextControl::_RemoveFilter() {
  if (fWindowFilter != nullptr && Window() != nullptr) {
    (void)Window()->RemoveCommonFilter(fWindowFilter);
  }
  fWindowFilter = nullptr;
}

AutoTextControlFilter::AutoTextControlFilter(AutoTextControl* box)
    : BMessageFilter(BMessageDelivery::Programmed, BMessageSource::Any,
                     kKeyDown),
      fBox(box),
      fCurrentMessage(NULL),
      fMessenger(nullptr) {}

AutoTextControlFilter::~AutoTextControlFilter() {}

BFilterResult AutoTextControlFilter::Filter(BMessage* msg,
                                            BHandler** /*target*/) {
  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->GetString("bytes", "");
  int32 rawchar = bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);
  int32 mod = msg->GetInt32("modifiers", 0);

  // NewGUI: key-down messages go to the window, which gives them to its
  // focus view (Haiku: the target was the focus view, "_input_")
  BWindow* window = fBox->Window();
  if (window == nullptr || window->CurrentFocus() != fBox->TextView() ||
      MenusOpen(window)) {
    return BFilterResult::Dispatch;
  }

  AutoTextControl* text = fBox;

  fCurrentMessage = msg;
  BFilterResult result = KeyFilter(rawchar, mod);
  fCurrentMessage = NULL;

  if (fBox->fCharLimit && result == BFilterResult::Dispatch) {
    // See to it that we still allow shortcut keys
    if (HasModifier(mod, BModifier::Command)) {
      return BFilterResult::Dispatch;
    }

    // We don't use strlen() because it is not UTF-8 aware, which can affect
    // how many characters can be typed.
    // NewGUI port: printable is any byte from the space on but Delete,
    // so that UTF-8 characters count as well (isprint() of the first
    // byte rejected them)
    bool printable = rawchar >= 0x20 && rawchar != keys::kDelete;
    if (printable && (uint32)CountChars(text->Text()) == text->fCharLimit) {
      return BFilterResult::Skip;
    }
  }

  return result;
}

BFilterResult AutoTextControlFilter::KeyFilter(const int32& /*rawchar*/,
                                               const int32& /*mod*/) {
  if (fBox) {
    (void)fBox->Invoke();
  }

  return BFilterResult::Dispatch;
}

void AutoTextControlFilter::SendMessage(const BMessage& msg) {
  if (fMessenger) {
    (void)fMessenger->SendMessage(msg);
  }
}

void AutoTextControlFilter::SetMessenger(std::unique_ptr<BMessenger> msgr) {
  fMessenger = std::move(msgr);
}

BMessenger* AutoTextControlFilter::GetMessenger() { return fMessenger.get(); }
