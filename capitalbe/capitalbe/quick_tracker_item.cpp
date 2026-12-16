/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/quick_tracker_item.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/locale/catalog.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "MainWindow";

namespace capitalbe_app {

// Calculates the user's net worth by adding up the balances of all accounts
QTNetWorthItem::QTNetWorthItem(const char* name, ViewFlags flags)
    : QuickTrackerItem(name, flags) {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->add_observer(this);
  }
}

QTNetWorthItem::~QTNetWorthItem() {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void QTNetWorthItem::attached_to_window() {
  QuickTrackerItem::attached_to_window();
  calculate();
}

void QTNetWorthItem::set_observing(const bool& value) {
  if (is_observing() != value) {
    Observer::set_observing(value);
    calculate();
  }
}

void QTNetWorthItem::handle_notify(const std::uint64_t& value,
                                   const Message* msg) {
  /*
        TODO(after-port): make QTNetWorthItem ignore mass edits
        if(value & WATCH_MASS_EDIT)
        {
            // Something which will massively change the database will happen.
            // We will receive two of them, so we will start ignoring when we
            // receive the first one and stop the second time. We do this
            // because each call to Calculate resultes in a hit on the database
            // for each account
            fIgnore = !fIgnore;
        }

        if(fIgnore)
            return;
    */
  if ((value & watch_account) != 0U) {
    if (msg == nullptr || !msg->has_pointer("item")) {
      return;
    }
    auto* acc = account_from_pointer(msg->get_pointer("item", nullptr));

    if ((value & watch_create) != 0U) {
      acc->add_observer(this);
      calculate();
    } else if ((value & watch_delete) != 0U) {
      acc->remove_observer(this);
      if (database().count_accounts() >= 1) {
        calculate();
        return;
      }
    } else if ((value & watch_locale) != 0U) {
      calculate();
    }
  }
  if ((value & watch_select) != 0U) {
    calculate();
  }
}

void QTNetWorthItem::calculate() {
  std::string balance_text;
  std::string balance_label;
  Fixed balance;

  if (database().count_accounts() == 0) {  // No accounts
    set_text(LIBNGUI_TRANSLATE("<No accounts>"));
    return;
  }

  std::string command;
  std::vector<std::string> currencies;
  std::string currency;
  CppSQLite3Query query;

  // Get list of currencies
  command = "SELECT DISTINCT currencysymbol FROM accountlocale";
  query = database().db_query(command.c_str(), "Database::Calculate");

  while (!query.eof()) {
    currency = query.get_string_field(0);
    currencies.push_back(currency);
    query.next_row();
  }

  // Get sum of default currency accounts that are open:
  command =
      "SELECT a.accountid FROM accountlist AS a LEFT JOIN accountlocale AS al "
      "ON "
      "a.accountid = al.accountid WHERE al.accountid IS NULL AND a.status = "
      "\"Open\" "
      "OR a.status = \"open\";";
  query = database().db_query(command.c_str(), "Database::Calculate");

  balance = 0;
  bool accounts_found = false;
  while (!query.eof()) {
    accounts_found = true;
    Account* account = database().account_by_id(
        static_cast<std::uint32_t>(query.get_int_field(0)));
    balance += account->balance();
    query.next_row();
  }

  if (accounts_found && default_locale().currency_to_string(
                            balance, balance_text) == Status::ok) {
    balance_label +=
        std::string(LIBNGUI_TRANSLATE("Balance")) + ": " + balance_text + "\n";
  }

  // Get sum of other currency accounts:
  for (const auto& currencie : currencies) {
    command =
        "SELECT a1.accountid FROM accountlist AS a1 JOIN accountlocale AS a2 "
        "ON "
        "a1.accountid=a2.accountid WHERE a2.currencysymbol = \"";
    command += currencie + R"(" AND a1.status = "Open";)";
    query = database().db_query(command.c_str(), "Database::Calculate");

    balance = 0;
    Locale acc_locale;

    while (!query.eof()) {
      Account* account = database().account_by_id(
          static_cast<std::uint32_t>(query.get_int_field(0)));
      balance += account->balance();
      acc_locale = account->get_locale();
      query.next_row();
    }

    if (acc_locale.currency_to_string(balance, balance_text) == Status::ok) {
      balance_label += std::string(LIBNGUI_TRANSLATE("Balance")) + ": " +
                       balance_text + "\n";
    }
  }

  if (window() != nullptr) {
    set_text(balance_label);
    invalidate();
  }
}

