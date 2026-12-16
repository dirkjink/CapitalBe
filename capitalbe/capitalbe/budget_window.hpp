/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#pragma once

#include <capitalbe/budget.hpp>
#include <capitalbe/report_grid.hpp>

#include <libngui/widgets/button.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_bar.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/window.hpp>

#include <ctime>
#include <memory>
#include <string>

namespace capitalbe_app {

class CurrencyBox;

class BudgetWindow : public ngui::Window {
 public:
  BudgetWindow(const ngui::gfx::Rect& frame);
  void message_received(ngui::Message* msg) override;

 private:
  void build_stats_and_editor();
  void build_budget_summary();
  void build_category_list();

  void refresh_categories();
  void refresh_budget_summary();
  void refresh_budget_grid();

  void generate_budget(const bool& zero);
  static void calc_stats(const char* cat, Fixed& high, Fixed& low, Fixed& avg);
  void handle_category_selection();
  void set_period(const BudgetPeriod& period);

  // NewGUI port: the views are made by the _Build methods and owned here
  // until the constructor puts them into the layout
  std::unique_ptr<ngui::widgets::MenuBar> bar_owner_;
  std::unique_ptr<ngui::widgets::ColumnListView> category_list_owner_,
      budget_summary_owner_, cat_stat_owner_;
  std::unique_ptr<ngui::widgets::GroupBox> cat_box_owner_;
  std::unique_ptr<ngui::View> amount_label_owner_, amount_box_owner_,
      monthly_owner_, weekly_owner_, quarterly_owner_, annually_owner_;

  ngui::widgets::MenuBar* bar_;

  ngui::widgets::ColumnListView* category_list_{};
  ngui::widgets::Row *income_row_{}, *expenses_row_{};

  ngui::widgets::ColumnListView* budget_summary_{};
  ngui::widgets::Row *summary_income_row_{}, *summary_expenses_row_{},
      *summary_total_row_{};

  ngui::widgets::GroupBox* cat_box_{};
  CurrencyBox* amount_box_{};
  ngui::widgets::Label* amount_label_{};
  ngui::widgets::RadioButton *monthly_{}, *weekly_{}, *quarterly_{},
      *annually_{};

  ngui::widgets::ColumnListView* cat_stat_{};
  ngui::widgets::Row *stat_average_row_{}, *stat_highest_row_{},
      *stat_lowest_row_{};

  ReportGrid income_grid_, expenses_grid_;
  std::string decimal_symbol_;
};

}  // namespace capitalbe_app
