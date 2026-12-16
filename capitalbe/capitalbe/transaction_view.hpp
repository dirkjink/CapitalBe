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

#include <capitalbe/account.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/ListView.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/View.hpp>

#include <string>

namespace capitalbe_app {

// The periods of the filter's period field, in the order of its menu.
enum class FilterPeriodField : std::uint8_t {
  all_transactions,
  this_month,
  last_month,
  this_quarter,
  last_quarter,
  this_year,
  last_year
};

inline constexpr std::uint32_t m_transaction_selected =
    ngui::FourCharCode("trsl");
inline constexpr std::uint32_t m_transaction_invoked =
    ngui::FourCharCode("trin");

class TransactionItem;

class TransactionList : public ngui::BListView {
 public:
  TransactionList();

  void MessageReceived(ngui::BMessage* message) override;
  void MouseDown(ngui::gfx::Point position) override;

 private:
  void show_pop_up_menu(ngui::gfx::Point position);
  bool showing_pop_up_menu_{false};
};

class TransactionContext : public ngui::BPopUpMenu {
 public:
  TransactionContext(const char* name, ngui::BMessenger target);
  ~TransactionContext() override;
  TransactionContext(const TransactionContext&) = delete;
  TransactionContext(TransactionContext&&) = delete;
  TransactionContext& operator=(const TransactionContext&) = delete;
  TransactionContext& operator=(TransactionContext&&) = delete;

 private:
  ngui::BMessenger target_;
};

class TransactionView : public ngui::BView, public Observer {
 public:
  TransactionView();
  ~TransactionView() override;
  TransactionView(const TransactionView&) = delete;
  TransactionView(TransactionView&&) = delete;
  TransactionView& operator=(const TransactionView&) = delete;
  TransactionView& operator=(TransactionView&&) = delete;

  void AttachedToWindow() override;
  void DetachedFromWindow() override;

  void set_account(Account* acc, ngui::BMessage* msg = nullptr);
  TransactionItem* add_transaction(const TransactionData& trans,
                                   const int32& index = -1);
  void delete_transaction(const int32& index);
  void edit_transaction();

  void Draw(ngui::DrawContext& context) override;
  void MessageReceived(ngui::BMessage* message) override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void FrameResized(float width, float height) override;

  bool select_next();
  bool select_previous();
  bool select_first();
  bool select_last();

 private:
  void handle_transaction_notify(const uint64& value,
                                 const ngui::BMessage* msg);
  void handle_account_notify(const uint64& value, const ngui::BMessage* msg);
  void transaction_created(uint32 id, uint32 accountid);
  void transaction_deleted(uint32 id);
  void transaction_changed(uint32 id, uint32 accountid);
  int32 find_item_for_id(const uint32& id);
  int32 find_index_for_date(const time_t& time, const char* payee);
  static void calculate_period(FilterPeriodField period, time_t& start,
                               time_t& end);
  static std::string generate_query_command(int32 account_id,
                                            ngui::BMessage* message = nullptr);

  // NewGUI port: the list owns its items; the original's second, owning
  // list of them (fItemList) is gone
  TransactionList* list_view_;
  ngui::BScrollView* scroll_view_;
};

}  // namespace capitalbe_app
