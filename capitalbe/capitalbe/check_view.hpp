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

#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/text_field.hpp>

#include <ctime>

namespace capitalbe_app {

inline constexpr std::uint32_t m_date_changed = ngui::four_char_code("dtch");
inline constexpr std::uint32_t m_payee_changed = ngui::four_char_code("pych");
inline constexpr std::uint32_t m_amount_changed = ngui::four_char_code("amch");
inline constexpr std::uint32_t m_category_changed =
    ngui::four_char_code("ctch");
inline constexpr std::uint32_t m_memo_changed = ngui::four_char_code("mmch");

class CheckViewFilter;
class CategoryBox;
class CurrencyBox;
class DateBox;
class NavTextBox;
class PayeeBox;

class CheckView : public ngui::View, public Observer {
 public:
  CheckView(const char* name, ngui::ViewFlags flags);
  ~CheckView() override;
  CheckView(const CheckView&) = delete;
  CheckView(CheckView&&) = delete;
  CheckView& operator=(const CheckView&) = delete;
  CheckView& operator=(CheckView&&) = delete;
  void attached_to_window() override;
  void all_attached() override;
  void message_received(ngui::Message* msg) override;
  void clear_all_fields();
  void set_fields(const char* date, const char* type, const char* payee,
                  const char* amount, const char* category, const char* memo);

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void make_empty();
  void make_focus(bool value = true) override;
  void frame_resized(float width, float height) override;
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

  ngui::widgets::Button* enter_;
};

}  // namespace capitalbe_app
