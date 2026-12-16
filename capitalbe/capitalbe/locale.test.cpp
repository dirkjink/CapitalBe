/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/port_support.hpp>

#include <gtest/gtest.h>
#include <libngui/locale/date_format.hpp>
#include <libngui/locale/number_format.hpp>

#include <cstdlib>
#include <ctime>
#include <string>

namespace capitalbe_app {

namespace {

time_t make_date(int year, int month, int day) {
  struct tm timestruct = {};
  timestruct.tm_year = year - 1900;
  timestruct.tm_mon = month - 1;
  timestruct.tm_mday = day;
  timestruct.tm_hour = 12;
  timestruct.tm_isdst = -1;
  return mktime(&timestruct);
}

void expect_date(time_t date, int year, int month, int day) {
  const struct tm timestruct = *localtime(&date);
  EXPECT_EQ(timestruct.tm_year + 1900, year);
  EXPECT_EQ(timestruct.tm_mon + 1, month);
  EXPECT_EQ(timestruct.tm_mday, day);
}

Fixed round_trip(Locale& locale, const Fixed& amount) {
  std::string text;
  EXPECT_EQ(locale.currency_to_string(amount, text), Status::ok);
  Fixed parsed;
  EXPECT_EQ(locale.string_to_currency(text.c_str(), parsed), Status::ok)
      << text;
  return parsed;
}

}  // namespace

// A custom symbol is put behind or in front of the number, which has the
// account's decimals.
TEST(LocaleTest, WritesACustomCurrencySymbol) {
  // What is tested: currency_to_string() with a custom symbol, "$" in front
  //   with the default two decimals, then "EUR" behind with no decimals.
  // Success criteria: 5 is written as "$5", the locale's decimal separator and
  //   "00"; 12.99 as "12EUR".
  // Why it matters: the user can set the currency symbol, its position and the
  //   number of decimals; every amount in the register and the reports is
  //   written this way.
  const std::string separator =
      ngui::locale::NumberFormat().decimal_separator();

  Locale locale;
  locale.set_currency_symbol("$");
  locale.set_currency_symbol_prefix(true);
  std::string text;
  locale.currency_to_string(Fixed(5), text);
  EXPECT_EQ(text, "$5" + separator + "00");

  locale.set_currency_symbol("EUR");
  locale.set_currency_symbol_prefix(false);
  locale.set_currency_decimal_place(0);
  locale.currency_to_string(Fixed(12.99), text);
  EXPECT_EQ(text, "12EUR");
}

// Amounts beyond what Fixed holds are refused instead of overflowing.
TEST(LocaleTest, RefusesAmountsBeyondItsRange) {
  // What is tested: string_to_currency() with the symbol "$" for the largest
  //   amount Fixed holds (90000000000000.00, Fixed::max_cents), positive and
  //   negative, one cent more, a run of 25 digits in the whole and in the
  //   fractional part, and the line of a QIF file the fuzz target found
  //   ("-10.71/!K4444444444444444444iosk", whose letters are ignored as
  //   before).
  // Success criteria: the largest amounts read back exactly; one cent more and
  //   the long runs of digits give Status::error; the QIF line reads as -10.71.
  // Why it matters: amounts come from typing and from imported files; a long
  //   run of digits overflowed the amount (undefined behavior), and an amount
  //   beyond Fixed's range must not silently become a different one.
  const std::string separator =
      ngui::locale::NumberFormat().decimal_separator();
  Locale locale;
  locale.set_currency_symbol("$");
  locale.set_currency_symbol_prefix(true);
  Fixed amount;

  EXPECT_EQ(locale.string_to_currency(
                ("90000000000000" + separator + "00").c_str(), amount),
            Status::ok);
  EXPECT_EQ(amount.as_fixed(), Fixed::max_cents);
  EXPECT_EQ(locale.string_to_currency(
                ("-90000000000000" + separator + "00").c_str(), amount),
            Status::ok);
  EXPECT_EQ(amount.as_fixed(), -Fixed::max_cents);

  EXPECT_EQ(locale.string_to_currency(
                ("90000000000000" + separator + "01").c_str(), amount),
            Status::error);
  EXPECT_EQ(locale.string_to_currency(
                ("-90000000000000" + separator + "01").c_str(), amount),
            Status::error);
  EXPECT_EQ(locale.string_to_currency("9999999999999999999999999", amount),
            Status::error);
  EXPECT_EQ(
      locale.string_to_currency(
          ("1" + separator + "9999999999999999999999999").c_str(), amount),
      Status::error);

  EXPECT_EQ(
      locale.string_to_currency(
          ("-10" + separator + "71/!K4444444444444444444iosk").c_str(), amount),
      Status::ok);
  EXPECT_EQ(amount, Fixed(-1071L, true));
}

// A string written with a custom symbol reads back as the same amount, negative
// ones too.
TEST(LocaleTest, RoundTripsACustomCurrency) {
  // What is tested: currency_to_string() and back with string_to_currency(),
  //   with the symbol "€" behind and then in front, for 1234.56, -12.34, 0.50
  //   and 98765.43.
  // Success criteria: both calls return Status::ok and every string reads back
  //   as the same amount.
  // Why it matters: amounts are written as text for display and read back from
  //   text when typed;
  // a round trip that lost a cent or the sign would change the ledger.
  Locale locale;
  locale.set_currency_symbol("€");
  locale.set_currency_symbol_prefix(false);
  EXPECT_EQ(round_trip(locale, Fixed(123456L, true)), Fixed(123456L, true));
  EXPECT_EQ(round_trip(locale, Fixed(-1234L, true)), Fixed(-1234L, true));
  EXPECT_EQ(round_trip(locale, Fixed(50L, true)), Fixed(50L, true));

  locale.set_currency_symbol_prefix(true);
  EXPECT_EQ(round_trip(locale, Fixed(9876543L, true)), Fixed(9876543L, true));
}

// Without a custom symbol the user's locale writes the money, and it reads back
// (whole amounts: some currencies, the yen, have no decimal places).
TEST(LocaleTest, RoundTripsTheLocaleCurrency) {
  // What is tested: the same round trip without a custom symbol, in the user's
  //   locale, for 1234 and -7 (whole amounts, as some currencies such as the
  //   yen have no decimals), and format_monetary(5.0).
  // Success criteria: both amounts read back unchanged, and format_monetary()'s
  //   text contains a 5.
  // Why it matters: without a custom symbol CapitalBe writes money as the
  //   user's locale does;
  // that text must parse back to the same amount in any locale.
  Locale locale;
  EXPECT_EQ(round_trip(locale, Fixed(1234)), Fixed(1234));
  EXPECT_EQ(round_trip(locale, Fixed(-7)), Fixed(-7));
  EXPECT_NE(format_monetary(5.0).find('5'), std::string::npos);
}

// The short date of the user's locale parses back to the same day.
TEST(LocaleTest, ParsesTheShortDate) {
  // What is tested: parse_short_date() on the short date of the user's locale
  //   for 2026-03-05, 2033-11-22 and 2024-12-31.
  // Success criteria: each parses with Status::ok to the same year, month and
  //   day, at hour 0.
  // Why it matters: dates are typed and shown in the locale's short format; a
  //   mixed-up day and month order would put transactions on the wrong date.
  const ngui::locale::DateFormat format;
  for (const time_t date : {make_date(2026, 3, 5), make_date(2033, 11, 22),
                            make_date(2024, 12, 31)}) {
    const std::string text =
        format.format(date, ngui::locale::DateFormatStyle::short_form);
    time_t parsed = 0;
    ASSERT_EQ(parse_short_date(text.c_str(), parsed), Status::ok) << text;
    const struct tm expected = *localtime(&date);
    expect_date(parsed, expected.tm_year + 1900, expected.tm_mon + 1,
                expected.tm_mday);

    const struct tm midnight = *localtime(&parsed);
    EXPECT_EQ(midnight.tm_hour, 0);
  }
}

// A year of two digits is one of this century.
TEST(LocaleTest, ParsesTwoDigitYears) {
  // What is tested: parse_short_date() on the locale's short date of 2033-11-22
  //   with the year shortened to "33".
  // Success criteria: it returns Status::ok and gives 2033-11-22.
  // Why it matters: users type short years; "33" must mean 2033, not 1933.
  std::string text = ngui::locale::DateFormat().format(
      make_date(2033, 11, 22), ngui::locale::DateFormatStyle::short_form);
  if (const auto at = text.find("2033"); at != std::string::npos) {
    text.replace(at, 4, "33");
  }
  time_t parsed = 0;
  ASSERT_EQ(parse_short_date(text.c_str(), parsed), Status::ok) << text;
  expect_date(parsed, 2033, 11, 22);
}

// Text that is no date is refused; string_to_date() then takes today.
TEST(LocaleTest, RefusesWhatIsNoDate) {
  // What is tested: parse_short_date() on "tomorrow", "31/31/31" and nullptr,
  //   and Locale::string_to_date() on "not a date".
  // Success criteria: parse_short_date() fails for all three; string_to_date()
  //   returns Status::ok with a date within 5 seconds of now.
  // Why it matters: a typo in a date field must not become a nonsense date; the
  //   date fields and the transaction data rely on the fallback to today.
  time_t parsed = 0;
  EXPECT_NE(parse_short_date("tomorrow", parsed), Status::ok);
  EXPECT_NE(parse_short_date("31/31/31", parsed), Status::ok);
  EXPECT_NE(parse_short_date(nullptr, parsed), Status::ok);

  time_t date = 0;
  EXPECT_EQ(Locale::string_to_date("not a date", date), Status::ok);
  EXPECT_LE(std::abs(static_cast<long long>(date - time(nullptr))), 5LL);
}

// The helpers for strings do what BString did for them.
TEST(LocaleTest, CapitalizesWordsAndEscapesXml) {
  // What is tested: the string helpers that replace BString in the port,
  //   capitalize_each_word() on "hello wIDE world", illegal_chars_to_entities()
  //   on a"b'c, and get_version_string().
  // Success criteria: the results are "Hello Wide World" and "a&quot;b&apos;c",
  //   and the version is not empty.
  // Why it matters: illegal_chars_to_entities() keeps the XML that Category
  //   writes well-formed, and the version goes into every bug report.
  std::string words = "hello wIDE world";
  capitalize_each_word(words);
  EXPECT_EQ(words, "Hello Wide World");

  std::string xml = "a\"b'c";
  illegal_chars_to_entities(&xml);
  EXPECT_EQ(xml, "a&quot;b&apos;c");

  std::string version;
  get_version_string(version);
  EXPECT_FALSE(version.empty());
}

}  // namespace capitalbe_app
