/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/cb_locale.hpp>

#include <capitalbe/fixed.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/Alert.hpp>
#include <libngui/Application.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/DateFormat.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/Message.hpp>
#include <libngui/NumberFormat.hpp>

#include <cctype>
#include <charconv>
#include <climits>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#ifndef _WIN32
// POSIX declares newlocale(), uselocale() and freelocale() in <locale.h>;
// <clocale> is only C's part of it.
#include <locale.h>  // NOLINT(modernize-deprecated-headers)
#endif

using namespace ngui;

namespace capitalbe_app {

namespace {

// NewGUI port: MainWindow.h's issues_url, without including the GUI's
// headers into the data core.
constexpr const char* issues_url =
    "https://github.com/HaikuArchives/CapitalBe/issues/";

}  // namespace

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "Locale"

Locale::Locale() { set_defaults(); }

bool Locale::operator!=(const Locale& other) const { return !(*this == other); }

bool Locale::operator==(const Locale& other) const {
  return currency_symbol_ == other.currency_symbol_ &&
         prefix_symbol_ == other.prefix_symbol_ &&
         currency_decimal_place_ == other.currency_decimal_place_;
}

void Locale::flatten(std::string& out) {
  std::string str("\t<Locale>\n");
  str += "\t\t<DateFormat Value=\"ddmmyyyy\" />\n";
  str += "\t\t<CurrencySymbol Value=\"" + currency_symbol_ + "\" />\n";
  if (!prefix_symbol_) {
    str += "\t\t<CurrencySuffixFlag />\n";
  }
  str += "\t</Locale>\n";
  out += str;
}

Status Locale::currency_to_string(const Fixed& amount, std::string& string) {
  const BNumberFormat number_formatter;
  const std::string& separator = number_formatter.DecimalSeparator();

  // Determine the formatted number as a string
  std::string num;
  if (currency_symbol_.empty()) {  // Using default locale
    string = format_monetary(amount.as_double());
    return Status::ok;
  }  // Using custom locale
  num = currency_decimal_place_ > 0
            ? number_formatter.Format(amount.as_double())
            : number_formatter.Format(amount.integer_part());

  // Check if the number already has a decimal separator
  const std::string::size_type separator_index = num.find(separator);
  if (separator_index == std::string::npos) {
    // No decimal separator found, append one if needed
    if (currency_decimal_place_ > 0) {
      num += separator;
      for (int i = 0; std::cmp_less(i, currency_decimal_place_); ++i) {
        num += '0';
      }
    }
  } else {
    // Ensure the number has exactly currency_decimal_place_ decimals
    const auto current_decimals =
        static_cast<int32>(num.size() - (separator_index + separator.size()));
    if (std::cmp_less(current_decimals, currency_decimal_place_)) {
      for (int i = 0; i < currency_decimal_place_ - current_decimals; ++i) {
        num += '0';
      }
    } else if (std::cmp_greater(current_decimals, currency_decimal_place_)) {
      num.resize(separator_index + separator.size() + currency_decimal_place_);
    }
  }

  // Append or prepend the currency symbol
  if (prefix_symbol_) {
    num.insert(0, currency_symbol_);
  } else {
    num.append(currency_symbol_);
  }

  // Prepend a negative sign if the amount is negative
  if (amount < 0) {
    string.insert(0, "-");
  }

  // Set the final string
  string = num;
  return Status::ok;
}

namespace {

// NewGUI port: the largest amount string_to_currency() accepts, in cents:
// Fixed's range (ninety trillion currency units).
constexpr long max_currency_cents = Fixed::max_cents;

// NewGUI port: the leading integer of \a text as atol() reads it (spaces, a
// sign, digits; the rest is ignored, no digits give 0), but nullopt when it
// does not fit in a long, where atol()'s behavior is undefined.
std::optional<long> leading_integer(std::string_view text) {
  while (!text.empty() &&
         (isspace(static_cast<unsigned char>(text.front())) != 0)) {
    text.remove_prefix(1);
  }
  if (!text.empty() && text.front() == '+') {
    text.remove_prefix(1);
  }
  long value = 0;
  const std::from_chars_result result = std::from_chars(
      std::to_address(text.begin()), std::to_address(text.end()), value);
  if (result.ec == std::errc::result_out_of_range) {
    return std::nullopt;
  }
  return result.ec == std::errc() ? value : 0;
}

// What format_monetary() writes before the amount: the common start of the
// amounts 5 and 6, cut back to the start of a UTF-8 sequence.
std::string monetary_prefix() {
  std::string format5 = format_monetary(5.0);
  const std::string format6 = format_monetary(6.0);
  std::string::size_type i = 0;
  while (i < format5.size() && i < format6.size() && format5[i] == format6[i]) {
    i++;
  }
  while (i > 0 && i < format5.size() && (format5[i] & 0xc0) == 0x80) {
    i--;
  }
  format5.resize(i);
  return format5;
}

// NewGUI port: format_monetary() may put the sign beside the symbol
// ("CHF-7.00") or write parentheses: keep the sign, the digits and the
// decimal separator.
std::string sign_digits_and_decimal(const std::string& dollars,
                                    const std::string& decimal_symbol) {
  const bool parentheses = dollars.find('(') != std::string::npos;
  std::string kept;
  for (std::string::size_type at = 0; at < dollars.size();) {
    if (!decimal_symbol.empty() &&
        dollars.compare(at, decimal_symbol.size(), decimal_symbol) == 0) {
      kept += decimal_symbol;
      at += decimal_symbol.size();
      continue;
    }
    if ((isdigit(static_cast<unsigned char>(dollars[at])) != 0) ||
        dollars[at] == '-') {
      kept += dollars[at];
    }
    at++;
  }
  if (parentheses && kept.find('-') == std::string::npos) {
    kept.insert(0, "-");
  }
  return kept;
}

}  // namespace

Status Locale::string_to_currency(const char* string, Fixed& amount) {
  // This is going to be a royal pain. We have to deal with separators (or lack
  // thereof) and the mere possibility of a cents separator. Yuck.

  if (string == nullptr) {
    return Status::error;
  }

  const BNumberFormat number_formatter;
  const std::string& decimal_symbol = number_formatter.DecimalSeparator();
  const std::string& grouping_separator = number_formatter.GroupingSeparator();
  std::string dollars(string);
  std::string cents;

  remove_all(dollars, grouping_separator);
  // Remove currency symbol
  if (currency_symbol_.empty()) {
    // Remove currency symbol
    // https://discuss.haiku-os.org/t/parsing-a-currency-formatted-string-to-number/15077/3
    remove_first(dollars, monetary_prefix());
    dollars = sign_digits_and_decimal(dollars, decimal_symbol);
  } else {
    remove_all(dollars, currency_symbol_);
  }

  const std::string::size_type index = dollars.find(decimal_symbol);
  if (index == std::string::npos) {
    // We're working with whole dollars here. :)
    cents = "00";
  } else {
    cents = dollars.substr(index + decimal_symbol.size());
    dollars.resize(index);
    if (dollars == "-0") {
      cents.insert(0, "-");
    }
  }

  // NewGUI port: atol() without a range check let a long run of digits (a
  // QIF file, found by import.fuzz.cpp) overflow the amount;
  // an amount beyond Fixed's range is refused, not saturated. The parts
  // are checked first, so that their sum cannot overflow a long, then the
  // sum against what Fixed holds.
  const std::optional<long> whole = leading_integer(dollars);
  const std::optional<long> fraction = leading_integer(cents);
  if (!whole || !fraction || *whole > max_currency_cents ||
      *whole < -max_currency_cents || *fraction > max_currency_cents ||
      *fraction < -max_currency_cents) {
    return Status::error;
  }

  long temp = *fraction;
  if (*whole < 0) {
    temp = -temp;
  }
  const long total = (*whole * 100) + temp;
  if (total > max_currency_cents || total < -max_currency_cents) {
    return Status::error;
  }

  amount.set_premultiplied(total);
  return Status::ok;
}

Status Locale::date_to_string(time_t date, std::string& string) {
  const BDateFormat date_formatter;
  string = date_formatter.Format(date, BDateFormatStyle::Short);
  return Status::ok;
}

Status Locale::string_to_date(const char* instring, time_t& date) {
  if (instring == nullptr) {
    return Status::bad_value;
  }

  // Use current date if parse failed
  if (parse_short_date(instring, date) != Status::ok) {
    date = time(nullptr);
  }

  return Status::ok;
}

// The user's monetary conventions, as std::localeconv() gives them.
struct MonetaryFormat {
  std::string symbol;
  std::string decimal_point;
  std::string thousands_separator;
  std::string positive_sign;
  std::string negative_sign;
  int fraction_digits = 2;
  bool positive_precedes = true;
  bool negative_precedes = true;
  int positive_separated_by_space = 0;
  int negative_separated_by_space = 0;
  int positive_sign_position = 1;
  int negative_sign_position = 1;
};

namespace {

int lconv_value(char value, int unspecified) {
  return value == CHAR_MAX ? unspecified : static_cast<int>(value);
}

MonetaryFormat read_monetary_format() {
  MonetaryFormat format;
#ifndef _WIN32
  // The categories of the environment for this thread only: setlocale()
  // would change them for the whole application.
  // locale_t comes from glibc's internal <bits/types/locale_t.h>, which
  // <locale.h> includes.
  // NOLINTNEXTLINE(misc-include-cleaner)
  locale_t handle =
      newlocale(LC_MONETARY_MASK, "", static_cast<locale_t>(nullptr));
  if (handle == static_cast<locale_t>(nullptr)) {
    return format;
  }
  locale_t previous = uselocale(handle);
#endif
  if (const struct lconv* conventions = std::localeconv();
      conventions != nullptr) {
    format.symbol = (conventions->currency_symbol != nullptr)
                        ? conventions->currency_symbol
                        : "";
    format.decimal_point = (conventions->mon_decimal_point != nullptr)
                               ? conventions->mon_decimal_point
                               : "";
    format.thousands_separator = (conventions->mon_thousands_sep != nullptr)
                                     ? conventions->mon_thousands_sep
                                     : "";
    format.positive_sign = (conventions->positive_sign != nullptr)
                               ? conventions->positive_sign
                               : "";
    format.negative_sign = (conventions->negative_sign != nullptr)
                               ? conventions->negative_sign
                               : "";
    format.fraction_digits = lconv_value(conventions->frac_digits, 2);
    format.positive_precedes = lconv_value(conventions->p_cs_precedes, 1) != 0;
    format.negative_precedes = lconv_value(conventions->n_cs_precedes, 1) != 0;
    format.positive_separated_by_space =
        lconv_value(conventions->p_sep_by_space, 0);
    format.negative_separated_by_space =
        lconv_value(conventions->n_sep_by_space, 0);
    format.positive_sign_position = lconv_value(conventions->p_sign_posn, 1);
    format.negative_sign_position = lconv_value(conventions->n_sign_posn, 1);
  }
#ifndef _WIN32
  uselocale(previous);
  freelocale(handle);
#endif
  if (format.fraction_digits < 0 || format.fraction_digits > 6) {
    format.fraction_digits = 2;
  }
  return format;
}

// \a digits as BNumberFormat writes them, with the separators of money.
std::string with_monetary_separators(const std::string& digits,
                                     const MonetaryFormat& format,
                                     const BNumberFormat& number_formatter) {
  // BNumberFormat writes the numeric separators; money may have its own.
  std::string value;
  const std::string& decimal = number_formatter.DecimalSeparator();
  const std::string& grouping = number_formatter.GroupingSeparator();
  for (std::string::size_type i = 0; i < digits.size();) {
    if (!decimal.empty() && digits.compare(i, decimal.size(), decimal) == 0) {
      value += format.decimal_point.empty() ? decimal : format.decimal_point;
      i += decimal.size();
    } else if (!grouping.empty() &&
               digits.compare(i, grouping.size(), grouping) == 0) {
      value += format.thousands_separator;
      i += grouping.size();
    } else {
      value += digits[i++];
    }
  }
  return value;
}

// \a amount with \a sign or parentheses where C's sign positions 0, 1 and 2
// put them; the other positions leave it as it is.
std::string with_sign(const std::string& amount, const std::string& sign,
                      int sign_position, int separated_by_space) {
  std::string result = amount;
  switch (sign_position) {
    case 0:
      result = "(" + result + ")";
      break;
    case 1:
      result =
          sign + (separated_by_space == 2 && !sign.empty() ? " " : "") + result;
      break;
    case 2:
      result += (separated_by_space == 2 && !sign.empty() ? " " : "") + sign;
      break;
    default:
      break;
  }
  return result;
}

}  // namespace

std::string format_monetary(double amount) {
  static const MonetaryFormat format = read_monetary_format();
  const BNumberFormat number_formatter;

  if (format.symbol.empty()) {
    return number_formatter.Format(amount, 2);
  }

  const bool negative = amount < 0;
  const std::string digits =
      number_formatter.Format(std::fabs(amount), format.fraction_digits);

  const std::string value =
      with_monetary_separators(digits, format, number_formatter);

  std::string sign = negative ? format.negative_sign : format.positive_sign;
  if (negative && sign.empty()) {
    sign = "-";
  }
  const bool precedes =
      negative ? format.negative_precedes : format.positive_precedes;
  const int separated_by_space = negative ? format.negative_separated_by_space
                                          : format.positive_separated_by_space;
  const int sign_position =
      negative ? format.negative_sign_position : format.positive_sign_position;

  // The symbol with the sign, if it sits next to it (C's sign positions 3, 4)
  std::string symbol = format.symbol;
  if (sign_position == 3) {
    symbol = sign + symbol;
  } else if (sign_position == 4) {
    symbol += sign;
  }

  const std::string space = separated_by_space == 1 ? " " : "";
  const std::string result =
      precedes ? symbol + space + value : value + space + symbol;
  return with_sign(result, sign, sign_position, separated_by_space);
}

// The order in which the short date style writes day, month and year.
struct ShortDateOrder {
  // The index of the day, the month and the year among the numbers
  int day = 1;
  int month = 0;
  int year = 2;
};

namespace {

std::vector<std::string> digit_groups(const char* text) {
  std::vector<std::string> groups;
  std::string group;
  for (const char c : std::string_view(text)) {
    if (isdigit(static_cast<unsigned char>(c)) != 0) {
      group += c;
    } else if (!group.empty()) {
      groups.push_back(group);
      group.clear();
    }
  }
  if (!group.empty()) {
    groups.push_back(group);
  }
  return groups;
}

ShortDateOrder learn_short_date_order() {
  // 22 November 2033 tells day (22), month (11) and year (33 or 2033) apart.
  struct tm known = {};
  known.tm_year = 2033 - 1900;
  known.tm_mon = 10;
  known.tm_mday = 22;
  known.tm_hour = 12;
  known.tm_isdst = -1;
  const time_t time = mktime(&known);

  const std::string text = BDateFormat().Format(time, BDateFormatStyle::Short);
  const std::vector<std::string> groups = digit_groups(text.c_str());

  ShortDateOrder order;
  ShortDateOrder learned{.day = -1, .month = -1, .year = -1};
  for (size_t i = 0; i < groups.size(); i++) {
    const int value = atoi(groups[i].c_str());
    if (value == 22) {
      learned.day = static_cast<int>(i);
    } else if (value == 11) {
      learned.month = static_cast<int>(i);
    } else if (value == 33 || value == 2033) {
      learned.year = static_cast<int>(i);
    }
  }
  if (groups.size() == 3 && learned.day >= 0 && learned.month >= 0 &&
      learned.year >= 0) {
    order = learned;
  }
  return order;
}

}  // namespace

Status parse_short_date(const char* text, time_t& date) {
  if (text == nullptr) {
    return Status::bad_value;
  }

  static const ShortDateOrder order = learn_short_date_order();

  const std::vector<std::string> groups = digit_groups(text);
  if (groups.size() != 3) {
    return Status::bad_value;
  }
  for (const std::string& group : groups) {
    if (group.size() > 4) {
      return Status::bad_value;
    }
  }

  const int day = atoi(groups[static_cast<size_t>(order.day)].c_str());
  const int month = atoi(groups[static_cast<size_t>(order.month)].c_str());
  int year = atoi(groups[static_cast<size_t>(order.year)].c_str());
  if (groups[static_cast<size_t>(order.year)].size() <= 2) {
    year += 2000;
  }

  if (month < 1 || month > 12 || day < 1 ||
      day > days_in_month(month - 1, year)) {
    return Status::bad_value;
  }

  struct tm timestruct = {};
  timestruct.tm_year = year - 1900;
  timestruct.tm_mon = month - 1;
  timestruct.tm_mday = day;
  timestruct.tm_isdst = -1;
  const time_t result = mktime(&timestruct);
  if (result == static_cast<time_t>(-1)) {
    return Status::bad_value;
  }

  date = result;
  return Status::ok;
}

void Locale::set_defaults() {
  currency_symbol_ = "";
  prefix_symbol_ = true;
  currency_decimal_place_ = 2;
}

void show_alert(const char* header, const char* message, BAlertType type) {
  auto alert = std::make_unique<BAlert>(header != nullptr ? header : "",
                                        message != nullptr ? message : "", "OK",
                                        "", "", BButtonWidth::AsUsual, type);
  std::ignore = BAlert::Go(std::move(alert));
}

// NewGUI port: the version comes from the build (CAPITALBE_VERSION, the
// project's version in CMakeLists.txt) instead of the executable's version
// resource (BAppFileInfo), which has no variety (alpha, beta…).
void get_version_string(std::string& string) {
#ifdef CAPITALBE_VERSION
  string = CAPITALBE_VERSION;
#else
  string = "unknown";
#endif
}

namespace {

// This function saves typing and makes debug messages more friendly and easier
// to test
//
// NewGUI port: BAlert::Go() is asynchronous, so ShowBug() cannot wait for the
// answer before it writes the report, as the original did. It writes the
// report into user_settings_directory()/CapitalBe at once and then asks: "Open
// issue tracker" opens it in the browser (the original's "Save bugreport"
// saved and then opened it), and either button quits the application, as in
// the original.
BugHandler& bug_handler() {
  static BugHandler handler = nullptr;
  return handler;
}

}  // namespace

void set_bug_handler(BugHandler handler) { bug_handler() = handler; }

void show_bug(const char* string) {
  if (bug_handler() != nullptr) {
    bug_handler()(string != nullptr ? string : "");
    return;
  }

  // Generate the report text
  std::string report = "CapitalBe Bug Report\n\n";

  std::string version;
  get_version_string(version);
  report += "Version: " + version + "\n";
  report += std::string("Error: ") + (string != nullptr ? string : "") + "\n";

  // Generate a text file of the bug in the settings
  std::error_code error;
  const std::filesystem::path directory =
      user_settings_directory() / "CapitalBe";
  std::filesystem::create_directories(directory, error);
  const std::filesystem::path path =
      directory / std::format("CapitalBe Bug Report {}.txt", time(nullptr));
  {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(report.data(), static_cast<std::streamsize>(report.size()));
  }
  std::cerr << report;

  std::string message = B_TRANSLATE(
      "CapitalBe has run into a bug. This shouldn't happen, but it has.\n"
      "The bug was saved to a text file for uploading to\n"
      "CapitalBe's issue tracker "
      "(https://github.com/HaikuArchives/CapitalBe/issues):\n\n");
  message += path.string();

  auto alert = std::make_unique<BAlert>(B_TRANSLATE("Agh! Bug!"), message,
                                        B_TRANSLATE("Open issue tracker"),
                                        B_TRANSLATE("Quit"));
  std::ignore = BAlert::Go(std::move(alert), [](int32 which) {
    // Open issue tracker in browser
    if (which == 0) {
      std::ignore = open_url(issues_url);
    }
    std::ignore = AppMessenger().SendMessage(BMessage(m_quit_now));
  });
}

// Code from Haiku's String.cpp
void capitalize_each_word(std::string& string) {
  if (count_chars(string) < 1) {
    return;
  }

  std::size_t count = 0;
  const std::size_t length = string.size();

  while (count < length) {
    // Find the first alphabetical character...
    for (; count < length; count++) {
      // <cctype> takes an unsigned char's value: a byte of a UTF-8
      // sequence as a negative char is undefined behavior.
      const auto c = static_cast<unsigned char>(string[count]);
      if (isalpha(c) != 0) {
        // ...found! Convert it to uppercase.
        string[count] = static_cast<char>(toupper(c));
        count++;
        break;
      }
    }
    // Now find the first non-alphabetical character,
    // and meanwhile, turn to lowercase all the alphabetical ones
    for (; count < length; count++) {
      const auto c = static_cast<unsigned char>(string[count]);
      if (isalpha(c) != 0) {
        string[count] = static_cast<char>(tolower(c));
      } else {
        break;
      }
    }
  }
}

void Locale::set_currency_symbol(const char* symbol) {
  if (symbol != nullptr) {
    currency_symbol_ = symbol;
  }
}

void Locale::set_currency_symbol_prefix(const bool& value) {
  prefix_symbol_ = value;
}

void Locale::set_currency_decimal_place(const uint8 place) {
  currency_decimal_place_ = place;
}

const char* get_currency_only_mask() {
  return "zxcvbnm/"
         "<>?asdfghjkl;':\"qwertyuiop[]\\{}|`-=~!@#%^&*()_"
         "à¡™∞ô¶•«»–≠œ∑é®†øπ‘¬å∫∂ƒ©Ωﬁ∆◊æäñ≈ç√ßñµ…÷";
}

void illegal_chars_to_entities(std::string* string) {
  if (string == nullptr) {
    return;
  }

  replace_all(*string, "<", "&lt;");
  replace_all(*string, ">", "&gt;");
  replace_all(*string, "&", "&amp;");
  replace_all(*string, "'", "&apos;");
  replace_all(*string, "\"", "&quot;");
}

}  // namespace capitalbe_app
