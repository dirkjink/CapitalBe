/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "Fixed.h"

#include <gtest/gtest.h>


// Fixed keeps two decimal places in an integer.
TEST(FixedTest, KeepsTwoDecimalPlaces)
{
	// What is tested: a Fixed made from the double 12.34.
	// Success criteria: its premultiplied value is 1234 and its integer part is 12.
	// Why it matters: Fixed is CapitalBe's money type and keeps every amount as whole cents; a
	// value entered as a decimal has to land on the right cent.
	const Fixed value(12.34);
	EXPECT_EQ(value.AsFixed(), 1234);
	EXPECT_EQ(value.IntegerPart(), 12);
}


// Adding and subtracting work on the premultiplied value, without rounding.
TEST(FixedTest, AddsAndSubtracts)
{
	// What is tested: += and -= on Fixed (10.50 plus and then minus 0.25), and IsNegative() of -1.
	// Success criteria: 10.50 + 0.25 gives 1075 cents, subtracting 0.25 again gives 1050, and -1
	// reports itself as negative.
	// Why it matters: balances and split totals are sums of Fixed values; they must be exact to the
	// cent, without the drift of floating point, and an expense must be seen as negative.
	Fixed a(10.5);
	const Fixed b(0.25);
	a += b;
	EXPECT_EQ(a.AsFixed(), 1075);
	a -= b;
	EXPECT_EQ(a.AsFixed(), 1050);
	EXPECT_TRUE(Fixed(-1).IsNegative());
}
