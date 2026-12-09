/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

// Fixed point class accurate to 2 decimal places
//
// NewGUI port: the cents are an int64 (an int32 on Haiku, at most
// 21,474,836.47, beyond which sums overflowed), held within max_cents: every
// operation saturates there instead of overflowing, wherever the values come
// from (a ledger file, an import, a sum).

class Fixed {
 public:
  // ninety trillion currency units; twice it still fits in an int64
  static constexpr int64 max_cents = 9'000'000'000'000'000;

  Fixed();
  Fixed(double val);
  Fixed(int64 val, bool premult = false);
  Fixed(int val);

  float as_float() const;
  double as_double() const;
  int64 as_long() const;
  int64 as_fixed() const;
  int64 integer_part() const;
  double decimal_part() const;
  void set_premultiplied(int64 value);
  void add_premultiplied(int64 value);
  void subtract_premultiplied(int64 value);
  Fixed invert_as_copy() const;
  void invert();
  Fixed absolute_value() const;
  void round();

  bool is_negative() const;
  bool is_positive() const;
  bool is_zero() const;

  Fixed operator+(const Fixed& from);
  Fixed operator-(const Fixed& from);
  bool operator<(const Fixed& from) const;
  bool operator>(const Fixed& from) const;
  bool operator<=(const Fixed& from) const;
  bool operator>=(const Fixed& from) const;
  bool operator!=(const Fixed& from) const;
  bool operator==(const Fixed& from) const;

  Fixed operator+(const double& from);
  Fixed operator-(const double& from);
  Fixed operator+=(const double& from);
  Fixed operator-=(const double& from);
  Fixed operator*=(const double& from);
  Fixed operator/=(const double& from);
  bool operator<(const int64& from) const;
  bool operator>(const int64& from) const;
  bool operator==(const int64& from) const;

  Fixed& operator+=(const Fixed& from);
  Fixed& operator-=(const Fixed& from);
  Fixed& operator=(const int64& from);

 private:
  int64 value_;
};
