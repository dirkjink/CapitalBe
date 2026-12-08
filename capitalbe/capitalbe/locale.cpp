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
#include <capitalbe/preferences.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Application.h>
#include <ngui/Catalog.h>
#include <ngui/DateFormat.h>
#include <ngui/NumberFormat.h>

#include <charconv>
#include <climits>
#include <clocale>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <vector>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef _WIN32
#include <locale.h>
#endif

using namespace ngui;

// NewGUI port: App.h's M_QUIT_NOW and MainWindow.h's kIssuesURL, without
// including the GUI's headers into the data core.
static const uint32 kQuitNowMessage = 'qnow';
static const char kIssuesURL[] =
    "https://github.com/HaikuArchives/CapitalBe/issues/";

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Locale"

Locale::Locale() { _SetDefaults(); }

Locale::~Locale() {}

bool Locale::operator!=(const Locale& other) const { return !(*this == other); }

bool Locale::operator==(const Locale& other) const {
  if (fCurrencySymbol != other.fCurrencySymbol ||
      fPrefixSymbol != other.fPrefixSymbol ||
      fCurrencyDecimalPlace != other.fCurrencyDecimalPlace) {
    return false;
  }
  return true;
}

void Locale::Flatten(std::string& out) {
  std::string str("\t<Locale>\n");
  str += "\t\t<DateFormat Value=\"ddmmyyyy\" />\n";
  str += "\t\t<CurrencySymbol Value=\"" + fCurrencySymbol + "\" />\n";
  if (!fPrefixSymbol) {
    str += "\t\t<CurrencySuffixFlag />\n";
  }
  str += "\t</Locale>\n";
  out += str;
}

status_t Locale::CurrencyToString(const Fixed& amount, std::string& string) {
  BNumberFormat numberFormatter;
  const std::string& separator = numberFormatter.DecimalSeparator();

  // Determine the formatted number as a string
  std::string num;
  if (fCurrencySymbol.empty()) {  // Using default locale
    string = FormatMonetary(amount.AsDouble());
    return B_OK;
  } else {  // Using custom locale
    num =
        fCurrencyDecimalPlace > 0
            ? numberFormatter.Format(amount.AsDouble())
            : numberFormatter.Format(static_cast<int64>(amount.IntegerPart()));
  }

  // Check if the number already has a decimal separator
  std::string::size_type separatorIndex = num.find(separator);
  if (separatorIndex == std::string::npos) {
    // No decimal separator found, append one if needed
    if (fCurrencyDecimalPlace > 0) {
      num += separator;
      for (int i = 0; i < fCurrencyDecimalPlace; ++i) {
        num += '0';
      }
    }
  } else {
    // Ensure the number has exactly fCurrencyDecimalPlace decimals
    int32 currentDecimals =
        static_cast<int32>(num.size() - (separatorIndex + separator.size()));
    if (currentDecimals < fCurrencyDecimalPlace) {
      for (int i = 0; i < fCurrencyDecimalPlace - currentDecimals; ++i) {
        num += '0';
      }
    } else if (currentDecimals > fCurrencyDecimalPlace) {
      num.resize(separatorIndex + separator.size() + fCurrencyDecimalPlace);
    }
  }

  // Append or prepend the currency symbol
  if (fPrefixSymbol) {
    num.insert(0, fCurrencySymbol);
  } else {
    num.append(fCurrencySymbol);
  }

  // Prepend a negative sign if the amount is negative
  if (amount < 0) {
    string.insert(0, "-");
  }

  // Set the final string
  string = num;
  return B_OK;
}

// NewGUI port: the largest amount StringToCurrency() accepts, in cents:
// Fixed's range (ninety trillion currency units).
static constexpr long kMaxCurrencyCents = Fixed::kMaxCents;

