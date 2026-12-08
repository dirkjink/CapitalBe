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
#include <capitalbe/database.hpp>
#include <capitalbe/report_grid.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>

#include <cinttypes>
#include <cmath>
#include <vector>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CashFlowReport"

void ReportWindow::_ComputeCashFlow() {
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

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
  const int32 timecount = static_cast<int32>(timelist.size());

  ReportGrid incomegrid(static_cast<uint32>(timecount - 1), 0),
      expensegrid(static_cast<uint32>(timecount - 1), 0);
  std::string longestname("");

  for (int32 i = 0; i < fCategoryList->CountItems(); i++) {
    BStringItem* catitem = (BStringItem*)fCategoryList->ItemAt(i);
    if (!catitem || !catitem->IsSelected() || catitem->Text().empty()) {
      continue;
    }

    if (CountChars(longestname) < CountChars(catitem->Text())) {
      longestname = catitem->Text();
    }

    std::string escaped = catitem->Text();

    CppSQLite3Query query;

    std::string command, expcommand;
    int32 accountcount = 0;

    int32 count = timecount - 1;

    // Add one row per category, prefill with "<emptyrow> so it
    // can be filtered out later
    incomegrid.AddItem();
    incomegrid.SetRowTitle(incomegrid.CountItems() - 1, "<emptyrow>");
    expensegrid.AddItem();
    expensegrid.SetRowTitle(incomegrid.CountItems() - 1, "<emptyrow>");

    for (int32 subtotal_index = 0; subtotal_index < count; subtotal_index++) {
      time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];
      time_t subtotal_end = timelist[static_cast<size_t>(subtotal_index) + 1];

      accountcount = 0;
      command = expcommand = "";
      CppSQLite3Buffer commandBuffer, expcommandBuffer;

      for (int32 i = 0; i < fAccountList->CountItems(); i++) {
        AccountItem* item = (AccountItem*)fAccountList->ItemAt(i);
        if (!item || !item->IsSelected()) {
          continue;
        }

        if (accountcount > 0) {
          command += " UNION ALL ";
          expcommand += " UNION ALL ";
        }

        std::string account =
            "account_" + std::to_string(item->account->GetID());
        commandBuffer.format(
            "SELECT SUM(amount) from %s WHERE category = %Q AND amount > "
            "0 AND date >= %" PRId64 " AND date < %" PRId64,
            account.c_str(), escaped.c_str(),
            static_cast<int64_t>(subtotal_start),
            static_cast<int64_t>(subtotal_end));
        command += commandBuffer;

        expcommandBuffer.format(
            "SELECT SUM(amount) from %s WHERE category = %Q AND amount "
            "< 0 AND date >= %" PRId64 " AND date < %" PRId64,
            account.c_str(), escaped.c_str(),
            static_cast<int64_t>(subtotal_start),
            static_cast<int64_t>(subtotal_end));
        expcommand += expcommandBuffer;

        accountcount++;
      }
      command += ";";
      expcommand += ";";

      // query for income in this category
      query = gDatabase.DBQuery(command.c_str(),
                                "ReportWindow::ComputeCashFlow:income");

      if (!query.eof()) {
        Fixed inctotal, f;

        while (!query.eof()) {
          f.SetPremultiplied(query.getInt64Field(0));
          inctotal += f;
          query.nextRow();
        }
        if (inctotal > 0) {
          incomegrid.SetRowTitle(incomegrid.CountItems() - 1,
                                 catitem->Text().c_str());
          incomegrid.SetValue(static_cast<uint32>(subtotal_index),
                              static_cast<uint32>(incomegrid.CountItems() - 1),
                              inctotal);
        }
      } else {
        incomegrid.SetValue(static_cast<uint32>(subtotal_index),
                            static_cast<uint32>(incomegrid.CountItems() - 1),
                            Fixed());
      }

      // query for expenses in this category
      query = gDatabase.DBQuery(expcommand.c_str(),
                                "ReportWindow::ComputeCashFlow:expense");

      if (!query.eof()) {
        Fixed exptotal, f;

        while (!query.eof()) {
          f.SetPremultiplied(query.getInt64Field(0));
          exptotal += f.AbsoluteValue();
          query.nextRow();
        }
        if (exptotal > 0) {
          expensegrid.SetRowTitle(expensegrid.CountItems() - 1,
                                  catitem->Text().c_str());
          expensegrid.SetValue(
              static_cast<uint32>(subtotal_index),
              static_cast<uint32>(expensegrid.CountItems() - 1), exptotal);
        }
      } else {
        expensegrid.SetValue(static_cast<uint32>(subtotal_index),
                             static_cast<uint32>(expensegrid.CountItems() - 1),
                             Fixed());
      }

      query.finalize();
    }
  }

  incomegrid.Sort();
  expensegrid.Sort();

  // Now that we have all the data, we need to set up the rows and columns for
  // the report grid
  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                           fGridView->StringWidth(longestname) + 20, 10, 300,
                           TruncationMode::End),
                       0);

  int32 i;
  for (i = 0; i < timecount - 1; i++) {
    char columntitle[128];
    struct tm* timestruct = localtime(&timelist[static_cast<size_t>(i)]);

    switch (fSubtotalMode) {
      case SUBTOTAL_MONTH: {
        strftime(columntitle, 128, "%b %Y", timestruct);
        break;
      }
      case SUBTOTAL_QUARTER: {
        char year[10];
        int quarternumber = timestruct->tm_mon / 3 + 1;
        strftime(year, 10, "%Y", timestruct);
        snprintf(columntitle, sizeof(columntitle), "Q%d %s", quarternumber,
                 year);
        break;
      }
      case SUBTOTAL_YEAR: {
        strftime(columntitle, 128, "%Y", timestruct);
        break;
      }
      default: {
        snprintf(columntitle, sizeof(columntitle), "%s",
                 B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
        break;
      }
    }

    fGridView->AddColumn(
        std::make_unique<BStringColumn>(columntitle,
                                        fGridView->StringWidth("$1,000,000.00"),
                                        10, 300, TruncationMode::End),
        i + 1);
  }

  _AddRow();
  BRow* titlerow = _AddRow();
  titlerow->SetField(std::make_unique<BStringField>(
                         B_TRANSLATE_CONTEXT("Income", "CommonTerms")),
                     0);
  _AddRow();

  if (!fGridView->IsHidden()) {
    // Now that the grid is set up, start adding data to the grid
    for (i = 0; i < incomegrid.CountItems(); i++) {
      // Don't output empty rows,
      // e.g. if the previously queried category wasn't of type 'income'
      if (strcmp(incomegrid.RowTitle(i), "<emptyrow>") == 0) {
        continue;
      }

      BRow* row = _AddRow();

      row->SetField(std::make_unique<BStringField>(incomegrid.RowTitle(i)), 0);

      for (int32 columnindex = 0; columnindex < timecount; columnindex++) {
        std::string temp;
        Fixed f;

        incomegrid.ValueAt(static_cast<uint32>(columnindex),
                           static_cast<uint32>(i), f);
        if (f == 0) {
          temp = "-";
        } else {
          gCurrentLocale.CurrencyToString(f, temp);
        }

        row->SetField(std::make_unique<BStringField>(temp), columnindex + 1);
      }
    }

    _AddRow();
    titlerow = _AddRow();
    titlerow->SetField(std::make_unique<BStringField>(
                           B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")),
                       0);
    _AddRow();

    for (i = 0; i < expensegrid.CountItems(); i++) {
      // Don't output empty rows,
      // e.g. if the previously queried category wasn't of type 'expense'
      if (strcmp(expensegrid.RowTitle(i), "<emptyrow>") == 0) {
        continue;
      }

      BRow* row = _AddRow();

      row->SetField(std::make_unique<BStringField>(expensegrid.RowTitle(i)), 0);

      for (int32 columnindex = 0; columnindex < timecount; columnindex++) {
        std::string temp;
        Fixed f;

        expensegrid.ValueAt(static_cast<uint32>(columnindex),
                            static_cast<uint32>(i), f);
        if (f == 0) {
          temp = "-";
        } else {
          gCurrentLocale.CurrencyToString(f, temp);
        }

        row->SetField(std::make_unique<BStringField>(temp), columnindex + 1);
      }
    }
  } else {
    // Graph view is showing. Render the graph
    // TODO: Implement as line graph

    // The main point behind the graphs is to give the user a different way of
    // looking at the data in order to calculate a trend and also be able to
    // look at quite a bit of data for an extended period of time, which the
    // report view doesn't do a very good job of showing.
    //
    // As such, what we need is a line graph view.
  }
}
