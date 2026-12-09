/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/time_support.hpp>

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/port_support.hpp>

#include <array>
#include <cstddef>
#include <ctime>
#include <ranges>
#include <string>

namespace capitalbe_app {

time_t increment_date_by_day(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_mday++;
  return mktime(&timestruct);
}

time_t decrement_date_by_day(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_mday--;
  return mktime(&timestruct);
}

time_t increment_date_by_week(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  for (int i = 0; i < 7; i++) {
    timestruct.tm_mday++;
  }
  return mktime(&timestruct);
}

time_t increment_date_by_month(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_mon++;
  return mktime(&timestruct);
}

time_t decrement_date_by_month(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_mon--;
  return mktime(&timestruct);
}

time_t increment_date_by_quarter(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  int quarter = (timestruct.tm_mon + 1) / 3;
  if ((timestruct.tm_mon + 1) % 3 > 0) {
    quarter++;
  }

  if (quarter == 4) {
    quarter = 1;
    timestruct.tm_year++;
  } else {
    quarter++;
  }

  // We subtract 3 because the actual month is (quarter * 3) - 2, but we
  // also have to factor in that this number is indexed from 0, not 1.
  timestruct.tm_mon = (quarter * 3) - 3;
  return mktime(&timestruct);
}

time_t increment_date_by_year(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_year++;
  return mktime(&timestruct);
}

time_t decrement_date_by_year(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_year--;
  return mktime(&timestruct);
}

time_t get_current_date() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  return mktime(&timestruct);
}

// Returns the value for the first day of the month.
time_t get_current_month() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;
  return mktime(&timestruct);
}

// Returns the value for the first day of the quarter
time_t get_current_quarter() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;

  // Calculate the current quarter
  int quarter = (timestruct.tm_mon + 1) / 3;
  if ((timestruct.tm_mon + 1) % 3 > 0) {
    quarter++;
  }

  // We subtract 3 because the actual month is (quarter * 3) - 2, but we
  // also have to factor in that this number is indexed from 0, not 1.
  timestruct.tm_mon = (quarter * 3) - 3;
  return mktime(&timestruct);
}

// Returns the value for the first day of the year
time_t get_current_year() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;
  timestruct.tm_mon = 0;
  timestruct.tm_yday = 0;
  return mktime(&timestruct);
}

time_t get_last_month() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;
  timestruct.tm_mon--;

  return mktime(&timestruct);
}

time_t get_last_quarter() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;

  // Calculate the current quarter
  int quarter = (timestruct.tm_mon + 1) / 3;
  if ((timestruct.tm_mon + 1) % 3 > 0) {
    quarter++;
  }

  if (quarter == 1) {
    quarter = 4;
    timestruct.tm_year--;
  } else {
    quarter--;
  }

  // We subtract 3 because the actual month is (quarter * 3) - 2, but we
  // also have to factor in that this number is indexed from 0, not 1.
  timestruct.tm_mon = (quarter * 3) - 3;
  return mktime(&timestruct);
}

time_t get_last_year() {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;
  timestruct.tm_mon = 0;
  timestruct.tm_yday = 0;
  timestruct.tm_year--;
  return mktime(&timestruct);
}

std::string format_date(const std::tm& time, const char* format) {
  std::array<char, 128> buffer{};
  const std::size_t length =
      std::strftime(buffer.data(), buffer.size(), format, &time);
  return {buffer.data(), length};
}

std::string get_short_month_name(const uint8& number) {
  time_t rawtime = 0;
  time(&rawtime);
  struct tm timestruct = *localtime(&rawtime);
  timestruct.tm_mon = number;
  return format_date(timestruct, "%b");
}

int day_of_week(int day, int month, int year) {
  // adjust months so February is the last one
  month -= 2;
  if (month < 1) {
    month += 12;
    --year;
  }

  // split by century
  const int cent = year / 100;
  year %= 100;
  return ((26 * month - 2) / 10 + day + year + year / 4 + cent / 4 - 2 * cent) %
         7;
}

int days_in_month(int month, int year) {
  if (month > 11 || month < 0 || year < 0) {
    show_bug("Bad value in DaysInMonth");
    return 0;
  }

  if (year < 200) {
    year += 1900;
  }

  switch (month) {
    case 0:   // January
    case 2:   // March
    case 4:   // May
    case 6:   // July
    case 7:   // August
    case 9:   // October
    case 11:  // December
    {
      return 31;
    }
    case 1: {
      return (is_leap_year(year) ? 29 : 28);
    }
    default:
      break;
  }

  return 30;
}

bool is_leap_year(int year) {
  if (year < 0) {
    show_bug("Bad value in IsLeapYear");
    return false;
  }

  if (year < 200) {
    year += 1900;
  }

  return static_cast<int>(year % 4 == 0 &&
                          (year % 100 != 0 || year % 400 == 0)) == 1;
}

int day_of_year(int day, int month, int year) {
  if (month > 11 || month < 0 || year < 0 || day < 0 || day > 31) {
    show_bug("Bad value in DayOfYear");
    return 0;
  }

  if (year < 200) {
    year += 1900;
  }

  constexpr std::array daysinmonth{31, 28, 31, 30, 31, 30,
                                   31, 31, 30, 31, 30, 31};

  int days = 0;
  for (const int month_days : daysinmonth | std::views::take(month)) {
    days += month_days;
  }

  if (is_leap_year(year)) {
    days++;
  }

  days += day - 1;

  return days;
}

int get_quarter_for_date(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;

  // Calculate the current quarter
  int quarter = (timestruct.tm_mon + 1) / 3;
  if ((timestruct.tm_mon + 1) % 3 > 0) {
    quarter++;
  }
  return quarter;
}

int get_quarter_month_for_date(const time_t& t) {
  struct tm timestruct = *localtime(&t);
  timestruct.tm_sec = 0;
  timestruct.tm_min = 0;
  timestruct.tm_hour = 0;
  timestruct.tm_mday = 1;

  // Calculate the current quarter
  int quarter = (timestruct.tm_mon + 1) / 3;
  if ((timestruct.tm_mon + 1) % 3 > 0) {
    quarter++;
  }

  // We subtract 3 because the actual month is (quarter * 3) - 2, but we
  // also have to factor in that this number is indexed from 0, not 1.
  return (quarter * 3) - 2;
}

}  // namespace capitalbe_app
