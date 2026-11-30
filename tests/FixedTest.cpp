/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "Fixed.h"

#include <gtest/gtest.h>


// Fixed keeps two decimal places in an integer.
TEST(FixedTest, KeepsTwoDecimalPlaces)
{
	const Fixed value(12.34);
	EXPECT_EQ(value.AsFixed(), 1234);
	EXPECT_EQ(value.IntegerPart(), 12);
}


// Adding and subtracting work on the premultiplied value, without rounding.
TEST(FixedTest, AddsAndSubtracts)
{
	Fixed a(10.5);
	const Fixed b(0.25);
	a += b;
	EXPECT_EQ(a.AsFixed(), 1075);
	a -= b;
	EXPECT_EQ(a.AsFixed(), 1050);
	EXPECT_TRUE(Fixed(-1).IsNegative());
}
