/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <string>

typedef enum { account_bank = 0, account_cash, account_credit } AccountType;

class Account : public Notifier {
 public:
  Account(const char* name = nullptr, const bool& isclosed = false);
  ~Account() override;

  void set_name(const char* name);
  const char* name() const { return name_.c_str(); }

  void set_id(const uint32 id) { id_ = id; }
  uint32 get_id() const { return id_; }

  void set_closed(const bool& value) { closed_ = value; }
  bool is_closed() const { return closed_; }

  uint32 current_transaction() const { return current_transaction_; }
  bool set_current_transaction(const uint32& id);

  std::string autocomplete_category(const char* input);
  std::string autocomplete_payee(const char* input);
  // std::string AutocompleteType(const char* input);

  Fixed balance();
  Fixed balance_at(const time_t& time);
  Fixed balance_at_transaction(const time_t& time, const char* payee);

  Locale get_locale() const;
  void set_locale(const Locale& locale);

  uint32 count_transactions();

  void do_for_each_transaction(
      void (*transaction_iterator_func)(const TransactionData&, void*),
      void* ptr);

  void use_default_locale(const bool& usedefault);
  bool is_using_default_locale() const { return use_default_locale_; }

 private:
  std::string name_;
  uint32 id_;
  bool closed_;
  uint32 current_transaction_;
  Locale locale_;
  bool use_default_locale_;
};
