/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "Category.h"

#include <gtest/gtest.h>

#include <string>


// A category holds names with amounts and memos; outside the list there is nothing.
TEST(CategoryTest, HoldsNamesAmountsAndMemos)
{
	Category category("Food", Fixed(12.5), "Lunch");
	ASSERT_EQ(category.CountItems(), 1);
	EXPECT_STREQ(category.NameAt(0), "Food");
	EXPECT_EQ(category.AmountAt(0), Fixed(12.5));
	EXPECT_STREQ(category.MemoAt(0), "Lunch");

	EXPECT_EQ(category.NameAt(1), nullptr);
	EXPECT_EQ(category.MemoAt(-1), nullptr);
	EXPECT_EQ(category.AmountAt(5), Fixed(0));
}


// Adding replaces an empty first entry; removing works by name and by index.
TEST(CategoryTest, AddsAndRemovesItems)
{
	Category category("");
	EXPECT_TRUE(category.AddItem("Rent", Fixed(500)));
	ASSERT_EQ(category.CountItems(), 1);
	EXPECT_STREQ(category.NameAt(0), "Rent");

	EXPECT_TRUE(category.AddItem("Power", Fixed(40), "Bill"));
	EXPECT_FALSE(category.AddItem(nullptr, Fixed(1)));
	EXPECT_EQ(category.CountItems(), 2);
	EXPECT_TRUE(category.HasItem("Power"));
	EXPECT_FALSE(category.HasItem("Water"));

	EXPECT_TRUE(category.RemoveItem("Rent"));
	EXPECT_EQ(category.CountItems(), 1);
	EXPECT_FALSE(category.RemoveItem(int32(3)));
	EXPECT_TRUE(category.RemoveItem(int32(0)));
	EXPECT_EQ(category.CountItems(), 0);
}


// Sorting orders the entries by name and keeps each amount with its name.
TEST(CategoryTest, SortsByName)
{
	Category category("Travel", Fixed(3));
	category.AddItem("Books", Fixed(1));
	category.AddItem("Garden", Fixed(2));
	category.Sort();

	ASSERT_EQ(category.CountItems(), 3);
	EXPECT_STREQ(category.NameAt(0), "Books");
	EXPECT_STREQ(category.NameAt(1), "Garden");
	EXPECT_STREQ(category.NameAt(2), "Travel");
	EXPECT_EQ(category.AmountAt(2), Fixed(3));
}


// Copies are deep: changing the copy leaves the original alone.
TEST(CategoryTest, CopiesItsEntries)
{
	Category original("A", Fixed(1));
	original.AddItem("B", Fixed(2));

	Category copy(original);
	copy.SetNameAt(0, "Z");
	EXPECT_STREQ(original.NameAt(0), "A");

	Category assigned;
	assigned = original;
	EXPECT_EQ(assigned.CountItems(), 2);
	assigned.MakeEmpty();
	EXPECT_EQ(assigned.CountItems(), 0);
	EXPECT_EQ(original.CountItems(), 2);
}


// Flatten() writes the entries as XML with their premultiplied amounts.
TEST(CategoryTest, FlattensToXml)
{
	Category category("Fun & Games", Fixed(1.5));
	std::string xml;
	category.Flatten(xml);
	EXPECT_NE(xml.find("<Category>"), std::string::npos);
	EXPECT_NE(xml.find("Amount=\"150\""), std::string::npos);
	EXPECT_EQ(xml.find("Fun & Games"), std::string::npos);
}
