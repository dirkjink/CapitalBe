/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/database.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/import.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

constexpr int db_version = 1;

// Function-local statics instead of globals (I.2): each is made on first
// use, so none depends on the order in which other files initialize.
Locale& default_locale() {
  static Locale locale;
  return locale;
}

Locale& current_locale() {
  static Locale locale;
  return locale;
}

Database& database() {
  static Database value;
  return value;
}

Database::Database(const char* path) : path_(path != nullptr ? path : "") {}

// NewGUI port: the accounts go to removed_accounts_ instead of being deleted,
// as notifications may still carry their pointers to other threads.
void Database::clear_accounts() {
  for (auto& account : list_) {
    removed_accounts_.push_back(std::move(account));
  }
  list_.clear();
}

std::int32_t Database::index_of(Account* acc) {
  for (std::int32_t i = 0; i < count_accounts(); i++) {
    if (list_[static_cast<size_t>(i)].get() == acc) {
      return i;
    }
  }
  return -1;
}

void Database::close_account(Account* item) {
  if (item == nullptr) {
    return;
  }

  std::string command;
  command += "UPDATE accountlist SET status = 'Closed' WHERE accountid = " +
             std::to_string(item->get_id()) + ";";
  db_command(command.c_str(), "Database::CloseAccount");

  item->set_closed(true);

  Message msg;
  std::ignore = msg.add_pointer("item", item);
  notify(watch_change | watch_account, &msg);
}

void Database::rename_account(Account* item, const char* name) {
  if ((item != nullptr) && (name != nullptr)) {
    CppSQLite3Buffer buf_sql;
    buf_sql.format("UPDATE accountlist SET name = %Q WHERE accountid = %i;",
                   name, item->get_id());
    db_command(buf_sql, "Database::RenameAccount");

    item->set_name(name);

    Message msg;
    std::ignore = msg.add_pointer("item", item);
    notify(watch_change | watch_account, &msg);
  }
}

void Database::reopen_account(Account* item) {
  if (item == nullptr) {
    return;
  }

  std::string command;
  command += "UPDATE accountlist SET status = 'Open' WHERE accountid = " +
             std::to_string(item->get_id()) + ";";
  db_command(command.c_str(), "Database::ReopenAccount");

  item->set_closed(false);
  Message msg;
  std::ignore = msg.add_pointer("item", item);
  notify(watch_change | watch_account, &msg);
}

void Database::create_file(const char* path) {
  if (path == nullptr) {
    return;
  }

  db_.close();
  path_ = path;

  try {
    db_.open(path);
  } catch (...) {
    // the file's name only: its path holds the user's name
    std::string error = "Couldn't create database file '";
    error += std::filesystem::path(path).filename().string() + "'.";
    show_bug(error.c_str());
    return;
  }

  // Clear account list
  clear_accounts();
  current_ = nullptr;

  // Character-Entry Limits:
  // Category names: 32
  // Account names: 32
  // Currency/Date separators: 2
  // Transaction Status: 10
  // Currency Symbol/Decimal: 2

  db_command("CREATE TABLE db_version (version INTEGER PRIMARY KEY);",
             "DatabaseCreateFile:create db_version");
  std::string command;
  command += "INSERT INTO db_version (version) VALUES (" +
             std::to_string(db_version) + ");";
  db_command(command.c_str(), "Database::CreateFile:create db_version");

  db_command(
      "CREATE TABLE accountlist (accountid INT PRIMARY KEY, name VARCHAR(96), "
      "type VARCHAR(12), status VARCHAR(30));",
      "Database::CreateFile:create accountlist");
  db_command(
      "CREATE TABLE accountlocale (accountid INT PRIMARY KEY, "
      "currencysymbol CHAR(6), currencydecimal CHAR(6), currencyprefix "
      "CHAR(1));",
      "Database::CreateFile:create accountlocale");
  db_command("CREATE TABLE memorizedlist (transactionid INT);",
             "Database::CreateFile:create memorizedlist");
  db_command(
      "CREATE TABLE scheduledlist (timestamp INT PRIMARY KEY, accountid INT, "
      "transid INT,"
      "date INT, type VARCHAR(24), payee VARCHAR(96), amount INT,"
      "category VARCHAR(96),memo VARCHAR(63), interval INT, count INT,"
      "nextdate INT, destination INT);",
      "Database::CreateFile:create scheduledlist");
  db_command(
      "CREATE TABLE budgetlist (entryid INT PRIMARY KEY, category VARCHAR(96), "
      "amount INT, period INT(2), isexpense INT(1));",
      "Database::CreateFile:create budgetlist");
  db_command(
      "CREATE TABLE transactionlist (timestamp INT PRIMARY KEY, transid INT, "
      "category VARCHAR(96), accountid INT);",
      "Database::CreateFile:create transactionlist");
  db_command("CREATE TABLE categorylist (name VARCHAR(96), type INT(2));",
             "Database::CreateFile:create categorylist");
}

Status Database::open_file(const char* path) {
  if (path == nullptr) {
    return Status::error;
  }

  // NewGUI port: Status::error instead of Haiku's B_NAME_NOT_FOUND for a
  // missing file
  std::error_code error;
  if (!std::filesystem::exists(path, error)) {
    return Status::error;
  }

  db_.close();
  path_ = path;

  try {
    db_.open(path);
  } catch (...) {
    show_alert(
        "Couldn't open account data",
        "CapitalBe couldn't open your financial data. "
        "If your data is in the old storage format from the Preview "
        "Edition 1.0, you "
        "will need to run the conversion program before you can use your "
        "data.");
    return Status::error;
  }

  // Check for and apply DB migrations
  if (apply_migrations() != Status::ok) {
    show_bug("Database::ApplyMigrations() failed");
    return Status::error;
  }

  // Clear account list
  clear_accounts();
  current_ = nullptr;

  // Populate account list
  CppSQLite3Query query = db_query("SELECT * FROM accountlist",
                                   "Database::OpenFile:get accounts from list");

  while (!query.eof()) {
    const auto id = static_cast<std::uint32_t>(query.get_int_field(0));
    const std::string name = query.get_string_field(1);
    const std::string status = query.get_string_field(3);

    auto owned =
        std::make_unique<Account>(name.c_str(), i_compare(status, "Open") != 0);
    Account* account = owned.get();
    account->set_id(id);
    if (!uses_default_locale(id)) {
      const Locale account_locale = locale_for_account(id);
      account->use_default_locale(false);
      account->set_locale(account_locale);
    }
    list_.push_back(std::move(owned));

    Message msg;
    std::ignore = msg.add_pointer("item", account);
    notify(watch_create | watch_account, &msg);

    query.next_row();
  }
  query.finalize();

  // Set the current transaction and last check number for each account
  for (std::int32_t i = 0; i < count_accounts(); i++) {
    Account* acc = account_at(i);
    std::string command;
    command += "SELECT transid FROM account_" + std::to_string(acc->get_id()) +
               " ORDER BY date,transid;";
    query =
        db_query(command.c_str(), "Database::OpenFile:set current transaction");

    if (!query.eof()) {
      acc->set_current_transaction(
          static_cast<std::uint32_t>(query.get_int64_field(0)));
    }
    query.finalize();
  }

  current_ = account_at(0);
  return Status::ok;
}

