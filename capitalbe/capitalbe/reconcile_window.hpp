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

#include <libngui/message.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/window.hpp>

#include <memory>

namespace capitalbe_app {

class DateBox;
class CurrencyBox;
class ReconcileItem;

void add_reconcile_items(const TransactionData& data, void* ptr);

class ReconcileWindow : public ngui::Window, public Observer {
 public:
  ReconcileWindow(ngui::gfx::Rect frame, Account* account);
  ~ReconcileWindow() override;
  ReconcileWindow(const ReconcileWindow&) = delete;
  ReconcileWindow(ReconcileWindow&&) = delete;
  ReconcileWindow& operator=(const ReconcileWindow&) = delete;
  ReconcileWindow& operator=(ReconcileWindow&&) = delete;

  void message_received(ngui::Message* msg) override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  bool quit_requested() override;

 private:
  friend void add_reconcile_items(const TransactionData& data, void* ptr);

  void handle_previous_field();
  void handle_next_field();
  void handle_reconcile();
  void handle_reset();
  void handle_toggle_deposit();
  void handle_toggle_charge();
  void handle_set_balances();
  void transaction_deleted(const ngui::Message* msg);
  void transaction_created(const ngui::Message* msg);
  void apply_charges_and_interest();
  bool auto_reconcile();
  static ReconcileItem* find_item_for_id(ngui::widgets::ListView* target,
                                         const std::uint32_t& id);
  static void insert_transaction_item(ngui::widgets::ListView* target,
                                      std::unique_ptr<ReconcileItem> item);

  Account* account_;

  ngui::widgets::ListView *deposit_list_, *charge_list_;
  CurrencyBox *opening_, *closing_, *charges_, *interest_;
  DateBox* date_;
  ngui::widgets::Button *reset_, *reconcile_, *cancel_, *auto_reconcile_;

  // total_ is the sum of all of the deposits, checks, and charges
  // The way to tell if we are done is if fDifference + fTotal == 0
  Fixed deposit_total_, charge_total_, difference_, total_;
  ngui::widgets::Label *dep_label_, *charge_label_, *total_label_;
  ngui::widgets::ScrollView *dep_scroll_, *charge_scroll_;

  HelpButton* help_button_;

  time_t current_date_;
};

}  // namespace capitalbe_app
