/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/account.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/notifier.hpp>

#include <libngui/Button.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

#include <memory>

namespace capitalbe_app {

class DateBox;
class CurrencyBox;
class ReconcileItem;

void add_reconcile_items(const TransactionData& data, void* ptr);

class ReconcileWindow : public ngui::BWindow, public Observer {
 public:
  ReconcileWindow(ngui::gfx::Rect frame, Account* account);
  ~ReconcileWindow() override;
  ReconcileWindow(const ReconcileWindow&) = delete;
  ReconcileWindow(ReconcileWindow&&) = delete;
  ReconcileWindow& operator=(const ReconcileWindow&) = delete;
  ReconcileWindow& operator=(ReconcileWindow&&) = delete;

  void MessageReceived(ngui::BMessage* msg) override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  bool QuitRequested() override;

 private:
  friend void add_reconcile_items(const TransactionData& data, void* ptr);

  void handle_previous_field();
  void handle_next_field();
  void handle_reconcile();
  void handle_reset();
  void handle_toggle_deposit();
  void handle_toggle_charge();
  void handle_set_balances();
  void transaction_deleted(const ngui::BMessage* msg);
  void transaction_created(const ngui::BMessage* msg);
  void apply_charges_and_interest();
  bool auto_reconcile();
  static ReconcileItem* find_item_for_id(ngui::BListView* target,
                                         const uint32& id);
  static void insert_transaction_item(ngui::BListView* target,
                                      std::unique_ptr<ReconcileItem> item);

  Account* account_;

  ngui::BListView *deposit_list_, *charge_list_;
  CurrencyBox *opening_, *closing_, *charges_, *interest_;
  DateBox* date_;
  ngui::BButton *reset_, *reconcile_, *cancel_, *auto_reconcile_;

  // total_ is the sum of all of the deposits, checks, and charges
  // The way to tell if we are done is if fDifference + fTotal == 0
  Fixed deposit_total_, charge_total_, difference_, total_;
  ngui::BStringView *dep_label_, *charge_label_, *total_label_;
  ngui::BScrollView *dep_scroll_, *charge_scroll_;

  HelpButton* help_button_;

  time_t current_date_;
};

}  // namespace capitalbe_app
