/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <ngui/Box.h>
#include <ngui/ListView.h>
#include <ngui/ScrollView.h>
#include <ngui/StringView.h>
#include <ngui/View.h>

#include <capitalbe/account_list_view.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_view.hpp>

namespace capitalbe_app {

class CheckView;
class FilterView;

enum {
  m_show_account_settings = 'acst',
  m_select_account = 'slac',
  m_select_current = 'slcu',
};

typedef enum {
  all_transactions = 0,
  this_month,
  last_month,
  this_quarter,
  last_quarter,
  this_year,
  last_year
} FilterPeriodField;

class RegisterView : public ngui::BView, public Observer {
 public:
  RegisterView(const char* name, int32 select);
  ~RegisterView() override;

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void select_account(const int32& index);
  void set_check_fields(const TransactionData& data);

  bool select_next_transaction() { return transaction_view_->select_next(); }
  bool select_previous_transaction() {
    return transaction_view_->select_previous();
  }
  bool select_first_transaction() { return transaction_view_->select_first(); }
  bool select_last_transaction() { return transaction_view_->select_last(); }

 private:
  CheckView* check_view_;
  AccountList* account_view_;
  FilterView* filter_view_;
  ngui::BScrollView* account_scroller_;
  ngui::BStringView* transactionlabel_;
  TransactionView* transaction_view_;
  int32 selected_acc_;
};

}  // namespace capitalbe_app
