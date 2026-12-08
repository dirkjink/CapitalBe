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
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/payee_box.hpp>

#include <ngui/Catalog.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/TextView.h>

#include <string>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TextInput"

PayeeBoxFilter::PayeeBoxFilter(PayeeBox* box) : AutoTextControlFilter(box) {}

BFilterResult PayeeBoxFilter::KeyFilter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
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

  if (key < 32 || (HasModifier(mod, BModifier::Command) &&
                   !HasModifier(mod, BModifier::Shift) &&
                   !HasModifier(mod, BModifier::Option) &&
                   !HasModifier(mod, BModifier::Control))) {
    return BFilterResult::Dispatch;
  }

  Account* acc = gDatabase.CurrentAccount();
  if (!acc) {
    return BFilterResult::Dispatch;
  }

  int32 start, end;
  TextControl()->TextView()->GetSelection(&start, &end);
  if (end == TextControl()->TextLength()) {
    TextControl()->TextView()->Delete(start, end);
    std::string string(GetCurrentMessage()->GetString("bytes", ""));
    int32 charLength = (int32)string.size();

    string.insert(0, TextControl()->Text());

    std::string autocomplete = acc->AutocompletePayee(string.c_str());
    if (CountChars(autocomplete) == 0) {
      autocomplete = string;
    }

    BMessage automsg(M_PAYEE_AUTOCOMPLETE);
    (void)automsg.AddInt32("start", TextControl()->TextLength() + charLength);
    (void)automsg.AddString("string", autocomplete);
    SendMessage(automsg);
  }

  return BFilterResult::Dispatch;
}

PayeeBox::PayeeBox(const char* name, const char* label, const char* text,
                   std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  SetFilter(std::make_unique<PayeeBoxFilter>(this));
  SetCharacterLimit(32);
}

bool PayeeBox::Validate(const bool& showalert) {
  if (showalert && Text().empty()) {
    ShowAlert(B_TRANSLATE("Payee is missing"),
              B_TRANSLATE("You need to enter a payee."));
    MakeFocus(true);
    return false;
  }

  //  BString text = Text();
  //  CapitalizeEachWord(text);
  //  SetText(text.String());

  return true;
}
