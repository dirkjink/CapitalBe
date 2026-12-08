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
#include <capitalbe/database.hpp>
#include <capitalbe/report_grid.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction.hpp>

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>

#include <stdlib.h>

#include <vector>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransactionReport"

void ReportWindow::_ComputeTransactions() {
  // Total of all accounts
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

  if (fSubtotalMode == SUBTOTAL_NONE) {
    timelist.push_back(fStartDate);
    timelist.push_back(fEndDate);
  } else {
    for (time_t t = fStartDate; t < fEndDate;) {
      timelist.push_back(t);

      switch (fSubtotalMode) {
        case SUBTOTAL_MONTH: {
          t = IncrementDateByMonth(t);
          break;
        }
        case SUBTOTAL_QUARTER: {
          t = IncrementDateByQuarter(t);
          break;
        }
        case SUBTOTAL_YEAR: {
          t = IncrementDateByYear(t);
          break;
        }
        default: {
          t = fEndDate;
          break;
        }
      }
    }
    timelist.push_back(fEndDate);
  }

  fGridView->AddColumn(
      std::make_unique<BStringColumn>(
          "", fGridView->StringWidth(B_TRANSLATE("Transactions")) + 20, 10, 300,
          TruncationMode::End, BHorizontalAlignment::Right),
      0);
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Date", "CommonTerms"),
                           fGridView->StringWidth("00-00-0000") + 15, 10, 300,
                           TruncationMode::End),
                       1);
  fGridView->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE_COMMENT("Type",
                              "Type of transaction, expenses or income"),
          fGridView->StringWidth("LongTypeName") + 20, 10, 300,
          TruncationMode::End),
      2);
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Payee", "CommonTerms"), 75, 10,
                           300, TruncationMode::End),
                       3);

  // The string we use for calculating width here should work well enough for
  // general purposes
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                           fGridView->StringWidth("$100,000.00") + 15, 10, 300,
                           TruncationMode::End),
                       4);
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                           fGridView->StringWidth("LongCategoryName") + 20, 10,
                           300, TruncationMode::End),
                       5);
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Memo", "CommonTerms"), 75, 10,
                           300, TruncationMode::End),
                       6);

  _AddRow();
  BRow* titlerow = _AddRow();
  titlerow->SetField(
      std::make_unique<BStringField>(B_TRANSLATE("Transactions")), 0);
  _AddRow();

  int32 payeechars = CountChars(B_TRANSLATE_CONTEXT("Payee", "CommonTerms")),
        memochars = CountChars(B_TRANSLATE_CONTEXT("Memo", "CommonTerms")),
        categorychars =
            CountChars(B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  float maxpayee =
            fGridView->StringWidth(B_TRANSLATE_CONTEXT("Payee", "CommonTerms")),
        maxmemo =
            fGridView->StringWidth(B_TRANSLATE_CONTEXT("Memo", "CommonTerms")),
        maxcategory = fGridView->StringWidth(
            B_TRANSLATE_CONTEXT("Category", "CommonTerms"));

  int32 count = static_cast<int32>(timelist.size()) - 1;
  for (int32 subtotal_index = 0; subtotal_index < count; subtotal_index++) {
    time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];
    time_t subtotal_end = timelist[static_cast<size_t>(subtotal_index) + 1];

    BRow* row = _AddRow();

    std::string datestring, tempstr;
    gDefaultLocale.DateToString(subtotal_start, datestring);
    row->SetField(std::make_unique<BStringField>(datestring), 0);
    row->SetField(std::make_unique<BStringField>("-"), 1);
    row = _AddRow();
    gDefaultLocale.DateToString(subtotal_end, datestring);
    row->SetField(std::make_unique<BStringField>(datestring), 0);

    _AddRow();

    std::string command;

    int32 accountcount = 0;
    for (int32 i = 0; i < fAccountList->CountItems(); i++) {
      AccountItem* item = (AccountItem*)fAccountList->ItemAt(i);
      if (!item || !item->IsSelected()) {
        continue;
      }

      if (accountcount > 0) {
        command += " union all ";
      }

      command +=
          "SELECT date,type,payee,amount,category,memo,transid FROM account_" +
          std::to_string(item->account->GetID()) + " WHERE category IN (" +
          fCategoryString + ") AND date >= " + std::to_string(subtotal_start) +
          " AND date < " + std::to_string(subtotal_end);

      accountcount++;
    }
    command += " ORDER BY date,transid;";
    CppSQLite3Query query = gDatabase.DBQuery(
        command.c_str(), "ReportWindow::ComputeTransactions()");

    if (query.eof()) {
      row = _AddRow();
      row->SetField(
          std::make_unique<BStringField>(B_TRANSLATE("No transactions")), 0);
      fGridView->ColumnAt(0)->SetWidth(
          fGridView->StringWidth(B_TRANSLATE("No transactions")) + 15);
    } else {
      while (!query.eof()) {
        row = _AddRow();

        row->SetField(std::make_unique<BStringField>(""), 0);

        // date
        gDefaultLocale.DateToString(query.getInt64Field(0), tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 1);

        // type
        std::string type(query.getStringField(1));
        if (type == "ATM") {
          type = B_TRANSLATE_CONTEXT("Expenses", "CommonTerms");
        } else if (type == "DEP") {
          type = B_TRANSLATE_CONTEXT("Income", "CommonTerms");
        } else if (type == "XFER") {
          type = B_TRANSLATE_CONTEXT("Transfer", "CommonTerms");
        }
        row->SetField(std::make_unique<BStringField>(type), 2);

        // payee
        tempstr = query.getStringField(2);
        if (CountChars(tempstr) > payeechars) {
          payeechars = CountChars(tempstr);
          maxpayee = fGridView->StringWidth(tempstr);
        }
        row->SetField(std::make_unique<BStringField>(tempstr), 3);

        // amount
        Fixed f(query.getInt64Field(3), true);
        gCurrentLocale.CurrencyToString(f.AbsoluteValue(), tempstr);
        row->SetField(std::make_unique<BStringField>(tempstr), 4);

        // category
        tempstr = query.getStringField(4);
        if (CountChars(tempstr) > categorychars) {
          categorychars = CountChars(tempstr);
          maxcategory = fGridView->StringWidth(tempstr);
        }
        row->SetField(std::make_unique<BStringField>(tempstr), 5);

        // memo
        if (!query.fieldIsNull(5)) {
          tempstr = query.getStringField(5);
          if (CountChars(tempstr) > memochars) {
            memochars = CountChars(tempstr);
            maxmemo = fGridView->StringWidth(tempstr);
          }
          row->SetField(std::make_unique<BStringField>(tempstr), 6);
        }

        query.nextRow();
      }
    }
    query.finalize();

    _AddRow();
  }
  fGridView->ColumnAt(3)->SetWidth(maxpayee + 15);
  fGridView->ColumnAt(5)->SetWidth(maxcategory + 15);
  fGridView->ColumnAt(6)->SetWidth(maxmemo + 15);
}
