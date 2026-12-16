/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  Thomas Schmidt
 */
#pragma once

#include <capitalbe/category.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/transaction.hpp>

#include <cstdio>
#include <string>

namespace capitalbe_app {

class TransactionData {
 public:
  TransactionData();
  TransactionData(Account* account, const char* date, const char* type,
                  const char* payee, const char* amount, const char* category,
                  const char* memo,
                  TransactionStatus status = TransactionStatus::open);
  // Copied by value, also into a ScheduledTransData (C.67 does not apply:
  // the copy is meant to slice).
  TransactionData(const TransactionData&) = default;
  TransactionData(TransactionData&&) = default;
  TransactionData& operator=(const TransactionData&) = default;
  TransactionData& operator=(TransactionData&&) = default;
  virtual ~TransactionData() = default;

  Status set(Account* account, const char* date, const char* type,
             const char* payee, const char* amount, const char* category,
             const char* memo,
             TransactionStatus status = TransactionStatus::open);

  std::uint8_t month();
  std::uint8_t year();

  [[nodiscard]] time_t date() const { return date_; }
  void set_date(const time_t& t) { date_ = t; }

  [[nodiscard]] TransactionType type() const { return type_; }

  void set_type(const TransactionType& type);
  void set_type(const char* type);

  [[nodiscard]] const char* payee() const { return payee_.c_str(); }
  void set_payee(const char* payee) { payee_ = payee != nullptr ? payee : ""; }

  [[nodiscard]] Fixed amount() const { return amount_; }
  void set_amount(const Fixed& fixed) { amount_ = fixed; }

  void print_to_stream();

  void set_category(const char* cat);
  void set_category(const Category& cat);
  void add_category(const char* name, const Fixed& amount = 0,
                    const bool& recalculate = true);
  void remove_category(const std::int32_t& index) {
    category_.remove_item(index);
  }

  void set_name_at(const std::int32_t& index, const char* name) {
    category_.set_name_at(index, name);
  }
  [[nodiscard]] const char* name_at(const std::int32_t& index) const {
    return category_.name_at(index);
  }

  void set_amount_at(const std::int32_t& index, const Fixed& amount) {
    category_.set_amount_at(index, amount);
  }

  [[nodiscard]] Fixed amount_at(const std::int32_t& index) const {
    return category_.amount_at(index);
  }

  void set_memo_at(const std::int32_t& index, const char* memo) {
    category_.set_memo_at(index, memo);
  }
  [[nodiscard]] const char* memo_at(const std::int32_t& index) const {
    return category_.memo_at(index);
  }

  [[nodiscard]] std::int32_t count_categories() const {
    return category_.count_items();
  }
  Category get_category() { return category_; }

  [[nodiscard]] const char* memo() const { return memo_.c_str(); }
  void set_memo(const char* memo) { memo_ = memo != nullptr ? memo : ""; }

  [[nodiscard]] Account* get_account() const { return account_; }
  void set_account(Account* acc) { account_ = acc; }

  [[nodiscard]] std::uint32_t get_id() const { return id_; }
  void set_id(const std::uint32_t value) { id_ = value; }

  // Cleared, Reconciled, etc.
  [[nodiscard]] TransactionStatus status() const { return status_; }
  void set_status(TransactionStatus value) { status_ = value; }

  void set_time_stamp(const std::int64_t& time) { time_stamp_ = time; }
  [[nodiscard]] std::int64_t get_time_stamp() const { return time_stamp_; }

  virtual void make_empty();
  // If everything which needs to be in a transaction is there and valid, it
  // returns true
  [[nodiscard]] virtual bool is_valid() const;

 private:
  time_t date_;
  TransactionType type_;

  Account* account_{};
  std::string payee_;
  Fixed amount_;
  Category category_;
  std::string memo_;
  TransactionStatus status_;
  std::uint32_t id_{};
  std::int64_t time_stamp_;
};

}  // namespace capitalbe_app
