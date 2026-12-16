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
#include <cstdint>

namespace capitalbe_app {

// NewGUI port: every value goes through these, so that a Fixed stays within
// max_cents and no operation overflows (see Fixed.h). Found by the fuzz
// targets (*.fuzz.cpp): amounts from QIF files and ledgers overflowed.
namespace {

std::int64_t clamp(std::int64_t cents) {
  return std::clamp(cents, -Fixed::max_cents, Fixed::max_cents);
}

// Truncates toward zero, as the original's casts did; NaN is 0.
std::int64_t clamp_double(double cents) {
  if (std::isnan(cents)) {
    return 0;
  }
  if (cents >= static_cast<double>(Fixed::max_cents)) {
    return Fixed::max_cents;
  }
  if (cents <= -static_cast<double>(Fixed::max_cents)) {
    return -Fixed::max_cents;
  }
  return static_cast<std::int64_t>(cents);
}

// Whole currency units as cents.
std::int64_t cents(std::int64_t units) {
  if (units > Fixed::max_cents / 100) {
    return Fixed::max_cents;
  }
  if (units < -Fixed::max_cents / 100) {
    return -Fixed::max_cents;
  }
  return units * 100;
}

}  // namespace

Fixed::Fixed() : value_(0) {}

Fixed::Fixed(double val) : value_(clamp_double(val * 100.0)) {}

Fixed::Fixed(std::int64_t val, bool premult)
    : value_(premult ? clamp(val) : cents(val)) {}

Fixed::Fixed(int val) : value_(cents(val)) {}

float Fixed::as_float() const {
  return static_cast<float>(static_cast<double>(value_) / 100.0);
}

double Fixed::as_double() const { return static_cast<double>(value_) / 100.0; }

std::int64_t Fixed::as_long() const { return value_ / 100; }

std::int64_t Fixed::as_fixed() const { return value_; }

std::int64_t Fixed::integer_part() const { return value_ / 100; }

double Fixed::decimal_part() const {
  const std::int64_t whole = value_ / 100;
  return (static_cast<double>(value_) / 100.0) - static_cast<double>(whole);
}

Fixed Fixed::absolute_value() const {
  Fixed f(*this);
  if (f.is_negative()) {
    f.invert();
  }
  return f;
}

void Fixed::round() {
  const std::int64_t integerpart = (value_ / 100) * 100;
  std::int64_t decimalpart = 0;

  decimalpart = value_ - integerpart;
  value_ -= decimalpart;
  if (value_ > 0) {
    if (decimalpart > 49) {
      value_ = clamp(value_ + 100);
    }
  } else {
    if (decimalpart < -49) {
      value_ = clamp(value_ - 100);
    }
  }
}

void Fixed::set_premultiplied(std::int64_t value) { value_ = clamp(value); }

void Fixed::add_premultiplied(std::int64_t value) {
  value_ = clamp(value_ + clamp(value));
}

// NewGUI port: the original added here
void Fixed::subtract_premultiplied(std::int64_t value) {
  value_ = clamp(value_ - clamp(value));
}

Fixed Fixed::invert_as_copy() const {
  Fixed f;
  f.set_premultiplied(-value_);
  return f;
}

void Fixed::invert() { value_ = -value_; }

bool Fixed::is_negative() const { return value_ < 0; }

bool Fixed::is_positive() const { return value_ > 0; }

bool Fixed::is_zero() const { return value_ == 0; }

bool Fixed::operator!=(const Fixed& from) const {
  return (value_ != from.value_);
}

bool Fixed::operator==(const Fixed& from) const {
  return (value_ == from.value_);
}

Fixed Fixed::operator+(const Fixed& from) const {
  return {clamp(value_ + from.value_), true};
}

Fixed Fixed::operator-(const Fixed& from) const {
  return {clamp(value_ - from.value_), true};
}

Fixed Fixed::operator+(const double& from) const {
  return {(static_cast<double>(value_) / 100.0) + from};
}

Fixed Fixed::operator-(const double& from) const {
  return {(static_cast<double>(value_) / 100.0) - from};
}

// NewGUI port: these four returned a copy built from the cents as whole
// units, and *= and /= worked with the factor cut to an integer and a
// divisor cut to hundredths (a divisor below 0.01 divided by zero); now they
// compute in double, truncated toward zero as before, which gives the same
// cents for the integer factors and divisors CapitalBe uses
Fixed Fixed::operator+=(const double& from) {
  value_ = clamp(value_ + clamp_double(from * 100.0));
  return *this;
}

Fixed Fixed::operator-=(const double& from) {
  value_ = clamp(value_ - clamp_double(from * 100.0));
  return *this;
}

Fixed Fixed::operator*=(const double& from) {
  value_ = clamp_double(static_cast<double>(value_) * from);
  return *this;
}

Fixed Fixed::operator/=(const double& from) {
  value_ = clamp_double(static_cast<double>(value_) / from);
  return *this;
}

bool Fixed::operator<(const std::int64_t& from) const {
  return value_ < cents(from);
}

bool Fixed::operator>(const std::int64_t& from) const {
  return value_ > cents(from);
}

bool Fixed::operator<(const Fixed& from) const { return value_ < from.value_; }

bool Fixed::operator>(const Fixed& from) const { return value_ > from.value_; }

bool Fixed::operator<=(const Fixed& from) const {
  return value_ <= from.value_;
}

bool Fixed::operator>=(const Fixed& from) const {
  return value_ >= from.value_;
}

bool Fixed::operator==(const std::int64_t& from) const {
  return value_ == cents(from);
}

Fixed& Fixed::operator+=(const Fixed& from) {
  value_ = clamp(value_ + from.value_);
  return *this;
}

Fixed& Fixed::operator-=(const Fixed& from) {
  value_ = clamp(value_ - from.value_);
  return *this;
}

Fixed& Fixed::operator=(const std::int64_t& from) {
  value_ = cents(from);
  return *this;
}

}  // namespace capitalbe_app
