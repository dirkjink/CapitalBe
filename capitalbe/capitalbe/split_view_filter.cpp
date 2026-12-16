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
#include <capitalbe/split_view_filter.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/split_view.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

#include <cstring>
#include <string>
#include <string_view>
#include <tuple>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "SplitFilterView"

namespace capitalbe_app {

namespace {

bool is_disallowed_in_amount(const int32 rawchar) {
  const std::string amount_disallowed(
      "`~!@#$%^&*()_-+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?qwertyuiopasdfghjklzxcvbnm");
  return amount_disallowed.find(static_cast<char>(rawchar)) !=
         std::string::npos;
}

}  // namespace

SplitViewFilter::SplitViewFilter(SplitView* checkview)
    : BMessageFilter(BMessageDelivery::Programmed, BMessageSource::Any,
                     kKeyDown),
      view_(checkview) {}

BFilterResult SplitViewFilter::Filter(BMessage* msg, BHandler** /*target*/) {
  const int32 mod = msg->GetInt32("modifiers", 0);
  if (has_modifier(mod, BModifier::Command) ||
      has_modifier(mod, BModifier::Option)) {
    return BFilterResult::Dispatch;
  }

  // NewGUI port: the focus view of the window (Haiku: *target)
  BView* v =
      view_->Window() != nullptr ? view_->Window()->CurrentFocus() : nullptr;
  if (v == nullptr) {
    return BFilterResult::Dispatch;
  }

  auto* text = dynamic_cast<BTextControl*>(v->Parent());
  auto* button = dynamic_cast<BButton*>(v);
  if ((text == nullptr) && (button == nullptr)) {
    return BFilterResult::Dispatch;
  }

  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->GetString("bytes", "");
  const int32 rawchar =
      bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);

  if (rawchar == keys::kTab) {
    if (has_modifier(mod, BModifier::Shift)) {
      std::ignore = view_->messenger_.SendMessage(m_previous_field);
    } else {
      std::ignore = view_->messenger_.SendMessage(m_next_field);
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
    return handle_enter(text, button);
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
      if (button != nullptr) {
        return BFilterResult::Dispatch;
      }
      [[fallthrough]];
    }
    default:
      break;
  }

  // NewGUI port: a focused button that is no text control's goes on (Haiku
  // dereferenced the NULL text control here)
  if (text == nullptr) {
    return BFilterResult::Dispatch;
  }

  if (text == view_->split_category_ || text == view_->split_amount_ ||
      text == view_->split_memo_) {
    return handle_split_key(text, rawchar, bytes);
  }

  return BFilterResult::Dispatch;
}

BFilterResult SplitViewFilter::handle_enter(const BTextControl* text,
                                            const BButton* button) {
  if (button != nullptr) {
    if (button == view_->enter_) {
      std::ignore = view_->messenger_.SendMessage(m_enter_transaction);
      return BFilterResult::Dispatch;
    }
  }

  if (!view_->split_container_->IsHidden()) {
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

    if (text == view_->split_memo_) {
      std::ignore = view_->messenger_.SendMessage(m_enter_transaction);
    }
  }
  return BFilterResult::Dispatch;
}

BFilterResult SplitViewFilter::handle_split_key(BTextControl* text,
                                                const int32 rawchar,
                                                const std::string_view bytes) {
  int32 start = 0;
  int32 end = 0;
  text->TextView()->GetSelection(&start, &end);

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
      send_edit_key(text);
      break;
    }
    default: {
      if (text == view_->split_amount_ && is_disallowed_in_amount(rawchar)) {
        return BFilterResult::Skip;
      }
      send_edit_key(text);
      break;
    }
  }
  if (end == text->TextLength()) {
    text->TextView()->Delete(start, end);

    std::string string(bytes);
    string.insert(0, text->Text());

    const std::string autocomplete =
        Account::autocomplete_category(string.c_str());

    if (count_chars(autocomplete) > 0 &&
        autocomplete !=
            B_TRANSLATE_ALL("Split", "CommonTerms",
                            "The noun 'split', as in 'a split-category'")) {
      BMessage automsg(m_category_autocomplete);
      std::ignore = automsg.AddInt32("start", text->TextLength() + 1);
      std::ignore = automsg.AddString("string", autocomplete);
      std::ignore = view_->messenger_.SendMessage(automsg);
    }
  }
  return BFilterResult::Dispatch;
}

void SplitViewFilter::send_edit_key(const BTextControl* text) {
  BMessage editmsg(m_edit_key);

  if (text == view_->split_category_) {
    std::ignore = editmsg.AddInt32("command", m_split_category_changed);
  } else if (text == view_->split_amount_) {
    std::ignore = editmsg.AddInt32("command", m_split_amount_changed);
  } else if (text == view_->split_memo_) {
    std::ignore = editmsg.AddInt32("command", m_split_memo_changed);
  }

  std::ignore = view_->messenger_.SendMessage(editmsg);
}

}  // namespace capitalbe_app
