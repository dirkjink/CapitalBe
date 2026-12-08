/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/fixed.hpp>

#include <algorithm>
#include <cmath>

// NewGUI port: every value goes through these, so that a Fixed stays within
// kMaxCents and no operation overflows (see Fixed.h). Found by the fuzz
// targets (*.fuzz.cpp): amounts from QIF files and ledgers overflowed.
namespace {

int64 Clamp(int64 cents) {
  return std::clamp(cents, -Fixed::kMaxCents, Fixed::kMaxCents);
}

// Truncates toward zero, as the original's casts did; NaN is 0.
int64 ClampDouble(double cents) {
  if (std::isnan(cents)) {
    return 0;
  }
  if (cents >= static_cast<double>(Fixed::kMaxCents)) {
    return Fixed::kMaxCents;
  }
  if (cents <= -static_cast<double>(Fixed::kMaxCents)) {
    return -Fixed::kMaxCents;
  }
  return static_cast<int64>(cents);
}

// Whole currency units as cents.
int64 Cents(int64 units) {
  if (units > Fixed::kMaxCents / 100) {
    return Fixed::kMaxCents;
  }
  if (units < -Fixed::kMaxCents / 100) {
    return -Fixed::kMaxCents;
  }
  return units * 100;
}

}  // namespace

Fixed::Fixed() { fValue = 0; }

Fixed::Fixed(double val) { fValue = ClampDouble(val * 100.0); }

Fixed::Fixed(int64 val, bool premult) {
  fValue = premult ? Clamp(val) : Cents(val);
}

Fixed::Fixed(int val) { fValue = Cents(val); }

float Fixed::AsFloat() const {
  return static_cast<float>(static_cast<double>(fValue) / 100.0);
}

double Fixed::AsDouble() const { return static_cast<double>(fValue) / 100.0; }

int64 Fixed::AsLong() const { return fValue / 100; }

int64 Fixed::AsFixed() const { return fValue; }

int64 Fixed::IntegerPart() const { return fValue / 100; }

double Fixed::DecimalPart() const {
  const int64 whole = fValue / 100;
  return static_cast<double>(fValue) / 100.0 - static_cast<double>(whole);
}

Fixed Fixed::AbsoluteValue() const {
  Fixed f(*this);
  if (f.IsNegative()) {
    f.Invert();
  }
  return f;
}

void Fixed::Round() {
  int64 integerpart = (fValue / 100) * 100;
  int64 decimalpart;

  decimalpart = fValue - integerpart;
  fValue -= decimalpart;
  if (fValue > 0) {
    if (decimalpart > 49) {
      fValue = Clamp(fValue + 100);
    }
  } else {
    if (decimalpart < -49) {
      fValue = Clamp(fValue - 100);
    }
  }
}

void Fixed::SetPremultiplied(int64 value) { fValue = Clamp(value); }

void Fixed::AddPremultiplied(int64 value) {
  fValue = Clamp(fValue + Clamp(value));
}

// NewGUI port: the original added here
void Fixed::SubtractPremultiplied(int64 value) {
  fValue = Clamp(fValue - Clamp(value));
}

Fixed Fixed::InvertAsCopy() const {
  Fixed f;
  f.SetPremultiplied(-fValue);
  return f;
}

void Fixed::Invert() { fValue = -fValue; }

bool Fixed::IsNegative() const { return fValue < 0; }

bool Fixed::IsPositive() const { return fValue > 0; }

bool Fixed::IsZero() const { return fValue == 0; }

bool Fixed::operator!=(const Fixed& from) const {
  return (fValue != from.fValue);
}

bool Fixed::operator==(const Fixed& from) const {
  return (fValue == from.fValue);
}

Fixed Fixed::operator+(const Fixed& from) {
  return Fixed(Clamp(fValue + from.fValue), true);
}

Fixed Fixed::operator-(const Fixed& from) {
  return Fixed(Clamp(fValue - from.fValue), true);
}

Fixed Fixed::operator+(const double& from) {
  return Fixed((double(fValue) / 100.0) + from);
}

Fixed Fixed::operator-(const double& from) {
  return Fixed((double(fValue) / 100.0) - from);
}

// NewGUI port: these four returned a copy built from the cents as whole
// units, and *= and /= worked with the factor cut to an integer and a
// divisor cut to hundredths (a divisor below 0.01 divided by zero); now they
// compute in double, truncated toward zero as before, which gives the same
// cents for the integer factors and divisors CapitalBe uses
Fixed Fixed::operator+=(const double& from) {
  fValue = Clamp(fValue + ClampDouble(from * 100.0));
  return *this;
}

Fixed Fixed::operator-=(const double& from) {
  fValue = Clamp(fValue - ClampDouble(from * 100.0));
  return *this;
}

Fixed Fixed::operator*=(const double& from) {
  fValue = ClampDouble(static_cast<double>(fValue) * from);
  return *this;
}

Fixed Fixed::operator/=(const double& from) {
  fValue = ClampDouble(static_cast<double>(fValue) / from);
  return *this;
}

bool Fixed::operator<(const int64& from) const { return fValue < Cents(from); }

bool Fixed::operator>(const int64& from) const { return fValue > Cents(from); }

bool Fixed::operator<(const Fixed& from) const { return fValue < from.fValue; }

bool Fixed::operator>(const Fixed& from) const { return fValue > from.fValue; }

bool Fixed::operator<=(const Fixed& from) const {
  return fValue <= from.fValue;
}

bool Fixed::operator>=(const Fixed& from) const {
  return fValue >= from.fValue;
}

bool Fixed::operator==(const int64& from) const {
  return fValue == Cents(from);
}

Fixed& Fixed::operator+=(const Fixed& from) {
  fValue = Clamp(fValue + from.fValue);
  return *this;
}

Fixed& Fixed::operator-=(const Fixed& from) {
  fValue = Clamp(fValue - from.fValue);
  return *this;
}

Fixed& Fixed::operator=(const int64& from) {
  fValue = Cents(from);
  return *this;
}
