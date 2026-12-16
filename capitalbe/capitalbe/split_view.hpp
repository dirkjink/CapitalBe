/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <capitalbe/category_button.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/text_field.hpp>

#include <memory>

namespace capitalbe_app {

inline constexpr std::uint32_t m_add_split = ngui::four_char_code("mads");
inline constexpr std::uint32_t m_remove_split = m_add_split + 1;
inline constexpr std::uint32_t m_enter_transaction =
    ngui::four_char_code("metr");
inline constexpr std::uint32_t m_expander_changed = m_enter_transaction + 1;
inline constexpr std::uint32_t m_select_split = m_expander_changed + 1;
inline constexpr std::uint32_t m_split_category_changed = m_select_split + 1;
inline constexpr std::uint32_t m_split_amount_changed =
    m_split_category_changed + 1;
inline constexpr std::uint32_t m_split_memo_changed =
    m_split_amount_changed + 1;
inline constexpr std::uint32_t m_edit_key = m_split_memo_changed + 1;
inline constexpr std::uint32_t m_next_split = m_edit_key + 1;
inline constexpr std::uint32_t m_previous_split = m_next_split + 1;
inline constexpr std::uint32_t m_show_calender = m_previous_split + 1;
inline constexpr std::uint32_t m_set_date = m_show_calender + 1;

class SplitViewFilter;
class Category;
class DateBox;
class PayeeBox;
class CurrencyBox;
class CategoryBox;
class NavTextBox;
class HelpButton;
class SplitTotalView;

class SplitView : public ngui::View, public Observer {
 public:
  SplitView(const char* name, const TransactionData& trans,
            const ngui::ViewFlags& flags);

  void attached_to_window() override;
  void all_attached() override;
  void detached_from_window() override;
  void message_received(ngui::Message* msg) override;

  void set_fields(const char* date, const char* type, const char* payee,
                  const char* amount, const char* category, const char* memo);

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void make_empty();
  void make_focus(bool value = true) override;
  void frame_resized(float width, float height) override;

  [[nodiscard]] bool is_split_hidden() const {
    return split_container_->is_hidden();
  }
  void toggle_split();

 private:
  friend SplitViewFilter;
  void handle_category_autocomplete(const ngui::Message* msg);
  void handle_enter_transaction();
  void handle_previous_field();
  bool focus_previous_from_entry();
  bool focus_previous_from_split();
  void handle_next_field();
  bool focus_next_from_entry();
  bool focus_next_from_split();
  void handle_add_split();
  void handle_remove_split();
  void handle_select_split();
  void handle_split_category_changed();
  void handle_split_amount_changed();
  void handle_split_memo_changed();
  void handle_next_split();
  void handle_previous_split();
  bool validate_all_fields();
  //  bool ValidateDateField();
  //  bool ValidateAmountField();
  bool validate_split_amount_field();
  //  bool ValidateCategoryField();
  bool validate_split_items();
  Fixed calculate_total();
  std::unique_ptr<Category> make_category();

  DateBox* date_;
  PayeeBox* payee_;
  CurrencyBox* amount_;
  CategoryBox* category_;
  CategoryButton* category_button_;
  NavTextBox* memo_;
  // NewGUI port: the window owns the filter while the view is attached
  SplitViewFilter* key_filter_{nullptr};
  ngui::Messenger messenger_;
  ngui::widgets::Button* enter_;

  ngui::widgets::CheckBox* split_;

  ngui::View* split_container_;
  CategoryBox* split_category_;
  ngui::widgets::TextField *split_amount_, *split_memo_;
  ngui::widgets::ListView* split_items_;
  ngui::widgets::ScrollView* split_scroller_;
  ngui::widgets::Button *add_split_, *remove_split_;
  SplitTotalView* split_total_;
  ngui::widgets::CheckBox* reconciled_{};

  time_t current_date_;
  bool start_expanded_{false};
  TransactionData transaction_;
};

}  // namespace capitalbe_app
