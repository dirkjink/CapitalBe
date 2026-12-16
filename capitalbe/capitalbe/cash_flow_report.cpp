/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/report_grid.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/locale/catalog.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>
#include <libngui/widgets/string_item.hpp>

#include <cinttypes>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <format>
#include <memory>
#include <string>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

namespace {

// The starting date of each column and, last, the end date.
std::vector<time_t> column_dates(time_t start_date, time_t end_date,
                                 Subtotal subtotal_mode) {
  std::vector<time_t> timelist;

  for (time_t t = start_date; t < end_date;) {
    timelist.push_back(t);

    switch (subtotal_mode) {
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
        t = end_date;
        break;
      }
    }
  }
  timelist.push_back(end_date);
  return timelist;
}

// The title of the column which starts at the date.
std::string column_title(const time_t& date, Subtotal subtotal_mode) {
  std::string columntitle;
  const std::tm* timestruct = localtime(&date);

  switch (subtotal_mode) {
    case Subtotal::month: {
      columntitle = format_date(*timestruct, "%b %Y");
      break;
    }
    case Subtotal::quarter: {
      const int quarternumber = (timestruct->tm_mon / 3) + 1;
      columntitle =
          std::format("Q{} {}", quarternumber, format_date(*timestruct, "%Y"));
      break;
    }
    case Subtotal::year: {
      columntitle = format_date(*timestruct, "%Y");
      break;
    }
    default: {
      columntitle = LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms");
      break;
    }
  }
  return columntitle;
}

// Puts the total of the amounts the query found into the last row of the grid,
// in the column of the subtotal period. The total adds up the absolute values
// if asked to.
void add_subtotal(ReportGrid& grid, CppSQLite3Query& query,
                  std::int32_t subtotal_index, const std::string& category,
                  bool absolute) {
  if (query.eof()) {
    grid.set_value(static_cast<std::uint32_t>(subtotal_index),
                   static_cast<std::uint32_t>(grid.count_items() - 1), Fixed());
    return;
  }

  Fixed total;
  Fixed f;

  while (!query.eof()) {
    f.set_premultiplied(query.get_int64_field(0));
    total += absolute ? f.absolute_value() : f;
    query.next_row();
  }
  if (total > 0) {
    grid.set_row_title(grid.count_items() - 1, category.c_str());
    grid.set_value(static_cast<std::uint32_t>(subtotal_index),
                   static_cast<std::uint32_t>(grid.count_items() - 1), total);
  }
}

}  // namespace

std::string ReportWindow::cash_flow_query(const std::string& category,
                                          time_t subtotal_start,
                                          time_t subtotal_end,
                                          bool income) const {
  std::string command;
  std::int32_t accountcount = 0;
  CppSQLite3Buffer command_buffer;

  for (std::int32_t i = 0; i < account_list_->count_items(); i++) {
    auto* item = dynamic_cast<AccountItem*>(account_list_->item_at(i));
    if ((item == nullptr) || !item->is_selected()) {
      continue;
    }

    if (accountcount > 0) {
      command += " UNION ALL ";
    }

    const std::string account =
        "account_" + std::to_string(item->account->get_id());
    if (income) {
      command_buffer.format(
          "SELECT SUM(amount) from %s WHERE category = %Q AND amount > "
          "0 AND date >= %" PRId64 " AND date < %" PRId64,
          account.c_str(), category.c_str(),
          static_cast<int64_t>(subtotal_start),
          static_cast<int64_t>(subtotal_end));
    } else {
      command_buffer.format(
          "SELECT SUM(amount) from %s WHERE category = %Q AND amount "
          "< 0 AND date >= %" PRId64 " AND date < %" PRId64,
          account.c_str(), category.c_str(),
          static_cast<int64_t>(subtotal_start),
          static_cast<int64_t>(subtotal_end));
    }
    command += command_buffer;

    accountcount++;
  }
  command += ";";
  return command;
}

