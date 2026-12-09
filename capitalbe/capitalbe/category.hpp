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

namespace capitalbe_app {

class Category {
 public:
  Category(const char* string = nullptr, const Fixed& fixed = 0,
           const char* memo = nullptr);
  Category(const Category& from);
  ~Category();

  void set_name_at(const int32& index, const char* string);
  void set_amount_at(const int32& index, const Fixed& fixed);
  void set_memo_at(const int32& index, const char* string);

  [[nodiscard]] const char* name_at(const int32& index) const;
  [[nodiscard]] const char* memo_at(const int32& index) const;
  [[nodiscard]] Fixed amount_at(const int32& index) const;

  bool add_item(const char* name, const Fixed& amount,
                const char* memo = nullptr);
  bool has_item(const char* name);
  bool remove_item(const char* name);
  bool remove_item(const int32& index);

  [[nodiscard]] int32 count_items() const {
    return static_cast<int32>(list_.size());
  }

  // Appends the XML of the category to \a out (the original wrote it to a
  // BFile).
  void flatten(std::string& out);
  void print_to_stream() const;
  void sort();

  Category& operator=(const Category& from);
  void make_empty();

 private:
  class CatItem {
   public:
    CatItem(const char* str = nullptr, const Fixed& fixed = 0,
            const char* str2 = nullptr)
        : string(str != nullptr ? str : ""),
          amount(fixed),
          memo(str2 != nullptr ? str2 : "") {}

    CatItem(const CatItem& from) = default;

    std::string string;
    Fixed amount;
    std::string memo;
  };

  static int compare_cat_item(const CatItem* item1, const CatItem* item2);
  [[nodiscard]] CatItem* item_at(const int32& index) const;
  std::vector<std::unique_ptr<Category::CatItem>> list_;
};

}  // namespace capitalbe_app
