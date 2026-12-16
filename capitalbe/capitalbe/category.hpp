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

  void set_name_at(const std::int32_t& index, const char* string);
  void set_amount_at(const std::int32_t& index, const Fixed& fixed);
  void set_memo_at(const std::int32_t& index, const char* string);

  [[nodiscard]] const char* name_at(const std::int32_t& index) const;
  [[nodiscard]] const char* memo_at(const std::int32_t& index) const;
  [[nodiscard]] Fixed amount_at(const std::int32_t& index) const;

  bool add_item(const char* name, const Fixed& amount,
                const char* memo = nullptr);
  bool has_item(const char* name);
  bool remove_item(const char* name);
  bool remove_item(const std::int32_t& index);

  [[nodiscard]] std::int32_t count_items() const {
    return static_cast<std::int32_t>(list_.size());
  }

  // Appends the XML of the category to \a out (the original wrote it to a
  // BFile).
  void flatten(std::string& out);
  void print_to_stream() const;
  void sort();

  void make_empty();

 private:
  class CatItem {
   public:
    CatItem(const char* str = nullptr, const Fixed& fixed = 0,
            const char* str2 = nullptr)
        : string(str != nullptr ? str : ""),
          amount(fixed),
          memo(str2 != nullptr ? str2 : "") {}

    std::string string;
    Fixed amount;
    std::string memo;
  };

  [[nodiscard]] CatItem* item_at(const std::int32_t& index);
  [[nodiscard]] const CatItem* item_at(const std::int32_t& index) const;
  std::vector<CatItem> list_;
};

}  // namespace capitalbe_app
