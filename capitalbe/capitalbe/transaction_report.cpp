/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  waddlesplash (Augustin Cavalier)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/TextSystem.hpp>

#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TransactionReport"

namespace capitalbe_app {

namespace {

// The starting date of each column and, last, the end date.
std::vector<time_t> column_dates(time_t start_date, time_t end_date,
                                 Subtotal subtotal_mode) {
  std::vector<time_t> timelist;

  if (subtotal_mode == Subtotal::none) {
    timelist.push_back(start_date);
    timelist.push_back(end_date);
    return timelist;
  }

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

// The widest text of a column, measured by its number of characters.
struct WidestText {
  int32 chars;
  float width;

  void measure(const BColumnListView& grid, const std::string& text) {
    if (count_chars(text) > chars) {
      chars = count_chars(text);
      width = grid.StringWidth(text);
    }
  }
};

// The displayed name of a transaction type.
std::string type_name(std::string type) {
  if (type == "ATM") {
    type = B_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
  } else if (type == "DEP") {
    type = B_TRANSLATE_CONTEXT("Income", "CommonTerms");
  } else if (type == "XFER") {
    type = B_TRANSLATE_CONTEXT("Transfer", "CommonTerms");
  }
  return type;
}

}  // namespace

void ReportWindow::add_transaction_columns() {
  grid_view_->AddColumn(
      std::make_unique<BStringColumn>(
          "", grid_view_->StringWidth(B_TRANSLATE("Transactions")) + 20, 10,
          300, TruncationMode::End, BHorizontalAlignment::Right),
      0);
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Date", "CommonTerms"),
                            grid_view_->StringWidth("00-00-0000") + 15, 10, 300,
                            TruncationMode::End),
                        1);
  grid_view_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE_COMMENT("Type",
                              "Type of transaction, expenses or income"),
          grid_view_->StringWidth("LongTypeName") + 20, 10, 300,
          TruncationMode::End),
      2);
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Payee", "CommonTerms"), 75, 10,
                            300, TruncationMode::End),
                        3);

  // The string we use for calculating width here should work well enough for
  // general purposes
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                            grid_view_->StringWidth("$100,000.00") + 15, 10,
                            300, TruncationMode::End),
                        4);
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                            grid_view_->StringWidth("LongCategoryName") + 20,
                            10, 300, TruncationMode::End),
                        5);
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Memo", "CommonTerms"), 75, 10,
                            300, TruncationMode::End),
                        6);
}

std::string ReportWindow::transaction_query(time_t subtotal_start,
                                            time_t subtotal_end) const {
  std::string command;

  int32 accountcount = 0;
  for (int32 i = 0; i < account_list_->CountItems(); i++) {
    auto* item = dynamic_cast<AccountItem*>(account_list_->ItemAt(i));
    if ((item == nullptr) || !item->IsSelected()) {
      continue;
    }

    if (accountcount > 0) {
      command += " union all ";
    }

    command +=
        "SELECT date,type,payee,amount,category,memo,transid FROM account_" +
        std::to_string(item->account->get_id()) + " WHERE category IN (" +
        category_string_ + ") AND date >= " + std::to_string(subtotal_start) +
        " AND date < " + std::to_string(subtotal_end);

    accountcount++;
  }
  command += " ORDER BY date,transid;";
  return command;
}

void ReportWindow::compute_transactions() {
  // Total of all accounts
  // Calculate the number of columns and the starting date for each one
  const std::vector<time_t> timelist =
      column_dates(start_date_, end_date_, subtotal_mode_);

  add_transaction_columns();

  add_row();
  BRow* titlerow = add_row();
  titlerow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Transactions")), 0);
  add_row();

  WidestText payee{
      .chars = count_chars(B_TRANSLATE_CONTEXT("Payee", "CommonTerms")),
      .width =
          grid_view_->StringWidth(B_TRANSLATE_CONTEXT("Payee", "CommonTerms"))};
  WidestText memo{
      .chars = count_chars(B_TRANSLATE_CONTEXT("Memo", "CommonTerms")),
      .width =
          grid_view_->StringWidth(B_TRANSLATE_CONTEXT("Memo", "CommonTerms"))};
  WidestText category{
      .chars = count_chars(B_TRANSLATE_CONTEXT("Category", "CommonTerms")),
      .width = grid_view_->StringWidth(
          B_TRANSLATE_CONTEXT("Category", "CommonTerms"))};

  const int32 count = static_cast<int32>(timelist.size()) - 1;
  for (int32 subtotal_index = 0; subtotal_index < count; subtotal_index++) {
    const time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];
    const time_t subtotal_end =
        timelist[static_cast<size_t>(subtotal_index) + 1];

    BRow* row = add_row();

    std::string datestring;
    std::string tempstr;
    Locale::date_to_string(subtotal_start, datestring);
    row->SetField(std::make_unique<BStringField>(datestring), 0);
    row->SetField(std::make_unique<BStringField>("-"), 1);
    row = add_row();
    Locale::date_to_string(subtotal_end, datestring);
    row->SetField(std::make_unique<BStringField>(datestring), 0);

    add_row();

    const std::string command = transaction_query(subtotal_start, subtotal_end);
    CppSQLite3Query query = database().db_query(
        command.c_str(), "ReportWindow::ComputeTransactions()");

    if (query.eof()) {
      row = add_row();
      row->SetField(
          std::make_unique<BStringField>(B_TRANSLATE("No transactions")), 0);
      grid_view_->ColumnAt(0)->SetWidth(
          grid_view_->StringWidth(B_TRANSLATE("No transactions")) + 15);
    } else {
      while (!query.eof()) {
        row = add_row();

        row->SetField(std::make_unique<BStringField>(""), 0);

        // date
        Locale::date_to_string(query.get_int64_field(0), tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 1);

        // type
        row->SetField(std::make_unique<BStringField>(
                          type_name(query.get_string_field(1))),
                      2);

        // payee
        tempstr = query.get_string_field(2);
        payee.measure(*grid_view_, tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 3);

        // amount
        const Fixed f(query.get_int64_field(3), true);
        current_locale().currency_to_string(f.absolute_value(), tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 4);

        // category
        tempstr = query.get_string_field(4);
        category.measure(*grid_view_, tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 5);

        // memo
        if (!query.field_is_null(5)) {
          tempstr = query.get_string_field(5);
          memo.measure(*grid_view_, tempstr);
          row->SetField(std::make_unique<BStringField>(tempstr), 6);
        }

        query.next_row();
      }
    }
    query.finalize();

    add_row();
  }
  grid_view_->ColumnAt(3)->SetWidth(payee.width + 15);
  grid_view_->ColumnAt(5)->SetWidth(category.width + 15);
  grid_view_->ColumnAt(6)->SetWidth(memo.width + 15);
}

}  // namespace capitalbe_app
