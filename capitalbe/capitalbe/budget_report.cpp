/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  waddlesplash (Augustin Cavalier)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Catalog.h>
#include <ngui/ColumnListView.h>
#include <ngui/ColumnTypes.h>
#include <ngui/StringItem.h>
#include <ngui/TextSystem.h>

#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <format>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "BudgetWindow"

namespace capitalbe_app {

// Status: different tack on the same task - go one row at a time by querying
// once for all transactions in the category within the time range and
// iterating over the row. Right now, it only acts on the first category in
// the list (easy to mod to work on all of 'em) and the logic doesn't work
// right. No subtotaling results in proper display, but going to monthly
// displays absolutely nothing.
//
// There also seems to be some bugs in the BudgetWindow editor code -- are
// the items in the budget defaulting to a Weekly period?

enum class MapStatus : std::int8_t {
  unchanged = 0,
  changed = 1,
  bad_value = -1
};

namespace {

MapStatus map_budget_to_subtotal(Fixed& fixed, BudgetPeriod budgetperiod,
                                 Subtotal subtotal, const time_t& start,
                                 const time_t& end);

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
      const int quarternumber = ((timestruct->tm_mon + 2) / 3) + 1;
      columntitle =
          std::format("Q{} {}", quarternumber, format_date(*timestruct, "%Y"));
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
  return columntitle;
}

// Adds up the amounts of the transactions before the end of a period. The
// query is on the transaction after the last one added, which is in
// transdate and transamount.
void add_up_until(CppSQLite3Query& query, time_t subtotal_end,
                  time_t& transdate, Fixed& transamount, Fixed& transtotal) {
  while (transdate < subtotal_end) {
    transtotal += transamount;

    query.next_row();

    if (query.eof()) {
      break;
    }

    transdate = query.get_int64_field(0);
    transamount.set_premultiplied(query.get_int64_field(1));
  }
}

}  // namespace

