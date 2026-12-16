/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/widgets/alert.hpp>

#include <ctime>
#include <string>

namespace capitalbe_app {

class Locale {
 public:
  Locale();

  bool operator==(const Locale& other) const;
  bool operator!=(const Locale& other) const;

  // Appends the XML of the locale to \a out (the original wrote it to a BFile).
  void flatten(std::string& out);

  Status currency_to_string(const Fixed& amount, std::string& string);
  static Status date_to_string(time_t date, std::string& string);
  Status string_to_currency(const char* string, Fixed& amount);
  Status premultiplied_string_to_currency(const char* string, Fixed& amount);
  static Status string_to_date(const char* instring, time_t& date);
  void number_to_currency(const Fixed& number, std::string& string);

  void set_currency_symbol(const char* symbol);
  [[nodiscard]] const char* currency_symbol() const {
    return currency_symbol_.c_str();
  }

  void set_currency_symbol_prefix(const bool& value);
  [[nodiscard]] bool is_currency_symbol_prefix() const {
    return prefix_symbol_;
  }

  void set_currency_decimal_place(std::uint8_t place);
  [[nodiscard]] std::uint8_t currency_decimal_place() const {
    return currency_decimal_place_;
  }

 private:
  friend class CapitalBeParser;

  void set_defaults();

  std::string currency_symbol_;
  bool prefix_symbol_{};
  std::uint8_t currency_decimal_place_{};
};

// NewGUI port: Haiku's BNumberFormat::FormatMonetary(), which NewGUI lacks.
// \a amount in the currency of the user's locale (the C library's monetary
// data: symbol, its position, the sign and the decimal places); without one,
// as NumberFormat writes it with two decimal places and no symbol.
std::string format_monetary(double amount);

// NewGUI port: Haiku's BDateFormat::Parse() in the short style, which NewGUI
// lacks. The order of day, month and year comes from how DateFormat writes a
// known date in the short style; any non-digits separate the numbers, and a
// year of one or two digits is one of 20xx. \a date is local midnight of that
// day. Status::bad_value if \a text is no such date.
Status parse_short_date(const char* text, time_t& date);

// The alert only informs: it shows and returns at once (NewGUI's Alert::go()
// is asynchronous).
void show_alert(const char* header, const char* message,
                ngui::widgets::AlertType type = ngui::widgets::AlertType::info);
void show_bug(const char* string);
// NewGUI port: for tests and fuzz targets, which run without an application:
// \a handler receives what show_bug() reports, instead of the report file and
// the alert. nullptr restores show_bug().
using BugHandler = void (*)(const char* string);
void set_bug_handler(BugHandler handler);
void get_version_string(std::string& string);
void capitalize_each_word(std::string& string);
const char* get_currency_only_mask();
void illegal_chars_to_entities(std::string* string);

}  // namespace capitalbe_app
