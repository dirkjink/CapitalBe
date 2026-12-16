/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/port_support.hpp>

namespace capitalbe_app {

// Fixed point class accurate to 2 decimal places
//
// NewGUI port: the cents are an std::int64_t (an std::int32_t on Haiku, at most
// 21,474,836.47, beyond which sums overflowed), held within max_cents: every
// operation saturates there instead of overflowing, wherever the values come
// from (a ledger file, an import, a sum).

class Fixed {
 public:
  // ninety trillion currency units; twice it still fits in an std::int64_t
  static constexpr std::int64_t max_cents = 9'000'000'000'000'000;

  Fixed();
  Fixed(double val);
  Fixed(std::int64_t val, bool premult = false);
  Fixed(int val);

  [[nodiscard]] float as_float() const;
  [[nodiscard]] double as_double() const;
  [[nodiscard]] std::int64_t as_long() const;
  [[nodiscard]] std::int64_t as_fixed() const;
  [[nodiscard]] std::int64_t integer_part() const;
  [[nodiscard]] double decimal_part() const;
  void set_premultiplied(std::int64_t value);
  void add_premultiplied(std::int64_t value);
  void subtract_premultiplied(std::int64_t value);
  [[nodiscard]] Fixed invert_as_copy() const;
  void invert();
  [[nodiscard]] Fixed absolute_value() const;
  void round();

  [[nodiscard]] bool is_negative() const;
  [[nodiscard]] bool is_positive() const;
  [[nodiscard]] bool is_zero() const;

  Fixed operator+(const Fixed& from) const;
  Fixed operator-(const Fixed& from) const;
  bool operator<(const Fixed& from) const;
  bool operator>(const Fixed& from) const;
  bool operator<=(const Fixed& from) const;
  bool operator>=(const Fixed& from) const;
  bool operator!=(const Fixed& from) const;
  bool operator==(const Fixed& from) const;

  Fixed operator+(const double& from) const;
  Fixed operator-(const double& from) const;
  Fixed operator+=(const double& from);
  Fixed operator-=(const double& from);
  Fixed operator*=(const double& from);
  Fixed operator/=(const double& from);
  bool operator<(const std::int64_t& from) const;
  bool operator>(const std::int64_t& from) const;
  bool operator==(const std::int64_t& from) const;

  Fixed& operator+=(const Fixed& from);
  Fixed& operator-=(const Fixed& from);
  Fixed& operator=(const std::int64_t& from);

 private:
  std::int64_t value_;
};

}  // namespace capitalbe_app
