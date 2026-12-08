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
#include <capitalbe/num_box.hpp>

#include <ngui/InterfaceDefs.h>
#include <ngui/TextView.h>

using namespace ngui;

NumBoxFilter::NumBoxFilter(NumBox* box) : AutoTextControlFilter(box) {}

BFilterResult NumBoxFilter::KeyFilter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
    if (!((NumBox*)TextControl())->IsTabFiltering()) {
      return BFilterResult::Dispatch;
    }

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

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  return BFilterResult::Dispatch;
}

NumBox::NumBox(const char* name, const char* label, const char* text,
               std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      fFilterTab(true),
      fAllowNegatives(true) {
  SetFilter(std::make_unique<NumBoxFilter>(this));

  const char num_disallowed[] =
      " `~!@#%^&*()_+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?/qwertyuiopasdfghjklzxcvbnm$¥£";
  int32 i = 0;
  while (num_disallowed[i]) {
    TextView()->DisallowChar(static_cast<unsigned char>(num_disallowed[i]));
    i++;
  }
}

bool NumBox::Validate(bool /*alert*/) {
  if (Text().empty()) {
    SetText("0");
  }

  return true;
}

void NumBox::AllowNegatives(const bool& value) {
  if (fAllowNegatives != value) {
    fAllowNegatives = value;
    if (fAllowNegatives) {
      TextView()->AllowChar('-');
    } else {
      TextView()->DisallowChar('-');
    }
  }
}
