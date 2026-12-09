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

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>
#include <ngui/StringItem.h>
#include <ngui/TextSystem.h>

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

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "CashFlowReport"

namespace capitalbe_app {

void ReportWindow::compute_cash_flow() {
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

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
  timelist.push_back(end_date_);
  const auto timecount = static_cast<int32>(timelist.size());

  ReportGrid incomegrid(static_cast<uint32>(timecount - 1), 0);
  ReportGrid expensegrid(static_cast<uint32>(timecount - 1), 0);
  std::string longestname;

  for (int32 i = 0; i < category_list_->CountItems(); i++) {
    auto* catitem = dynamic_cast<BStringItem*>(category_list_->ItemAt(i));
    if ((catitem == nullptr) || !catitem->IsSelected() ||
        catitem->Text().empty()) {
      continue;
    }

    if (count_chars(longestname) < count_chars(catitem->Text())) {
      longestname = catitem->Text();
    }

    const std::string escaped = catitem->Text();

    CppSQLite3Query query;

    std::string command;
    std::string expcommand;
    int32 accountcount = 0;

    const int32 count = timecount - 1;

    // Add one row per category, prefill with "<emptyrow> so it
    // can be filtered out later
    incomegrid.add_item();
    incomegrid.set_row_title(incomegrid.count_items() - 1, "<emptyrow>");
    expensegrid.add_item();
    expensegrid.set_row_title(incomegrid.count_items() - 1, "<emptyrow>");

    for (int32 subtotal_index = 0; subtotal_index < count; subtotal_index++) {
      const time_t subtotal_start =
          timelist[static_cast<size_t>(subtotal_index)];
      const time_t subtotal_end =
          timelist[static_cast<size_t>(subtotal_index) + 1];

      accountcount = 0;
      command = expcommand = "";
      CppSQLite3Buffer command_buffer;
      CppSQLite3Buffer expcommand_buffer;

      for (int32 i = 0; i < account_list_->CountItems(); i++) {
        auto* item = dynamic_cast<AccountItem*>(account_list_->ItemAt(i));
        if ((item == nullptr) || !item->IsSelected()) {
          continue;
        }

        if (accountcount > 0) {
          command += " UNION ALL ";
          expcommand += " UNION ALL ";
        }

        const std::string account =
            "account_" + std::to_string(item->account->get_id());
        command_buffer.format(
            "SELECT SUM(amount) from %s WHERE category = %Q AND amount > "
            "0 AND date >= %" PRId64 " AND date < %" PRId64,
            account.c_str(), escaped.c_str(),
            static_cast<int64_t>(subtotal_start),
            static_cast<int64_t>(subtotal_end));
        command += command_buffer;

        expcommand_buffer.format(
            "SELECT SUM(amount) from %s WHERE category = %Q AND amount "
            "< 0 AND date >= %" PRId64 " AND date < %" PRId64,
            account.c_str(), escaped.c_str(),
            static_cast<int64_t>(subtotal_start),
            static_cast<int64_t>(subtotal_end));
        expcommand += expcommand_buffer;

        accountcount++;
      }
      command += ";";
      expcommand += ";";

      // query for income in this category
      query = database().db_query(command.c_str(),
                                  "ReportWindow::ComputeCashFlow:income");

      if (!query.eof()) {
        Fixed inctotal;
        Fixed f;

        while (!query.eof()) {
          f.set_premultiplied(query.get_int64_field(0));
          inctotal += f;
          query.next_row();
        }
        if (inctotal > 0) {
          incomegrid.set_row_title(incomegrid.count_items() - 1,
                                   catitem->Text().c_str());
          incomegrid.set_value(
              static_cast<uint32>(subtotal_index),
              static_cast<uint32>(incomegrid.count_items() - 1), inctotal);
        }
      } else {
        incomegrid.set_value(static_cast<uint32>(subtotal_index),
                             static_cast<uint32>(incomegrid.count_items() - 1),
                             Fixed());
      }

      // query for expenses in this category
      query = database().db_query(expcommand.c_str(),
                                  "ReportWindow::ComputeCashFlow:expense");

      if (!query.eof()) {
        Fixed exptotal;
        Fixed f;

        while (!query.eof()) {
          f.set_premultiplied(query.get_int64_field(0));
          exptotal += f.absolute_value();
          query.next_row();
        }
        if (exptotal > 0) {
          expensegrid.set_row_title(expensegrid.count_items() - 1,
                                    catitem->Text().c_str());
          expensegrid.set_value(
              static_cast<uint32>(subtotal_index),
              static_cast<uint32>(expensegrid.count_items() - 1), exptotal);
        }
      } else {
        expensegrid.set_value(
            static_cast<uint32>(subtotal_index),
            static_cast<uint32>(expensegrid.count_items() - 1), Fixed());
      }

      query.finalize();
    }
  }

  incomegrid.sort();
  expensegrid.sort();

  // Now that we have all the data, we need to set up the rows and columns for
  // the report grid
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                            grid_view_->StringWidth(longestname) + 20, 10, 300,
                            TruncationMode::End),
                        0);

  int32 i = 0;
  for (i = 0; i < timecount - 1; i++) {
    std::string columntitle;
    const std::tm* timestruct = localtime(&timelist[static_cast<size_t>(i)]);

    switch (subtotal_mode_) {
      case Subtotal::month: {
        columntitle = format_date(*timestruct, "%b %Y");
        break;
      }
      case Subtotal::quarter: {
        const int quarternumber = (timestruct->tm_mon / 3) + 1;
        columntitle = std::format("Q{} {}", quarternumber,
                                  format_date(*timestruct, "%Y"));
        break;
      }
      case Subtotal::year: {
        columntitle = format_date(*timestruct, "%Y");
        break;
      }
      default: {
        columntitle = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
        break;
      }
    }

    grid_view_->AddColumn(
        std::make_unique<BStringColumn>(
            columntitle, grid_view_->StringWidth("$1,000,000.00"), 10, 300,
            TruncationMode::End),
        i + 1);
  }

  add_row();
  BRow* titlerow = add_row();
  titlerow->SetField(std::make_unique<BStringField>(
                         B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                     0);
  add_row();

  if (!grid_view_->IsHidden()) {
    // Now that the grid is set up, start adding data to the grid
    for (i = 0; i < incomegrid.count_items(); i++) {
      // Don't output empty rows,
      // e.g. if the previously queried category wasn't of type 'income'
      if (strcmp(incomegrid.row_title(i), "<emptyrow>") == 0) {
        continue;
      }

      BRow* row = add_row();

      row->SetField(std::make_unique<BStringField>(incomegrid.row_title(i)), 0);

      for (int32 columnindex = 0; columnindex < timecount; columnindex++) {
        std::string temp;
        Fixed f;

        incomegrid.value_at(static_cast<uint32>(columnindex),
                            static_cast<uint32>(i), f);
        if (f == 0) {
          temp = "-";
        } else {
          current_locale().currency_to_string(f, temp);
        }

        row->SetField(std::make_unique<BStringField>(temp), columnindex + 1);
      }
    }

    add_row();
    titlerow = add_row();
    titlerow->SetField(std::make_unique<BStringField>(
                           B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                       0);
    add_row();

    for (i = 0; i < expensegrid.count_items(); i++) {
      // Don't output empty rows,
      // e.g. if the previously queried category wasn't of type 'expense'
      if (strcmp(expensegrid.row_title(i), "<emptyrow>") == 0) {
        continue;
      }

      BRow* row = add_row();

      row->SetField(std::make_unique<BStringField>(expensegrid.row_title(i)),
                    0);

      for (int32 columnindex = 0; columnindex < timecount; columnindex++) {
        std::string temp;
        Fixed f;

        expensegrid.value_at(static_cast<uint32>(columnindex),
                             static_cast<uint32>(i), f);
        if (f == 0) {
          temp = "-";
        } else {
          current_locale().currency_to_string(f, temp);
        }

        row->SetField(std::make_unique<BStringField>(temp), columnindex + 1);
      }
    }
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
