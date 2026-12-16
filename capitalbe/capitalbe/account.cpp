/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/account.hpp>

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/message.hpp>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <format>
#include <string>
#include <tuple>

using namespace ngui;

namespace capitalbe_app {

Account::Account(const char* name, const bool& isclosed)
    : name_(name != nullptr ? name : ""),

      closed_(isclosed) {}

void Account::set_name(const char* name) {
  name_ = name != nullptr ? name : "";
}

bool Account::set_current_transaction(const std::uint32_t& id) {
  if (database().has_transaction(id)) {
    if (id != current_transaction_) {
      Message msg;
      std::ignore = msg.add_int32("id", static_cast<std::int32_t>(id));
      notify(watch_transaction | watch_select, &msg);
    }
    current_transaction_ = id;
    return true;
  }
  return false;
}

Fixed Account::balance() const {
  std::string command;
  command = std::format("SELECT SUM(amount) FROM account_{};", id_);
  CppSQLite3Query query =
      database().db_query(command.c_str(), "Account::Balance");

  std::int64_t amount = 0;
  if (!query.eof()) {
    amount = query.get_int64_field(0);
  }

  Fixed f;
  f.set_premultiplied(amount);
  return f;
}

Fixed Account::balance_at(const time_t& date) const {
  std::string command;
  command = std::format(
      "SELECT SUM(amount) FROM account_{} WHERE date <= {} ORDER BY payee;",
      id_, static_cast<long long>(date));
  CppSQLite3Query query =
      database().db_query(command.c_str(), "Account::BalanceAt");

  std::int64_t amount = 0;
  if (query.eof()) {
    return {};
  }

  amount = query.get_int64_field(0);

  Fixed f;
  f.set_premultiplied(amount);
  return f;
}

Fixed Account::balance_at_transaction(const time_t& time,
                                      const char* payee) const {
  if (payee == nullptr) {
    return {};
  }

  std::string command;
  command = std::format(
      "SELECT date,payee,amount FROM account_{} WHERE date <= {} ORDER BY "
      "date,payee;",
      id_, static_cast<long long>(time));
  CppSQLite3Query query =
      database().db_query(command.c_str(), "Account::BalanceAt");

  // NewGUI port: summed as a Fixed, which saturates; the std::int64_t sum of
  // the amounts of a ledger changed elsewhere overflowed (database.fuzz.cpp)
  Fixed f;
  time_t date = 0;

  while (!query.eof()) {
    date = query.get_int64_field(0);
    if (date < time) {
      f.add_premultiplied(query.get_int64_field(2));
    } else {
      if (strcmp(query.get_string_field(1), payee) <= 0) {
        f.add_premultiplied(query.get_int64_field(2));
      }
    }
    query.next_row();
  }

  return f;
}

std::string Account::autocomplete_category(const char* input) {
  if (input == nullptr) {
    return {};
  }

  CppSQLite3Buffer buf_sql;
  std::string search_string;
  search_string += std::string(input) + "%";
  buf_sql.format("SELECT name FROM categorylist WHERE name LIKE %Q",
                 search_string.c_str());
  CppSQLite3Query query =
      database().db_query(buf_sql, "Account::AutocompleteCategory");

  if (query.eof()) {
    return {};
  }

  return query.get_string_field(0);
}

std::string Account::autocomplete_payee(const char* input) const {
  if (input == nullptr) {
    return {};
  }

  CppSQLite3Buffer buf_sql;
  std::string search_string;
  search_string += std::string(input) + "%";
  buf_sql.format("SELECT payee FROM account_%i WHERE payee LIKE %Q", id_,
                 search_string.c_str());
  CppSQLite3Query query =
      database().db_query(buf_sql, "Account::AutocompletePayee");

  if (query.eof()) {
    return {};
  }

  return query.get_string_field(0);
}

Locale Account::get_locale() const {
  return use_default_locale_ ? default_locale() : locale_;
}

void Account::set_locale(const Locale& locale) {
  if (use_default_locale_) {
    show_bug("Calling SetLocale on an account with default locale settings");
    return;
  }

  if (locale != locale_) {
    locale_ = locale;
    database().set_account_locale(id_, locale_);

    Message msg;
    std::ignore = msg.add_pointer("item", this);
    notify(watch_account | watch_locale | watch_change, &msg);
  }
}

std::uint32_t Account::count_transactions() const {
  std::string command;
  command += "SELECT COUNT(*) FROM account_" + std::to_string(get_id());
  CppSQLite3Query query =
      database().db_query(command.c_str(), "Account::CountTransactions");

  if (query.eof()) {
    return 0;
  }

  return static_cast<std::uint32_t>(query.get_int_field(0));
}

void Account::do_for_each_transaction(void (*func)(const TransactionData&,
                                                   void*),
                                      void* ptr) {
  std::string command;
  command += "SELECT * FROM account_" + std::to_string(get_id()) +
             " ORDER BY date,transid";
  CppSQLite3Query query =
      database().db_query(command.c_str(), "Account::DoForEachTransaction");

  std::uint32_t currentid = 0;
  if (!query.eof()) {
    TransactionData data;

    currentid = static_cast<std::uint32_t>(query.get_int_field(1));
    data.set_id(currentid);
    data.set_date(query.get_int64_field(2));
    data.set_type(query.get_string_field(3));
    data.set_payee(query.get_string_field(4));
    data.set_account(this);

    Fixed f;
    f.set_premultiplied(query.get_int64_field(5));
    data.add_category(query.get_string_field(6), f, true);

    if (!query.field_is_null(7)) {
      data.set_memo_at(data.count_categories() - 1, query.get_string_field(7));
    }

    std::string status = query.get_string_field(8);
    if (i_compare(status, "Reconciled") == 0) {
      data.set_status(TransactionStatus::reconciled);
    } else if (i_compare(status, "Cleared") == 0) {
      data.set_status(TransactionStatus::cleared);
    } else {
      data.set_status(TransactionStatus::open);
    }
    query.next_row();

    while (!query.eof()) {
      const auto newid = static_cast<std::uint32_t>(query.get_int_field(1));

      if (currentid != newid) {
        if (data.count_categories() == 1) {
          data.set_memo(data.memo_at(0));
        }

        func(data, ptr);
        data.make_empty();

        currentid = newid;
        data.set_id(currentid);
        data.set_date(query.get_int64_field(2));
        data.set_type(query.get_string_field(3));
        data.set_payee(query.get_string_field(4));
        data.set_account(this);
      }

      f.set_premultiplied(query.get_int64_field(5));
      data.add_category(query.get_string_field(6), f, true);

      if (!query.field_is_null(7)) {
        data.set_memo_at(data.count_categories() - 1,
                         query.get_string_field(7));
      }

      status = query.get_string_field(8);
      if (i_compare(status, "Reconciled") == 0) {
        data.set_status(TransactionStatus::reconciled);
      } else if (i_compare(status, "Cleared") == 0) {
        data.set_status(TransactionStatus::cleared);
      } else {
        data.set_status(TransactionStatus::open);
      }
      query.next_row();
    }

    func(data, ptr);
  }
}

void Account::use_default_locale(const bool& usedefault) {
  if (usedefault == use_default_locale_) {
    return;
  }

  use_default_locale_ = usedefault;

  std::string command;
  if (use_default_locale_) {
    command +=
        "DELETE FROM accountlocale WHERE accountid = " + std::to_string(id_) +
        ";";
    database().db_command(command.c_str(), "Account::UseDefaultLocale");
    current_locale() = default_locale();
  } else {
    // update the local copy in case it changed since the program was opened
    locale_ = current_locale();
    database().set_account_locale(id_, locale_);
  }

  Message msg;
  std::ignore = msg.add_pointer("item", this);
  notify(watch_account | watch_locale | watch_change, &msg);
}

Account* account_from_pointer(const void* pointer) {
  // The one place that undoes Message's const; see the declaration.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
  return static_cast<Account*>(const_cast<void*>(pointer));
}

}  // namespace capitalbe_app
