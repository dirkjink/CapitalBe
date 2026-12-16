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

#include <libngui/Catalog.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <optional>
#include <string>
#include <vector>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "MainWindow"

namespace capitalbe_app {

// Calculates the user's net worth by adding up the balances of all accounts
QTNetWorthItem::QTNetWorthItem(const char* name, BViewFlags flags)
    : QuickTrackerItem(name, flags) {
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->add_observer(this);
  }
}

QTNetWorthItem::~QTNetWorthItem() {
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void QTNetWorthItem::AttachedToWindow() {
  QuickTrackerItem::AttachedToWindow();
  calculate();
}

void QTNetWorthItem::set_observing(const bool& value) {
  if (is_observing() != value) {
    Observer::set_observing(value);
    calculate();
  }
}

void QTNetWorthItem::handle_notify(const uint64& value, const BMessage* msg) {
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
    if (msg == nullptr || !msg->HasPointer("item")) {
      return;
    }
    auto* acc = account_from_pointer(msg->GetPointer("item", nullptr));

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
    SetText(B_TRANSLATE("<No accounts>"));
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
    Account* account =
        database().account_by_id(static_cast<uint32>(query.get_int_field(0)));
    balance += account->balance();
    query.next_row();
  }

  if (accounts_found && default_locale().currency_to_string(
                            balance, balance_text) == Status::ok) {
    balance_label +=
        std::string(B_TRANSLATE("Balance")) + ": " + balance_text + "\n";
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
      Account* account =
          database().account_by_id(static_cast<uint32>(query.get_int_field(0)));
      balance += account->balance();
      acc_locale = account->get_locale();
      query.next_row();
    }

    if (acc_locale.currency_to_string(balance, balance_text) == Status::ok) {
      balance_label +=
          std::string(B_TRANSLATE("Balance")) + ": " + balance_text + "\n";
    }
  }

  if (Window() != nullptr) {
    SetText(balance_label);
    Invalidate();
  }
}

// Calculates the budget variance for one category
QTBudgetCategoryItem::QTBudgetCategoryItem(const char* category,
                                           const char* name, BViewFlags flags)
    : QuickTrackerItem(name, flags) {
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->add_observer(this);
  }

  database().get_budget_entry(category, entry_);
}

QTBudgetCategoryItem::~QTBudgetCategoryItem() {
  for (int32 i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void QTBudgetCategoryItem::AttachedToWindow() {
  QuickTrackerItem::AttachedToWindow();
  calculate();
}

void QTBudgetCategoryItem::set_observing(const bool& value) {
  if (is_observing() != value) {
    Observer::set_observing(value);
    calculate();
  }
}

void QTBudgetCategoryItem::handle_notify(const uint64& value,
                                         const BMessage* msg) {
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
    if (msg == nullptr || !msg->HasPointer("item")) {
      return;
    }
    auto* acc = account_from_pointer(msg->GetPointer("item", nullptr));

    if ((value & watch_create) != 0U) {
      acc->add_observer(this);
    } else if ((value & watch_delete) != 0U) {
      acc->remove_observer(this);
      if (database().count_accounts() == 1) {
        std::string label;
        std::string temp;
        temp += std::string(B_TRANSLATE("Account total")) + ": ";
        if (current_locale().currency_to_string(Fixed(), label) == Status::ok) {
          temp += label;
        }
        SetText(temp);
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

  temp += std::string(B_TRANSLATE("Budget")) + ": " + entry_.name;

  if (default_locale().currency_to_string(variance, label) == Status::ok) {
    temp += " \n" + label;

    if (Window() != nullptr) {
      SetText(label);
      Invalidate();
    }
  }
}

QuickTrackerItem::QuickTrackerItem(const char* name, BViewFlags flags)
    : BTextView(name, flags) {
  MakeEditable(false);
  MakeSelectable(false);
  database().add_observer(this);
}

QuickTrackerItem::~QuickTrackerItem() { database().remove_observer(this); }

void QuickTrackerItem::AttachedToWindow() {
  BTextView::AttachedToWindow();

  // NewGUI port: ViewUIColor() is optional; else the parent's plain color
  if (std::optional<BColorWhich> which = Parent()->ViewUIColor();
      which.has_value()) {
    SetViewUIColor(*which);
  } else {
    SetViewColor(Parent()->ViewColor());
  }

  set_notify_target(this);
}

void QuickTrackerItem::MessageReceived(BMessage* message) {
  if (dispatch_notification(message)) {
    return;
  }

  BTextView::MessageReceived(message);
}

void QuickTrackerItem::handle_notify(const uint64& /*value*/,
                                     const BMessage* /*msg*/) {
  // Does nothing by default - hook function for child classes
}

void QuickTrackerItem::configure() {
  // Does nothing by default - hook function for child classes
}

}  // namespace capitalbe_app