void Database::close_file() { db_.close(); }

bool Database::import_file(const std::filesystem::path& path) {
  notify(watch_mass_edit, nullptr);
  const bool value = import_qif(path);
  notify(watch_mass_edit, nullptr);

  return value;
}

bool Database::export_file(const std::filesystem::path& path) {
  const bool value = export_qif(path);

  return value;
}

Account* Database::set_current_account(const std::int32_t& index) {
  // We actually permit a NULL pointer here because sometimes we don't *have* an
  // account to operate on
  if (index < 0) {
    current_ = nullptr;
  } else {
    Account* acc = account_at(index);
    current_ = acc;
    if (acc != nullptr) {
      current_locale() = acc->get_locale();
    }
  }
  Message msg;
  std::ignore = msg.add_pointer("item", current_);
  notify(watch_select | watch_account, &msg);

  return current_;
}

std::int32_t Database::set_current_account(Account* account) {
  if (account == nullptr) {
    set_current_account(-1);
    return -1;
  }

  // We actually permit a NULL pointer here because sometimes we don't *have* an
  // account to operate on
  if (index_of(account) < 0) {
    return -1;
  }

  current_ = account;
  current_locale() = account->get_locale();

  Message msg;
  std::ignore = msg.add_pointer("item", account);
  notify(watch_select | watch_account, &msg);

  const std::int32_t value = index_of(account);
  return value;
}

Account* Database::add_account(const char* name, const AccountType& type,
                               const char* status, const Locale* locale) {
  if ((name == nullptr) || (status == nullptr)) {
    return nullptr;
  }

  std::int32_t id = get_last_key("accountlist", "accountid");
  id++;

  CppSQLite3Buffer buf_sql;
  buf_sql.format("INSERT INTO accountlist VALUES(%i, %Q, %Q, %Q);", id, name,
                 account_type_to_string(type).c_str(), status);
  db_command(buf_sql, "Database::AddAccount:insert accountlist");

  if (locale != nullptr) {
    set_account_locale(static_cast<std::uint32_t>(id), *locale);
  }

  std::string command;
  command +=
      "CREATE TABLE account_" + std::to_string(id) +
      " (timestamp INT PRIMARY KEY, transid INT, date INT, type VARCHAR(24), "
      "payee VARCHAR(96), amount INT, category VARCHAR(96), memo VARCHAR(63), "
      "status CHAR(21));";

  db_command(command.c_str(), "Database::AddAccount:create account");

  auto owned = std::make_unique<Account>(name);
  Account* account = owned.get();
  account->set_id(static_cast<std::uint32_t>(id));
  account->use_default_locale(locale == nullptr);
  if (strcmp(status, "closed") == 0) {
    account->set_closed(true);
  }
  list_.push_back(std::move(owned));

  if (count_accounts() == 1) {
    current_ = account;
  }

  Message msg;
  std::ignore = msg.add_pointer("item", account);
  notify(watch_create | watch_account | watch_locale, &msg);

  return account;
}

bool Database::remove_account(const int& accountid) {
  std::string command;
  command = std::format(
      "SELECT accountid FROM accountlist WHERE accountid = {};", accountid);
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::RemoveAccount:accountid check");

  if (!query.eof()) {
    query.finalize();

    Account* item = account_by_id(static_cast<std::uint32_t>(accountid));
    if (item != nullptr) {
      Message msg;
      std::ignore = msg.add_pointer("item", item);
      notify(watch_delete | watch_account, &msg);
    }

    command =
        std::format("DELETE FROM accountlist WHERE accountid = {};", accountid);
    db_command(command.c_str(),
               "Database::RemoveAccount:delete accountlist item");

    command = std::format("DELETE FROM accountlocale WHERE accountid = {};",
                          accountid);
    db_command(command.c_str(),
               "Database::RemoveAccount:delete accountlocale item");

    command = std::format(
        "DELETE FROM scheduledlist WHERE accountid = {} OR destination = {};",
        accountid, accountid);
    db_command(command.c_str(),
               "Database::RemoveAccount:delete scheduled items");

    command = std::format("DELETE FROM transactionlist WHERE accountid = {};",
                          accountid);
    db_command(command.c_str(),
               "Database::RemoveAccount:delete transactionlist items");

    command = std::format("DROP TABLE account_{};", accountid);
    db_command(command.c_str(), "Database::RemoveAccount:drop account table");

    // NewGUI port: the account stays alive (removed_accounts_) for the
    // notifications that carry its pointer to other threads
    auto it = std::ranges::find_if(
        list_, [item](const std::unique_ptr<Account>& account) {
          return account.get() == item;
        });
    if (it != list_.end()) {
      removed_accounts_.push_back(std::move(*it));
      list_.erase(it);
    }
    if (current_ == item) {
      current_ = account_at(0);
    }
    if (count_accounts() == 0) {
      current_ = nullptr;
    }

    return true;
  }
  query.finalize();
  return false;
}

void Database::remove_account(Account* account) {
  if (account != nullptr) {
    remove_account(static_cast<int>(account->get_id()));
  }
}

Account* Database::account_by_name(const char* name) {
  if (name == nullptr) {
    return nullptr;
  }

  for (std::int32_t i = 0; i < count_accounts(); i++) {
    Account* acc = account_at(i);
    if ((acc != nullptr) && (acc->name() != nullptr) &&
        strcmp(name, acc->name()) == 0) {
      return acc;
    }
  }
  return nullptr;
}

Account* Database::account_by_id(const std::uint32_t& accountid) {
  for (std::int32_t i = 0; i < count_accounts(); i++) {
    Account* acc = account_at(i);
    if ((acc != nullptr) && acc->get_id() == accountid) {
      return acc;
    }
  }
  return nullptr;
}

void Database::add_budget_entry(const BudgetEntry& entry) {
  if (count_chars(entry.name) < 1 || !has_category(entry.name.c_str())) {
    return;
  }

  const std::string category = entry.name;

  // See if the budget list already has the category and if it does, update the
  // entry to the new value. Otherwise, add the entry to the list
  CppSQLite3Buffer buf_sql;
  buf_sql.format("SELECT entryid FROM budgetlist WHERE category = %Q;",
                 category.c_str());
  CppSQLite3Query query =
      db_query(buf_sql, "Database::AddBudgetEntry:check existing");

  int value = -1;
  if (!query.eof()) {
    value = query.get_int_field(0);
  }
  query.finalize();

  if (value >= 0) {
    buf_sql.format("UPDATE budgetlist SET amount = %" PRId64
                   " WHERE entryid = %i;",
                   entry.amount.as_fixed(), value);
    db_command(buf_sql, "Database::AddBudgetEntry:update budgetlist amount");

    buf_sql.format("UPDATE budgetlist SET period = %i WHERE entryid = %i;",
                   static_cast<int>(entry.period), value);
    db_command(buf_sql, "Database::AddBudgetEntry:update budgetlist period");
    return;
  }

  // We got this far, so we just add the entry to the list
  value = get_last_key("budgetlist", "entryid");
  value++;
  buf_sql.format("INSERT INTO budgetlist VALUES(%i, %Q, %" PRId64 ", %i, %i);",
                 value, category.c_str(), entry.amount.as_fixed(),
                 static_cast<int>(entry.period), (entry.isexpense ? 1 : 0));
  db_command(buf_sql, "Database::AddBudgetEntry:insert into budgetlist");
}

