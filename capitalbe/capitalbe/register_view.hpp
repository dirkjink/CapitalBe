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

#include <capitalbe/account_list_view.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_view.hpp>

#include <libngui/view.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/scroll_view.hpp>

namespace capitalbe_app {

class CheckView;
class FilterView;

inline constexpr std::uint32_t m_show_account_settings =
    ngui::four_char_code("acst");
inline constexpr std::uint32_t m_select_account = ngui::four_char_code("slac");
inline constexpr std::uint32_t m_select_current = ngui::four_char_code("slcu");

class RegisterView : public ngui::View, public Observer {
 public:
  RegisterView(const char* name, std::int32_t select);
  ~RegisterView() override;
  RegisterView(const RegisterView&) = delete;
  RegisterView(RegisterView&&) = delete;
  RegisterView& operator=(const RegisterView&) = delete;
  RegisterView& operator=(RegisterView&&) = delete;

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void select_account(const std::int32_t& index);
  void set_check_fields(const TransactionData& data);

  bool select_next_transaction() { return transaction_view_->select_next(); }
  bool select_previous_transaction() {
    return transaction_view_->select_previous();
  }
  bool select_first_transaction() { return transaction_view_->select_first(); }
  bool select_last_transaction() { return transaction_view_->select_last(); }

 private:
  void handle_account_notify(const std::uint64_t& value,
                             const ngui::Message* msg);

  CheckView* check_view_;
  AccountList* account_view_;
  FilterView* filter_view_;
  ngui::widgets::ScrollView* account_scroller_;
  ngui::widgets::Label* transactionlabel_;
  TransactionView* transaction_view_;
  std::int32_t selected_acc_;
};

}  // namespace capitalbe_app
