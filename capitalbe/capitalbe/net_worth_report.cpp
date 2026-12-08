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
#include <capitalbe/report_grid.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>

#include <vector>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NetWorthReport"

void ReportWindow::_ComputeNetWorth() {
  // Total of all accounts
  // Calculate the number of columns and the starting date for each one
  std::vector<time_t> timelist;

  if (fSubtotalMode != SUBTOTAL_NONE) {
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
  }
  timelist.push_back(fEndDate);
  const int32 timecount = static_cast<int32>(timelist.size());

  ReportGrid accountgrid(1, static_cast<uint32>(timecount));
  std::string longestname(B_TRANSLATE("Total worth"));
  int longestnamelength = CountChars(longestname);

  for (int32 subtotal_index = 0; subtotal_index < timecount; subtotal_index++) {
    time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];

    std::string datestring;
    gDefaultLocale.DateToString(subtotal_start, datestring);
    accountgrid.SetRowTitle(subtotal_index, datestring.c_str());

    // NewGUI port: measures the row title (the original measured an
    // uninitialized buffer)
    int length = CountChars(datestring);
    if (length > longestnamelength) {
      longestname = datestring;
      longestnamelength = length;
    }

    Fixed accounttotal;

    for (int32 i = 0; i < fAccountList->CountItems(); i++) {
      AccountItem* item = (AccountItem*)fAccountList->ItemAt(i);
      if (!item) {
        continue;
      }

      accounttotal += item->account->BalanceAt(subtotal_start);
    }  // end for each account

    accountgrid.SetValue(0, static_cast<uint32>(subtotal_index), accounttotal);
  }

  // Now that we have all the data, we need to set up the rows and columns for
  // the report grid

  fGridView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Date", "CommonTerms"),
                           fGridView->StringWidth(longestname) + 20, 10, 300,
                           TruncationMode::End),
                       0);
  fGridView->AddColumn(
      std::make_unique<BStringColumn>(B_TRANSLATE("Total"),
                                      fGridView->StringWidth("$100,000,000.00"),
                                      10, 300, TruncationMode::End),
      1);

  _AddRow();
  BRow* titlerow = _AddRow();
  titlerow->SetField(std::make_unique<BStringField>(B_TRANSLATE("Total worth")),
                     0);
  _AddRow();

  // Now that the grid is set up, start adding data to the grid
  for (int32 rowindex = 0; rowindex < accountgrid.CountItems(); rowindex++) {
    BRow* row = _AddRow();

    row->SetField(
        std::make_unique<BStringField>(accountgrid.RowTitle(rowindex)), 0);

    std::string temp;
    Fixed f;

    accountgrid.ValueAt(0, static_cast<uint32>(rowindex), f);
    gCurrentLocale.CurrencyToString(f, temp);

    row->SetField(std::make_unique<BStringField>(temp), 1);
  }
}
