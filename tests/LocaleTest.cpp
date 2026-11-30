/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "CBLocale.h"

#include <ngui/DateFormat.h>
#include <ngui/NumberFormat.h>

#include <gtest/gtest.h>

#include <cstdlib>
#include <ctime>
#include <string>


namespace {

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


void
ExpectDate(time_t date, int year, int month, int day)
{
	const struct tm timestruct = *localtime(&date);
	EXPECT_EQ(timestruct.tm_year + 1900, year);
	EXPECT_EQ(timestruct.tm_mon + 1, month);
	EXPECT_EQ(timestruct.tm_mday, day);
}


Fixed
RoundTrip(Locale& locale, const Fixed& amount)
{
	std::string text;
	EXPECT_EQ(locale.CurrencyToString(amount, text), B_OK);
	Fixed parsed;
	EXPECT_EQ(locale.StringToCurrency(text.c_str(), parsed), B_OK) << text;
	return parsed;
}

}	// namespace


// A custom symbol is put behind or in front of the number, which has the account's decimals.
TEST(LocaleTest, WritesACustomCurrencySymbol)
{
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


// A string written with a custom symbol reads back as the same amount, negative ones too.
TEST(LocaleTest, RoundTripsACustomCurrency)
{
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
TEST(LocaleTest, RoundTripsTheLocaleCurrency)
{
	Locale locale;
	EXPECT_EQ(RoundTrip(locale, Fixed(1234)), Fixed(1234));
	EXPECT_EQ(RoundTrip(locale, Fixed(-7)), Fixed(-7));
	EXPECT_NE(FormatMonetary(5.0).find('5'), std::string::npos);
}


// The short date of the user's locale parses back to the same day.
TEST(LocaleTest, ParsesTheShortDate)
{
	const ngui::BDateFormat format;
	for (const time_t date :
		{MakeDate(2026, 3, 5), MakeDate(2033, 11, 22), MakeDate(2024, 12, 31)}) {
		const std::string text = format.Format(date, ngui::BDateFormatStyle::Short);
		time_t parsed = 0;
		ASSERT_EQ(ParseShortDate(text.c_str(), parsed), B_OK) << text;
		const struct tm expected = *localtime(&date);
		ExpectDate(parsed, expected.tm_year + 1900, expected.tm_mon + 1, expected.tm_mday);

		const struct tm midnight = *localtime(&parsed);
		EXPECT_EQ(midnight.tm_hour, 0);
	}
}


// A year of two digits is one of this century.
TEST(LocaleTest, ParsesTwoDigitYears)
{
	std::string text
		= ngui::BDateFormat().Format(MakeDate(2033, 11, 22), ngui::BDateFormatStyle::Short);
	if (const auto at = text.find("2033"); at != std::string::npos)
		text.replace(at, 4, "33");
	time_t parsed = 0;
	ASSERT_EQ(ParseShortDate(text.c_str(), parsed), B_OK) << text;
	ExpectDate(parsed, 2033, 11, 22);
}


// Text that is no date is refused; StringToDate() then takes today.
TEST(LocaleTest, RefusesWhatIsNoDate)
{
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
TEST(LocaleTest, CapitalizesWordsAndEscapesXml)
{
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
