/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/fixed.hpp>

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

// Fixed keeps two decimal places in an integer.
TEST(FixedTest, KeepsTwoDecimalPlaces) {
  // What is tested: a Fixed made from the double 12.34.
  // Success criteria: its premultiplied value is 1234 and its integer part is
  //   12.
  // Why it matters: Fixed is CapitalBe's money type and keeps every amount as
  //   whole cents; a value entered as a decimal has to land on the right cent.
  const Fixed value(12.34);
  EXPECT_EQ(value.AsFixed(), 1234);
  EXPECT_EQ(value.IntegerPart(), 12);
}

// Adding and subtracting work on the premultiplied value, without rounding.
TEST(FixedTest, AddsAndSubtracts) {
  // What is tested: += and -= on Fixed (10.50 plus and then minus 0.25), and
  //   IsNegative() of -1.
  // Success criteria: 10.50 + 0.25 gives 1075 cents, subtracting 0.25 again
  //   gives 1050, and -1 reports itself as negative.
  // Why it matters: balances and split totals are sums of Fixed values; they
  //   must be exact to the cent, without the drift of floating point, and an
  //   expense must be seen as negative.
  Fixed a(10.5);
  const Fixed b(0.25);
  a += b;
  EXPECT_EQ(a.AsFixed(), 1075);
  a -= b;
  EXPECT_EQ(a.AsFixed(), 1050);
  EXPECT_TRUE(Fixed(-1).IsNegative());
}

// Amounts beyond Haiku's int32 cents are exact, and every operation stops at
// the limits.
TEST(FixedTest, KeepsLargeAmountsAndSaturates) {
  // What is tested: Fixed with 20 million and its double, the sum of two
  //   balances beyond the former int32 limit, and values at and beyond
  //   Fixed::kMaxCents from SetPremultiplied(), AddPremultiplied(), the double
  //   constructor (1e300, NaN), += of a Fixed, a division by zero and
  //   SubtractPremultiplied().
  // Success criteria: 20,000,000.00 + 20,000,000.00 is 40,000,000.00 exactly;
  //   INT64_MAX and 1e300 become kMaxCents, its negatives -kMaxCents; adding to
  //   kMaxCents stays there; NaN is 0; a division by zero gives kMaxCents for a
  //   positive value; SubtractPremultiplied(5) takes 5 cents off.
  // Why it matters: Fixed is CapitalBe's money type; with int32 cents, sums
  //   beyond 21,474,836.47 overflowed (undefined behavior, wrong balances), and
  //   amounts from ledgers and imports reached it unchecked.
  Fixed big(static_cast<int64>(20000000));
  EXPECT_EQ((big + big).AsFixed(), 4000000000LL);
  Fixed sum = big;
  sum += big;
  EXPECT_EQ(sum.AsLong(), 40000000);

  Fixed value;
  value.SetPremultiplied(INT64_MAX);
  EXPECT_EQ(value.AsFixed(), Fixed::kMaxCents);
  value.AddPremultiplied(INT64_MAX);
  EXPECT_EQ(value.AsFixed(), Fixed::kMaxCents);
  value += Fixed(1e300);
  EXPECT_EQ(value.AsFixed(), Fixed::kMaxCents);
  value.SetPremultiplied(INT64_MIN);
  EXPECT_EQ(value.AsFixed(), -Fixed::kMaxCents);
  EXPECT_EQ(Fixed(-1e300).AsFixed(), -Fixed::kMaxCents);
  EXPECT_EQ(Fixed(std::nan("")).AsFixed(), 0);

  Fixed divided(static_cast<int64>(5));
  divided /= 0.0;
  EXPECT_EQ(divided.AsFixed(), Fixed::kMaxCents);

  Fixed less(static_cast<int64>(100), true);
  less.SubtractPremultiplied(5);
  EXPECT_EQ(less.AsFixed(), 95);
}
