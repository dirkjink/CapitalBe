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

#include <ngui/ColumnListView.h>
#include <ngui/Font.h>
#include <ngui/ListItem.h>
#include <ngui/ListView.h>
#include <ngui/Menu.h>
#include <ngui/MenuField.h>
#include <ngui/MenuItem.h>
#include <ngui/ScrollView.h>
#include <ngui/StringItem.h>
#include <ngui/TextControl.h>
#include <ngui/Window.h>

#include <string>

#include <time.h>

namespace capitalbe_app {

class StickyDrawButton;
class DateBox;

// This is ordered from smallest interval to largest for a reason. :^)
// Note that if this is changed, you need to also change the BUDGET_ enum in
// Budget.h. The BudgetReport code depends on them having the same values
enum {
  subtotal_week = 0,
  subtotal_month,
  subtotal_quarter,
  subtotal_year,
  subtotal_none
};

enum {
  report_cash_flow = 0,
  report_net_worth,
  report_transactions,
  report_budget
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

  uint8 subtotal_mode_{subtotal_none};
  uint8 report_mode_{report_cash_flow};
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
