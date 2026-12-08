/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/cb_locale.hpp>

#include <ngui/DateFormat.h>
#include <ngui/NumberFormat.h>

#include <gtest/gtest.h>

#include <cstdlib>
#include <ctime>
#include <string>

namespace {

time_t MakeDate(int year, int month, int day) {
  struct tm timestruct = {};
  timestruct.tm_year = year - 1900;
  timestruct.tm_mon = month - 1;
  timestruct.tm_mday = day;
  timestruct.tm_hour = 12;
  timestruct.tm_isdst = -1;
  return mktime(&timestruct);
}

void ExpectDate(time_t date, int year, int month, int day) {
  const struct tm timestruct = *localtime(&date);
  EXPECT_EQ(timestruct.tm_year + 1900, year);
  EXPECT_EQ(timestruct.tm_mon + 1, month);
  EXPECT_EQ(timestruct.tm_mday, day);
}

Fixed RoundTrip(Locale& locale, const Fixed& amount) {
  std::string text;
  EXPECT_EQ(locale.CurrencyToString(amount, text), B_OK);
  Fixed parsed;
  EXPECT_EQ(locale.StringToCurrency(text.c_str(), parsed), B_OK) << text;
  return parsed;
}

}  // namespace

// A custom symbol is put behind or in front of the number, which has the
// account's decimals.
TEST(LocaleTest, WritesACustomCurrencySymbol) {
  // What is tested: CurrencyToString() with a custom symbol, "$" in front with
  //   the default two decimals, then "EUR" behind with no decimals.
  // Success criteria: 5 is written as "$5", the locale's decimal separator and
  //   "00"; 12.99 as "12EUR".
  // Why it matters: the user can set the currency symbol, its position and the
  //   number of decimals; every amount in the register and the reports is
  //   written this way.
  const std::string separator = ngui::BNumberFormat().DecimalSeparator();

  Locale locale;
  locale.SetCurrencySymbol("$");
  locale.SetCurrencySymbolPrefix(true);
  std::string text;
  locale.CurrencyToString(Fixed(5), text);
  EXPECT_EQ(text, "$5" + separator + "00");

  locale.SetCurrencySymbol("EUR");
  locale.SetCurrencySymbolPrefix(false);
  locale.SetCurrencyDecimalPlace(0);
  locale.CurrencyToString(Fixed(12.99), text);
  EXPECT_EQ(text, "12EUR");
}

// Amounts beyond what Fixed holds are refused instead of overflowing.
TEST(LocaleTest, RefusesAmountsBeyondItsRange) {
  // What is tested: StringToCurrency() with the symbol "$" for the largest
  //   amount Fixed holds (90000000000000.00, Fixed::kMaxCents), positive and
  //   negative, one cent more, a run of 25 digits in the whole and in the
  //   fractional part, and the line of a QIF file the fuzz target found
  //   ("-10.71/!K4444444444444444444iosk", whose letters are ignored as
  //   before).
  // Success criteria: the largest amounts read back exactly; one cent more and
  //   the long runs of digits give B_ERROR; the QIF line reads as -10.71.
  // Why it matters: amounts come from typing and from imported files; a long
  //   run of digits overflowed the amount (undefined behavior), and an amount
  //   beyond Fixed's range must not silently become a different one.
  const std::string separator = ngui::BNumberFormat().DecimalSeparator();
  Locale locale;
  locale.SetCurrencySymbol("$");
  locale.SetCurrencySymbolPrefix(true);
  Fixed amount;

  EXPECT_EQ(locale.StringToCurrency(
                ("90000000000000" + separator + "00").c_str(), amount),
            B_OK);
  EXPECT_EQ(amount.AsFixed(), Fixed::kMaxCents);
  EXPECT_EQ(locale.StringToCurrency(
                ("-90000000000000" + separator + "00").c_str(), amount),
            B_OK);
  EXPECT_EQ(amount.AsFixed(), -Fixed::kMaxCents);

  EXPECT_EQ(locale.StringToCurrency(
                ("90000000000000" + separator + "01").c_str(), amount),
            B_ERROR);
  EXPECT_EQ(locale.StringToCurrency(
                ("-90000000000000" + separator + "01").c_str(), amount),
            B_ERROR);
  EXPECT_EQ(locale.StringToCurrency("9999999999999999999999999", amount),
            B_ERROR);
  EXPECT_EQ(
      locale.StringToCurrency(
          ("1" + separator + "9999999999999999999999999").c_str(), amount),
      B_ERROR);

  EXPECT_EQ(
      locale.StringToCurrency(
          ("-10" + separator + "71/!K4444444444444444444iosk").c_str(), amount),
      B_OK);
  EXPECT_EQ(amount, Fixed(-1071L, true));
}

// A string written with a custom symbol reads back as the same amount, negative
// ones too.
TEST(LocaleTest, RoundTripsACustomCurrency) {
  // What is tested: CurrencyToString() and back with StringToCurrency(), with
  //   the symbol "€" behind and then in front, for 1234.56, -12.34, 0.50 and
  //   98765.43.
  // Success criteria: both calls return B_OK and every string reads back as the
  //   same amount.
  // Why it matters: amounts are written as text for display and read back from
  //   text when typed;
  // a round trip that lost a cent or the sign would change the ledger.
  Locale locale;
  locale.SetCurrencySymbol("€");
  locale.SetCurrencySymbolPrefix(false);
  EXPECT_EQ(RoundTrip(locale, Fixed(123456L, true)), Fixed(123456L, true));
  EXPECT_EQ(RoundTrip(locale, Fixed(-1234L, true)), Fixed(-1234L, true));
  EXPECT_EQ(RoundTrip(locale, Fixed(50L, true)), Fixed(50L, true));

  locale.SetCurrencySymbolPrefix(true);
  EXPECT_EQ(RoundTrip(locale, Fixed(9876543L, true)), Fixed(9876543L, true));
}

