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

#include <ngui/Locker.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <time.h>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/notifier.hpp>

class Fixed;
class BudgetEntry;
class TransactionType;
class TransactionData;
class ScheduledTransData;

enum category_type { EXPENSES = 0, INCOME };

std::string AccountTypeToString(const AccountType& type);
bool IsInternalCategory(const char* category);

class Database : public Notifier {
 public:
  Database(const char* file = NULL);
  ~Database();

  // ---------------------------------------------------------------------------
  // Old API functions (list-based)
  // ---------------------------------------------------------------------------
  Account* SetCurrentAccount(const int32& index);
  int32 SetCurrentAccount(Account* account);

  Account* CurrentAccount() const { return fCurrent; }

  Account* AccountAt(int32 index) {
    return index >= 0 && index < CountAccounts()
               ? fList[static_cast<size_t>(index)].get()
               : NULL;
  }

  Account* AccountByName(const char* name);
  Account* AccountByID(const uint32& accountid);

  int32 CountAccounts() { return static_cast<int32>(fList.size()); }

  void PrintToStream() const;

  int32 IndexOf(Account* acc);

  void CloseAccount(Account* item);
  void ReopenAccount(Account* item);

  bool ImportFile(const std::filesystem::path& path);
  bool ExportFile(const std::filesystem::path& path);

  // ---------------------------------------------------------------------------
  // SQLite-based functions
  // ---------------------------------------------------------------------------
  void CreateFile(const char* path);
  status_t OpenFile(const char* path);
  void CloseFile();

  Account* AddAccount(const char* name, const AccountType& type,
                      const char* status = "Open", const Locale* locale = NULL);
  bool RemoveAccount(const int& accountid);
  void RemoveAccount(Account* item);
  void RenameAccount(Account* item, const char* name);

  void AddBudgetEntry(const BudgetEntry& entry);
  bool RemoveBudgetEntry(const char* category);
  bool HasBudgetEntry(const char* category);
  bool GetBudgetEntry(const char* name, BudgetEntry& entry);
  int32 CountBudgetEntries();

  void SetAccountLocale(const uint32& accountid, const Locale& data);
  Locale LocaleForAccount(const uint32& id);
  Locale GetDefaultLocale();
  bool UsesDefaultLocale(const uint32& id);

  bool AddTransaction(const uint32& accountid, const uint32& id,
                      const time_t& date, const TransactionType& type,
                      const char* payee, const Fixed& amount,
                      const char* category, const char* memo,
                      const uint8& status = TRANS_OPEN);
  bool AddTransaction(TransactionData& data, const bool& newid = true);
  bool RemoveTransaction(const uint32& transid);
  uint32 NextTransactionID();
  bool HasTransaction(const uint32& transid);
  bool GetTransaction(const uint32& transid, TransactionData& data);
  bool GetTransaction(const uint32& transid, const uint32& accountid,
                      TransactionData& data);
  void SetTransactionStatus(const uint32& transid, const uint8& status);

  bool GetTransferCounterpart(const uint32& transid, TransactionData& data);
  int32 GetTransferDestination(const uint32& transid, const uint32& accountid);

  void AddScheduledTransaction(const ScheduledTransData& data,
                               const bool& newid = true);
  void RemoveScheduledTransaction(const uint32& id);
  bool GetScheduledTransaction(const uint32& transid, ScheduledTransData& data);
  uint32 CountScheduledTransactions();
  uint32 CountScheduledTransactions(int accountid);

  void AddCategory(const char* name, const bool& isexpense);
  void RemoveCategory(const char* name);
  bool RenameCategory(const char* oldname, const char* newname);
  bool HasCategory(const char* name);
  bool IsCategoryExpense(const char* name);
  void SetCategoryExpense(const char* name, const bool& isexpense);
  void RecategorizeTransactions(const char* from, const char* to);

  void DBCommand(const char* command, const char* functionname);
  CppSQLite3Query DBQuery(const char* query, const char* functionname);

 private:
  status_t _ApplyMigrations();
  void _ClearAccounts();
  status_t _CreateDBBackup(int32 version);
  status_t _DeescapeDatabase();
  int32 _GetLastKey(const char* table, const char* column);

  // Used to allow split scheduled transactions
  bool _InsertSchedTransaction(const uint32& id, const uint32& accountid,
                               const time_t& startdate,
                               const TransactionType& type, const char* payee,
                               const Fixed& amount, const char* category,
                               const char* memo,
                               const TransactionInterval& interval,
                               const time_t& nextdate, const int32& count = -1,
                               const int32& destination = -1);

  Account* fCurrent;
  std::vector<std::unique_ptr<Account>> fList;
  // NewGUI port: removed accounts stay alive until the database is
  // destroyed, as notifications carry their pointer to other threads.
  std::vector<std::unique_ptr<Account>> fRemovedAccounts;

  ngui::BLocker fLocker;
  std::string fPath;
  CppSQLite3DB fDB;
};

std::string EscapeIllegalCharacters(const char* string);
std::string DeescapeIllegalCharacters(const char* string);

// NewGUI port: what a bug report (ShowBug()) may say about a failed database
// call: SQLite's error code and its fixed name, e.g. "SQLITE_CONSTRAINT[19]".
// Not the error message, which may quote the statement, nor the statement:
// both can hold payees, amounts and memos, and the report is meant to be
// uploaded to a public issue tracker.
std::string ReportableError(CppSQLite3Exception& exception);

extern Locale gDefaultLocale;
extern Locale gCurrentLocale;
extern Database gDatabase;