// Calculates the budget variance for one category
QTBudgetCategoryItem::QTBudgetCategoryItem(const char* category,
                                           const char* name, ViewFlags flags)
    : QuickTrackerItem(name, flags) {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->add_observer(this);
  }

  database().get_budget_entry(category, entry_);
}

QTBudgetCategoryItem::~QTBudgetCategoryItem() {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void QTBudgetCategoryItem::attached_to_window() {
  QuickTrackerItem::attached_to_window();
  calculate();
}

void QTBudgetCategoryItem::set_observing(const bool& value) {
  if (is_observing() != value) {
    Observer::set_observing(value);
    calculate();
  }
}

void QTBudgetCategoryItem::handle_notify(const std::uint64_t& value,
                                         const Message* msg) {
  /*
        TODO(after-port): make QTBudgetCategoryItem ignore mass edits
        if(value & WATCH_MASS_EDIT)
        {
            // Something which will massively change the database will happen.
            // We will receive two of them, so we will start ignoring when we
            // receive the first one and stop the second time. We do this
            // because each call to Calculate resultes in a hit on the database
            // for each account
            fIgnore = !fIgnore;
        }

        if(fIgnore)
            return;
    */
  if ((value & watch_account) != 0U) {
    if (msg == nullptr || !msg->has_pointer("item")) {
      return;
    }
    auto* acc = account_from_pointer(msg->get_pointer("item", nullptr));

    if ((value & watch_create) != 0U) {
      acc->add_observer(this);
    } else if ((value & watch_delete) != 0U) {
      acc->remove_observer(this);
      if (database().count_accounts() == 1) {
        std::string label;
        std::string temp;
        temp += std::string(LIBNGUI_TRANSLATE("Account total")) + ": ";
        if (current_locale().currency_to_string(Fixed(), label) == Status::ok) {
          temp += label;
        }
        set_text(temp);
        return;
      }
    }
  }
  if ((value & watch_select) == 0U) {
    calculate();
  }
}

void QTBudgetCategoryItem::calculate() {
  std::string label;
  std::string temp;
  const Fixed variance;

  temp += std::string(LIBNGUI_TRANSLATE("Budget")) + ": " + entry_.name;

  if (default_locale().currency_to_string(variance, label) == Status::ok) {
    temp += " \n" + label;

    if (window() != nullptr) {
      set_text(label);
      invalidate();
    }
  }
}

QuickTrackerItem::QuickTrackerItem(const char* name, ViewFlags flags)
    : widgets::TextView(name, flags) {
  make_editable(false);
  make_selectable(false);
  database().add_observer(this);
}

QuickTrackerItem::~QuickTrackerItem() { database().remove_observer(this); }

void QuickTrackerItem::attached_to_window() {
  widgets::TextView::attached_to_window();

  // NewGUI port: view_color_role() is optional; else the parent's plain color
  if (std::optional<look::ColorRole> which = parent()->view_color_role();
      which.has_value()) {
    set_view_color(*which);
  } else {
    set_view_color(parent()->view_color());
  }

  set_notify_target(this);
}

void QuickTrackerItem::message_received(Message* message) {
  if (dispatch_notification(message)) {
    return;
  }

  widgets::TextView::message_received(message);
}

void QuickTrackerItem::handle_notify(const std::uint64_t& /*value*/,
                                     const Message* /*msg*/) {
  // Does nothing by default - hook function for child classes
}

void QuickTrackerItem::configure() {
  // Does nothing by default - hook function for child classes
}

}  // namespace capitalbe_app
