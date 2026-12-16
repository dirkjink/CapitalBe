/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/account.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/notifier.hpp>

#include <libngui/Button.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/View.hpp>

#include <ctime>

namespace capitalbe_app {

inline constexpr std::uint32_t m_date_changed = ngui::FourCharCode("dtch");
inline constexpr std::uint32_t m_payee_changed = ngui::FourCharCode("pych");
inline constexpr std::uint32_t m_amount_changed = ngui::FourCharCode("amch");
inline constexpr std::uint32_t m_category_changed = ngui::FourCharCode("ctch");
inline constexpr std::uint32_t m_memo_changed = ngui::FourCharCode("mmch");

class CheckViewFilter;
class CategoryBox;
class CurrencyBox;
class DateBox;
class NavTextBox;
class PayeeBox;

class CheckView : public ngui::BView, public Observer {
 public:
  CheckView(const char* name, ngui::BViewFlags flags);
  ~CheckView() override;
  CheckView(const CheckView&) = delete;
  CheckView(CheckView&&) = delete;
  CheckView& operator=(const CheckView&) = delete;
  CheckView& operator=(CheckView&&) = delete;
  void AttachedToWindow() override;
  void AllAttached() override;
  void MessageReceived(ngui::BMessage* msg) override;
  void clear_all_fields();
  void set_fields(const char* date, const char* type, const char* payee,
                  const char* amount, const char* category, const char* memo);

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void make_empty();
  void MakeFocus(bool value = true) override;
  void FrameResized(float width, float height) override;
  void set_fields_enabled(bool enabled);

 private:
  void handle_enter_transaction();
  void handle_previous_field();
  void do_next_field();

  DateBox* date_;
  PayeeBox* payee_;
  CurrencyBox* amount_;
  CategoryBox* category_;
  NavTextBox* memo_;

  ngui::BButton* enter_;
};

}  // namespace capitalbe_app
