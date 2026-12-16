/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/split_item.hpp>

#include <capitalbe/database.hpp>

#include <libngui/widgets/string_item.hpp>

using namespace ngui;

namespace capitalbe_app {

SplitItem::SplitItem() : widgets::StringItem(""), amount_(0L) {}

void SplitItem::set_category(const char* value) {
  name_ = value != nullptr ? value : "";
  update_label();
}

const char* SplitItem::get_category() const { return name_.c_str(); }

void SplitItem::set_amount(const Fixed& fixed) {
  amount_ = fixed;
  update_label();
}

Fixed SplitItem::get_amount() const { return amount_; }

void SplitItem::set_memo(const char* value) {
  memo_ = value != nullptr ? value : "";
  update_label();
}

const char* SplitItem::get_memo() const { return memo_.c_str(); }

void SplitItem::update_label() {
  std::string text = name_;
  std::string amount;
  current_locale().currency_to_string(amount_.absolute_value(), amount);
  text += "    " + amount + "    " + memo_;
  set_text(text);
}

}  // namespace capitalbe_app
