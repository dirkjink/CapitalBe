/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>

#include <memory>
#include <string>
#include <vector>

class Category {
 public:
  Category(const char* string = NULL, const Fixed& fixed = 0,
           const char* memo = NULL);
  Category(const Category& from);
  ~Category();

  void SetNameAt(const int32& index, const char* string);
  void SetAmountAt(const int32& index, const Fixed& fixed);
  void SetMemoAt(const int32& index, const char* string);

  const char* NameAt(const int32& index) const;
  const char* MemoAt(const int32& index) const;
  Fixed AmountAt(const int32& index) const;

  bool AddItem(const char* name, const Fixed& amount, const char* memo = NULL);
  bool HasItem(const char* name);
  bool RemoveItem(const char* name);
  bool RemoveItem(const int32& index);

  int32 CountItems() const { return static_cast<int32>(fList.size()); }

  // Appends the XML of the category to \a out (the original wrote it to a
  // BFile).
  void Flatten(std::string& out);
  void PrintToStream() const;
  void Sort();

  Category& operator=(const Category& from);
  void MakeEmpty();

 private:
  class CatItem {
   public:
    CatItem(const char* str = NULL, const Fixed& fixed = 0,
            const char* str2 = NULL) {
      string = str != NULL ? str : "";
      amount = fixed;
      memo = str2 != NULL ? str2 : "";
    }

    CatItem(const CatItem& from) {
      string = from.string;
      amount = from.amount;
      memo = from.memo;
    }

    std::string string;
    Fixed amount;
    std::string memo;
  };

  static int CompareCatItem(const CatItem* item1, const CatItem* item2);
  CatItem* _ItemAt(const int32& index) const;
  std::vector<std::unique_ptr<Category::CatItem>> fList;
};
