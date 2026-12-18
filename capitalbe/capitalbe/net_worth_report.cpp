/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/report_grid.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/locale/catalog.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>

#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "NetWorthReport";

namespace capitalbe_app {

void ReportWindow::compute_net_worth() {
  // Total of all accounts
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

  if (subtotal_mode_ != Subtotal::none) {
    for (time_t t = start_date_; t < end_date_;) {
      timelist.push_back(t);

      switch (subtotal_mode_) {
        case Subtotal::month: {
          t = increment_date_by_month(t);
          break;
        }
        case Subtotal::quarter: {
          t = increment_date_by_quarter(t);
          break;
        }
        case Subtotal::year: {
          t = increment_date_by_year(t);
          break;
        }
        default: {
          t = end_date_;
          break;
        }
      }
    }
  }
  timelist.push_back(end_date_);
  const auto timecount = static_cast<std::int32_t>(timelist.size());

  ReportGrid accountgrid(1, static_cast<std::uint32_t>(timecount));
  std::string longestname(LIBNGUI_TRANSLATE("Total worth"));
  int longestnamelength = count_chars(longestname);

  for (std::int32_t subtotal_index = 0; subtotal_index < timecount;
       subtotal_index++) {
    const time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];

    std::string datestring;
    Locale::date_to_string(subtotal_start, datestring);
    accountgrid.set_row_title(subtotal_index, datestring.c_str());

    // NewGUI port: measures the row title (the original measured an
    // uninitialized buffer)
    const int length = count_chars(datestring);
    if (length > longestnamelength) {
      longestname = datestring;
      longestnamelength = length;
    }

    Fixed accounttotal;

    for (std::int32_t i = 0; i < account_list_->count_items(); i++) {
      auto* item = dynamic_cast<AccountItem*>(account_list_->item_at(i));
      if (item == nullptr) {
        continue;
      }

      accounttotal += item->account->balance_at(subtotal_start);
    }  // end for each account

    accountgrid.set_value(0, static_cast<std::uint32_t>(subtotal_index),
                          accounttotal);
  }

  // Now that we have all the data, we need to set up the rows and columns for
  // the report grid

  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Date", "CommonTerms"),
                             grid_view_->string_width(longestname) + 20, 10,
                             300, text::TruncationMode::end),
                         0);
  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE("Total"),
                             grid_view_->string_width("$100,000,000.00"), 10,
                             300, text::TruncationMode::end),
                         1);

  add_row();
  widgets::Row* titlerow = add_row();
  (void)titlerow->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Total worth")),
      0);
  add_row();

  // Now that the grid is set up, start adding data to the grid
  for (std::int32_t rowindex = 0; rowindex < accountgrid.count_items();
       rowindex++) {
    widgets::Row* row = add_row();

    (void)row->set_field(
        std::make_unique<widgets::StringField>(accountgrid.row_title(rowindex)),
        0);

    std::string temp;
    Fixed f;

    accountgrid.value_at(0, static_cast<std::uint32_t>(rowindex), f);
    current_locale().currency_to_string(f, temp);

    (void)row->set_field(std::make_unique<widgets::StringField>(temp), 1);
  }
}

}  // namespace capitalbe_app
