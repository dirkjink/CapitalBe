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

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/TextSystem.h>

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

void ReportWindow::compute_transactions() {
  // Total of all accounts
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

  if (subtotal_mode_ == Subtotal::none) {
    timelist.push_back(start_date_);
    timelist.push_back(end_date_);
  } else {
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
  }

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

  add_row();
  BRow* titlerow = add_row();
  titlerow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Transactions")), 0);
  add_row();

  int32 payeechars = count_chars(B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  int32 memochars = count_chars(B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  int32 categorychars =
      count_chars(B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  float maxpayee =
      grid_view_->StringWidth(B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  float maxmemo =
      grid_view_->StringWidth(B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  float maxcategory =
      grid_view_->StringWidth(B_TRANSLATE_CONTEXT("Category", "CommonTerms"));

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
        std::string type(query.get_string_field(1));
        if (type == "ATM") {
          type = B_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
        } else if (type == "DEP") {
          type = B_TRANSLATE_CONTEXT("Income", "CommonTerms");
        } else if (type == "XFER") {
          type = B_TRANSLATE_CONTEXT("Transfer", "CommonTerms");
        }
        row->SetField(std::make_unique<BStringField>(type), 2);

        // payee
        tempstr = query.get_string_field(2);
        if (count_chars(tempstr) > payeechars) {
          payeechars = count_chars(tempstr);
          maxpayee = grid_view_->StringWidth(tempstr);
        }
        row->SetField(std::make_unique<BStringField>(tempstr), 3);

        // amount
        const Fixed f(query.get_int64_field(3), true);
        current_locale().currency_to_string(f.absolute_value(), tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 4);

        // category
        tempstr = query.get_string_field(4);
        if (count_chars(tempstr) > categorychars) {
          categorychars = count_chars(tempstr);
          maxcategory = grid_view_->StringWidth(tempstr);
        }
        row->SetField(std::make_unique<BStringField>(tempstr), 5);

        // memo
        if (!query.field_is_null(5)) {
          tempstr = query.get_string_field(5);
          if (count_chars(tempstr) > memochars) {
            memochars = count_chars(tempstr);
            maxmemo = grid_view_->StringWidth(tempstr);
          }
          row->SetField(std::make_unique<BStringField>(tempstr), 6);
        }

        query.next_row();
      }
    }
    query.finalize();

    add_row();
  }
  grid_view_->ColumnAt(3)->SetWidth(maxpayee + 15);
  grid_view_->ColumnAt(5)->SetWidth(maxcategory + 15);
  grid_view_->ColumnAt(6)->SetWidth(maxmemo + 15);
}

}  // namespace capitalbe_app
