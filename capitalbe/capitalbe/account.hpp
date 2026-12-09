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

namespace capitalbe_app {

enum class AccountType : std::uint8_t { bank, cash, credit };

class Account : public Notifier {
 public:
  Account(const char* name = nullptr, const bool& isclosed = false);

  void set_name(const char* name);
  [[nodiscard]] const char* name() const { return name_.c_str(); }

  void set_id(const uint32 id) { id_ = id; }
  [[nodiscard]] uint32 get_id() const { return id_; }

  void set_closed(const bool& value) { closed_ = value; }
  [[nodiscard]] bool is_closed() const { return closed_; }

  [[nodiscard]] uint32 current_transaction() const {
    return current_transaction_;
  }
  bool set_current_transaction(const uint32& id);

  static std::string autocomplete_category(const char* input);
  std::string autocomplete_payee(const char* input) const;
  // std::string AutocompleteType(const char* input);

  [[nodiscard]] Fixed balance() const;
  [[nodiscard]] Fixed balance_at(const time_t& date) const;
  Fixed balance_at_transaction(const time_t& time, const char* payee) const;

  [[nodiscard]] Locale get_locale() const;
  void set_locale(const Locale& locale);

  [[nodiscard]] uint32 count_transactions() const;

  void do_for_each_transaction(
      void (*transaction_iterator_func)(const TransactionData&, void*),
      void* ptr);

  void use_default_locale(const bool& usedefault);
  [[nodiscard]] bool is_using_default_locale() const {
    return use_default_locale_;
  }

 private:
  std::string name_;
  uint32 id_{0};
  bool closed_;
  uint32 current_transaction_{0};
  Locale locale_;
  bool use_default_locale_{true};
};

// The account behind a pointer from a BMessage, which keeps pointers as
// const void* (NewGUI); the accounts themselves are not const.
Account* account_from_pointer(const void* pointer);

}  // namespace capitalbe_app
