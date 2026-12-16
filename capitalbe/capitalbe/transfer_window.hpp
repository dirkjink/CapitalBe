/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/account.hpp>
#include <capitalbe/account_list_view.hpp>
#include <capitalbe/fixed.hpp>

#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/window.hpp>

#include <ctime>

namespace capitalbe_app {

inline constexpr std::uint32_t m_create_transfer = ngui::four_char_code("crtn");
inline constexpr std::uint32_t m_edit_transfer = ngui::four_char_code("edtn");

class DateBox;
class CurrencyBox;

// NewGUI port: the window reports to a messenger (was a BHandler*), as it
// runs on its own thread.
class TransferWindow : public ngui::Window {
 public:
  TransferWindow(ngui::Messenger target);
  TransferWindow(ngui::Messenger target, Account* src, Account* dest,
                 const Fixed& amount);
  void message_received(ngui::Message* msg) override;

  void set_message(ngui::Message msg);

 private:
  friend class TransferFilter;

  void init_object(Account* src, Account* dest, const Fixed& amount);
  void handle_ok_button();

  ngui::widgets::TextField* memo_{};
  DateBox* date_{};
  CurrencyBox* amount_{};

  ngui::widgets::Button *cancel_{}, *ok_{};

  ngui::widgets::Label *from_label_{}, *to_label_{};
  ngui::widgets::ListView *source_list_{}, *dest_list_{};

  ngui::Messenger messenger_;
  ngui::Message message_;
};

}  // namespace capitalbe_app
