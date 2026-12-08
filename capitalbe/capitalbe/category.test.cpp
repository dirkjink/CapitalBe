/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/category.hpp>

#include <gtest/gtest.h>

#include <string>

// A category holds names with amounts and memos; outside the list there is
// nothing.
TEST(CategoryTest, HoldsNamesAmountsAndMemos) {
  // What is tested: a Category made with one entry ("Food", 12.50, memo
  //   "Lunch"), read at index 0 and at indices outside its list (1, -1, 5).
  // Success criteria: it has one entry with that name, amount and memo;
  //   NameAt(1) and MemoAt(-1) give nullptr and AmountAt(5) gives 0.
  // Why it matters: a Category holds the category lines of a transaction; a
  //   read outside the list must give nothing instead of reading past it.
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
TEST(CategoryTest, AddsAndRemovesItems) {
  // What is tested: AddItem(), HasItem() and RemoveItem() on a Category created
  //   with an empty name.
  // Success criteria: adding "Rent" replaces the empty first entry (one entry),
  //   "Power" is added as a second, a nullptr name is refused; HasItem() finds
  //   "Power" but not "Water"; removing "Rent" by name and index 0 succeeds,
  //   index 3 fails, and no entry is left.
  // Why it matters: editing a split transaction adds and removes category
  //   lines; an empty placeholder must not stay behind as a nameless category,
  //   and a bad index must remove nothing.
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
TEST(CategoryTest, SortsByName) {
  // What is tested: Sort() on a Category with Travel 3, Books 1 and Garden 2.
  // Success criteria: the order is Books, Garden, Travel, and Travel still has
  //   the amount 3.
  // Why it matters: sorting must move each amount with its name, otherwise
  //   money would end up in the wrong category.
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
TEST(CategoryTest, CopiesItsEntries) {
  // What is tested: the copy constructor and the assignment of a Category with
  //   the entries A 1 and B 2, followed by changes to the copies.
  // Success criteria: renaming the copy's first entry leaves the original's
  //   "A"; the assigned copy has 2 entries, 0 after MakeEmpty(), while the
  //   original keeps 2.
  // Why it matters: transaction data, with its categories, is copied between
  //   the register, the edit windows and the database; a shallow copy would let
  //   editing one transaction change or empty another.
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
TEST(CategoryTest, FlattensToXml) {
  // What is tested: Flatten() of a Category with the entry "Fun & Games", 1.50.
  // Success criteria: the XML contains <Category> and Amount="150", and the
  //   name does not appear with a raw "&".
  // Why it matters: a category name with a markup character must not break the
  //   XML, and the amount is written as exact cents rather than a rounded
  //   decimal.
  Category category("Fun & Games", Fixed(1.5));
  std::string xml;
  category.Flatten(xml);
  EXPECT_NE(xml.find("<Category>"), std::string::npos);
  EXPECT_NE(xml.find("Amount=\"150\""), std::string::npos);
  EXPECT_EQ(xml.find("Fun & Games"), std::string::npos);
}
