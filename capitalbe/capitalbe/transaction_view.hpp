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

#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/scroll_view.hpp>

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
    ngui::four_char_code("trsl");
inline constexpr std::uint32_t m_transaction_invoked =
    ngui::four_char_code("trin");

class TransactionItem;

class TransactionList : public ngui::widgets::ListView {
 public:
  TransactionList();

  void message_received(ngui::Message* message) override;
  void mouse_down(ngui::gfx::Point position) override;

 private:
  void show_pop_up_menu(ngui::gfx::Point position);
  bool showing_pop_up_menu_{false};
};

class TransactionContext : public ngui::widgets::PopUpMenu {
 public:
  TransactionContext(const char* name, ngui::Messenger target);
  ~TransactionContext() override;
  TransactionContext(const TransactionContext&) = delete;
  TransactionContext(TransactionContext&&) = delete;
  TransactionContext& operator=(const TransactionContext&) = delete;
  TransactionContext& operator=(TransactionContext&&) = delete;

 private:
  ngui::Messenger target_;
};

class TransactionView : public ngui::View, public Observer {
 public:
  TransactionView();
  ~TransactionView() override;
  TransactionView(const TransactionView&) = delete;
  TransactionView(TransactionView&&) = delete;
  TransactionView& operator=(const TransactionView&) = delete;
  TransactionView& operator=(TransactionView&&) = delete;

  void attached_to_window() override;
  void detached_from_window() override;

  void set_account(Account* acc, ngui::Message* msg = nullptr);
  TransactionItem* add_transaction(const TransactionData& trans,
                                   const std::int32_t& index = -1);
  void delete_transaction(const std::int32_t& index);
  void edit_transaction();

  void draw(ngui::look::DrawContext& context) override;
  void message_received(ngui::Message* message) override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void frame_resized(float width, float height) override;

  bool select_next();
  bool select_previous();
  bool select_first();
  bool select_last();

 private:
  void handle_transaction_notify(const std::uint64_t& value,
                                 const ngui::Message* msg);
  void handle_account_notify(const std::uint64_t& value,
                             const ngui::Message* msg);
  void transaction_created(std::uint32_t id, std::uint32_t accountid);
  void transaction_deleted(std::uint32_t id);
  void transaction_changed(std::uint32_t id, std::uint32_t accountid);
  std::int32_t find_item_for_id(const std::uint32_t& id);
  std::int32_t find_index_for_date(const time_t& time, const char* payee);
  static void calculate_period(FilterPeriodField period, time_t& start,
                               time_t& end);
  static std::string generate_query_command(std::int32_t account_id,
                                            ngui::Message* message = nullptr);

  // NewGUI port: the list owns its items; the original's second, owning
  // list of them (fItemList) is gone
  TransactionList* list_view_;
  ngui::widgets::ScrollView* scroll_view_;
};

}  // namespace capitalbe_app
