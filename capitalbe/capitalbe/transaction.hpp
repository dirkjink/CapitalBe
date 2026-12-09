/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/category.hpp>
#include <capitalbe/fixed.hpp>

#include <string>

namespace capitalbe_app {

class Account;

// The status of a transaction, as the database keeps it (0, 1, 2).
enum class TransactionStatus : std::uint8_t { open, cleared, reconciled };

enum class TransactionTypeCode : std::uint8_t { atm, xfer, dep, other, init };

// The interval of a scheduled transaction, as the database keeps it.
enum class TransactionInterval : std::uint8_t {
  monthly,
  weekly,
  quarterly,
  annually,
  unknown
};

class TransactionType {
 public:
  TransactionType(const char* data) { set_type(data); }

  void set_type(const char* data);
  [[nodiscard]] const char* type() const { return type_data_.c_str(); }
  [[nodiscard]] TransactionTypeCode type_code() const { return type_code_; }

 private:
  TransactionTypeCode type_code_{};
  std::string type_data_;
};

class Transaction {
 public:
  Transaction();

  void set_id(const time_t& id) { id_ = id; }
  [[nodiscard]] time_t get_id() const { return id_; }

 private:
  std::int64_t id_{0};
};

}  // namespace capitalbe_app
