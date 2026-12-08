/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Fuzz target of opening a ledger file (Database::OpenFile()) and of what
// the application reads from it afterwards. A ledger is a SQLite database;
// random bytes would hardly ever be one, and SQLite itself is fuzzed
// elsewhere. What matters here is a valid file with hostile content, so the
// input is SQL: each line is applied to a ledger CapitalBe wrote itself,
// then the result is opened and read like the application does.
#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/transaction_data.hpp>

#include <sqlite3.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <source_location>
#include <string>
#include <string_view>
#include <system_error>

namespace {

bool sBugReported = false;

void RecordBug(const char*) { sBugReported = true; }

// A directory of this process for the ledgers, removed when it ends.
struct WorkDirectoryHolder {
  WorkDirectoryHolder() {
    const auto stamp =
        std::chrono::steady_clock::now().time_since_epoch().count();
    path = std::filesystem::temp_directory_path() /
           ("capitalbe-fuzz-ledger-" + std::to_string(stamp));
    std::filesystem::create_directories(path);
  }

  ~WorkDirectoryHolder() {
    std::error_code error;
    std::filesystem::remove_all(path, error);
  }

  std::filesystem::path path;
};

const std::filesystem::path& WorkDirectory() {
  static const WorkDirectoryHolder holder;
  return holder.path;
}

// Removes everything but the template: the ledger of the last input and
// the backups a migration of an old version makes beside it.
void ClearWorkDirectory(const std::filesystem::path& keep) {
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(WorkDirectory(), error)) {
    if (entry.path() != keep) {
      std::filesystem::remove_all(entry.path(), error);
    }
  }
}

TransactionData MakeTransaction(Account* account, const char* payee, long cents,
                                const char* category, time_t date) {
  TransactionData data;
  data.SetAccount(account);
  data.SetDate(date);
  data.SetType(cents < 0 ? "ATM" : "DEP");
  data.SetPayee(payee);
  data.AddCategory(category, Fixed(cents, true), true);
  data.SetMemo("memo");
  return data;
}

// A ledger as CapitalBe writes it: accounts of three types, transactions
// with a split, a closed account, a budget entry and a scheduled transaction.
const std::filesystem::path& TemplateLedger() {
  static const std::filesystem::path path = [] {
    const std::filesystem::path file = WorkDirectory() / "template";
    gDatabase.CreateFile(file.string().c_str());
    Account* checking = gDatabase.AddAccount("Checking", ACCOUNT_BANK);
    Account* card = gDatabase.AddAccount("Card", ACCOUNT_CREDIT);
    Account* wallet = gDatabase.AddAccount("Wallet", ACCOUNT_CASH);

    TransactionData groceries =
        MakeTransaction(checking, "Grocer", -1234, "Food", 1700000000);
    gDatabase.AddTransaction(groceries);
    TransactionData salary =
        MakeTransaction(checking, "Employer", 250000, "Salary", 1700100000);
    gDatabase.AddTransaction(salary);
    TransactionData split =
        MakeTransaction(card, "Store", -1000, "Garden", 1700200000);
    split.AddCategory("Home", Fixed(-500L, true), true);
    gDatabase.AddTransaction(split);
    TransactionData coffee =
        MakeTransaction(wallet, "Cafe", -350, "Food", 1700300000);
    gDatabase.AddTransaction(coffee);
    gDatabase.CloseAccount(wallet);

    gDatabase.AddBudgetEntry(
        BudgetEntry("Food", Fixed(300), BUDGET_MONTHLY, true));

    TransactionData rent =
        MakeTransaction(checking, "Landlord", -80000, "Rent", 1700400000);
    ScheduledTransData scheduled(rent, SCHEDULED_MONTHLY, 0);
    scheduled.SetNextDueDate(4102444800);  // 2100-01-01: not due while fuzzing
    gDatabase.AddScheduledTransaction(scheduled);
    gDatabase.CloseFile();
    return file;
  }();
  return path;
}

// What the SQL of an input may do to the ledger: change its content, not
// reach other files, not run for long and not allocate much.
int Authorize(void*, int action, const char* argument1, const char* argument2,
              const char*, const char*) {
  switch (action) {
    case SQLITE_ATTACH:
    case SQLITE_DETACH:
    case SQLITE_PRAGMA:
    case SQLITE_RECURSIVE:
      return SQLITE_DENY;
    case SQLITE_FUNCTION: {
      const std::string_view name = argument2 != nullptr ? argument2 : "";
      if (name == "zeroblob" || name == "randomblob" ||
          name == "load_extension") {
        return SQLITE_DENY;
      }
      return SQLITE_OK;
    }
    default:
      (void)argument1;
      return SQLITE_OK;
  }
}

int StopLongStatements(void* steps) {
  return ++*static_cast<int*>(steps) > 1000;
}

