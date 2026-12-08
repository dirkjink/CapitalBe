/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/split_view_filter.hpp>

#include <ngui/AppDefs.h>
#include <ngui/Button.h>
#include <ngui/Catalog.h>
#include <ngui/TextControl.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>

#include <string>
#include <string_view>

#include <string.h>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SplitFilterView"

SplitViewFilter::SplitViewFilter(SplitView* checkview)
    : BMessageFilter(BMessageDelivery::Programmed, BMessageSource::Any,
                     kKeyDown),
      fView(checkview) {}

SplitViewFilter::~SplitViewFilter() {}

BFilterResult SplitViewFilter::Filter(BMessage* msg, BHandler** /*target*/) {
  int32 mod = msg->GetInt32("modifiers", 0);
  if (HasModifier(mod, BModifier::Command) ||
      HasModifier(mod, BModifier::Option)) {
    return BFilterResult::Dispatch;
  }

  // NewGUI port: the focus view of the window (Haiku: *target)
  BView* v = fView->Window() != NULL ? fView->Window()->CurrentFocus() : NULL;
  if (!v) {
    return BFilterResult::Dispatch;
  }

  BTextControl* text = dynamic_cast<BTextControl*>(v->Parent());
  BButton* button = dynamic_cast<BButton*>(v);
  if (!text && !button) {
    return BFilterResult::Dispatch;
  }

  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->GetString("bytes", "");
  int32 rawchar = bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);

  if (rawchar == keys::kTab) {
    if (HasModifier(mod, BModifier::Shift)) {
      (void)fView->fMessenger.SendMessage(M_PREVIOUS_FIELD);
    } else {
      (void)fView->fMessenger.SendMessage(M_NEXT_FIELD);
    }
    return BFilterResult::Skip;
  }

  //      Enter Key Navigation Behavior:
  //
  //      If the transaction is not split, Enter jumps between fields until it
  //      hits the memo field. From the memo field, it is as if the Enter button
  //      was clicked.
  //
  //      If the transaction is split, it jumps from the memo field to the split
  //      category field. The regular category box is disabled while the split
  //      list is shown. When Enter is pressed from the split memo field, it is
  //      also as if the Enter button was pushed
  if (rawchar == keys::kEnter) {
    if (button) {
      if (button == fView->fEnter) {
        (void)fView->fMessenger.SendMessage(M_ENTER_TRANSACTION);
        return BFilterResult::Dispatch;
      }
#ifdef ENTER_NAVIGATION

      else if (button == fView->fSplit) {
        fView->ToggleSplit();
        (void)fView->fMessenger.SendMessage(M_NEXT_FIELD);
        return BFilterResult::Skip;
      } else {
        (void)fView->fMessenger.SendMessage(M_NEXT_FIELD);
        return BFilterResult::Skip;
      }

#endif
    }

    if (!fView->fSplitContainer->IsHidden()) {
      // Enter transaction if the last split item amount box
      //          if(text==fView->fSplitCategory || text==fView->fSplitAmount)
      //          {
      //              fView->fMessenger->SendMessage(new
      //              BMessage(M_NEXT_FIELD));
      //          }
      //          else
      //          {
      //              if(text==fView->fSplitMemo)
      //                  fView->fMessenger->SendMessage(new
      //                  BMessage(M_ENTER_TRANSACTION));
      //          }

      if (text == fView->fSplitMemo) {
        (void)fView->fMessenger.SendMessage(M_ENTER_TRANSACTION);
      }
#ifdef ENTER_NAVIGATION

      else {
        (void)fView->fMessenger.SendMessage(M_NEXT_FIELD);
      }

#endif
    }
    return BFilterResult::Dispatch;
  }

  // Weed out navigation keys
  //  if(text!=fView->fSplitCategory && text!=fView->fSplitAmount &&
  //  text!=fView->fSplitMemo)
  //  if(rawchar<32 || (button && rawchar==B_SPACE))
  switch (rawchar) {
    case keys::kUpArrow:
    case keys::kDownArrow:
    case keys::kLeftArrow:
    case keys::kRightArrow:
    case keys::kHome:
    case keys::kEnd: {
      return BFilterResult::Dispatch;
    }
    case keys::kSpace: {
      if (button) {
        return BFilterResult::Dispatch;
      }
      [[fallthrough]];
    }
    default:
      break;
  }

  // NewGUI port: a focused button that is no text control's goes on (Haiku
  // dereferenced the NULL text control here)
  if (!text) {
    return BFilterResult::Dispatch;
  }

  int32 start, end;
  text->TextView()->GetSelection(&start, &end);

  Account* acc = gDatabase.CurrentAccount();

  if (text == fView->fSplitCategory || text == fView->fSplitAmount ||
      text == fView->fSplitMemo) {
    switch (rawchar) {
      case keys::kUpArrow:
      case keys::kDownArrow:
      case keys::kLeftArrow:
      case keys::kRightArrow: {
        break;
      }
      case keys::kDelete:
      case keys::kBackspace: {
        // handle this case because of UTF-8 handling needed

        BMessage editmsg(M_EDIT_KEY);

        if (text == fView->fSplitCategory) {
          (void)editmsg.AddInt32("command", M_SPLIT_CATEGORY_CHANGED);
        } else if (text == fView->fSplitAmount) {
          (void)editmsg.AddInt32("command", M_SPLIT_AMOUNT_CHANGED);
        } else if (text == fView->fSplitMemo) {
          (void)editmsg.AddInt32("command", M_SPLIT_MEMO_CHANGED);
        }

        (void)fView->fMessenger.SendMessage(editmsg);
        break;
      }
      default: {
        if (text == fView->fSplitAmount) {
          std::string amount_disallowed(
              "`~!@#$%^&*()_-+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
              "ZXCVBNM<>?qwertyuiopasdfghjklzxcvbnm");
          if (amount_disallowed.find(static_cast<char>(rawchar)) !=
              std::string::npos) {
            return BFilterResult::Skip;
          }
        }

        BMessage keymsg(M_EDIT_KEY);
        if (text == fView->fSplitCategory) {
          (void)keymsg.AddInt32("command", M_SPLIT_CATEGORY_CHANGED);
        } else if (text == fView->fSplitAmount) {
          (void)keymsg.AddInt32("command", M_SPLIT_AMOUNT_CHANGED);
        } else if (text == fView->fSplitMemo) {
          (void)keymsg.AddInt32("command", M_SPLIT_MEMO_CHANGED);
        }

        (void)fView->fMessenger.SendMessage(keymsg);
        break;
      }
    }
    if (end == text->TextLength()) {
      text->TextView()->Delete(start, end);

      std::string string(bytes);
      string.insert(0, text->Text());

      std::string autocomplete = acc->AutocompleteCategory(string.c_str());

      if (CountChars(autocomplete) > 0 &&
          autocomplete !=
              B_TRANSLATE_ALL("Split", "CommonTerms",
                              "The noun 'split', as in 'a split-category'")) {
        BMessage automsg(M_CATEGORY_AUTOCOMPLETE);
        (void)automsg.AddInt32("start", text->TextLength() + 1);
        (void)automsg.AddString("string", autocomplete);
        (void)fView->fMessenger.SendMessage(automsg);
      }
    }
  }

  return BFilterResult::Dispatch;
}
