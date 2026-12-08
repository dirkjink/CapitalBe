/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <ngui/Button.h>
#include <ngui/CheckBox.h>
#include <ngui/View.h>
#include <ngui/Window.h>

#include <capitalbe/currency_box.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/transaction_data.hpp>

class AutoTextControl;
class CurrencyPrefView;
class Account;

class AccountSettingsWindow : public ngui::BWindow {
 public:
  AccountSettingsWindow(Account* name);
  void MessageReceived(ngui::BMessage* msg) override;

 private:
  friend class NewAccountFilter;

  bool _GetOpeningTransaction();
  void _UpdateStates();

  bool fOpeningTransactionExists;
  AutoTextControl* fAccountName;
  DateBox* fOpeningDate;
  CurrencyBox* fOpeningAmount;
  ngui::BButton* fNegativeButton;
  ngui::BButton* fOK;
  CurrencyPrefView* fPrefView;
  Account* fAccount;
  TransactionData fOpeningTransaction;
  ngui::BCheckBox* fUseDefault;
};
