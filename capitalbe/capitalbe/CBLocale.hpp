/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *	darkwyrm (Jon Yoder)
 */
#ifndef CBLOCALE_H
#define CBLOCALE_H

#include <capitalbe/Fixed.hpp>
#include <capitalbe/PortSupport.hpp>

#include <ngui/Alert.h>

#include <string>

#include <time.h>

class Locale {
public:
	Locale();
	~Locale();

	bool operator==(const Locale& other) const;
	bool operator!=(const Locale& other) const;

	// Appends the XML of the locale to \a out (the original wrote it to a BFile).
	void Flatten(std::string& out);

	status_t CurrencyToString(const Fixed& amount, std::string& string);
	status_t DateToString(time_t date, std::string& string);
	status_t StringToCurrency(const char* string, Fixed& amount);
	status_t PremultipliedStringToCurrency(const char* string, Fixed& amount);
	status_t StringToDate(const char* instring, time_t& date);
	void NumberToCurrency(const Fixed& number, std::string& string);

	void SetCurrencySymbol(const char* symbol);
	const char* CurrencySymbol() const { return fCurrencySymbol.c_str(); }

	void SetCurrencySymbolPrefix(const bool& value);
	bool IsCurrencySymbolPrefix() const { return fPrefixSymbol; }

	void SetCurrencyDecimalPlace(const uint8 place);
	uint8 CurrencyDecimalPlace() const { return fCurrencyDecimalPlace; }

private:
	friend class CapitalBeParser;

	void _SetDefaults();

	std::string fCurrencySymbol;
	bool fPrefixSymbol;
	uint8 fCurrencyDecimalPlace;
};

// NewGUI port: Haiku's BNumberFormat::FormatMonetary(), which NewGUI lacks.
// \a amount in the currency of the user's locale (the C library's monetary
// data: symbol, its position, the sign and the decimal places); without one,
// as BNumberFormat writes it with two decimal places and no symbol.
std::string FormatMonetary(double amount);

// NewGUI port: Haiku's BDateFormat::Parse() in the short style, which NewGUI
// lacks. The order of day, month and year comes from how BDateFormat writes a
// known date in the short style; any non-digits separate the numbers, and a
// year of one or two digits is one of 20xx. \a date is local midnight of that
// day. B_BAD_VALUE if \a text is no such date.
status_t ParseShortDate(const char* text, time_t& date);

// The alert only informs: it shows and returns at once (NewGUI's BAlert::Go()
// is asynchronous).
void ShowAlert(
	const char* header, const char* message, ngui::BAlertType type = ngui::BAlertType::Info);
void ShowBug(const char* string);
// NewGUI port: for tests and fuzz targets, which run without an application:
// \a handler receives what ShowBug() reports, instead of the report file and
// the alert. nullptr restores ShowBug().
using BugHandler = void (*)(const char* string);
void SetBugHandler(BugHandler handler);
void GetVersionString(std::string& string);
void CapitalizeEachWord(std::string& string);
const char* GetCurrencyOnlyMask();
void IllegalCharsToEntities(std::string* string);

#endif	// CBLOCALE_H
