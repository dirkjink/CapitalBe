/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  waddlesplash (Augustin Cavalier)
 */
#pragma once

#include <capitalbe/account.hpp>
#include <capitalbe/notifier.hpp>

#include <libngui/ColumnListView.hpp>
#include <libngui/Font.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuField.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/Window.hpp>

#include <ctime>
#include <span>
#include <string>
#include <vector>

namespace capitalbe_app {

class StickyDrawButton;
class DateBox;
class ReportGrid;
struct DatedAmount;
class BudgetEntry;

// This is ordered from smallest interval to largest for a reason. :^)
// Note that if this is changed, you need to also change BudgetPeriod in
// budget.hpp. The budget report depends on them having the same values.
enum class Subtotal : std::uint8_t { week, month, quarter, year, none };

enum class ReportKind : std::uint8_t {
  cash_flow,
  net_worth,
  transactions,
  budget
};

// NewGUI port: FrameResized() and _FixGridScrollbar() are gone. They set the
// scroll ranges of the category list and the grid by hand; NewGUI's
// BListView (with frame events) and BColumnListView keep their scroll bars
// right themselves.
class ReportWindow : public ngui::BWindow, public Observer {
 public:
  ReportWindow(ngui::gfx::Rect frame);

  void MessageReceived(ngui::BMessage* msg) override;
  bool QuitRequested() override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;

 private:
  void add_account(Account* acc);
  ngui::BRow* add_row();
  void render_report();

  void compute_cash_flow();
  void compute_net_worth();
  void compute_transactions();
  void compute_budget();
  // The transactions of \a category in the selected accounts and the date
  // range, by date.
  [[nodiscard]] std::vector<DatedAmount> category_transactions(
      const std::string& category) const;
  // Adds the rows of \a category, budgeted as \a entry, for the columns that
  // begin at \a boundaries. False for a subtotal the report does not support.
  bool add_budget_rows(const std::string& category, const BudgetEntry& entry,
                       std::span<const time_t> boundaries);

  // The SQL which sums up the income (or the expenses) of a category in the
  // period over the selected accounts.
  [[nodiscard]] std::string cash_flow_query(const std::string& category,
                                            time_t subtotal_start,
                                            time_t subtotal_end,
                                            bool income) const;
  // The rows of the cash flow report for the categories of a grid.
  void add_cash_flow_rows(ReportGrid& grid, int32 timecount);

  void add_transaction_columns();
  // The SQL which finds the transactions in the selected accounts and
  // categories in the period.
  [[nodiscard]] std::string transaction_query(time_t subtotal_start,
                                              time_t subtotal_end) const;

  void calc_category_string();

  ngui::BMenuField* report_field_;
  ngui::BMenuField* subtotal_field_;
  ngui::BListView* account_list_;
  ngui::BListView* category_list_;
  ngui::BColumnListView* grid_view_;
  ngui::BView* graph_view_{nullptr};
  ngui::BScrollView* category_scroller_;
  DateBox *start_date_box_, *end_date_box_;
  StickyDrawButton* graph_button_{nullptr};

  Subtotal subtotal_mode_{Subtotal::none};
  ReportKind report_mode_{ReportKind::cash_flow};
  time_t start_date_, end_date_;

  ngui::BFont title_font_, header_font_;
  std::string account_string_, category_string_;
};

class AccountItem : public ngui::BStringItem {
 public:
  AccountItem(Account* acc) : ngui::BStringItem("") {
    if (acc != nullptr) {
      SetText(acc->name());
    }
    account = acc;
  }

  Account* account;
};

}  // namespace capitalbe_app
