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
#include <capitalbe/budget_report.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/report_window.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/TextSystem.hpp>

#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "BudgetWindow"

namespace capitalbe_app {

// For each selected category with a budget, the report queries once for its
// transactions within the time range and sums them per column
// (budget_columns()).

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
      columntitle = B_TRANSLATE_CONTEXT("Amount", "CommonTerms");
      break;
    }
  }
  return columntitle;
}

// Adds up the amounts of the transactions before the end of a period. The
// query is on the transaction after the last one added, which is in
// transdate and transamount.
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

  for (int32 i = 0; i < count; i++) {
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

  // Spacer row under title headings
  add_row();

  // Three rows for each selected category that has a budget: the budget,
  // the actual amount and their difference
  float category_width = maxwidths[0];
  for (int32 i = 0; i < category_list_->CountItems(); i++) {
    auto* stringitem = dynamic_cast<BStringItem*>(category_list_->ItemAt(i));
    BudgetEntry budgetentry;
    if (stringitem == nullptr || !stringitem->IsSelected() ||
        !database().get_budget_entry(stringitem->Text().c_str(), budgetentry)) {
      continue;
    }
    if (!add_budget_rows(stringitem->Text(), budgetentry, timelist)) {
      show_bug("Unsupported subtotal period in ReportWindow::compute_budget");
      return;
    }
    category_width = std::max(
        category_width, BFont::Plain().StringWidth(stringitem->Text()) + 20);
  }
  grid_view_->ColumnAt(0)->SetWidth(category_width);
}

bool ReportWindow::add_budget_rows(const std::string& category,
                                   const BudgetEntry& entry,
                                   std::span<const time_t> boundaries) {
  const std::optional<std::vector<BudgetColumn>> columns = budget_columns(
      entry, subtotal_mode_, boundaries, category_transactions(category));
  if (!columns.has_value()) {
    return false;
  }

  BRow* budrow = add_row();
  budrow->SetField(std::make_unique<BStringField>(category), 0);

  BRow* amtrow = add_row();
  amtrow->SetField(std::make_unique<BStringField>(""), 0);

  BRow* diffrow = add_row();
  diffrow->SetField(std::make_unique<BStringField>(""), 0);

  // Column 0 holds the category; the periods follow from column 1 on.
  int32 field = 1;
  for (const BudgetColumn& column : *columns) {
    // NewGUI port: BString's << of a float wrote two decimals
    if (column.budget.has_value()) {
      budrow->SetField(
          std::make_unique<BStringField>(std::format(
              "{:.2f}", column.budget->absolute_value().as_float())),
          field);
    }
    amtrow->SetField(std::make_unique<BStringField>(
                         std::format("{:.2f}", column.actual.as_float())),
                     field);
    if (column.difference.has_value()) {
      diffrow->SetField(std::make_unique<BStringField>(std::format(
                            "{:.2f}", column.difference->as_float())),
                        field);
    }
    field++;
  }
  add_row();
  return true;
}

std::vector<DatedAmount> ReportWindow::category_transactions(
    const std::string& category) const {
  // Construct and execute the query which finds all expense in the selected
  // category
  std::string command;
  CppSQLite3Buffer buf_sql;
  for (int32 i = 0; i < account_list_->CountItems(); i++) {
    auto* item = dynamic_cast<AccountItem*>(account_list_->ItemAt(i));
    if ((item == nullptr) || !item->IsSelected()) {
      continue;
    }

    if (!command.empty()) {
      command += " UNION ALL ";
    }

    const std::string account =
        "account_" + std::to_string(item->account->get_id());

    buf_sql.format(
        "SELECT date,amount FROM %s WHERE category = %Q AND date >= %" PRId64
        " AND date < %" PRId64,
        account.c_str(), category.c_str(), static_cast<int64_t>(start_date_),
        static_cast<int64_t>(end_date_));
    command += buf_sql;
  }

  std::vector<DatedAmount> transactions;
  // No account selected: there is nothing to query.
  if (command.empty()) {
    return transactions;
  }
  command += " ORDER BY date;";

  CppSQLite3Query query =
      database().db_query(command.c_str(), "ComputeBudget::Get amounts");
  while (!query.eof()) {
    transactions.push_back(
        {.date = static_cast<time_t>(query.get_int64_field(0)),
         .amount = Fixed(query.get_int64_field(1), true)});
    query.next_row();
  }
  query.finalize();
  return transactions;
}

std::optional<std::vector<BudgetColumn>> budget_columns(
    const BudgetEntry& entry, Subtotal subtotal,
    std::span<const time_t> boundaries,
    std::span<const DatedAmount> transactions) {
  std::vector<BudgetColumn> columns;
  for (std::size_t i = 0; i + 1 < boundaries.size(); i++) {
    const time_t start = boundaries[i];
    const time_t end = boundaries[i + 1];

    BudgetColumn column;
    Fixed total;
    for (const DatedAmount& transaction : transactions) {
      if (transaction.date >= start && transaction.date < end) {
        total += transaction.amount;
      }
    }
    column.actual = total.absolute_value();

    Fixed budget = entry.amount;
    switch (
        map_budget_to_subtotal(budget, entry.period, subtotal, start, end)) {
      case MapStatus::bad_value: {
        return std::nullopt;
      }
      case MapStatus::changed: {
        column.budget = budget;
        column.difference = budget.absolute_value() - column.actual;
        break;
      }
      case MapStatus::unchanged: {
        break;
      }
    }
    columns.push_back(column);
  }
  return columns;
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
          fixed *= 3;
          break;
        }
        case Subtotal::year: {
          // Budget = $/Month, Report = Yearly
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
