/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/time_support.hpp>

#include <gtest/gtest.h>

#include <ctime>

namespace capitalbe_app {

namespace {

// Local noon of a day, away from the hours a change of daylight saving time
// moves.
time_t make_date(int year, int month, int day) {
  struct tm timestruct = {};
  timestruct.tm_year = year - 1900;
  timestruct.tm_mon = month - 1;
  timestruct.tm_mday = day;
  timestruct.tm_hour = 12;
  timestruct.tm_isdst = -1;
  return mktime(&timestruct);
}

struct tm local(time_t date) { return *localtime(&date); }

void expect_date(time_t date, int year, int month, int day) {
  const struct tm timestruct = local(date);
  EXPECT_EQ(timestruct.tm_year + 1900, year);
  EXPECT_EQ(timestruct.tm_mon + 1, month);
  EXPECT_EQ(timestruct.tm_mday, day);
}

}  // namespace

// Days step over the end of a month, in a leap year to the 29th of February.
TEST(TimeSupportTest, StepsByDayOverMonthEnds) {
  // What is tested: increment_date_by_day() from 2023-12-31,
  //   decrement_date_by_day() from 2028-03-01 and increment_date_by_week() from
  //   2026-11-28.
  // Success criteria: the results are 2024-01-01, 2028-02-29 and 2026-12-05.
  // Why it matters: CapitalBe's date fields step dates with these functions; a
  //   step over a month or year end, or a missed leap day, would put a
  //   transaction on the wrong date.
  expect_date(increment_date_by_day(make_date(2023, 12, 31)), 2024, 1, 1);
  expect_date(decrement_date_by_day(make_date(2028, 3, 1)), 2028, 2, 29);
  expect_date(increment_date_by_week(make_date(2026, 11, 28)), 2026, 12, 5);
}

// Months and years keep the day and step over the end of a year.
TEST(TimeSupportTest, StepsByMonthAndYear) {
  // What is tested: increment_date_by_month() from 2026-01-15 and 2026-12-15,
  //   decrement_date_by_month() from 2026-01-15, and the year steps from
  //   2026-06-01.
  // Success criteria: the results are 2026-02-15, 2027-01-15, 2025-12-15,
  //   2027-06-01 and 2025-06-01.
  // Why it matters: the date field and the cash-flow and net-worth reports step
  //   by months and years; the day must stay and the year must turn over
  //   correctly.
  expect_date(increment_date_by_month(make_date(2026, 1, 15)), 2026, 2, 15);
  expect_date(increment_date_by_month(make_date(2026, 12, 15)), 2027, 1, 15);
  expect_date(decrement_date_by_month(make_date(2026, 1, 15)), 2025, 12, 15);
  expect_date(increment_date_by_year(make_date(2026, 6, 1)), 2027, 6, 1);
  expect_date(decrement_date_by_year(make_date(2026, 6, 1)), 2025, 6, 1);
}

// A quarter goes to the first month of the next quarter, after the fourth to
// January.
TEST(TimeSupportTest, StepsByQuarter) {
  // What is tested: increment_date_by_quarter() from 2026-05-10 and 2026-11-10,
  //   and get_quarter_for_date() and get_quarter_month_for_date() for
  //   2026-08-20 and 2026-12-31.
  // Success criteria: the steps give 2026-07-10 and 2027-01-10; 20 August is in
  //   quarter 3, which starts in July (7), and 31 December in quarter 4.
  // Why it matters: the cash-flow and budget reports step and group by quarter;
  //   a wrong boundary would count money in the wrong period.
  expect_date(increment_date_by_quarter(make_date(2026, 5, 10)), 2026, 7, 10);
  expect_date(increment_date_by_quarter(make_date(2026, 11, 10)), 2027, 1, 10);
  EXPECT_EQ(get_quarter_for_date(make_date(2026, 8, 20)), 3);
  EXPECT_EQ(get_quarter_month_for_date(make_date(2026, 8, 20)), 7);
  EXPECT_EQ(get_quarter_for_date(make_date(2026, 12, 31)), 4);
}

// Leap years follow the Gregorian rules; years below 200 count from 1900.
TEST(TimeSupportTest, KnowsLeapYearsAndMonthLengths) {
  // What is tested: is_leap_year() for 2000, 1900, 2024, 2023 and 100, and
  //   days_in_month() for February 2024 and 2023, April and December 2023
  //   (months count from 0).
  // Success criteria: 2000, 2024 and 100 (read as 2000) are leap years, 1900
  //   and 2023 are not;
  // February has 29 days in 2024 and 28 in 2023, April 30 and December 31.
  // Why it matters: the date parser checks a typed day against days_in_month();
  //   a wrong month length would refuse a valid date or accept an impossible
  //   one.
  EXPECT_TRUE(is_leap_year(2000));
  EXPECT_FALSE(is_leap_year(1900));
  EXPECT_TRUE(is_leap_year(2024));
  EXPECT_FALSE(is_leap_year(2023));
  EXPECT_TRUE(is_leap_year(100));  // 2000

  EXPECT_EQ(days_in_month(1, 2024), 29);
  EXPECT_EQ(days_in_month(1, 2023), 28);
  EXPECT_EQ(days_in_month(3, 2023), 30);
  EXPECT_EQ(days_in_month(11, 2023), 31);
}

// The day of the year counts from 0 and includes the 29th of February.
TEST(TimeSupportTest, CountsTheDayOfTheYear) {
  // What is tested: day_of_year() for 1 March 2023 and 1 March 2024.
  // Success criteria: it gives 59 and 60, counting from 0 and with the 29th of
  //   February in 2024.
  // Why it matters: date calculations that work with the day of the year must
  //   count the leap day.
  EXPECT_EQ(day_of_year(1, 2, 2023), 59);
  EXPECT_EQ(day_of_year(1, 2, 2024), 60);
}

// The current month, quarter and year start on their first day at midnight.
TEST(TimeSupportTest, StartsPeriodsAtTheirFirstDay) {
  // What is tested: get_current_month(), get_current_quarter() and
  //   get_current_year(), and get_last_month(), get_last_quarter() and
  //   get_last_year(), at the time the test runs.
  // Success criteria: the month starts on day 1 at hour 0, the quarter on day 1
  //   of month 0, 3, 6 or 9, the year on 1 January; each "last" period is
  //   earlier than the current one.
  // Why it matters: reports start their periods at these dates (the report
  //   window starts at the current year); a start after the first day would
  //   leave transactions out.
  const struct tm month = local(get_current_month());
  EXPECT_EQ(month.tm_mday, 1);
  EXPECT_EQ(month.tm_hour, 0);

  const struct tm quarter = local(get_current_quarter());
  EXPECT_EQ(quarter.tm_mday, 1);
  EXPECT_EQ(quarter.tm_mon % 3, 0);

  const struct tm year = local(get_current_year());
  EXPECT_EQ(year.tm_mday, 1);
  EXPECT_EQ(year.tm_mon, 0);

  EXPECT_LT(get_last_year(), get_current_year());
  EXPECT_LT(get_last_month(), get_current_month());
  EXPECT_LT(get_last_quarter(), get_current_quarter());
}

// Month names come from the C library.
TEST(TimeSupportTest, NamesMonths) {
  // What is tested: get_short_month_name() for months 0 and 1.
  // Success criteria: January's name is not empty and differs from February's.
  // Why it matters: month names come from the C library in the port; an empty
  //   or repeated name would make month labels unreadable.
  EXPECT_FALSE(get_short_month_name(0).empty());
  EXPECT_NE(get_short_month_name(0), get_short_month_name(1));
}

}  // namespace capitalbe_app
