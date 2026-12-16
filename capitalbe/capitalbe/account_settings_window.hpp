/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/currency_box.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

namespace capitalbe_app {

class AutoTextControl;
class CurrencyPrefView;
class Account;

class AccountSettingsWindow : public ngui::BWindow {
 public:
  AccountSettingsWindow(Account* account);
  void MessageReceived(ngui::BMessage* msg) override;

 private:
  friend class NewAccountFilter;

  bool get_opening_transaction();
  void handle_edit_account_settings();
  void save_opening_transaction();
  void update_states();

  bool opening_transaction_exists_{false};
  AutoTextControl* account_name_;
  DateBox* opening_date_;
  CurrencyBox* opening_amount_;
  ngui::BButton* negative_button_;
  ngui::BButton* ok_;
  CurrencyPrefView* pref_view_;
  Account* account_;
  TransactionData opening_transaction_;
  ngui::BCheckBox* use_default_;
};

}  // namespace capitalbe_app