void ReportWindow::compute_budget() {
  // Calculate the number of columns and the starting date for each one
  const std::vector<time_t> timelist =
      column_dates(start_date_, end_date_, subtotal_mode_);

  // Here's where all the *real* work begins. For each category in the selected
  // accounts, we need to get the budget amount, the actual amount, and the
  // difference for each time period.

  // The real kicker is that the subtotal period may not necessarily fit the
  // budget period. A category budgeted in quarterly periods should not be
  // arbitrarily divided up by 3 for a monthly display -- it should be displayed
  // only at the beginning of each quarter. Yuck.
  const int32 count = static_cast<int32>(timelist.size()) - 1;

  // Just in case I missed it somewhere else. Otherwise, this will crash rather
  // spectacularly.
  // "Where's the kaboom? There's supposed to be an earth-shattering kaboom!"
  if (count < 1) {
    return;
  }

  // Add all the columns that we'll need for the report

  // The rest of the array will be initialized in the column-adding loop
  std::vector<float> maxwidths(static_cast<size_t>(count) + 1);
  maxwidths[0] = BFont::Plain().StringWidth("Category") + 20;
  grid_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Category", "CommonTerms"),
                            maxwidths[0], 10, 300, TruncationMode::End),
                        0);

  int32 i = 0;
  for (i = 0; i < count; i++) {
    const std::string columntitle =
        column_title(timelist[static_cast<size_t>(i)], subtotal_mode_);
    maxwidths[static_cast<size_t>(i) + 1] =
        BFont::Plain().StringWidth(columntitle) + 20;
    grid_view_->AddColumn(
        std::make_unique<BStringColumn>(columntitle,
                                        maxwidths[static_cast<size_t>(i) + 1],
                                        10, 300, TruncationMode::End),
        i + 1);
  }

  // Later this will iterate over all items in the category list
  auto* stringitem = dynamic_cast<BStringItem*>(category_list_->ItemAt(0));
  if (stringitem == nullptr) {
    return;
  }

  BudgetEntry budgetentry;

  // Remove this line when moving to code which loops over all categories
  database().get_budget_entry(stringitem->Text().c_str(), budgetentry);

  // TODO(after-port): operate on the selected categories which are in the
  // budget instead of the first entry only
  //  if( !stringitem->IsSelected() ||
  //          !gDatabase.GetBudgetEntry(stringitem->Text(),budgetentry) )
  //      continue;

  // Spacer row under title headings
  add_row();

  // Construct and execute the query which finds all expense in the selected
  // category
  std::string command;
  std::string account;
  CppSQLite3Buffer buf_sql;
  int32 accountcount = 0;
  for (i = 0; i < account_list_->CountItems(); i++) {
    auto* item = dynamic_cast<AccountItem*>(account_list_->ItemAt(i));
    if ((item == nullptr) || !item->IsSelected()) {
      continue;
    }

    if (accountcount > 0) {
      command += " UNION ALL ";
    }

    account = "account_" + std::to_string(item->account->get_id());

    buf_sql.format(
        "SELECT date,amount FROM %s WHERE category = %Q AND date >= %" PRId64
        " AND date < %" PRId64 ";",
        account.c_str(), stringitem->Text().c_str(),
        static_cast<int64_t>(start_date_), static_cast<int64_t>(end_date_));
    command += buf_sql;

    accountcount++;
  }
  command += " ORDER BY date;";
  CppSQLite3Query query =
      database().db_query(command.c_str(), "ComputeBudget::Get amounts");
  if (query.eof()) {
    return;
  }

  BRow* budrow = add_row();
  budrow->SetField(std::make_unique<BStringField>(stringitem->Text()), 0);

  BRow* amtrow = add_row();
  amtrow->SetField(std::make_unique<BStringField>(""), 0);

  BRow* diffrow = add_row();
  diffrow->SetField(std::make_unique<BStringField>(""), 0);

  const float stringwidth = BFont::Plain().StringWidth(stringitem->Text()) + 20;
  maxwidths[0] = std::max(maxwidths[0], stringwidth);

  // This flag is for getting the next value from the row only when we don't
  // already have a value
  bool have_row = false;
  time_t transdate = 0;
  Fixed transamount;
  Fixed transtotal;

  // This loop places values for a row into corresponding places in each grid
  for (int32 subtotal_index = 0; subtotal_index < count; subtotal_index++) {
    const time_t subtotal_start = timelist[static_cast<size_t>(subtotal_index)];
    const time_t subtotal_end =
        timelist[static_cast<size_t>(subtotal_index) + 1];

    Fixed budamount = budgetentry.amount;
    const MapStatus mapstatus =
        map_budget_to_subtotal(budamount, budgetentry.period, subtotal_mode_,
                               subtotal_start, subtotal_end);

    if (mapstatus == MapStatus::unchanged) {
      continue;
    }
    if (mapstatus == MapStatus::bad_value) {
      show_bug(
          "Passed bad value to ReportWindow::BudgetReport:MapBudgetToSubtotal");
      return;
    }

    if (!have_row) {
      transdate = query.get_int64_field(0);
      transamount.set_premultiplied(query.get_int64_field(1));
      have_row = true;
    }

    if (transdate < subtotal_start) {
      continue;
    }

    add_up_until(query, subtotal_end, transdate, transamount, transtotal);

    std::cout << "Actual vs Budget for " << stringitem->Text() << ": ("
              << transtotal.as_long() << ',' << budamount.as_long() << ")\n";
    // NewGUI port: BString's << of a float wrote two decimals
    std::string string;

    string = std::format("{:.2f}", budamount.absolute_value().as_float());
    budrow->SetField(std::make_unique<BStringField>(string), i);

    string = std::format("{:.2f}", transtotal.absolute_value().as_float());
    amtrow->SetField(std::make_unique<BStringField>(string), i);

    transamount = budamount.absolute_value() - transtotal.absolute_value();

    string = std::format("{:.2f}", transamount.as_float());
    diffrow->SetField(std::make_unique<BStringField>(string), i);

  }  // end for-each-subtotal-period row loop
  query.finalize();
  add_row();
}