// NewGUI port: the leading integer of \a text as atol() reads it (spaces, a
// sign, digits; the rest is ignored, no digits give 0), but nullopt when it
// does not fit in a long, where atol()'s behavior is undefined.
static std::optional<long> LeadingInteger(const std::string& text) {
  const char* begin = text.c_str();
  const char* end = begin + text.size();
  while (begin < end && isspace(static_cast<unsigned char>(*begin))) {
    begin++;
  }
  if (begin < end && *begin == '+') {
    begin++;
  }
  long value = 0;
  const auto [stop, error] = std::from_chars(begin, end, value);
  (void)stop;
  if (error == std::errc::result_out_of_range) {
    return std::nullopt;
  }
  return error == std::errc() ? value : 0;
}

status_t Locale::StringToCurrency(const char* string, Fixed& amount) {
  // This is going to be a royal pain. We have to deal with separators (or lack
  // thereof) and the mere possibility of a cents separator. Yuck.

  if (!string) {
    return B_ERROR;
  }

  BNumberFormat numberFormatter;
  const std::string& decimalSymbol = numberFormatter.DecimalSeparator();
  const std::string& groupingSeparator = numberFormatter.GroupingSeparator();
  std::string dollars(string), cents;

  RemoveAll(dollars, groupingSeparator);
  // Remove currency symbol
  if (fCurrencySymbol.empty()) {
    // Remove currency symbol
    // https://discuss.haiku-os.org/t/parsing-a-currency-formatted-string-to-number/15077/3
    std::string format5 = FormatMonetary(5.0);
    std::string format6 = FormatMonetary(6.0);
    std::string::size_type i = 0;
    while (i < format5.size() && i < format6.size() &&
           format5[i] == format6[i]) {
      i++;
    }
    while (i > 0 && i < format5.size() && (format5[i] & 0xc0) == 0x80) {
      i--;
    }
    format5.resize(i);
    RemoveFirst(dollars, format5);

    // NewGUI port: FormatMonetary() may put the sign beside the symbol
    // ("CHF-7.00") or write parentheses: keep the sign, the digits and the
    // decimal separator.
    const bool parentheses = dollars.find('(') != std::string::npos;
    std::string kept;
    for (std::string::size_type at = 0; at < dollars.size();) {
      if (!decimalSymbol.empty() &&
          dollars.compare(at, decimalSymbol.size(), decimalSymbol) == 0) {
        kept += decimalSymbol;
        at += decimalSymbol.size();
        continue;
      }
      if (isdigit(static_cast<unsigned char>(dollars[at])) ||
          dollars[at] == '-') {
        kept += dollars[at];
      }
      at++;
    }
    if (parentheses && kept.find('-') == std::string::npos) {
      kept.insert(0, "-");
    }
    dollars = kept;
  } else {
    RemoveAll(dollars, fCurrencySymbol);
  }

  std::string::size_type index = dollars.find(decimalSymbol);
  if (index == std::string::npos) {
    // We're working with whole dollars here. :)
    cents = "00";
  } else {
    cents = dollars.substr(index + decimalSymbol.size());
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
  const std::optional<long> whole = LeadingInteger(dollars);
  const std::optional<long> fraction = LeadingInteger(cents);
  if (!whole || !fraction || *whole > kMaxCurrencyCents ||
      *whole < -kMaxCurrencyCents || *fraction > kMaxCurrencyCents ||
      *fraction < -kMaxCurrencyCents) {
    return B_ERROR;
  }

  long temp = *fraction;
  if (*whole < 0) {
    temp = -temp;
  }
  const long total = *whole * 100 + temp;
  if (total > kMaxCurrencyCents || total < -kMaxCurrencyCents) {
    return B_ERROR;
  }

  amount.SetPremultiplied(total);
  return B_OK;
}

status_t Locale::DateToString(time_t date, std::string& string) {
  BDateFormat dateFormatter;
  string = dateFormatter.Format(date, BDateFormatStyle::Short);
  return B_OK;
}

status_t Locale::StringToDate(const char* instring, time_t& date) {
  if (instring == NULL) {
    return B_BAD_VALUE;
  }

  // Use current date if parse failed
  if (ParseShortDate(instring, date) != B_OK) {
    date = time(NULL);
  }

  return B_OK;
}

// The user's monetary conventions, as std::localeconv() gives them.
struct MonetaryFormat {
  std::string symbol;
  std::string decimalPoint;
  std::string thousandsSeparator;
  std::string positiveSign;
  std::string negativeSign;
  int fractionDigits = 2;
  bool positivePrecedes = true;
  bool negativePrecedes = true;
  int positiveSeparatedBySpace = 0;
  int negativeSeparatedBySpace = 0;
  int positiveSignPosition = 1;
  int negativeSignPosition = 1;
};

static int LconvValue(char value, int unspecified) {
  return value == CHAR_MAX ? unspecified : static_cast<int>(value);
}

static MonetaryFormat ReadMonetaryFormat() {
  MonetaryFormat format;
#ifndef _WIN32
  // The categories of the environment for this thread only: setlocale()
  // would change them for the whole application.
  locale_t handle =
      newlocale(LC_MONETARY_MASK, "", static_cast<locale_t>(nullptr));
  if (handle == static_cast<locale_t>(nullptr)) {
    return format;
  }
  locale_t previous = uselocale(handle);
#endif
  if (const struct lconv* conventions = std::localeconv();
      conventions != nullptr) {
    format.symbol =
        conventions->currency_symbol ? conventions->currency_symbol : "";
    format.decimalPoint =
        conventions->mon_decimal_point ? conventions->mon_decimal_point : "";
    format.thousandsSeparator =
        conventions->mon_thousands_sep ? conventions->mon_thousands_sep : "";
    format.positiveSign =
        conventions->positive_sign ? conventions->positive_sign : "";
    format.negativeSign =
        conventions->negative_sign ? conventions->negative_sign : "";
    format.fractionDigits = LconvValue(conventions->frac_digits, 2);
    format.positivePrecedes = LconvValue(conventions->p_cs_precedes, 1) != 0;
    format.negativePrecedes = LconvValue(conventions->n_cs_precedes, 1) != 0;
    format.positiveSeparatedBySpace =
        LconvValue(conventions->p_sep_by_space, 0);
    format.negativeSeparatedBySpace =
        LconvValue(conventions->n_sep_by_space, 0);
    format.positiveSignPosition = LconvValue(conventions->p_sign_posn, 1);
    format.negativeSignPosition = LconvValue(conventions->n_sign_posn, 1);
  }
#ifndef _WIN32
  uselocale(previous);
  freelocale(handle);
#endif
  if (format.fractionDigits < 0 || format.fractionDigits > 6) {
    format.fractionDigits = 2;
  }
  return format;
}

std::string FormatMonetary(double amount) {
  static const MonetaryFormat format = ReadMonetaryFormat();
  const BNumberFormat numberFormatter;

  if (format.symbol.empty()) {
    return numberFormatter.Format(amount, 2);
  }

  const bool negative = amount < 0;
  const std::string digits =
      numberFormatter.Format(std::fabs(amount), format.fractionDigits);

  // BNumberFormat writes the numeric separators; money may have its own.
  std::string value;
  const std::string& decimal = numberFormatter.DecimalSeparator();
  const std::string& grouping = numberFormatter.GroupingSeparator();
  for (std::string::size_type i = 0; i < digits.size();) {
    if (!decimal.empty() && digits.compare(i, decimal.size(), decimal) == 0) {
      value += format.decimalPoint.empty() ? decimal : format.decimalPoint;
      i += decimal.size();
    } else if (!grouping.empty() &&
               digits.compare(i, grouping.size(), grouping) == 0) {
      value += format.thousandsSeparator;
      i += grouping.size();
    } else {
      value += digits[i++];
    }
  }

  std::string sign = negative ? format.negativeSign : format.positiveSign;
  if (negative && sign.empty()) {
    sign = "-";
  }
  const bool precedes =
      negative ? format.negativePrecedes : format.positivePrecedes;
  const int separatedBySpace = negative ? format.negativeSeparatedBySpace
                                        : format.positiveSeparatedBySpace;
  const int signPosition =
      negative ? format.negativeSignPosition : format.positiveSignPosition;

  // The symbol with the sign, if it sits next to it (C's sign positions 3, 4)
  std::string symbol = format.symbol;
  if (signPosition == 3) {
    symbol = sign + symbol;
  } else if (signPosition == 4) {
    symbol += sign;
  }

  const std::string space = separatedBySpace == 1 ? " " : "";
  std::string result =
      precedes ? symbol + space + value : value + space + symbol;
  switch (signPosition) {
    case 0:
      result = "(" + result + ")";
      break;
    case 1:
      result =
          sign + (separatedBySpace == 2 && !sign.empty() ? " " : "") + result;
      break;
    case 2:
      result += (separatedBySpace == 2 && !sign.empty() ? " " : "") + sign;
      break;
    default:
      break;
  }
  return result;
}

// The order in which the short date style writes day, month and year.
struct ShortDateOrder {
  // The index of the day, the month and the year among the numbers
  int day = 1;
  int month = 0;
  int year = 2;
};

static std::vector<std::string> DigitGroups(const char* text) {
  std::vector<std::string> groups;
  std::string group;
  for (const char* c = text; *c != '\0'; c++) {
    if (isdigit(static_cast<unsigned char>(*c))) {
      group += *c;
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

static ShortDateOrder LearnShortDateOrder() {
  // 22 November 2033 tells day (22), month (11) and year (33 or 2033) apart.
  struct tm known = {};
  known.tm_year = 2033 - 1900;
  known.tm_mon = 10;
  known.tm_mday = 22;
  known.tm_hour = 12;
  known.tm_isdst = -1;
  const time_t time = mktime(&known);

  const std::string text = BDateFormat().Format(time, BDateFormatStyle::Short);
  const std::vector<std::string> groups = DigitGroups(text.c_str());

  ShortDateOrder order;
  ShortDateOrder learned{-1, -1, -1};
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

status_t ParseShortDate(const char* text, time_t& date) {
  if (text == NULL) {
    return B_BAD_VALUE;
  }

  static const ShortDateOrder order = LearnShortDateOrder();

  const std::vector<std::string> groups = DigitGroups(text);
  if (groups.size() != 3) {
    return B_BAD_VALUE;
  }
  for (const std::string& group : groups) {
    if (group.size() > 4) {
      return B_BAD_VALUE;
    }
  }

  const int day = atoi(groups[static_cast<size_t>(order.day)].c_str());
  const int month = atoi(groups[static_cast<size_t>(order.month)].c_str());
  int year = atoi(groups[static_cast<size_t>(order.year)].c_str());
  if (groups[static_cast<size_t>(order.year)].size() <= 2) {
    year += 2000;
  }

  if (month < 1 || month > 12 || day < 1 ||
      day > DaysInMonth(month - 1, year)) {
    return B_BAD_VALUE;
  }

  struct tm timestruct = {};
  timestruct.tm_year = year - 1900;
  timestruct.tm_mon = month - 1;
  timestruct.tm_mday = day;
  timestruct.tm_isdst = -1;
  const time_t result = mktime(&timestruct);
  if (result == static_cast<time_t>(-1)) {
    return B_BAD_VALUE;
  }

  date = result;
  return B_OK;
}

void Locale::_SetDefaults() {
  fCurrencySymbol = "";
  fPrefixSymbol = true;
  fCurrencyDecimalPlace = 2;
}

void ShowAlert(const char* header, const char* message, BAlertType type) {
  auto alert = std::make_unique<BAlert>(header != NULL ? header : "",
                                        message != NULL ? message : "", "OK",
                                        "", "", BButtonWidth::AsUsual, type);
  (void)BAlert::Go(std::move(alert));
}

// NewGUI port: the version comes from the build (CAPITALBE_VERSION, the
// project's version in CMakeLists.txt) instead of the executable's version
// resource (BAppFileInfo), which has no variety (alpha, beta…).
void GetVersionString(std::string& string) {
#ifdef CAPITALBE_VERSION
  string = CAPITALBE_VERSION;
#else
  string = "unknown";
#endif
}

// This function saves typing and makes debug messages more friendly and easier
// to test
//
// NewGUI port: BAlert::Go() is asynchronous, so ShowBug() cannot wait for the
// answer before it writes the report, as the original did. It writes the
// report into UserSettingsDirectory()/CapitalBe at once and then asks: "Open
// issue tracker" opens it in the browser (the original's "Save bugreport"
// saved and then opened it), and either button quits the application, as in
// the original.
static BugHandler sBugHandler = nullptr;

void SetBugHandler(BugHandler handler) { sBugHandler = handler; }

void ShowBug(const char* string) {
  if (sBugHandler != nullptr) {
    sBugHandler(string != NULL ? string : "");
    return;
  }

  // Generate the report text
  std::string report = "CapitalBe Bug Report\n\n";

  std::string version;
  GetVersionString(version);
  report += "Version: " + version + "\n";
  report += std::string("Error: ") + (string != NULL ? string : "") + "\n";

  // Generate a text file of the bug in the settings
  std::error_code error;
  const std::filesystem::path directory = UserSettingsDirectory() / "CapitalBe";
  std::filesystem::create_directories(directory, error);
  const std::filesystem::path path =
      directory / Format("CapitalBe Bug Report %lld.txt",
                         static_cast<long long>(time(NULL)));
  {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(report.data(), static_cast<std::streamsize>(report.size()));
  }
  fprintf(stderr, "%s", report.c_str());

  std::string message = B_TRANSLATE(
      "CapitalBe has run into a bug. This shouldn't happen, but it has.\n"
      "The bug was saved to a text file for uploading to\n"
      "CapitalBe's issue tracker "
      "(https://github.com/HaikuArchives/CapitalBe/issues):\n\n");
  message += path.string();

  auto alert = std::make_unique<BAlert>(B_TRANSLATE("Agh! Bug!"), message,
                                        B_TRANSLATE("Open issue tracker"),
                                        B_TRANSLATE("Quit"));
  (void)BAlert::Go(std::move(alert), [](int32 which) {
    // Open issue tracker in browser
    if (which == 0) {
      (void)OpenUrl(kIssuesURL);
    }
    (void)AppMessenger().SendMessage(BMessage(kQuitNowMessage));
  });
}

// Code from Haiku's String.cpp
void CapitalizeEachWord(std::string& string) {
  if (CountChars(string) < 1) {
    return;
  }

  char* index = string.data();

  int32 count = 0;
  int32 length = static_cast<int32>(string.size());

  do {
    // Find the first alphabetical character...
    for (; count < length; count++) {
      // <cctype> takes an unsigned char's value: a byte of a UTF-8
      // sequence as a negative char is undefined behavior.
      const unsigned char c = static_cast<unsigned char>(index[count]);
      if (isalpha(c)) {
        // ...found! Convert it to uppercase.
        index[count] = static_cast<char>(toupper(c));
        count++;
        break;
      }
    }
    // Now find the first non-alphabetical character,
    // and meanwhile, turn to lowercase all the alphabetical ones
    for (; count < length; count++) {
      const unsigned char c = static_cast<unsigned char>(index[count]);
      if (isalpha(c)) {
        index[count] = static_cast<char>(tolower(c));
      } else {
        break;
      }
    }
  } while (count < length);
}

void Locale::SetCurrencySymbol(const char* symbol) {
  if (symbol) {
    fCurrencySymbol = symbol;
  }
}

void Locale::SetCurrencySymbolPrefix(const bool& value) {
  fPrefixSymbol = value;
}

void Locale::SetCurrencyDecimalPlace(const uint8 place) {
  fCurrencyDecimalPlace = place;
}

const char* GetCurrencyOnlyMask() {
  return "zxcvbnm/"
         "<>?asdfghjkl;':\"qwertyuiop[]\\{}|`-=~!@#%^&*()_"
         "à¡™∞ô¶•«»–≠œ∑é®†øπ‘¬å∫∂ƒ©Ωﬁ∆◊æäñ≈ç√ßñµ…÷";
}

void IllegalCharsToEntities(std::string* string) {
  if (!string) {
    return;
  }

  ReplaceAll(*string, "<", "&lt;");
  ReplaceAll(*string, ">", "&gt;");
  ReplaceAll(*string, "&", "&amp;");
  ReplaceAll(*string, "'", "&apos;");
  ReplaceAll(*string, "\"", "&quot;");
}
