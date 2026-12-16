/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/category.hpp>

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

namespace capitalbe_app {

Category::Category(const char* string, const Fixed& fixed, const char* memo) {
  if (string != nullptr) {
    list_.emplace_back(string, fixed, memo);
  }
}

// BObjectList::ItemAt(): NULL outside the list.
Category::CatItem* Category::item_at(const std::int32_t& index) {
  if (index < 0 || index >= count_items()) {
    return nullptr;
  }
  return &list_[static_cast<size_t>(index)];
}

const Category::CatItem* Category::item_at(const std::int32_t& index) const {
  if (index < 0 || index >= count_items()) {
    return nullptr;
  }
  return &list_[static_cast<size_t>(index)];
}

void Category::set_name_at(const std::int32_t& index, const char* string) {
  CatItem* item = item_at(index);

  if (item != nullptr) {
    item->string = string != nullptr ? string : "";
  }
}

void Category::set_amount_at(const std::int32_t& index, const Fixed& fixed) {
  CatItem* item = item_at(index);

  if (item != nullptr) {
    item->amount = fixed;
  }
}

void Category::set_memo_at(const std::int32_t& index, const char* string) {
  CatItem* item = item_at(index);

  if (item != nullptr) {
    item->memo = string != nullptr ? string : "";
  }
}

const char* Category::name_at(const std::int32_t& index) const {
  const CatItem* item = item_at(index);

  return (item != nullptr) ? item->string.c_str() : nullptr;
}

Fixed Category::amount_at(const std::int32_t& index) const {
  const CatItem* item = item_at(index);

  return (item != nullptr) ? item->amount : Fixed(0);
}

const char* Category::memo_at(const std::int32_t& index) const {
  const CatItem* item = item_at(index);

  return (item != nullptr) ? item->memo.c_str() : nullptr;
}

bool Category::add_item(const char* name, const Fixed& amount,
                        const char* memo) {
  if (name == nullptr) {
    return false;
  }

  CatItem* item = item_at(0);
  if (item != nullptr) {
    if (count_chars(item->string) == 0) {
      list_.erase(list_.begin());
    }
  }
  list_.emplace_back(name, amount, memo);

  return true;
}

bool Category::has_item(const char* name) {
  // Prevent duplicates
  if (name == nullptr) {
    return false;
  }

  for (std::int32_t i = 0; i < count_items(); i++) {
    CatItem* data = item_at(i);
    if (data->string == name) {
      return true;
    }
  }
  return false;
}

bool Category::remove_item(const char* name) {
  if (name == nullptr) {
    return false;
  }

  // Find item and remove
  for (std::int32_t i = 0; i < count_items(); i++) {
    CatItem* data = item_at(i);
    if (data->string == name) {
      // owns item, so it does the delete
      list_.erase(list_.begin() + i);
      break;
    }
  }
  return true;
}

bool Category::remove_item(const std::int32_t& index) {
  if (index < 0 || index >= count_items()) {
    return false;
  }

  list_.erase(list_.begin() + index);
  return true;
}

void Category::flatten(std::string& out) {
  std::string str("\t\t<Category>\n");

  for (std::int32_t i = 0; i < count_items(); i++) {
    CatItem* data = item_at(i);
    std::string temp(data->string);
    illegal_chars_to_entities(&temp);
    str += "\t\t\t<CategoryEntry Name=\"" + temp + "\" Amount=\"" +
           std::to_string(data->amount.as_fixed()) + "\" />\n";
  }

  str += "\t\t</Category>\n";
  out += str;
}

void Category::print_to_stream() const {
  std::string str("<CAT>  ");

  for (std::int32_t i = 0; i < count_items(); i++) {
    const CatItem* data = item_at(i);
    str += data->string + "  " + std::to_string(data->amount.as_fixed());
    if (i == count_items() - 1) {
      str += "  ";
    } else {
      str += "|";
    }
  }
  str += "</CAT>";
  std::cout << str;
}

void Category::make_empty() { list_.clear(); }

void Category::sort() { std::ranges::stable_sort(list_, {}, &CatItem::string); }

}  // namespace capitalbe_app
