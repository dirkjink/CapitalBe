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

#include <libngui/Box.hpp>
#include <libngui/Button.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/MenuBar.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/StringView.hpp>
#include <libngui/Window.hpp>

#include <ctime>
#include <memory>
#include <string>

namespace capitalbe_app {

class CurrencyBox;

class BudgetWindow : public ngui::BWindow {
 public:
  BudgetWindow(const ngui::gfx::Rect& frame);
  void MessageReceived(ngui::BMessage* msg) override;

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
  std::unique_ptr<ngui::BMenuBar> bar_owner_;
  std::unique_ptr<ngui::BColumnListView> category_list_owner_,
      budget_summary_owner_, cat_stat_owner_;
  std::unique_ptr<ngui::BBox> cat_box_owner_;
  std::unique_ptr<ngui::BView> amount_label_owner_, amount_box_owner_,
      monthly_owner_, weekly_owner_, quarterly_owner_, annually_owner_;

  ngui::BMenuBar* bar_;

  ngui::BColumnListView* category_list_{};
  ngui::BRow *income_row_{}, *expenses_row_{};

  ngui::BColumnListView* budget_summary_{};
  ngui::BRow *summary_income_row_{}, *summary_expenses_row_{},
      *summary_total_row_{};

  ngui::BBox* cat_box_{};
  CurrencyBox* amount_box_{};
  ngui::BStringView* amount_label_{};
  ngui::BRadioButton *monthly_{}, *weekly_{}, *quarterly_{}, *annually_{};

  ngui::BColumnListView* cat_stat_{};
  ngui::BRow *stat_average_row_{}, *stat_highest_row_{}, *stat_lowest_row_{};

  ReportGrid income_grid_, expenses_grid_;
  std::string decimal_symbol_;
};

}  // namespace capitalbe_app
