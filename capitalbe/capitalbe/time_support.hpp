/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <ctime>
#include <string>

namespace capitalbe_app {

inline constexpr time_t seconds_per_day = 86400;
inline constexpr time_t seconds_per_week = 604800;
inline constexpr time_t seconds_per_year = 31557600;

time_t increment_date_by_day(const time_t& t);
time_t decrement_date_by_day(const time_t& t);

time_t increment_date_by_week(const time_t& t);
time_t increment_date_by_month(const time_t& t);
time_t decrement_date_by_month(const time_t& t);
time_t increment_date_by_quarter(const time_t& t);
time_t increment_date_by_year(const time_t& t);
time_t decrement_date_by_year(const time_t& t);

time_t get_current_date();
time_t get_current_month();
time_t get_current_quarter();
time_t get_current_year();

time_t get_last_month();
time_t get_last_quarter();
time_t get_last_year();

// strftime() into a std::string.
[[nodiscard]] std::string format_date(const std::tm& time, const char* format);

std::string get_short_month_name(const std::uint8_t& number);

int get_quarter_for_date(const time_t& t);
int get_quarter_month_for_date(const time_t& t);

bool is_leap_year(int year);
int days_in_month(int month, int year);
int day_of_week(int day, int month, int year);
int day_of_year(int day, int month, int year);

}  // namespace capitalbe_app
