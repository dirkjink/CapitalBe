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

#define TRANS_OPEN 0
#define TRANS_CLEARED 1
#define TRANS_RECONCILED 2

enum { trans_atm = 0, trans_xfer, trans_dep, trans_other, trans_init };

typedef enum {
  scheduled_monthly = 0,
  scheduled_weekly,
  scheduled_quarterly,
  scheduled_annually,
  scheduled_unknown
} TransactionInterval;

class TransactionType {
 public:
  TransactionType(const char* data) { set_type(data); }

  void set_type(const char* data);
  [[nodiscard]] const char* type() const { return type_data_.c_str(); }
  [[nodiscard]] uint8 type_code() const { return type_code_; }

 private:
  uint8 type_code_{};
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
