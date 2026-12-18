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

#include <libngui/interface_defs.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <vector>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "TransactionReport";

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
  std::int32_t chars;
  float width;

  void measure(const widgets::ColumnListView& grid, const std::string& text) {
    if (count_chars(text) > chars) {
      chars = count_chars(text);
      width = grid.string_width(text);
    }
  }
};

// The displayed name of a transaction type.
std::string type_name(std::string type) {
  if (type == "ATM") {
    type = LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
  } else if (type == "DEP") {
    type = LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms");
  } else if (type == "XFER") {
    type = LIBNGUI_TRANSLATE_CONTEXT("Transfer", "CommonTerms");
  }
  return type;
}

}  // namespace

void ReportWindow::add_transaction_columns() {
  grid_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          "", grid_view_->string_width(LIBNGUI_TRANSLATE("Transactions")) + 20,
          10, 300, text::TruncationMode::end,
          layout::HorizontalAlignment::right),
      0);
  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Date", "CommonTerms"),
                             grid_view_->string_width("00-00-0000") + 15, 10,
                             300, text::TruncationMode::end),
                         1);
  grid_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_COMMENT("Type",
                                    "Type of transaction, expenses or income"),
          grid_view_->string_width("LongTypeName") + 20, 10, 300,
          text::TruncationMode::end),
      2);
  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"),
                             75, 10, 300, text::TruncationMode::end),
                         3);

  // The string we use for calculating width here should work well enough for
  // general purposes
  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                             grid_view_->string_width("$100,000.00") + 15, 10,
                             300, text::TruncationMode::end),
                         4);
  grid_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"),
          grid_view_->string_width("LongCategoryName") + 20, 10, 300,
          text::TruncationMode::end),
      5);
  grid_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"),
                             75, 10, 300, text::TruncationMode::end),
                         6);
}

std::string ReportWindow::transaction_query(time_t subtotal_start,
                                            time_t subtotal_end) const {
  std::string command;

  std::int32_t accountcount = 0;
  for (std::int32_t i = 0; i < account_list_->count_items(); i++) {
    auto* item = dynamic_cast<AccountItem*>(account_list_->item_at(i));
    if ((item == nullptr) || !item->is_selected()) {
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
  widgets::Row* titlerow = add_row();
  (void)titlerow->set_field(
      std::make_unique<widgets::StringField>(LIBNGUI_TRANSLATE("Transactions")),
      0);
  add_row();

  WidestText payee{
      .chars = count_chars(LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms")),
      .width = grid_view_->string_width(
          LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"))};
  WidestText memo{
      .chars = count_chars(LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms")),
      .width = grid_view_->string_width(
          LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"))};
  WidestText category{
      .chars =
          count_chars(LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms")),
      .width = grid_view_->string_width(
          LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"))};

  const std::int32_t count = static_cast<std::int32_t>(timelist.size()) - 1;
  for (std::int32_t subtotal_index = 0; subtotal_index < count;
       subtotal_index++) {
    const time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];
    const time_t subtotal_end =
        timelist[static_cast<size_t>(subtotal_index) + 1];

    widgets::Row* row = add_row();

    std::string datestring;
    std::string tempstr;
    Locale::date_to_string(subtotal_start, datestring);
    (void)row->set_field(std::make_unique<widgets::StringField>(datestring), 0);
    (void)row->set_field(std::make_unique<widgets::StringField>("-"), 1);
    row = add_row();
    Locale::date_to_string(subtotal_end, datestring);
    (void)row->set_field(std::make_unique<widgets::StringField>(datestring), 0);

    add_row();

    const std::string command = transaction_query(subtotal_start, subtotal_end);
    CppSQLite3Query query = database().db_query(
        command.c_str(), "ReportWindow::ComputeTransactions()");

    if (query.eof()) {
      row = add_row();
      (void)row->set_field(std::make_unique<widgets::StringField>(
                               LIBNGUI_TRANSLATE("No transactions")),
                           0);
      grid_view_->column_at(0)->set_width(
          grid_view_->string_width(LIBNGUI_TRANSLATE("No transactions")) + 15);
    } else {
      while (!query.eof()) {
        row = add_row();

        (void)row->set_field(std::make_unique<widgets::StringField>(""), 0);

        // date
        Locale::date_to_string(query.get_int64_field(0), tempstr);
        (void)row->set_field(std::make_unique<widgets::StringField>(tempstr),
                             1);

        // type
        (void)row->set_field(std::make_unique<widgets::StringField>(
                                 type_name(query.get_string_field(1))),
                             2);

        // payee
        tempstr = query.get_string_field(2);
        payee.measure(*grid_view_, tempstr);
        (void)row->set_field(std::make_unique<widgets::StringField>(tempstr),
                             3);

        // amount
        const Fixed f(query.get_int64_field(3), true);
        current_locale().currency_to_string(f.absolute_value(), tempstr);
        (void)row->set_field(std::make_unique<widgets::StringField>(tempstr),
                             4);

        // category
        tempstr = query.get_string_field(4);
        category.measure(*grid_view_, tempstr);
        (void)row->set_field(std::make_unique<widgets::StringField>(tempstr),
                             5);

        // memo
        if (!query.field_is_null(5)) {
          tempstr = query.get_string_field(5);
          memo.measure(*grid_view_, tempstr);
          (void)row->set_field(std::make_unique<widgets::StringField>(tempstr),
                               6);
        }

        query.next_row();
      }
    }
    query.finalize();

    add_row();
  }
  grid_view_->column_at(3)->set_width(payee.width + 15);
  grid_view_->column_at(5)->set_width(category.width + 15);
  grid_view_->column_at(6)->set_width(memo.width + 15);
}

}  // namespace capitalbe_app
