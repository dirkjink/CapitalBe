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
// 21,474,836.47, beyond which sums overflowed), held within kMaxCents: every
// operation saturates there instead of overflowing, wherever the values come
// from (a ledger file, an import, a sum).

class Fixed {
 public:
  // ninety trillion currency units; twice it still fits in an int64
  static constexpr int64 kMaxCents = 9'000'000'000'000'000;

  Fixed();
  Fixed(double val);
  Fixed(int64 val, bool premult = false);
  Fixed(int val);

  float AsFloat() const;
  double AsDouble() const;
  int64 AsLong() const;
  int64 AsFixed() const;
  int64 IntegerPart() const;
  double DecimalPart() const;
  void SetPremultiplied(int64 value);
  void AddPremultiplied(int64 value);
  void SubtractPremultiplied(int64 value);
  Fixed InvertAsCopy() const;
  void Invert();
  Fixed AbsoluteValue() const;
  void Round();

  bool IsNegative() const;
  bool IsPositive() const;
  bool IsZero() const;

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
  int64 fValue;
};
