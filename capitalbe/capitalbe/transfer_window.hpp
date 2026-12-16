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

#include <libngui/Button.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

#include <ctime>

namespace capitalbe_app {

inline constexpr std::uint32_t m_create_transfer = ngui::FourCharCode("crtn");
inline constexpr std::uint32_t m_edit_transfer = ngui::FourCharCode("edtn");

class DateBox;
class CurrencyBox;

// NewGUI port: the window reports to a messenger (was a BHandler*), as it
// runs on its own thread.
class TransferWindow : public ngui::BWindow {
 public:
  TransferWindow(ngui::BMessenger target);
  TransferWindow(ngui::BMessenger target, Account* src, Account* dest,
                 const Fixed& amount);
  void MessageReceived(ngui::BMessage* msg) override;

  void set_message(ngui::BMessage msg);

 private:
  friend class TransferFilter;

  void init_object(Account* src, Account* dest, const Fixed& amount);
  void handle_ok_button();

  ngui::BTextControl* memo_{};
  DateBox* date_{};
  CurrencyBox* amount_{};

  ngui::BButton *cancel_{}, *ok_{};

  ngui::BStringView *from_label_{}, *to_label_{};
  ngui::BListView *source_list_{}, *dest_list_{};

  ngui::BMessenger messenger_;
  ngui::BMessage message_;
};

}  // namespace capitalbe_app