void ReportWindow::add_cash_flow_rows(ReportGrid& grid,
                                      std::int32_t timecount) {
  for (std::int32_t i = 0; i < grid.count_items(); i++) {
    // Don't output empty rows, e.g. if the previously queried category
    // wasn't of the grid's type, 'income' or 'expense'
    if (strcmp(grid.row_title(i), "<emptyrow>") == 0) {
      continue;
    }

    widgets::Row* row = add_row();

    row->set_field(std::make_unique<widgets::StringField>(grid.row_title(i)),
                   0);

    for (std::int32_t columnindex = 0; columnindex < timecount; columnindex++) {
      std::string temp;
      Fixed f;

      grid.value_at(static_cast<std::uint32_t>(columnindex),
                    static_cast<std::uint32_t>(i), f);
      if (f == 0) {
        temp = "-";
      } else {
        current_locale().currency_to_string(f, temp);
      }

      row->set_field(std::make_unique<widgets::StringField>(temp),
                     columnindex + 1);
    }
  }
}

void ReportWindow::compute_cash_flow() {
  // Calculate the number of columns and the starting date for each one
  const std::vector<time_t> timelist =
      column_dates(start_date_, end_date_, subtotal_mode_);
  const auto timecount = static_cast<std::int32_t>(timelist.size());

  ReportGrid incomegrid(static_cast<std::uint32_t>(timecount - 1), 0);
  ReportGrid expensegrid(static_cast<std::uint32_t>(timecount - 1), 0);
  std::string longestname;

  for (std::int32_t i = 0; i < category_list_->count_items(); i++) {
    auto* catitem =
        dynamic_cast<widgets::StringItem*>(category_list_->item_at(i));
    if ((catitem == nullptr) || !catitem->is_selected() ||
        catitem->text().empty()) {
      continue;
    }

    if (count_chars(longestname) < count_chars(catitem->text())) {
      longestname = catitem->text();
    }

    const std::string escaped = catitem->text();

    CppSQLite3Query query;

    const std::int32_t count = timecount - 1;

    // Add one row per category, prefill with "<emptyrow> so it
    // can be filtered out later
    incomegrid.add_item();
    incomegrid.set_row_title(incomegrid.count_items() - 1, "<emptyrow>");
    expensegrid.add_item();
    expensegrid.set_row_title(incomegrid.count_items() - 1, "<emptyrow>");

    for (std::int32_t subtotal_index = 0; subtotal_index < count;
         subtotal_index++) {
      const time_t subtotal_start =
          timelist[static_cast<size_t>(subtotal_index)];
      const time_t subtotal_end =
          timelist[static_cast<size_t>(subtotal_index) + 1];

      const std::string command =
          cash_flow_query(escaped, subtotal_start, subtotal_end, true);
      const std::string expcommand =
          cash_flow_query(escaped, subtotal_start, subtotal_end, false);

      // query for income in this category
      query = database().db_query(command.c_str(),
                                  "ReportWindow::ComputeCashFlow:income");
      add_subtotal(incomegrid, query, subtotal_index, catitem->text(), false);

      // query for expenses in this category
      query = database().db_query(expcommand.c_str(),
                                  "ReportWindow::ComputeCashFlow:expense");
      add_subtotal(expensegrid, query, subtotal_index, catitem->text(), true);

      query.finalize();
    }
  }

  incomegrid.sort();
  expensegrid.sort();

  // Now that we have all the data, we need to set up the rows and columns for
  // the report grid
  grid_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"),
          grid_view_->string_width(longestname) + 20, 10, 300,
          text::TruncationMode::end),
      0);

  for (std::int32_t i = 0; i < timecount - 1; i++) {
    grid_view_->add_column(
        std::make_unique<widgets::StringColumn>(
            column_title(timelist[static_cast<size_t>(i)], subtotal_mode_),
            grid_view_->string_width("$1,000,000.00"), 10, 300,
            text::TruncationMode::end),
        i + 1);
  }

  add_row();
  widgets::Row* titlerow = add_row();
  titlerow->set_field(std::make_unique<widgets::StringField>(
                          LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                      0);
  add_row();

  if (!grid_view_->is_hidden()) {
    // Now that the grid is set up, start adding data to the grid
    add_cash_flow_rows(incomegrid, timecount);

    add_row();
    titlerow = add_row();
    titlerow->set_field(
        std::make_unique<widgets::StringField>(
            LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
        0);
    add_row();

    add_cash_flow_rows(expensegrid, timecount);
  } else {
    // Graph view is showing. Render the graph
    // TODO(after-port): draw the graph as a line graph

    // The main point behind the graphs is to give the user a different way of
    // looking at the data in order to calculate a trend and also be able to
    // look at quite a bit of data for an extended period of time, which the
    // report view doesn't do a very good job of showing.
    //
    // As such, what we need is a line graph view.
  }
}

}  // namespace capitalbe_app
