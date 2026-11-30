/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "TimeSupport.h"

#include <gtest/gtest.h>

#include <ctime>


namespace {

// Local noon of a day, away from the hours a change of daylight saving time moves.
time_t
MakeDate(int year, int month, int day)
{
	struct tm timestruct = {};
	timestruct.tm_year = year - 1900;
	timestruct.tm_mon = month - 1;
	timestruct.tm_mday = day;
	timestruct.tm_hour = 12;
	timestruct.tm_isdst = -1;
	return mktime(&timestruct);
}


struct tm
Local(time_t date)
{
	return *localtime(&date);
}


void
ExpectDate(time_t date, int year, int month, int day)
{
	const struct tm timestruct = Local(date);
	EXPECT_EQ(timestruct.tm_year + 1900, year);
	EXPECT_EQ(timestruct.tm_mon + 1, month);
	EXPECT_EQ(timestruct.tm_mday, day);
}

}	// namespace


// Days step over the end of a month, in a leap year to the 29th of February.
TEST(TimeSupportTest, StepsByDayOverMonthEnds)
{
	ExpectDate(IncrementDateByDay(MakeDate(2023, 12, 31)), 2024, 1, 1);
	ExpectDate(DecrementDateByDay(MakeDate(2028, 3, 1)), 2028, 2, 29);
	ExpectDate(IncrementDateByWeek(MakeDate(2026, 11, 28)), 2026, 12, 5);
}


// Months and years keep the day and step over the end of a year.
TEST(TimeSupportTest, StepsByMonthAndYear)
{
	ExpectDate(IncrementDateByMonth(MakeDate(2026, 1, 15)), 2026, 2, 15);
	ExpectDate(IncrementDateByMonth(MakeDate(2026, 12, 15)), 2027, 1, 15);
	ExpectDate(DecrementDateByMonth(MakeDate(2026, 1, 15)), 2025, 12, 15);
	ExpectDate(IncrementDateByYear(MakeDate(2026, 6, 1)), 2027, 6, 1);
	ExpectDate(DecrementDateByYear(MakeDate(2026, 6, 1)), 2025, 6, 1);
}


// A quarter goes to the first month of the next quarter, after the fourth to January.
TEST(TimeSupportTest, StepsByQuarter)
{
	ExpectDate(IncrementDateByQuarter(MakeDate(2026, 5, 10)), 2026, 7, 10);
	ExpectDate(IncrementDateByQuarter(MakeDate(2026, 11, 10)), 2027, 1, 10);
	EXPECT_EQ(GetQuarterForDate(MakeDate(2026, 8, 20)), 3);
	EXPECT_EQ(GetQuarterMonthForDate(MakeDate(2026, 8, 20)), 7);
	EXPECT_EQ(GetQuarterForDate(MakeDate(2026, 12, 31)), 4);
}


// Leap years follow the Gregorian rules; years below 200 count from 1900.
TEST(TimeSupportTest, KnowsLeapYearsAndMonthLengths)
{
	EXPECT_TRUE(IsLeapYear(2000));
	EXPECT_FALSE(IsLeapYear(1900));
	EXPECT_TRUE(IsLeapYear(2024));
	EXPECT_FALSE(IsLeapYear(2023));
	EXPECT_TRUE(IsLeapYear(100));	// 2000

	EXPECT_EQ(DaysInMonth(1, 2024), 29);
	EXPECT_EQ(DaysInMonth(1, 2023), 28);
	EXPECT_EQ(DaysInMonth(3, 2023), 30);
	EXPECT_EQ(DaysInMonth(11, 2023), 31);
}


// The day of the year counts from 0 and includes the 29th of February.
TEST(TimeSupportTest, CountsTheDayOfTheYear)
{
	EXPECT_EQ(DayOfYear(1, 2, 2023), 59);
	EXPECT_EQ(DayOfYear(1, 2, 2024), 60);
}


// The current month, quarter and year start on their first day at midnight.
TEST(TimeSupportTest, StartsPeriodsAtTheirFirstDay)
{
	const struct tm month = Local(GetCurrentMonth());
	EXPECT_EQ(month.tm_mday, 1);
	EXPECT_EQ(month.tm_hour, 0);

	const struct tm quarter = Local(GetCurrentQuarter());
	EXPECT_EQ(quarter.tm_mday, 1);
	EXPECT_EQ(quarter.tm_mon % 3, 0);

	const struct tm year = Local(GetCurrentYear());
	EXPECT_EQ(year.tm_mday, 1);
	EXPECT_EQ(year.tm_mon, 0);

	EXPECT_LT(GetLastYear(), GetCurrentYear());
	EXPECT_LT(GetLastMonth(), GetCurrentMonth());
	EXPECT_LT(GetLastQuarter(), GetCurrentQuarter());
}


// Month names come from the C library.
TEST(TimeSupportTest, NamesMonths)
{
	EXPECT_FALSE(GetShortMonthName(0).empty());
	EXPECT_NE(GetShortMonthName(0), GetShortMonthName(1));
}