bool Database::remove_budget_entry(const char* category) {
  if ((category == nullptr) || !has_budget_entry(category)) {
    return false;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("DELETE FROM budgetlist WHERE category = %Q;", category);
  db_command(buf_sql, "Database::RemoveBudgetEntry");
  return true;
}

bool Database::has_budget_entry(const char* category) {
  if (category == nullptr) {
    return false;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format(
      "SELECT entryid FROM budgetlist WHERE category = %Q ORDER BY 1;",
      category);
  CppSQLite3Query query = db_query(buf_sql, "Database::HasBudgetEntry");

  // NewGUI port: the original returned query.eof(), true without an entry
  const bool value = !query.eof();
  return value;
}

bool Database::get_budget_entry(const char* name, BudgetEntry& entry) {
  if (name == nullptr) {
    return false;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format(
      "SELECT amount,period,isexpense FROM budgetlist WHERE category = %Q;",
      name);
  CppSQLite3Query query = db_query(buf_sql, "Database::GetBudgetEntry");

  if (!query.eof()) {
    entry.name = name;
    entry.amount.set_premultiplied(query.get_int64_field(0));
    entry.period = static_cast<BudgetPeriod>(query.get_int_field(1));
    entry.isexpense = (query.get_int_field(2) == 1);
    return true;
  }
  return false;
}

std::int32_t Database::count_budget_entries() {
  CppSQLite3Query query = db_query("SELECT COUNT(*) FROM budgetlist",
                                   "Database::CountBudgetEntries");

  if (query.eof()) {
    return 0;
  }

  return query.get_int_field(0);
}

void Database::set_account_locale(const std::uint32_t& accountid,
                                  const Locale& data) {
  // Check if there are any changes, return early if not
  if (current_locale() == data) {
    return;
  }

  current_locale() = data;

  std::string command;
  command += "SELECT accountid FROM accountlocale WHERE accountid = " +
             std::to_string(accountid) + ";";
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::SetAccountLocale:find accountid");

  // Todo: remove table columns for date format
  if (query.eof()) {
    command += "INSERT INTO accountlocale VALUES(" + std::to_string(accountid) +
               ",'" + data.currency_symbol() + "'," +
               std::to_string(data.currency_decimal_place()) + ",'" +
               (data.is_currency_symbol_prefix() ? "true" : "false") + "');";
    db_command(command.c_str(),
               "Database::SetAccountLocale:insert into accountlocale");
    return;
  }

  query.finalize();

  // This already has the locale data in the table, so we'll just update it and
  // return
  command = "";
  command += std::string("UPDATE accountlocale SET ") + "currencysymbol = '" +
             data.currency_symbol() + "', " + "currencydecimal = '" +
             std::to_string(data.currency_decimal_place()) + "', " +
             "currencyprefix = '" +
             (data.is_currency_symbol_prefix() ? "true" : "false") + "' " +
             "WHERE accountid = " + std::to_string(accountid) + ";";
  db_command(command.c_str(), "Database::SetAccountLocale:update all fields");
}

Locale Database::locale_for_account(const std::uint32_t& id) {
  std::string command;
  command +=
      "SELECT * FROM accountlocale WHERE accountid = " + std::to_string(id) +
      ";";
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::LocaleForAccount:find account");

  Locale locale;
  if (query.eof()) {
    return locale;
  }

  locale.set_currency_symbol(query.get_string_field(1));
  locale.set_currency_decimal_place(
      static_cast<std::uint8_t>(query.get_int_field(2)));
  const std::string is_currency_prefix = query.get_string_field(3);
  locale.set_currency_symbol_prefix(is_currency_prefix == "true");
  return locale;
}

bool Database::uses_default_locale(const std::uint32_t& id) {
  std::string command;
  command += "SELECT accountid FROM accountlocale WHERE accountid = " +
             std::to_string(id) + ";";

  CppSQLite3Query query =
      db_query(command.c_str(), "Database::UsesDefaultLocale");
  const bool value = query.eof();
  return value;
}

bool Database::add_transaction(const std::uint32_t& accountid,
                               const std::uint32_t& id, const time_t& date,
                               const TransactionType& type, const char* payee,
                               const Fixed& amount, const char* category,
                               const char* memo, TransactionStatus status) {
  if ((payee == nullptr) || (category == nullptr)) {
    return false;
  }

  const std::int64_t timestamp = real_time_clock_usecs();

  add_category(category, amount.is_negative());

  CppSQLite3Buffer buf_sql;
  buf_sql.format("INSERT INTO transactionlist VALUES(%" PRId64 ", %i, %Q, %i);",
                 timestamp, id, category, accountid);
  db_command(buf_sql, "Database::AddTransaction:insert into transactionlist");

  std::string status_text;
  std::string command;

  if (status == TransactionStatus::cleared) {
    status_text += "cleared";
  } else if (status == TransactionStatus::reconciled) {
    status_text += "reconciled";
  } else {
    status_text += "open";
  }

  buf_sql.format("INSERT INTO account_%i VALUES(%" PRId64 ", %i, %" PRId64
                 ", %Q, %Q, %" PRId64 ", %Q, %Q, %Q);",
                 accountid, timestamp, id, static_cast<std::int64_t>(date),
                 type.type(), payee, amount.as_fixed(), category, memo,
                 status_text.c_str());

  db_command(buf_sql, "Database::AddTransaction:insert into account");

  Account* account = account_by_id(accountid);
  if (account != nullptr) {
    if (account->current_transaction() == 0) {
      // It appears that the account is empty. Make sure and, if so, set the
      // just-added transaction to the current one
      command = "SELECT * FROM account_";
      command += std::to_string(accountid) + ";";
      CppSQLite3Query query = db_query(
          command.c_str(), "Database::AddTransaction:get current transaction");
      if (query.eof()) {
        // account is empty. make it the current one.
        account->set_current_transaction(id);
      }
    }
  }

  if (is_notifying()) {
    // NewGUI port: observers in windows get the notification after this
    // returns, so it carries the transaction's ID ("id") instead of a
    // pointer to a TransactionData on this stack ("item"); they read it
    // with get_transaction(id, accountid, data).
    Message msg;
    std::ignore =
        msg.add_int32("accountid", static_cast<std::int32_t>(accountid));
    std::ignore = msg.add_int32("id", static_cast<std::int32_t>(id));
    notify(watch_create | watch_transaction, &msg);
  }

  return true;
}

bool Database::add_transaction(TransactionData& data, const bool& newid) {
  // NewGUI port: not without an account, which the statements below need
  if (!data.is_valid() || data.get_account() == nullptr) {
    return false;
  }

  std::uint32_t id = 0;
  if (newid) {
    id = next_transaction_id();
  } else {
    id = data.get_id();
  }

  if (data.count_categories() == 1) {
    add_transaction(data.get_account()->get_id(), id, data.date(), data.type(),
                    data.payee(), data.amount(), data.name_at(0), data.memo(),
                    data.status());
  } else {
    // We are disabling notifications for the moment so that we don't end up
    // with multiple single-category transaction entries in the transaction
    // view.
    set_notify(false);
    for (std::int32_t i = 0; i < data.count_categories() - 1; i++) {
      // We have to be careful here because we have the potential to be adding
      // multiple categories.
      add_transaction(data.get_account()->get_id(), id, data.date(),
                      data.type(), data.payee(), data.amount_at(i),
                      data.name_at(i), data.memo_at(i), data.status());
    }

    // We now re-enable notifications and add the final transaction entry. This
    // will cause everyone to be notified of what really is just 1 transaction
    // that has multiple categories
    set_notify(true);
    const std::int32_t index = data.count_categories() - 1;
    add_transaction(data.get_account()->get_id(), id, data.date(), data.type(),
                    data.payee(), data.amount_at(index), data.name_at(index),
                    data.memo_at(index), data.status());
  }
  return true;
}

bool Database::remove_transaction(const std::uint32_t& transid) {
  if (!has_transaction(transid)) {
    return false;
  }

  // Timestamps are not used. They are used as unique identifiers for each
  // transaction, but transid's are not unique. This is because a transaction
  // that the user has entered in may be split across multiple categories and
  // the transid is what links them all together.

  std::string command;
  std::vector<std::uint32_t> idlist;

  command += "SELECT accountid FROM transactionlist WHERE transid = " +
             std::to_string(transid) + ";";
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::RemoveTransaction:find transaction");

  while (!query.eof()) {
    idlist.push_back(static_cast<std::uint32_t>(query.get_int64_field(0)));
    query.next_row();
  }

  query.finalize();

  if (idlist.empty()) {
    return false;
  }

  for (const unsigned int accountid : idlist) {
    Message msg;
    std::ignore =
        msg.add_int32("accountid", static_cast<std::int32_t>(accountid));
    std::ignore = msg.add_int32("id", static_cast<std::int32_t>(transid));
    notify(watch_transaction | watch_delete, &msg);

    command = "DELETE FROM account_";
    command += std::to_string(accountid) +
               " WHERE transid = " + std::to_string(transid) + ";";
    db_command(command.c_str(),
               "Database::RemoveTransaction:delete from account");

    // determine if the account is empty and set the current to -1 if it is.
    Account* account = account_by_id(accountid);
    if (account != nullptr) {
      command = "SELECT * FROM account_";
      command += std::to_string(accountid) + ";";
      query = db_query(command.c_str(),
                       "Database::RemoveTransaction:check account empty");
      if (query.eof()) {
        account->set_current_transaction(static_cast<std::uint32_t>(-1));
      }
      query.finalize();
    }
  }

  command = "DELETE FROM transactionlist WHERE transid = ";
  command += std::to_string(transid) + ";";
  db_command(command.c_str(),
             "Database::RemoveTransaction:delete from transactionlist");

  return true;
}

std::uint32_t Database::next_transaction_id() {
  auto key =
      static_cast<std::uint32_t>(get_last_key("transactionlist", "transid"));
  key++;
  return key;
}

bool Database::has_transaction(const std::uint32_t& transid) {
  std::string command;
  command += "SELECT transid FROM transactionlist WHERE transid = " +
             std::to_string(transid) + ";";
  CppSQLite3Query query = db_query(command.c_str(), "Database::HasTransaction");

  const bool value = !query.eof();
  return value;
}

bool Database::get_transaction(const std::uint32_t& transid,
                               const std::uint32_t& accountid,
                               TransactionData& data) {
  std::string command;
  CppSQLite3Query query;

  // Make sure the account exists. We might not have all tables from account_0
  // to account_N, if an account was deleted.
  command += "SELECT accountid FROM accountlist WHERE accountid = " +
             std::to_string(accountid) + ";";
  query = db_query(command.c_str(),
                   "Database::GetTransaction: check for account table");
  if (query.eof()) {
    return false;
  }

  command =
      "SELECT date,payee,amount,category,memo,type,timestamp FROM account_";
  command += std::to_string(accountid) +
             " WHERE transid = " + std::to_string(transid) + ";";
  query = db_query(command.c_str(),
                   "Database::GetTransaction:get transaction data");

  if (query.eof()) {
    return false;
  }

  const Locale loc = locale_for_account(accountid);

  data.make_empty();
  data.set_account(account_by_id(accountid));
  data.set_date(query.get_int64_field(0));
  data.set_payee(query.get_string_field(1));
  data.set_type(query.get_string_field(5));
  data.set_id(transid);
  while (!query.eof()) {
    Fixed f;
    f.set_premultiplied(query.get_int64_field(2));

    data.add_category(query.get_string_field(3), f, true);

    if (!query.field_is_null(4)) {
      data.set_memo_at(data.count_categories() - 1, query.get_string_field(4));
    }

    query.next_row();
  }

  if ((data.count_categories() == 1) && strlen(data.memo_at(0)) > 0) {
    data.set_memo(data.memo_at(0));
  }

  return true;
}

bool Database::get_transaction(const std::uint32_t& transid,
                               TransactionData& data) {
  std::string command;
  CppSQLite3Query query;

  command += "SELECT accountid FROM transactionlist WHERE transid = " +
             std::to_string(transid) + ";";
  query = db_query(command.c_str(), "Database::GetTransaction:get accountid");

  const auto accountid = static_cast<std::uint32_t>(query.get_int_field(0));
  query.finalize();

  return get_transaction(transid, accountid, data);
}

void Database::set_transaction_status(const std::uint32_t& transid,
                                      TransactionStatus status) {
  std::string command;
  command += "SELECT accountid FROM transactionlist WHERE transid = " +
             std::to_string(transid) + ";";
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::SetTransactionStatus:get accountid");

  const auto accountid = static_cast<std::uint32_t>(query.get_int_field(0));
  query.finalize();

  command = "UPDATE account_";
  command += std::to_string(accountid) + " SET status = ";

  if (status == TransactionStatus::open) {
    command += "'Open' ";
  } else if (status == TransactionStatus::reconciled) {
    command += "'Reconciled' ";
  } else {
    command += "'Cleared'";
  }

  command += "WHERE transid = " + std::to_string(transid) + ";";
  db_command(command.c_str(), "Database::SetTransactionStatus:set status");

  // NewGUI port: the ID instead of a pointer to a TransactionData on this
  // stack, as in add_transaction()
  Message msg;
  std::ignore =
      msg.add_int32("accountid", static_cast<std::int32_t>(accountid));
  std::ignore = msg.add_int32("id", static_cast<std::int32_t>(transid));
  notify(watch_change | watch_transaction, &msg);
}

bool Database::get_transfer_counterpart(const std::uint32_t& transid,
                                        TransactionData& data) {
  std::string command;
  command += "SELECT accountid FROM transactionlist WHERE transid = " +
             std::to_string(transid) + " AND " +
             "accountid != " + std::to_string(data.get_account()->get_id()) +
             ";";
  CppSQLite3Query query = db_query(
      command.c_str(), "Database::SetTransferCounterpart:get accountid");

  const auto accountid = static_cast<std::uint32_t>(query.get_int_field(0));
  query.finalize();

  data.set_account(account_by_id(accountid));

  return get_transaction(transid, data);
}

std::int32_t Database::get_transfer_destination(
    const std::uint32_t& transid, const std::uint32_t& accountid) {
  std::string command;
  command = std::format(
      "SELECT accountid FROM transactionlist WHERE transid = {} AND "
      "accountid != {};",
      transid, accountid);
  CppSQLite3Query query = db_query(
      command.c_str(), "Database::GetTransferDestination:get accountid");

  if (query.eof()) {
    return -1;
  }

  const std::int32_t destination = query.get_int_field(0);
  query.finalize();

  return destination;
}

void Database::add_scheduled_transaction(const ScheduledTransData& data,
                                         const bool& newid) {
  if (!data.is_valid()) {
    return;
  }

  std::uint32_t id = 0;
  if (newid) {
    id = static_cast<std::uint32_t>(get_last_key("scheduledlist", "transid"));
    id++;
  } else {
    id = data.get_id();
  }

  time_t nextdate = data.get_next_due_date();
  if (nextdate == 0) {
    switch (data.get_interval()) {
      case TransactionInterval::monthly: {
        nextdate = increment_date_by_month(data.date());
        break;
      }
      case TransactionInterval::weekly: {
        nextdate = increment_date_by_week(data.date());
        break;
      }
      case TransactionInterval::quarterly: {
        nextdate = increment_date_by_quarter(data.date());
        break;
      }
      case TransactionInterval::annually: {
        nextdate = increment_date_by_year(data.date());
        break;
      }
      default: {
        show_bug(
            "Unknown scheduled value in Database::AddScheduledTransaction()");
        break;
      }
    }
  }

  if (data.count_categories() == 1) {
    insert_sched_transaction(id, data.get_account()->get_id(), data.date(),
                             data.type(), data.payee(), data.amount(),
                             data.name_at(0), data.memo(), data.get_interval(),
                             nextdate, data.get_count(),
                             data.get_destination());
  } else {
    // We are disabling notifications for the moment so that we don't end up
    // with multiple single-category transaction entries in the transaction
    // view.
    set_notify(false);
    for (std::int32_t i = 0; i < data.count_categories() - 1; i++) {
      // We have to be careful here because we have the potential to be adding
      // multiple categories.
      insert_sched_transaction(id, data.get_account()->get_id(), data.date(),
                               data.type(), data.payee(), data.amount_at(i),
                               data.name_at(i), data.memo_at(i),
                               data.get_interval(), nextdate, data.get_count(),
                               data.get_destination());
    }

    // We now re-enable notifications and add the final transaction entry. This
    // will cause everyone to be notified of what really is just 1 transaction
    // that has multiple categories
    set_notify(true);
    const std::int32_t index = data.count_categories() - 1;
    insert_sched_transaction(id, data.get_account()->get_id(), data.date(),
                             data.type(), data.payee(), data.amount_at(index),
                             data.name_at(index), data.memo_at(index),
                             data.get_interval(), nextdate, data.get_count(),
                             data.get_destination());
  }
}

void Database::remove_scheduled_transaction(const std::uint32_t& id) {
  std::string command = "DELETE FROM scheduledlist WHERE transid = ";
  command += std::to_string(id) + ";";
  db_command(command.c_str(), "Database::RemoveScheduledTransactionStatus");

  // TODO(after-port): notify the observers, as adding a scheduled
  // transaction does
}

bool Database::get_scheduled_transaction(const std::uint32_t& transid,
                                         ScheduledTransData& data) {
  std::string command;
  CppSQLite3Query query;

  command =
      "SELECT accountid,date,payee,amount,category,memo,type,nextdate,"
      "count,interval,destination FROM scheduledlist WHERE transid = ";
  command += std::to_string(transid) + ";";
  query = db_query(command.c_str(),
                   "Database::GetScheduledTransaction:get transaction data");

  if (query.eof()) {
    return false;
  }

  // NewGUI port: a scheduled transaction of an account that does not exist
  // (a ledger changed elsewhere) was read through a null pointer
  Account* account =
      account_by_id(static_cast<std::uint32_t>(query.get_int_field(0)));
  if (account == nullptr) {
    return false;
  }

  data.make_empty();
  data.set_account(account);
  const Locale loc = locale_for_account(account->get_id());

  data.set_id(transid);
  data.set_date(query.get_int64_field(1));
  data.set_payee(query.get_string_field(2));
  data.set_type(query.get_string_field(6));
  data.set_next_due_date(query.get_int64_field(7));
  data.set_count(query.get_int_field(8));
  // NewGUI port: an interval the enum does not know is
  // TransactionInterval::unknown (is_valid() is false), not a value outside the
  // enum
  const int interval = query.get_int_field(9);
  data.set_interval(
      interval >= 0 &&
              std::cmp_less(interval,
                            std::to_underlying(TransactionInterval::unknown))
          ? static_cast<TransactionInterval>(interval)
          : TransactionInterval::unknown);
  data.set_destination(static_cast<std::int32_t>(query.get_int64_field(10)));
  while (!query.eof()) {
    Fixed f;
    f.set_premultiplied(query.get_int64_field(3));

    data.add_category(query.get_string_field(4), f, true);

    if (!query.field_is_null(4)) {
      data.set_memo_at(data.count_categories() - 1, query.get_string_field(5));
    }

    query.next_row();
  }

  if ((data.count_categories() == 1) && strlen(data.memo_at(0)) > 0) {
    data.set_memo(data.memo_at(0));
  }

  return true;
}

std::uint32_t Database::count_scheduled_transactions() {
  CppSQLite3Query query =
      db_query("SELECT COUNT(*) FROM scheduledlist",
               "ScheduleListView::RefreshScheduleList: count transactions");
  if (query.eof()) {
    return 0;
  }

  return static_cast<std::uint32_t>(query.get_int64_field(0));
}

std::uint32_t Database::count_scheduled_transactions(int accountid) {
  std::string command;
  command = std::format(
      "SELECT COUNT(*) FROM scheduledlist WHERE accountid = {} OR destination "
      "= {};",
      accountid, accountid);
  CppSQLite3Query query =
      db_query(command.c_str(), "Database::CountScheduledTransactions");

  if (query.eof()) {
    return 0;
  }

  return static_cast<std::uint32_t>(query.get_int64_field(0));
}

bool Database::insert_sched_transaction(
    const std::uint32_t& id, const std::uint32_t& accountid,
    const time_t& startdate, const TransactionType& type, const char* payee,
    const Fixed& amount, const char* category, const char* memo,
    const TransactionInterval& interval, const time_t& nextdate,
    const std::int32_t& count, const std::int32_t& destination) {
  // Internal method. No locking required
  if ((payee == nullptr) || (category == nullptr)) {
    return false;
  }

  const std::int64_t timestamp = real_time_clock_usecs();

  CppSQLite3Buffer buf_sql;
  const std::string memo_text = memo != nullptr ? memo : "";
  buf_sql.format("INSERT INTO scheduledlist VALUES(%" PRId64
                 ", %u, %u, %" PRId64 ", %Q, %Q, %" PRId64
                 ", %Q, %Q, %u, %d, %" PRId64 ", %i);",
                 timestamp, accountid, id, static_cast<std::int64_t>(startdate),
                 type.type(), payee, amount.as_fixed(), category,
                 memo_text.c_str(), static_cast<std::uint32_t>(interval), count,
                 static_cast<std::int64_t>(nextdate), destination);
  const CppSQLite3Query query =
      db_query(buf_sql, "Database::InsertSchedTransaction:insert into table");
  // TODO(after-port): enter the destination of a scheduled transfer into the
  // other account

  return true;
}

namespace {

// The last key of an empty table: the first key is then 0.
constexpr std::int32_t no_key = -1;

}  // namespace

std::int32_t Database::get_last_key(const char* table, const char* column) {
  // Internal method. No locking required
  if ((table == nullptr) || (column == nullptr)) {
    return no_key;
  }

  std::string command;
  command +=
      std::string("SELECT ") + column + " FROM " + table + " ORDER BY 1;";
  CppSQLite3Query query = db_query(command.c_str(), "Database::GetLastKey");

  int value = no_key;
  while (!query.eof()) {
    value = query.get_int_field(0);
    query.next_row();
  }
  return value;
}

void Database::add_category(const char* name, const bool& isexpense) {
  if ((name == nullptr) || has_category(name)) {
    return;
  }

  if (i_compare(name, LIBNGUI_TRANSLATE_ALL(
                          "Split", "CommonTerms",
                          "The noun 'split', as in 'a split-category'")) == 0) {
    return;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("INSERT INTO categorylist VALUES(%Q, %i)", name,
                 (isexpense ? 0 : 1));
  const CppSQLite3Query query = db_query(buf_sql, "Database::AddCategory");
}

void Database::remove_category(const char* name) {
  if ((name == nullptr) || !has_category(name)) {
    return;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("DELETE FROM categorylist WHERE name = %Q;", name);
  const CppSQLite3Query query = db_query(buf_sql, "Database::RemoveCategory");
}

bool Database::rename_category(const char* oldname, const char* newname) {
  if (oldname == nullptr || newname == nullptr) {
    return false;
  }

  if (strcmp(oldname, newname) == 0) {
    return false;
  }

  if (!has_category(oldname) || has_category(newname)) {
    return false;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("UPDATE categorylist SET name = %Q WHERE name = %Q", newname,
                 oldname);
  const CppSQLite3Query query = db_query(buf_sql, "Database::RenameCategory");

  return true;
}

bool Database::has_category(const char* name) {
  std::string command;
  CppSQLite3Query query;

  if ((name == nullptr) || strlen(name) == 0) {
    command = "SELECT * FROM categorylist;";
    query = db_query(command.c_str(), "Database::HasCategory:find category");

    while (!query.eof()) {
      const std::string cat = query.get_string_field(0);
      if (count_chars(cat) == 0) {
        return true;
      }

      query.next_row();
    }

    return false;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("SELECT name FROM categorylist WHERE name = %Q", name);
  query = db_query(buf_sql, "Database::HasCategory:find category");

  return !query.eof();
}

bool Database::is_category_expense(const char* name) {
  if (name == nullptr) {
    return false;
  }

  if (!has_category(name)) {
    show_bug("Called IsCategoryExpense on a nonexistent category");
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("SELECT type FROM categorylist WHERE name = %Q", name);
  CppSQLite3Query query = db_query(buf_sql, "Database::IsCategoryExpense");

  if (query.eof()) {
    show_bug("Called IsCategoryExpense and search had no results");
  }

  const int value = query.get_int_field(0);
  return (value == 0);
}

void Database::set_category_expense(const char* name, const bool& isexpense) {
  if ((name == nullptr) || !has_category(name)) {
    return;
  }

  CppSQLite3Buffer buf_sql;
  buf_sql.format("UPDATE categorylist SET type = %i WHERE name = %Q;",
                 (isexpense ? 0 : 1), name);
  db_command(buf_sql, "Database::SetCategoryExpense");
}

void Database::recategorize_transactions(const char* from, const char* to) {
  if (!has_category(from)) {
    return;
  }

  if (!has_category(to)) {
    add_category(to, is_category_expense(from));
  }

  notify(watch_mass_edit, nullptr);

  for (std::int32_t i = 0; i < count_accounts(); i++) {
    Account* acc = account_at(i);
    if (acc == nullptr) {
      continue;
    }

    CppSQLite3Buffer buf_sql;
    std::string account;
    account += "account_" + std::to_string(acc->get_id());
    buf_sql.format("UPDATE %s SET category = %Q WHERE category = %Q;",
                   account.c_str(), to, from);
    db_command(buf_sql, "Database::RecategorizeTransactions");
  }

  notify(watch_mass_edit, nullptr);
}

std::string account_type_to_string(const AccountType& type) {
  switch (type) {
    case AccountType::bank:
      return "Bank";
    case AccountType::credit:
      return "Credit";
    default:
      return "Unknown";
  }
}

namespace {

// This will prevent SQL injection attacks: a character or word and its
// escaped form.
struct Escape {
  std::string_view plain;
  std::string_view escaped;
};

constexpr std::array illegal_characters{
    Escape{.plain = "!", .escaped = "£21£"},
    Escape{.plain = "@", .escaped = "£40£"},
    Escape{.plain = "#", .escaped = "£23£"},
    Escape{.plain = "$", .escaped = "£24£"},
    Escape{.plain = "%", .escaped = "£25£"},
    Escape{.plain = "^", .escaped = "£5e£"},
    Escape{.plain = "&", .escaped = "£26£"},
    Escape{.plain = "*", .escaped = "£2a£"},
    Escape{.plain = "(", .escaped = "£28£"},
    Escape{.plain = ")", .escaped = "£29£"},
    Escape{.plain = "-", .escaped = "£2d£"},
    Escape{.plain = "+", .escaped = "£2b£"},
    Escape{.plain = "=", .escaped = "£3d£"},
    Escape{.plain = "{", .escaped = "£7b£"},
    Escape{.plain = "}", .escaped = "£7d£"},
    Escape{.plain = "[", .escaped = "£5b£"},
    Escape{.plain = "]", .escaped = "£5d£"},
    Escape{.plain = "\\", .escaped = "£5c£"},
    Escape{.plain = "|", .escaped = "£7c£"},
    Escape{.plain = ";", .escaped = "£3b£"},
    Escape{.plain = ":", .escaped = "£3a£"},
    Escape{.plain = "'", .escaped = "£27£"},
    Escape{.plain = "\"", .escaped = "£22£"},
    Escape{.plain = "<", .escaped = "£3c£"},
    Escape{.plain = ">", .escaped = "£3e£"},
    Escape{.plain = ",", .escaped = "£2c£"},
    Escape{.plain = ".", .escaped = "£2e£"},
    Escape{.plain = "/", .escaped = "£2f£"},
    Escape{.plain = "?", .escaped = "£3f£"},
    Escape{.plain = "`", .escaped = "£60£"},
    Escape{.plain = "~", .escaped = "£7e£"},
    Escape{.plain = " ", .escaped = "£20£"}};

constexpr std::array illegal_words{
    Escape{.plain = " select ", .escaped = " ¥select "},
    Escape{.plain = " drop ", .escaped = " ¥drop "},
    Escape{.plain = " create ", .escaped = " ¥create "},
    Escape{.plain = " delete ", .escaped = " ¥delete "},
    Escape{.plain = " where ", .escaped = " ¥where "},
    Escape{.plain = " update ", .escaped = " ¥update "},
    Escape{.plain = " order ", .escaped = " ¥order "},
    Escape{.plain = " by ", .escaped = " ¥by "},
    Escape{.plain = " and ", .escaped = " ¥and "},
    Escape{.plain = " or ", .escaped = " ¥or "},
    Escape{.plain = " in ", .escaped = " ¥in "},
    Escape{.plain = " between ", .escaped = " ¥between "},
    Escape{.plain = " aliases ", .escaped = " ¥aliases "},
    Escape{.plain = " join ", .escaped = " ¥join "},
    Escape{.plain = " union ", .escaped = " ¥union "},
    Escape{.plain = " alter ", .escaped = " ¥alter "},
    Escape{.plain = " functions ", .escaped = " ¥functions "},
    Escape{.plain = " group ", .escaped = " ¥group "},
    Escape{.plain = " into ", .escaped = " ¥into "},
    Escape{.plain = " view ", .escaped = " ¥view "}};

}  // namespace

std::string reportable_error(CppSQLite3Exception& exception) {
  const int code = exception.error_code();
  return std::string(CppSQLite3Exception::error_code_as_string(code)) + "[" +
         std::to_string(code) + "]";
}

std::string escape_illegal_characters(const char* instr) {
  // Because the £ symbol isn't allowed in a category but is a valid database
  // character, we'll use it as the escape character for illegal characters

  std::string string(instr != nullptr ? instr : "");
  if (count_chars(string) < 1) {
    return string;
  }

  remove_all(string, "£");
  remove_all(string, "¥");

  for (const auto& [plain, escaped] : illegal_characters) {
    replace_all(string, plain, escaped);
  }

  // Just to make sure that reserved words aren't used, we'll prefix them with
  // the ¥ character for the same reasons that we used £ with bad characters
  for (const auto& [plain, escaped] : illegal_words) {
    replace_all(string, plain, escaped);
  }
  return string;
}

std::string deescape_illegal_characters(const char* instr) {
  std::string string(instr != nullptr ? instr : "");
  if (count_chars(string) < 1) {
    return string;
  }

  for (const auto& [plain, escaped] : illegal_characters) {
    replace_all(string, escaped, plain);
  }

  // Just to make sure that reserved words aren't used, we'll prefix them with
  // the ¥ character for the same reasons that we used £ with bad characters
  for (const auto& [plain, escaped] : illegal_words) {
    replace_all(string, escaped, plain);
  }
  return string;
}

void Database::db_command(const char* command, const char* functionname) {
  if (command == nullptr) {
    show_bug("NULL database command in Database::DBCommand");
  }
  if (functionname == nullptr) {
    show_bug("NULL function name in Database::DBCommand");
  }

  try {
    db_.exec_dml(command);
  } catch (CppSQLite3Exception& e) {
    // NewGUI port: the message and the command only on the terminal, see
    // reportable_error()
    std::cout << "Database Exception in " << functionname << ".\n\n"
              << e.error_message()
              << "\n\nDatabase Exception Command: " << command << "\n\n";
    const std::string msg = std::string("Database Exception in ") +
                            functionname + ": " + reportable_error(e) + "\n";
    show_bug(msg.c_str());
  }
}

CppSQLite3Query Database::db_query(const char* query,
                                   const char* functionname) {
  if (query == nullptr) {
    show_bug("NULL database command in Database::DBQuery");
  }
  if (functionname == nullptr) {
    show_bug("NULL function name in Database::DBQuery");
  }

  try {
    return db_.exec_query(query);
  } catch (CppSQLite3Exception& e) {
    // NewGUI port: the message and the query only on the terminal, see
    // reportable_error()
    std::cout << "Database Exception in " << functionname << ".\n\n"
              << e.error_message() << "\n\nDatabase Exception Query: " << query
              << "\n\n";
    const std::string msg = std::string("Database Exception in ") +
                            functionname + ": " + reportable_error(e) + "\n";
    show_bug(msg.c_str());
  }
  // this will never be reached - just to shut up the compiler
  return {};
}

Status Database::apply_migrations() {
  int current_version = 0;

  // Look for db_version, create if it doesn't exist. Set version to 0,
  // all migrations will be applied.
  if (!db_.table_exists("db_version")) {
    if (create_db_backup(current_version) != Status::ok) {
      return Status::error;
    }

    db_command("CREATE TABLE db_version (version INTEGER PRIMARY KEY);",
               "Database::ApplyMigrations:create db_version");
    db_command("INSERT INTO db_version (version) VALUES (0);",
               "Database::ApplyMigrations:insert db_version");
  } else {
    // Get current db_version
    CppSQLite3Query query =
        db_query("SELECT version FROM db_version",
                 "Database::ApplyMigrations: get currentVersion");

    if (query.eof()) {
      return Status::error;
    }

    current_version = query.get_int_field(0);
  }

  // Apply all missing migrations
  if (current_version < 1) {
    // Remove unused tables from accountlocale
    db_command("ALTER TABLE accountlocale DROP COLUMN dateformat;",
               "Database::ApplyMigrations: accountlocale:remove dateformat");
    db_command("ALTER TABLE accountlocale DROP COLUMN dateseparator;",
               "Database::ApplyMigrations: accountlocale:remove dateseparator");
    db_command(
        "ALTER TABLE accountlocale DROP COLUMN currencyseparator;",
        "Database::ApplyMigrations: accountlocale:remove currencyseparator");
    // Set decimal count to 2 by default
    db_command("UPDATE accountlocale SET currencydecimal = 2;",
               "Database::ApplyMigrations: accountlocale:set default currency "
               "decimal");

    // Add column for transfer destination in scheduled transactions
    db_command(
        "ALTER TABLE scheduledlist ADD COLUMN destination;",
        "Database::ApplyMigrations: scheduledlist:add destination column");

    // TODO(after-port): drop the unused table of default date settings (the
    // system's settings are always used) once DROP TABLE no longer fails with
    // "SQLITE_LOCKED[6]: database table is locked"
    // db_command("DROP TABLE defaultlocale;",
    //      "Database::ApplyMigrations: defaultlocale:remove dateformat");

    // Deescape database
    if (!(deescape_database() == Status::ok)) {
      return Status::error;
    }
    // Update version number
    db_command("UPDATE db_version SET version = 1;",
               "Database::ApplyMigrations:update version");
  }

  return Status::ok;
}

Status Database::create_db_backup(std::int32_t version) {
  // NewGUI port: the file being opened, not the default ledger in the
  // settings (settings_path / "MyAccountData"), as the original copied:
  // a ledger opened from elsewhere was migrated without a backup of its
  // own, and without a default ledger its migration failed
  const std::filesystem::path source_path = path_;
  std::filesystem::path destination_path = source_path;
  destination_path += "_backup_" + std::to_string(version);

  // Copy the database file to the backup
  std::error_code error;
  if (!std::filesystem::is_regular_file(source_path, error)) {
    return Status::error;
  }
  if (!std::filesystem::copy_file(
          source_path, destination_path,
          std::filesystem::copy_options::overwrite_existing, error)) {
    return Status::error;
  }

  return Status::ok;
}

Status Database::deescape_database() {
  CppSQLite3Buffer buf_sql;
  CppSQLite3Query query;
  CppSQLite3Query transaction_query;
  std::string name;
  std::string payee;
  std::string category;
  std::string memo;
  // Deescape account names
  query = db_query("SELECT name, accountid FROM accountlist",
                   "Database::DeescapeDatabase:account names");
  while (!query.eof()) {
    name = deescape_illegal_characters(query.get_string_field(0));
    const auto id = static_cast<std::uint32_t>(query.get_int_field(1));
    buf_sql.format("UPDATE accountlist SET name = %Q WHERE accountid = %i;",
                   name.c_str(), id);
    db_command(buf_sql, "Database::DeescapeDatabase:account names");

    // Deescape transactions for current account
    buf_sql.format(
        "SELECT timestamp, payee, category, memo FROM account_%" PRIu32, id);
    transaction_query =
        db_query(buf_sql, "Database::DeescapeDatabase:account data");
    while (!transaction_query.eof()) {
      payee =
          deescape_illegal_characters(transaction_query.get_string_field(1));
      category =
          deescape_illegal_characters(transaction_query.get_string_field(2));
      memo = deescape_illegal_characters(transaction_query.get_string_field(3));

      buf_sql.format("UPDATE account_%" PRIu32
                     " SET payee = %Q, category = %Q, memo = %Q"
                     "WHERE timestamp = %" PRId64 ";",
                     id, payee.c_str(), category.c_str(), memo.c_str(),
                     transaction_query.get_int64_field(0));
      db_command(buf_sql, "Database::DeescapeDatabase:account details");
      transaction_query.next_row();
    }

    // Deescape transactionlist
    buf_sql.format("SELECT timestamp, category FROM account_%" PRIu32, id);
    transaction_query =
        db_query(buf_sql, "Database::DeescapeDatabase:transactionlist");
    while (!transaction_query.eof()) {
      category =
          deescape_illegal_characters(transaction_query.get_string_field(1));

      buf_sql.format(
          "UPDATE transactionlist SET category = %Q WHERE timestamp = %" PRId64
          ";",
          category.c_str(), transaction_query.get_int64_field(0));
      db_command(buf_sql, "Database::DeescapeDatabase:transactionlist");
      transaction_query.next_row();
    }

    query.next_row();
  }

  // Deescape categories
  query =
      db_query("SELECT name FROM categorylist;", "Database::DeescapeDatabase");
  std::string original_name;
  while (!query.eof()) {
    original_name = query.get_string_field(0);
    name = deescape_illegal_characters(original_name.c_str());
    buf_sql.format("UPDATE categorylist SET name = %Q WHERE name = %Q;",
                   name.c_str(), original_name.c_str());
    db_command(buf_sql, "Database::DeescapeDatabase:update category");
    query.next_row();
  }

  // Deescape scheduled transactions
  query = db_query("SELECT transid, payee, category, memo FROM scheduledlist;",
                   "Database::DeescapeDatabase:scheduledlist");
  while (!query.eof()) {
    payee = deescape_illegal_characters(query.get_string_field(1));
    category = deescape_illegal_characters(query.get_string_field(2));
    memo = deescape_illegal_characters(query.get_string_field(3));

    buf_sql.format(
        "UPDATE scheduledlist SET payee = %Q, category = %Q, memo = %Q"
        "WHERE transid = %i;",
        payee.c_str(), category.c_str(), memo.c_str(), query.get_int_field(0));
    db_command(buf_sql, "Database::DeescapeDatabase:scheduledlist");
    query.next_row();
  }

  // Deescape budget entries
  query = db_query("SELECT entryid, category FROM budgetlist;",
                   "Database::DeescapeDatabase:budgetlist");
  while (!query.eof()) {
    category = deescape_illegal_characters(query.get_string_field(1));

    buf_sql.format(
        "UPDATE budgetlist SET category = %Q"
        "WHERE entryid = %i;",
        category.c_str(), query.get_int_field(0));
    db_command(buf_sql, "Database::DeescapeDatabase:budgetlist");
    query.next_row();
  }

  return Status::ok;
}

bool is_internal_category(const char* category) {
  if (category == nullptr) {
    return false;
  }
  const std::array internal_categories{
      LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"),
      LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"),
      LIBNGUI_TRANSLATE_ALL("Split", "CommonTerms",
                            "The noun 'split', as in 'a split-category'"),
      LIBNGUI_TRANSLATE_CONTEXT("Transfer", "CommonTerms"),
      LIBNGUI_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"),
      LIBNGUI_TRANSLATE_CONTEXT("Opening balance", "CommonTerms")};
  return std::ranges::any_of(internal_categories, [category](const char* name) {
    return i_compare(name, category) == 0;
  });
}

}  // namespace capitalbe_app
