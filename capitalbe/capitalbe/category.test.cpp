/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/category.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/port_support.hpp>

#include <gtest/gtest.h>

#include <string>

namespace capitalbe_app {

// A category holds names with amounts and memos; outside the list there is
// nothing.
TEST(CategoryTest, HoldsNamesAmountsAndMemos) {
  // What is tested: a Category made with one entry ("Food", 12.50, memo
  //   "Lunch"), read at index 0 and at indices outside its list (1, -1, 5).
  // Success criteria: it has one entry with that name, amount and memo;
  //   name_at(1) and memo_at(-1) give nullptr and amount_at(5) gives 0.
  // Why it matters: a Category holds the category lines of a transaction; a
  //   read outside the list must give nothing instead of reading past it.
  const Category category("Food", Fixed(12.5), "Lunch");
  ASSERT_EQ(category.count_items(), 1);
  EXPECT_STREQ(category.name_at(0), "Food");
  EXPECT_EQ(category.amount_at(0), Fixed(12.5));
  EXPECT_STREQ(category.memo_at(0), "Lunch");

  EXPECT_EQ(category.name_at(1), nullptr);
  EXPECT_EQ(category.memo_at(-1), nullptr);
  EXPECT_EQ(category.amount_at(5), Fixed(0));
}

// Adding replaces an empty first entry; removing works by name and by index.
TEST(CategoryTest, AddsAndRemovesItems) {
  // What is tested: add_item(), has_item() and remove_item() on a Category
  //   created with an empty name.
  // Success criteria: adding "Rent" replaces the empty first entry (one entry),
  //   "Power" is added as a second, a nullptr name is refused; has_item() finds
  //   "Power" but not "Water"; removing "Rent" by name and index 0 succeeds,
  //   index 3 fails, and no entry is left.
  // Why it matters: editing a split transaction adds and removes category
  //   lines; an empty placeholder must not stay behind as a nameless category,
  //   and a bad index must remove nothing.
  Category category("");
  EXPECT_TRUE(category.add_item("Rent", Fixed(500)));
  ASSERT_EQ(category.count_items(), 1);
  EXPECT_STREQ(category.name_at(0), "Rent");

  EXPECT_TRUE(category.add_item("Power", Fixed(40), "Bill"));
  EXPECT_FALSE(category.add_item(nullptr, Fixed(1)));
  EXPECT_EQ(category.count_items(), 2);
  EXPECT_TRUE(category.has_item("Power"));
  EXPECT_FALSE(category.has_item("Water"));

  EXPECT_TRUE(category.remove_item("Rent"));
  EXPECT_EQ(category.count_items(), 1);
  EXPECT_FALSE(category.remove_item(int32(3)));
  EXPECT_TRUE(category.remove_item(int32(0)));
  EXPECT_EQ(category.count_items(), 0);
}

// Sorting orders the entries by name and keeps each amount with its name.
TEST(CategoryTest, SortsByName) {
  // What is tested: sort() on a Category with Travel 3, Books 1 and Garden 2.
  // Success criteria: the order is Books, Garden, Travel, and Travel still has
  //   the amount 3.
  // Why it matters: sorting must move each amount with its name, otherwise
  //   money would end up in the wrong category.
  Category category("Travel", Fixed(3));
  category.add_item("Books", Fixed(1));
  category.add_item("Garden", Fixed(2));
  category.sort();

  ASSERT_EQ(category.count_items(), 3);
  EXPECT_STREQ(category.name_at(0), "Books");
  EXPECT_STREQ(category.name_at(1), "Garden");
  EXPECT_STREQ(category.name_at(2), "Travel");
  EXPECT_EQ(category.amount_at(2), Fixed(3));
}

// Copies are deep: changing the copy leaves the original alone.
TEST(CategoryTest, CopiesItsEntries) {
  // What is tested: the copy constructor and the assignment of a Category with
  //   the entries A 1 and B 2, followed by changes to the copies.
  // Success criteria: renaming the copy's first entry leaves the original's
  //   "A"; the assigned copy has 2 entries, 0 after make_empty(), while the
  //   original keeps 2.
  // Why it matters: transaction data, with its categories, is copied between
  //   the register, the edit windows and the database; a shallow copy would let
  //   editing one transaction change or empty another.
  Category original("A", Fixed(1));
  original.add_item("B", Fixed(2));

  Category copy(original);
  copy.set_name_at(0, "Z");
  EXPECT_STREQ(original.name_at(0), "A");

  Category assigned;
  assigned = original;
  EXPECT_EQ(assigned.count_items(), 2);
  assigned.make_empty();
  EXPECT_EQ(assigned.count_items(), 0);
  EXPECT_EQ(original.count_items(), 2);
}

// flatten() writes the entries as XML with their premultiplied amounts.
TEST(CategoryTest, FlattensToXml) {
  // What is tested: flatten() of a Category with the entry "Fun & Games", 1.50.
  // Success criteria: the XML contains <Category> and Amount="150", and the
  //   name does not appear with a raw "&".
  // Why it matters: a category name with a markup character must not break the
  //   XML, and the amount is written as exact cents rather than a rounded
  //   decimal.
  Category category("Fun & Games", Fixed(1.5));
  std::string xml;
  category.flatten(xml);
  EXPECT_NE(xml.find("<Category>"), std::string::npos);
  EXPECT_NE(xml.find("Amount=\"150\""), std::string::npos);
  EXPECT_EQ(xml.find("Fun & Games"), std::string::npos);
}

}  // namespace capitalbe_app
