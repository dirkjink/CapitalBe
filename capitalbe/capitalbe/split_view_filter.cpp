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

#include <libngui/app_defs.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <tuple>

using namespace ngui;

namespace capitalbe_app {

namespace {

bool is_disallowed_in_amount(const std::int32_t rawchar) {
  const std::string amount_disallowed(
      "`~!@#$%^&*()_-+=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM<>?qwertyuiopasdfghjklzxcvbnm");
  return amount_disallowed.find(static_cast<char>(rawchar)) !=
         std::string::npos;
}

}  // namespace

SplitViewFilter::SplitViewFilter(SplitView* checkview)
    : MessageFilter(MessageDelivery::programmed, MessageSource::any,
                    msg_key_down),
      view_(checkview) {}

FilterResult SplitViewFilter::filter(Message* msg, Handler** /*target*/) {
  const std::int32_t mod = msg->get_int32("modifiers", 0);
  if (has_modifier(mod, Modifier::command) ||
      has_modifier(mod, Modifier::option)) {
    return FilterResult::dispatch;
  }

  // NewGUI port: the focus view of the window (Haiku: *target)
  View* v =
      view_->window() != nullptr ? view_->window()->current_focus() : nullptr;
  if (v == nullptr) {
    return FilterResult::dispatch;
  }

  auto* text = dynamic_cast<widgets::TextField*>(v->parent());
  auto* button = dynamic_cast<widgets::Button*>(v);
  if ((text == nullptr) && (button == nullptr)) {
    return FilterResult::dispatch;
  }

  // Haiku's "raw_char": the first byte of what the key types
  const std::string_view bytes = msg->get_string("bytes", "");
  const std::int32_t rawchar =
      bytes.empty() ? 0 : static_cast<unsigned char>(bytes[0]);

  if (rawchar == keys::tab) {
    if (has_modifier(mod, Modifier::shift)) {
      std::ignore = view_->messenger_.send_message(m_previous_field);
    } else {
      std::ignore = view_->messenger_.send_message(m_next_field);
    }
    return FilterResult::skip;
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
  if (rawchar == keys::enter) {
    return handle_enter(text, button);
  }

  // Weed out navigation keys
  //  if(text!=fView->fSplitCategory && text!=fView->fSplitAmount &&
  //  text!=fView->fSplitMemo)
  //  if(rawchar<32 || (button && rawchar==B_SPACE))
  switch (rawchar) {
    case keys::up_arrow:
    case keys::down_arrow:
    case keys::left_arrow:
    case keys::right_arrow:
    case keys::home:
    case keys::end: {
      return FilterResult::dispatch;
    }
    case keys::space: {
      if (button != nullptr) {
        return FilterResult::dispatch;
      }
      [[fallthrough]];
    }
    default:
      break;
  }

  // NewGUI port: a focused button that is no text control's goes on (Haiku
  // dereferenced the NULL text control here)
  if (text == nullptr) {
    return FilterResult::dispatch;
  }

  if (text == view_->split_category_ || text == view_->split_amount_ ||
      text == view_->split_memo_) {
    return handle_split_key(text, rawchar, bytes);
  }

  return FilterResult::dispatch;
}

FilterResult SplitViewFilter::handle_enter(const widgets::TextField* text,
                                           const widgets::Button* button) {
  if (button != nullptr) {
    if (button == view_->enter_) {
      std::ignore = view_->messenger_.send_message(m_enter_transaction);
      return FilterResult::dispatch;
    }
  }

  if (!view_->split_container_->is_hidden()) {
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
      std::ignore = view_->messenger_.send_message(m_enter_transaction);
    }
  }
  return FilterResult::dispatch;
}

FilterResult SplitViewFilter::handle_split_key(widgets::TextField* text,
                                               const std::int32_t rawchar,
                                               const std::string_view bytes) {
  std::int32_t start = 0;
  std::int32_t end = 0;
  text->text_view()->get_selection(&start, &end);

  switch (rawchar) {
    case keys::up_arrow:
    case keys::down_arrow:
    case keys::left_arrow:
    case keys::right_arrow: {
      break;
    }
    case keys::del:
    case keys::backspace: {
      // handle this case because of UTF-8 handling needed
      send_edit_key(text);
      break;
    }
    default: {
      if (text == view_->split_amount_ && is_disallowed_in_amount(rawchar)) {
        return FilterResult::skip;
      }
      send_edit_key(text);
      break;
    }
  }
  if (end == text->text_length()) {
    text->text_view()->erase(start, end);

    std::string string(bytes);
    string.insert(0, text->text());

    const std::string autocomplete =
        Account::autocomplete_category(string.c_str());

    if (count_chars(autocomplete) > 0 &&
        autocomplete != LIBNGUI_TRANSLATE_ALL(
                            "Split", "CommonTerms",
                            "The noun 'split', as in 'a split-category'")) {
      Message automsg(m_category_autocomplete);
      std::ignore = automsg.add_int32("start", text->text_length() + 1);
      std::ignore = automsg.add_string("string", autocomplete);
      std::ignore = view_->messenger_.send_message(automsg);
    }
  }
  return FilterResult::dispatch;
}

void SplitViewFilter::send_edit_key(const widgets::TextField* text) {
  Message editmsg(m_edit_key);

  if (text == view_->split_category_) {
    std::ignore = editmsg.add_int32("command", m_split_category_changed);
  } else if (text == view_->split_amount_) {
    std::ignore = editmsg.add_int32("command", m_split_amount_changed);
  } else if (text == view_->split_memo_) {
    std::ignore = editmsg.add_int32("command", m_split_memo_changed);
  }

  std::ignore = view_->messenger_.send_message(editmsg);
}

}  // namespace capitalbe_app