// Applies each line of \a text as SQL to the ledger at \a path; errors are
// part of the game and ignored.
void Prepare(const std::filesystem::path& path, std::string_view text) {
  sqlite3* db = nullptr;
  if (sqlite3_open_v2(path.string().c_str(), &db, SQLITE_OPEN_READWRITE,
                      nullptr) != SQLITE_OK) {
    sqlite3_close(db);
    return;
  }
  (void)sqlite3_exec(db, "PRAGMA max_page_count = 1024;", nullptr, nullptr,
                     nullptr);
  sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 1 << 20);
  sqlite3_set_authorizer(db, &Authorize, nullptr);

  std::size_t start = 0;
  while (start < text.size()) {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos) {
      end = text.size();
    }
    const std::string line(text.substr(start, end - start));
    int steps = 0;
    sqlite3_progress_handler(db, 1000, &StopLongStatements, &steps);
    (void)sqlite3_exec(db, line.c_str(), nullptr, nullptr, nullptr);
    start = end + 1;
  }
  sqlite3_close(db);
}

void VisitTransaction(const TransactionData& data, void*) {
  TransactionData copy;
  (void)gDatabase.GetTransaction(data.GetID(), copy);
  if (data.GetAccount() != nullptr) {
    (void)gDatabase.GetTransferDestination(data.GetID(),
                                           data.GetAccount()->GetID());
  }
}

// Reads what the application reads after opening a ledger: the accounts
// with their balances, transactions and autocompletion, the categories,
// the budget and the scheduled transactions.
void ReadLedger() {
  HandleScheduledTransactions();

  const time_t now = 1750000000;
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    (void)account->Balance();
    (void)account->BalanceAt(now);
    (void)account->BalanceAtTransaction(now, "Grocer");
    (void)account->CountTransactions();
    (void)account->AutocompletePayee("G");
    (void)account->AutocompleteCategory("F");
    (void)account->GetLocale();
    account->DoForEachTransaction(&VisitTransaction, nullptr);
    (void)gDatabase.CountScheduledTransactions(
        static_cast<int>(account->GetID()));
  }

  CppSQLite3Query categories =
      gDatabase.DBQuery("SELECT name FROM categorylist", "fuzz");
  while (!categories.eof()) {
    const std::string name = categories.getStringField(0);
    (void)gDatabase.IsCategoryExpense(name.c_str());
    categories.nextRow();
  }
  categories.finalize();

  (void)gDatabase.CountBudgetEntries();
  CppSQLite3Query budget =
      gDatabase.DBQuery("SELECT category FROM budgetlist", "fuzz");
  while (!budget.eof()) {
    BudgetEntry entry;
    (void)gDatabase.GetBudgetEntry(budget.getStringField(0), entry);
    budget.nextRow();
  }
  budget.finalize();

  (void)gDatabase.CountScheduledTransactions();
  CppSQLite3Query scheduled =
      gDatabase.DBQuery("SELECT transid FROM scheduledlist", "fuzz");
  while (!scheduled.eof()) {
    ScheduledTransData data;
    (void)gDatabase.GetScheduledTransaction(
        static_cast<uint32>(scheduled.getInt64Field(0)), data);
    scheduled.nextRow();
  }
  scheduled.finalize();
}

// Aborts on a broken invariant: a finding in the fuzz build, a failed test
// in the regression run.
void Check(bool invariant,
           std::source_location where = std::source_location::current()) {
  if (!invariant) {
    std::fprintf(stderr, "%s:%u: fuzz invariant failed\n", where.file_name(),
                 static_cast<unsigned>(where.line()));
    std::abort();
  }
}

}  // namespace

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  // What is tested: opening a ledger (Database::OpenFile()) that a line-by-line
  //   SQL input changed after CapitalBe wrote it (accounts of three types, a
  //   split, a closed account, a budget entry, a scheduled transaction), then
  //   what the application reads from it: the scheduled transactions that are
  //   due, the accounts with their balances, transactions and transfer
  //   destinations, the categories and the budget.
  // Success criteria: the ledger as CapitalBe wrote it (the empty input) opens
  //   and reads without a database error (ShowBug()); with any input, opening
  //   and reading end, without a crash and, under the sanitizers of the
  //   libFuzzer build, without a memory error or undefined behavior.
  // Why it matters: a ledger file can come from elsewhere (a backup, a
  //   download, a file written by another version) and is read without further
  //   checks; its content decides the queries and the amounts CapitalBe works
  //   with.
  SetBugHandler(&RecordBug);
  const std::filesystem::path& source = TemplateLedger();
  const std::filesystem::path ledger = WorkDirectory() / "ledger";
  ClearWorkDirectory(source);
  std::error_code error;
  std::filesystem::copy_file(source, ledger, error);
  Check(!error);

  Prepare(ledger, std::string_view(reinterpret_cast<const char*>(data), size));

  sBugReported = false;
  if (gDatabase.OpenFile(ledger.string().c_str()) == B_OK) {
    // speed only: no waiting for the disk while due transactions are booked
    gDatabase.DBCommand("PRAGMA synchronous = OFF;", "fuzz");
    ReadLedger();
  }
  if (size == 0) {
    Check(!sBugReported);
  }

  gDatabase.CloseFile();
  SetBugHandler(nullptr);
  return 0;
}
