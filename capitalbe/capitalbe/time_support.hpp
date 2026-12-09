/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <string>

#include <time.h>

#define SECONDS_PER_DAY 86400
#define SECONDS_PER_WEEK 604800
#define SECONDS_PER_YEAR 31557600

namespace capitalbe_app {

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

std::string get_short_month_name(const uint8& number);

int get_quarter_for_date(const time_t& t);
int get_quarter_month_for_date(const time_t& t);

bool is_leap_year(int year);
int days_in_month(int month, int year);
int day_of_week(int day, int month, int year);
int day_of_year(int day, int month, int year);

}  // namespace capitalbe_app