// Without a custom symbol the user's locale writes the money, and it reads back
// (whole amounts: some currencies, the yen, have no decimal places).
TEST(LocaleTest, RoundTripsTheLocaleCurrency) {
  // What is tested: the same round trip without a custom symbol, in the user's
  //   locale, for 1234 and -7 (whole amounts, as some currencies such as the
  //   yen have no decimals), and FormatMonetary(5.0).
  // Success criteria: both amounts read back unchanged, and FormatMonetary()'s
  //   text contains a 5.
  // Why it matters: without a custom symbol CapitalBe writes money as the
  //   user's locale does;
  // that text must parse back to the same amount in any locale.
  Locale locale;
  EXPECT_EQ(RoundTrip(locale, Fixed(1234)), Fixed(1234));
  EXPECT_EQ(RoundTrip(locale, Fixed(-7)), Fixed(-7));
  EXPECT_NE(FormatMonetary(5.0).find('5'), std::string::npos);
}

// The short date of the user's locale parses back to the same day.
TEST(LocaleTest, ParsesTheShortDate) {
  // What is tested: ParseShortDate() on the short date of the user's locale for
  //   2026-03-05, 2033-11-22 and 2024-12-31.
  // Success criteria: each parses with B_OK to the same year, month and day, at
  //   hour 0.
  // Why it matters: dates are typed and shown in the locale's short format; a
  //   mixed-up day and month order would put transactions on the wrong date.
  const ngui::BDateFormat format;
  for (const time_t date :
       {MakeDate(2026, 3, 5), MakeDate(2033, 11, 22), MakeDate(2024, 12, 31)}) {
    const std::string text = format.Format(date, ngui::BDateFormatStyle::Short);
    time_t parsed = 0;
    ASSERT_EQ(ParseShortDate(text.c_str(), parsed), B_OK) << text;
    const struct tm expected = *localtime(&date);
    ExpectDate(parsed, expected.tm_year + 1900, expected.tm_mon + 1,
               expected.tm_mday);

    const struct tm midnight = *localtime(&parsed);
    EXPECT_EQ(midnight.tm_hour, 0);
  }
}

// A year of two digits is one of this century.
TEST(LocaleTest, ParsesTwoDigitYears) {
  // What is tested: ParseShortDate() on the locale's short date of 2033-11-22
  //   with the year shortened to "33".
  // Success criteria: it returns B_OK and gives 2033-11-22.
  // Why it matters: users type short years; "33" must mean 2033, not 1933.
  std::string text = ngui::BDateFormat().Format(MakeDate(2033, 11, 22),
                                                ngui::BDateFormatStyle::Short);
  if (const auto at = text.find("2033"); at != std::string::npos) {
    text.replace(at, 4, "33");
  }
  time_t parsed = 0;
  ASSERT_EQ(ParseShortDate(text.c_str(), parsed), B_OK) << text;
  ExpectDate(parsed, 2033, 11, 22);
}

// Text that is no date is refused; StringToDate() then takes today.
TEST(LocaleTest, RefusesWhatIsNoDate) {
  // What is tested: ParseShortDate() on "tomorrow", "31/31/31" and nullptr, and
  //   Locale::StringToDate() on "not a date".
  // Success criteria: ParseShortDate() fails for all three; StringToDate()
  //   returns B_OK with a date within 5 seconds of now.
  // Why it matters: a typo in a date field must not become a nonsense date; the
  //   date fields and the transaction data rely on the fallback to today.
  time_t parsed = 0;
  EXPECT_NE(ParseShortDate("tomorrow", parsed), B_OK);
  EXPECT_NE(ParseShortDate("31/31/31", parsed), B_OK);
  EXPECT_NE(ParseShortDate(nullptr, parsed), B_OK);

  Locale locale;
  time_t date = 0;
  EXPECT_EQ(locale.StringToDate("not a date", date), B_OK);
  EXPECT_LE(std::abs(static_cast<long long>(date - time(NULL))), 5LL);
}

// The helpers for strings do what BString did for them.
TEST(LocaleTest, CapitalizesWordsAndEscapesXml) {
  // What is tested: the string helpers that replace BString in the port,
  //   CapitalizeEachWord() on "hello wIDE world", IllegalCharsToEntities() on
  //   a"b'c, and GetVersionString().
  // Success criteria: the results are "Hello Wide World" and "a&quot;b&apos;c",
  //   and the version is not empty.
  // Why it matters: IllegalCharsToEntities() keeps the XML that Category writes
  //   well-formed, and the version goes into every bug report.
  std::string words = "hello wIDE world";
  CapitalizeEachWord(words);
  EXPECT_EQ(words, "Hello Wide World");

  std::string xml = "a\"b'c";
  IllegalCharsToEntities(&xml);
  EXPECT_EQ(xml, "a&quot;b&apos;c");

  std::string version;
  GetVersionString(version);
  EXPECT_FALSE(version.empty());
}
