/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/category_box.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/Alert.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Invoker.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "CategoryWindow"

namespace capitalbe_app {

// NewGUI port: the answer of the alert of ask_for_type()
constexpr std::uint32_t m_category_type_chosen = ngui::FourCharCode("catc");

CategoryBoxFilter::CategoryBoxFilter(CategoryBox* box)
    : AutoTextControlFilter(box) {}

BFilterResult CategoryBoxFilter::key_filter(const int32& key,
                                            const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
    if (has_modifier(mod, BModifier::Shift)) {
      send_message(BMessage(m_previous_field));
    } else {
      send_message(BMessage(m_next_field));
    }
    return BFilterResult::Skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  if (key < 32 || (has_modifier(mod, BModifier::Command) &&
                   !has_modifier(mod, BModifier::Shift) &&
                   !has_modifier(mod, BModifier::Option) &&
                   !has_modifier(mod, BModifier::Control))) {
    return BFilterResult::Dispatch;
  }

  Account* acc = database().current_account();
  if (acc == nullptr) {
    return BFilterResult::Dispatch;
  }

  int32 start = 0;
  int32 end = 0;
  text_control()->TextView()->GetSelection(&start, &end);
  if (end == text_control()->TextLength()) {
    text_control()->TextView()->Delete(start, end);
    std::string string(get_current_message()->GetString("bytes", ""));
    const auto char_length = static_cast<int32>(string.size());

    string.insert(0, text_control()->Text());

    std::string autocomplete = Account::autocomplete_category(string.c_str());
    if (count_chars(autocomplete) == 0 ||
        is_internal_category(autocomplete.c_str())) {
      autocomplete = string;
    }

    BMessage automsg(m_category_autocomplete);
    std::ignore =
        automsg.AddInt32("start", text_control()->TextLength() + char_length);
    std::ignore = automsg.AddString("string", autocomplete);
    send_message(automsg);
  }

  return BFilterResult::Dispatch;
}

CategoryBox::CategoryBox(const char* name, const char* label, const char* text,
                         std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<CategoryBoxFilter>(this));
  set_character_limit(32);
}

bool CategoryBox::validate(std::unique_ptr<BMessage> retry) {
  const std::string category(Text());

  // NewGUI port: the user chose the type of this text in the alert
  if (!answered_category_.empty() && category == answered_category_) {
    return true;
  }
  if (asking_) {
    return false;
  }
  retry_message_ = std::move(retry);

  if (category.empty()) {
    ask_for_type(
        B_TRANSLATE("Category is missing"),
        B_TRANSLATE(
            "Do you really want to add this transaction without a category?\n\n"
            "Even then, you need to select a transaction type, 'income' or "
            "'expenses'.\n"),
        true);
    // the answer arrives in MessageReceived()
    return false;
  }

  if (is_internal_category(category.c_str())) {
    show_alert(
        B_TRANSLATE("Can't use this category name"),
        B_TRANSLATE("CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                    "'Split', 'Transfer', "
                    "and 'Uncategorized' for managing accounts, so you can't "
                    "use them as category "
                    "names.\n\n"
                    "Please choose a different name for your new category."));
    return false;
  }

  SetText(category);
  const bool success = set_type_from_category(category);

  return success;
}

void CategoryBox::SetText(std::string_view text) {
  answered_category_.clear();
  AutoTextControl::SetText(text);
}

void CategoryBox::MessageReceived(BMessage* message) {
  if (message->what != m_category_type_chosen) {
    AutoTextControl::MessageReceived(message);
    return;
  }

  // the answer to ask_for_type(): Income, Expenses or Cancel
  asking_ = false;
  const int32 value = message->GetInt32("which", 2);
  const std::unique_ptr<BMessage> retry = std::move(retry_message_);
  if (value != 0 && value != 1) {
    return;
  }

  if (message->GetBool("uncategorized", false)) {
    SetText(B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  }
  type_ = value == 0 ? "DEP" : "ATM";
  answered_category_ = std::string(Text());

  BMessenger* messenger =
      get_filter() != nullptr ? get_filter()->get_messenger() : nullptr;
  if (retry != nullptr && messenger != nullptr) {
    std::ignore = messenger->SendMessage(*retry);
  }
}

bool CategoryBox::set_type_from_category(const std::string& category) {
  CppSQLite3Query query =
      database().db_query("SELECT * FROM categorylist ORDER BY name ASC",
                          "CategoryView::CategoryView");

  bool category_exists = false;
  while (!query.eof()) {
    const auto type = static_cast<CategoryType>(query.get_int_field(1));
    const std::string name =
        deescape_illegal_characters(query.get_string_field(0));

    if (i_compare(name, category) == 0) {
      type == CategoryType::expenses ? type_ = "ATM" : type_ = "DEP";
      category_exists = true;
      break;
    }
    query.next_row();
  }

  bool success = true;
  if (!category_exists &&
      i_compare(
          category,
          B_TRANSLATE_ALL("Split", "CommonTerms",
                          "The noun 'split', as in 'a split-category'")) != 0) {
    success = add_new_category(category);
  }

  return success;
}

bool CategoryBox::add_new_category(const std::string& category) {
  std::string text(B_TRANSLATE(
      "You created the new category '%categoryname%'.\n\n"
      "Please select a transaction type for it, 'income' or 'expenses'."));
  replace_all(text, "%categoryname%", category);

  ask_for_type(B_TRANSLATE("New category"), text, false);
  // the answer arrives in MessageReceived()
  return false;
}

void CategoryBox::ask_for_type(const char* title, const std::string& text,
                               bool uncategorized) {
  auto alert = std::make_unique<BAlert>(
      title, text, B_TRANSLATE_CONTEXT("Income", "CommonTerms"),
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"), B_TRANSLATE("Cancel"),
      BButtonWidth::AsUsual, BAlertType::Warning);

  auto answer = std::make_unique<BMessage>(m_category_type_chosen);
  std::ignore = answer->AddBool("uncategorized", uncategorized);
  if (BAlert::Go(std::move(alert), std::make_unique<BInvoker>(std::move(answer),
                                                              BMessenger(this)))
          .has_value()) {
    asking_ = true;
  } else {
    retry_message_.reset();
  }
}

}  // namespace capitalbe_app
