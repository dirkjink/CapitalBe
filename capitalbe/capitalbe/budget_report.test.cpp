/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/budget.hpp>
#include <capitalbe/budget_report.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/report_window.hpp>

#include <gtest/gtest.h>

#include <cstddef>
#include <ctime>
#include <optional>
#include <vector>

namespace capitalbe_app {

namespace {

// Midnight of a day in local time, as the report's periods are.
time_t local_date(int year, int month, int day) {
  std::tm date{};
  date.tm_year = year - 1900;
  date.tm_mon = month - 1;
  date.tm_mday = day;
  date.tm_isdst = -1;
  return std::mktime(&date);
}

// The starts of the months of 2025 from January on, and the end of the last.
std::vector<time_t> months_of_2025(int count) {
  std::vector<time_t> boundaries;
  for (int month = 1; month <= count + 1; month++) {
    boundaries.push_back(local_date(2025, month, 1));
  }
  return boundaries;
}

}  // namespace

// Each month shows its own budget, its own spending and their difference.
TEST(BudgetReportTest, PutsEachMonthInItsOwnColumn) {
  // What is tested: budget_columns() for a monthly budget of 100.00 over the
  //   months January to March 2025, with expenses of 30.00 and 20.00 in
  //   January and 70.00 in February.
  // Success criteria: three columns; each has the budget 100.00; the actual
  //   amounts are 50.00, 70.00 and 0.00; the differences 50.00, 30.00 and
  //   100.00.
  // Why it matters: the report wrote every period into the same column and
  //   summed the spending from the first period on, so it showed the wrong
  //   numbers in the wrong place.
  const BudgetEntry entry("Food", Fixed(100), BudgetPeriod::monthly, true);
  const std::vector<DatedAmount> transactions{
      {.date = local_date(2025, 1, 10), .amount = Fixed(-30)},
      {.date = local_date(2025, 1, 20), .amount = Fixed(-20)},
      {.date = local_date(2025, 2, 5), .amount = Fixed(-70)}};

  const std::vector<BudgetColumn> columns =
      budget_columns(entry, Subtotal::month, months_of_2025(3), transactions)
          .value_or(std::vector<BudgetColumn>{});

  ASSERT_EQ(columns.size(), 3U);
  const std::vector<int> actual{50, 70, 0};
  const std::vector<int> difference{50, 30, 100};
  for (std::size_t i = 0; i < columns.size(); i++) {
    const BudgetColumn& column = columns.at(i);
    EXPECT_EQ(column.budget, std::optional<Fixed>(Fixed(100)))
        << "column " << i;
    EXPECT_EQ(column.actual, Fixed(actual.at(i))) << "column " << i;
    EXPECT_EQ(column.difference, std::optional<Fixed>(Fixed(difference.at(i))))
        << "column " << i;
  }
}

// A quarterly budget shows in the first month of its quarter only.
TEST(BudgetReportTest, ShowsAQuarterlyBudgetInTheQuartersFirstMonth) {
  // What is tested: budget_columns() for a quarterly budget of 300.00 over
  //   the months January to April 2025, with an expense of 40.00 in
  //   February.
  // Success criteria: January and April have the budget 300.00, February and
  //   March none and no difference; February's actual amount is 40.00, the
  //   other months' 0.00.
  // Why it matters: a budget for a quarter cannot be split by month; the
  //   report shows it where the quarter begins, and still shows what was
  //   spent in every month, in that month.
  const BudgetEntry entry("Car", Fixed(300), BudgetPeriod::quarterly, true);
  const std::vector<DatedAmount> transactions{
      {.date = local_date(2025, 2, 14), .amount = Fixed(-40)}};

  const std::vector<BudgetColumn> columns =
      budget_columns(entry, Subtotal::month, months_of_2025(4), transactions)
          .value_or(std::vector<BudgetColumn>{});

  ASSERT_EQ(columns.size(), 4U);
  EXPECT_EQ(columns.at(0).budget, std::optional<Fixed>(Fixed(300)));
  EXPECT_FALSE(columns.at(1).budget.has_value());
  EXPECT_FALSE(columns.at(1).difference.has_value());
  EXPECT_EQ(columns.at(1).actual, Fixed(40));
  EXPECT_FALSE(columns.at(2).budget.has_value());
  EXPECT_EQ(columns.at(3).budget, std::optional<Fixed>(Fixed(300)));
  EXPECT_EQ(columns.at(3).actual, Fixed(0));
}

// A monthly budget for a quarter is three months' budget.
TEST(BudgetReportTest, MultipliesAMonthlyBudgetByThreeForAQuarter) {
  // What is tested: budget_columns() for a monthly budget of 100.00 in one
  //   quarterly column, January to March 2025.
  // Success criteria: the column's budget is 300.00.
  // Why it matters: the report multiplied a monthly budget by four for a
  //   quarter and showed a third more budget than there was.
  const BudgetEntry entry("Food", Fixed(100), BudgetPeriod::monthly, true);
  const std::vector<time_t> boundaries{local_date(2025, 1, 1),
                                       local_date(2025, 4, 1)};

  const std::vector<BudgetColumn> columns =
      budget_columns(entry, Subtotal::quarter, boundaries, {})
          .value_or(std::vector<BudgetColumn>{});

  ASSERT_EQ(columns.size(), 1U);
  EXPECT_EQ(columns.at(0).budget, std::optional<Fixed>(Fixed(300)));
}

// Weekly columns are not supported, and say so.
TEST(BudgetReportTest, RefusesWeeklyColumns) {
  // What is tested: budget_columns() with the subtotal Subtotal::week.
  // Success criteria: the result is empty (nullopt).
  // Why it matters: the budget periods cannot be mapped onto weeks; the
  //   report must refuse them instead of showing made-up numbers.
  const BudgetEntry entry("Food", Fixed(100), BudgetPeriod::monthly, true);

  EXPECT_FALSE(
      budget_columns(entry, Subtotal::week, months_of_2025(1), {}).has_value());
}

}  // namespace capitalbe_app
