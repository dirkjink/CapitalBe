/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <time.h>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/notifier.hpp>

namespace capitalbe_app {

class Fixed;
class BudgetEntry;
class TransactionType;
class TransactionData;
class ScheduledTransData;

enum class CategoryType : std::uint8_t { expenses, income };

std::string account_type_to_string(const AccountType& type);
bool is_internal_category(const char* category);

class Database : public Notifier {
 public:
  Database(const char* path = nullptr);

  // ---------------------------------------------------------------------------
  // Old API functions (list-based)
  // ---------------------------------------------------------------------------
  Account* set_current_account(const int32& index);
  int32 set_current_account(Account* account);

  [[nodiscard]] Account* current_account() const { return current_; }

  Account* account_at(int32 index) {
    return index >= 0 && index < count_accounts()
               ? list_[static_cast<size_t>(index)].get()
               : nullptr;
  }

  Account* account_by_name(const char* name);
  Account* account_by_id(const uint32& accountid);

  int32 count_accounts() { return static_cast<int32>(list_.size()); }

  void print_to_stream() const;

  int32 index_of(Account* acc);

  void close_account(Account* item);
  void reopen_account(Account* item);

  bool import_file(const std::filesystem::path& path);
  static bool export_file(const std::filesystem::path& path);

  // ---------------------------------------------------------------------------
  // SQLite-based functions
  // ---------------------------------------------------------------------------
  void create_file(const char* path);
  Status open_file(const char* path);
  void close_file();

  Account* add_account(const char* name, const AccountType& type,
                       const char* status = "Open",
                       const Locale* locale = nullptr);
  bool remove_account(const int& accountid);
  void remove_account(Account* account);
  void rename_account(Account* item, const char* name);

  void add_budget_entry(const BudgetEntry& entry);
  bool remove_budget_entry(const char* category);
  bool has_budget_entry(const char* category);
  bool get_budget_entry(const char* name, BudgetEntry& entry);
  int32 count_budget_entries();

  void set_account_locale(const uint32& accountid, const Locale& data);
  Locale locale_for_account(const uint32& id);
  Locale get_default_locale();
  bool uses_default_locale(const uint32& id);

  bool add_transaction(const uint32& accountid, const uint32& id,
                       const time_t& date, const TransactionType& type,
                       const char* payee, const Fixed& amount,
                       const char* category, const char* memo,
                       TransactionStatus status = TransactionStatus::open);
  bool add_transaction(TransactionData& data, const bool& newid = true);
  bool remove_transaction(const uint32& transid);
  uint32 next_transaction_id();
  bool has_transaction(const uint32& transid);
  bool get_transaction(const uint32& transid, TransactionData& data);
  bool get_transaction(const uint32& transid, const uint32& accountid,
                       TransactionData& data);
  void set_transaction_status(const uint32& transid, TransactionStatus status);

  bool get_transfer_counterpart(const uint32& transid, TransactionData& data);
  int32 get_transfer_destination(const uint32& transid,
                                 const uint32& accountid);

  void add_scheduled_transaction(const ScheduledTransData& data,
                                 const bool& newid = true);
  void remove_scheduled_transaction(const uint32& id);
  bool get_scheduled_transaction(const uint32& transid,
                                 ScheduledTransData& data);
  uint32 count_scheduled_transactions();
  uint32 count_scheduled_transactions(int accountid);

  void add_category(const char* name, const bool& isexpense);
  void remove_category(const char* name);
  bool rename_category(const char* oldname, const char* newname);
  bool has_category(const char* name);
  bool is_category_expense(const char* name);
  void set_category_expense(const char* name, const bool& isexpense);
  void recategorize_transactions(const char* from, const char* to);

  void db_command(const char* command, const char* functionname);
  CppSQLite3Query db_query(const char* query, const char* functionname);

 private:
  Status apply_migrations();
  void clear_accounts();
  Status create_db_backup(int32 version);
  Status deescape_database();
  int32 get_last_key(const char* table, const char* column);

  // Used to allow split scheduled transactions
  bool insert_sched_transaction(const uint32& id, const uint32& accountid,
                                const time_t& startdate,
                                const TransactionType& type, const char* payee,
                                const Fixed& amount, const char* category,
                                const char* memo,
                                const TransactionInterval& interval,
                                const time_t& nextdate, const int32& count = -1,
                                const int32& destination = -1);

  Account* current_{nullptr};
  std::vector<std::unique_ptr<Account>> list_;
  // NewGUI port: removed accounts stay alive until the database is
  // destroyed, as notifications carry their pointer to other threads.
  std::vector<std::unique_ptr<Account>> removed_accounts_;

  std::string path_;
  CppSQLite3DB db_;
};

std::string escape_illegal_characters(const char* instr);
std::string deescape_illegal_characters(const char* instr);

// NewGUI port: what a bug report (show_bug()) may say about a failed database
// call: SQLite's error code and its fixed name, e.g. "SQLITE_CONSTRAINT[19]".
// Not the error message, which may quote the statement, nor the statement:
// both can hold payees, amounts and memos, and the report is meant to be
// uploaded to a public issue tracker.
std::string reportable_error(CppSQLite3Exception& exception);

// The locale of the system, for currency and date formatting.
Locale& default_locale();
// The locale of the active account.
Locale& current_locale();
// All financial data of CapitalBe.
Database& database();

}  // namespace capitalbe_app
