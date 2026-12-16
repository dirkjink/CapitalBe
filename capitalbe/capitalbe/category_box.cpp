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

#include <libngui/interface_defs.hpp>
#include <libngui/invoker.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/alert.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "CategoryWindow";

namespace capitalbe_app {

// NewGUI port: the answer of the alert of ask_for_type()
constexpr std::uint32_t m_category_type_chosen = ngui::four_char_code("catc");

CategoryBoxFilter::CategoryBoxFilter(CategoryBox* box)
    : AutoTextControlFilter(box) {}

FilterResult CategoryBoxFilter::key_filter(const std::int32_t& key,
                                           const std::int32_t& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::tab) {
    if (has_modifier(mod, Modifier::shift)) {
      send_message(Message(m_previous_field));
    } else {
      send_message(Message(m_next_field));
    }
    return FilterResult::skip;
  }

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  if (key < 32 || (has_modifier(mod, Modifier::command) &&
                   !has_modifier(mod, Modifier::shift) &&
                   !has_modifier(mod, Modifier::option) &&
                   !has_modifier(mod, Modifier::control))) {
    return FilterResult::dispatch;
  }

  Account* acc = database().current_account();
  if (acc == nullptr) {
    return FilterResult::dispatch;
  }

  std::int32_t start = 0;
  std::int32_t end = 0;
  text_control()->text_view()->get_selection(&start, &end);
  if (end == text_control()->text_length()) {
    text_control()->text_view()->erase(start, end);
    std::string string(get_current_message()->get_string("bytes", ""));
    const auto char_length = static_cast<std::int32_t>(string.size());

    string.insert(0, text_control()->text());

    std::string autocomplete = Account::autocomplete_category(string.c_str());
    if (count_chars(autocomplete) == 0 ||
        is_internal_category(autocomplete.c_str())) {
      autocomplete = string;
    }

    Message automsg(m_category_autocomplete);
    std::ignore =
        automsg.add_int32("start", text_control()->text_length() + char_length);
    std::ignore = automsg.add_string("string", autocomplete);
    send_message(automsg);
  }

  return FilterResult::dispatch;
}

CategoryBox::CategoryBox(const char* name, const char* label, const char* text,
                         std::unique_ptr<Message> msg, ViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags) {
  set_filter(std::make_unique<CategoryBoxFilter>(this));
  set_character_limit(32);
}

bool CategoryBox::validate(std::unique_ptr<Message> retry) {
  const std::string category(text());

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
        LIBNGUI_TRANSLATE("Category is missing"),
        LIBNGUI_TRANSLATE(
            "Do you really want to add this transaction without a category?\n\n"
            "Even then, you need to select a transaction type, 'income' or "
            "'expenses'.\n"),
        true);
    // the answer arrives in message_received()
    return false;
  }

  if (is_internal_category(category.c_str())) {
    show_alert(LIBNGUI_TRANSLATE("Can't use this category name"),
               LIBNGUI_TRANSLATE(
                   "CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                   "'Split', 'Transfer', "
                   "and 'Uncategorized' for managing accounts, so you can't "
                   "use them as category "
                   "names.\n\n"
                   "Please choose a different name for your new category."));
    return false;
  }

  set_text(category);
  const bool success = set_type_from_category(category);

  return success;
}

void CategoryBox::set_text(std::string_view text) {
  answered_category_.clear();
  AutoTextControl::set_text(text);
}

void CategoryBox::message_received(Message* message) {
  if (message->what != m_category_type_chosen) {
    AutoTextControl::message_received(message);
    return;
  }

  // the answer to ask_for_type(): Income, Expenses or Cancel
  asking_ = false;
  const std::int32_t value = message->get_int32("which", 2);
  const std::unique_ptr<Message> retry = std::move(retry_message_);
  if (value != 0 && value != 1) {
    return;
  }

  if (message->get_bool("uncategorized", false)) {
    set_text(LIBNGUI_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  }
  type_ = value == 0 ? "DEP" : "ATM";
  answered_category_ = std::string(text());

  Messenger* messenger =
      get_filter() != nullptr ? get_filter()->get_messenger() : nullptr;
  if (retry != nullptr && messenger != nullptr) {
    std::ignore = messenger->send_message(*retry);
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
      i_compare(category, LIBNGUI_TRANSLATE_ALL(
                              "Split", "CommonTerms",
                              "The noun 'split', as in 'a split-category'")) !=
          0) {
    success = add_new_category(category);
  }

  return success;
}

bool CategoryBox::add_new_category(const std::string& category) {
  std::string text(LIBNGUI_TRANSLATE(
      "You created the new category '%categoryname%'.\n\n"
      "Please select a transaction type for it, 'income' or 'expenses'."));
  replace_all(text, "%categoryname%", category);

  ask_for_type(LIBNGUI_TRANSLATE("New category"), text, false);
  // the answer arrives in message_received()
  return false;
}

void CategoryBox::ask_for_type(const char* title, const std::string& text,
                               bool uncategorized) {
  auto alert = std::make_unique<widgets::Alert>(
      title, text, LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"),
      LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"),
      LIBNGUI_TRANSLATE("Cancel"), ButtonWidth::as_usual,
      widgets::AlertType::warning);

  auto answer = std::make_unique<Message>(m_category_type_chosen);
  std::ignore = answer->add_bool("uncategorized", uncategorized);
  if (widgets::Alert::go(
          std::move(alert),
          std::make_unique<Invoker>(std::move(answer), Messenger(this)))
          .has_value()) {
    asking_ = true;
  } else {
    retry_message_.reset();
  }
}

}  // namespace capitalbe_app