namespace {

MapStatus map_budget_to_subtotal(Fixed& fixed, BudgetPeriod budgetperiod,
                                 Subtotal subtotal, const time_t& start,
                                 const time_t& end) {
  // Converts a Fixed value into the proper period. When the value is actually
  // converted (Subtotal-Monthly + Budget-Weekly, etc.), MAP_CHANGED is returned
  // and the actual value is found in the Fixed parameter originally passed to
  // it.
  // When the value is untouched because the budget period is greater than the
  // subtotal period, MAP_UNCHANGED is returned. MAP_BAD_VALUE is kicked back
  // only on developer stupidity errors -- unsupported subtotal and budget
  // periods.

  // This is currently unsupported
  if (subtotal == Subtotal::week) {
    show_bug("Weekly Subtotal period in MapBudgetToSubtotal");
    return MapStatus::bad_value;
  }

  struct tm const timestruct = *localtime(&start);

  switch (budgetperiod) {
    case BudgetPeriod::weekly: {
      switch (subtotal) {
        case Subtotal::month: {
          // Budget = $/Week, Report = Monthly
          fixed *= 4;
          break;
        }
        case Subtotal::quarter: {
          // Budget = $/Week, Report = Quarterly
          // We use the average # of weeks in a quarter for this: 13.
          fixed *= 13;
          break;
        }
        case Subtotal::year: {
          // Budget = $/Week, Report = Yearly
          fixed *= 52;
          break;
        }
        case Subtotal::none: {
          // Budget = $/Week, Report = Whatever
          time_t span = end - start;
          span /= seconds_per_week;
          fixed *= static_cast<double>(span);
          return MapStatus::changed;
        }
        default: {
          return MapStatus::bad_value;
        }
      }
      break;
    }
    case BudgetPeriod::monthly: {
      switch (subtotal) {
        case Subtotal::month: {
          // Budget = $/Month, Report = Monthly
          // We do nothing because we want the monthly amount (which is
          // what we were given) in the amount box.
          break;
        }
        case Subtotal::quarter: {
          // Budget = $/Month, Report = Quarterly
          fixed *= 4;
          break;
        }
        case Subtotal::year: {
          // Budget = $/Month, Report = Quarterly
          fixed *= 12;
          break;
        }
        case Subtotal::none: {
          // Budget = $/Month, Report = Whatever
          // basing calculations on a 30-day should work well enough
          // for our purposes
          time_t span = end - start;
          span /= static_cast<time_t>(seconds_per_day) * 30;
          fixed *= static_cast<double>((span < 1) ? 1 : span);
          break;
        }
        default: {
          return MapStatus::bad_value;
        }
      }
      break;
    }
    case BudgetPeriod::quarterly: {
      switch (subtotal) {
        case Subtotal::month: {
          // Budget = $/Quarter, Report = Monthly
          // If it's not the beginning of the quarter, return MAP_UNCHANGED
          // so that the caller knows to skip this box in the grid
          if (get_quarter_month_for_date(start) != timestruct.tm_mon + 1) {
            return MapStatus::unchanged;
          }

          // Note that we don't do anything if it's the beginning of the
          // quarter -- we *want* to return the budget amount in the box
          // for the beginning of the quarter
          break;
        }
        case Subtotal::quarter: {
          // Budget = $/Quarter, Report = Quarterly
          break;
        }
        case Subtotal::year: {
          // Budget = $/Quarter, Report = Yearly
          fixed *= 4;
          break;
        }
        case Subtotal::none: {
          // Budget = $/Quarter, Report = Whatever
          // Q1 is 90 days, Q2 is 91, Q3 is 92, Q4 is 91, so we will
          // go with the average: 91
          time_t span = end - start;
          span /= static_cast<time_t>(seconds_per_day) * 91;
          fixed *= static_cast<double>((span < 1) ? 1 : span);
          break;
        }
        default: {
          return MapStatus::bad_value;
        }
      }
      break;
    }
    case BudgetPeriod::annually: {
      switch (subtotal) {
        case Subtotal::month:
        case Subtotal::quarter: {
          // Budget = $/Year, Report = Monthly, Quarterly
          // On yearly basis for a budget item, we only show the
          // amount in January
          if (timestruct.tm_mon != 0) {
            return MapStatus::unchanged;
          }
          break;
        }
        case Subtotal::year: {
          break;
        }
        case Subtotal::none: {
          time_t span = end - start;
          span /= seconds_per_year;
          fixed *= static_cast<double>((span < 1) ? 1 : span);
          break;
        }
        default: {
          return MapStatus::bad_value;
        }
      }
      break;
    }
    default:
      return MapStatus::bad_value;
  }
  return MapStatus::changed;
}

}  // namespace

}  // namespace capitalbe_app
