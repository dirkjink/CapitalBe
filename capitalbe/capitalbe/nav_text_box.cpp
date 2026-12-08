/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>

#include <ngui/InterfaceDefs.h>

using namespace ngui;

NavTextBoxFilter::NavTextBoxFilter(NavTextBox* box)
    : AutoTextControlFilter(box) {}

BFilterResult NavTextBoxFilter::KeyFilter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab && ((NavTextBox*)TextControl())->IsTabFiltering()) {
    if (HasModifier(mod, BModifier::Shift)) {
      SendMessage(BMessage(M_PREVIOUS_FIELD));
    } else {
      SendMessage(BMessage(M_NEXT_FIELD));
    }
    return BFilterResult::Skip;
  }

#ifdef ENTER_NAVIGATION
  if (key == keys::kEnter) {
    SendMessage(BMessage(M_ENTER_NAVIGATION));
    return BFilterResult::Skip;
  }
#endif

  return BFilterResult::Dispatch;
}

NavTextBox::NavTextBox(const char* name, const char* label, const char* text,
                       std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      fFilterTab(true) {
  SetFilter(std::make_unique<NavTextBoxFilter>(this));
}

bool NavTextBox::Validate(const bool& /*alert*/) { return true; }
