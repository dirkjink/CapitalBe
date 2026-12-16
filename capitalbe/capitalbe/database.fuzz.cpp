/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
// Fuzz target of opening a ledger file (Database::open_file()) and of what
// the application reads from it afterwards. A ledger is a SQLite database;
// random bytes would hardly ever be one, and SQLite itself is fuzzed
// elsewhere. What matters here is a valid file with hostile content, so the
// input is SQL: each line is applied to a ledger CapitalBe wrote itself,
// then the result is opened and read like the application does.
#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <sqlite3.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <source_location>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>

namespace capitalbe_app {

namespace {

// Whether the code under test reported a bug (show_bug()).
bool& bug_reported() {
  static bool reported = false;
  return reported;
}

void record_bug(const char* /*unused*/) { bug_reported() = true; }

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
  WorkDirectoryHolder(const WorkDirectoryHolder&) = delete;
  WorkDirectoryHolder(WorkDirectoryHolder&&) = delete;
  WorkDirectoryHolder& operator=(const WorkDirectoryHolder&) = delete;
  WorkDirectoryHolder& operator=(WorkDirectoryHolder&&) = delete;

  std::filesystem::path path;
};

const std::filesystem::path& work_directory() {
  static const WorkDirectoryHolder holder;
  return holder.path;
}

// Removes everything but the template: the ledger of the last input and
// the backups a migration of an old version makes beside it.
void clear_work_directory(const std::filesystem::path& keep) {
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(work_directory(), error)) {
    if (entry.path() != keep) {
      std::filesystem::remove_all(entry.path(), error);
    }
  }
}

TransactionData make_transaction(Account* account, const char* payee,
                                 long cents, const char* category,
                                 time_t date) {
  TransactionData data;
  data.set_account(account);
  data.set_date(date);
  data.set_type(cents < 0 ? "ATM" : "DEP");
  data.set_payee(payee);
  data.add_category(category, Fixed(cents, true), true);
  data.set_memo("memo");
  return data;
}

// A ledger as CapitalBe writes it: accounts of three types, transactions
// with a split, a closed account, a budget entry and a scheduled transaction.
const std::filesystem::path& template_ledger() {
  static const std::filesystem::path path = [] {
    const std::filesystem::path file = work_directory() / "template";
    database().create_file(file.string().c_str());
    Account* checking = database().add_account("Checking", AccountType::bank);
    Account* card = database().add_account("Card", AccountType::credit);
    Account* wallet = database().add_account("Wallet", AccountType::cash);

    TransactionData groceries =
        make_transaction(checking, "Grocer", -1234, "Food", 1700000000);
    database().add_transaction(groceries);
    TransactionData salary =
        make_transaction(checking, "Employer", 250000, "Salary", 1700100000);
    database().add_transaction(salary);
    TransactionData split =
        make_transaction(card, "Store", -1000, "Garden", 1700200000);
    split.add_category("Home", Fixed(-500L, true), true);
    database().add_transaction(split);
    TransactionData coffee =
        make_transaction(wallet, "Cafe", -350, "Food", 1700300000);
    database().add_transaction(coffee);
    database().close_account(wallet);

    database().add_budget_entry(
        BudgetEntry("Food", Fixed(300), BudgetPeriod::monthly, true));

    const TransactionData rent =
        make_transaction(checking, "Landlord", -80000, "Rent", 1700400000);
    ScheduledTransData scheduled(rent, TransactionInterval::monthly, 0);
    scheduled.set_next_due_date(
        4102444800);  // 2100-01-01: not due while fuzzing
    database().add_scheduled_transaction(scheduled);
    database().close_file();
    return file;
  }();
  return path;
}

// What the SQL of an input may do to the ledger: change its content, not
// reach other files, not run for long and not allocate much.
int authorize(void* /*unused*/, int action, const char* /*unused*/,
              const char* argument2, const char* /*unused*/,
              const char* /*unused*/) {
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
      return SQLITE_OK;
  }
}

int stop_long_statements(void* steps) {
  return static_cast<int>(++*static_cast<int*>(steps) > 1000);
}

// Applies each line of \a text as SQL to the ledger at \a path; errors are
// part of the game and ignored.
void prepare(const std::filesystem::path& path, std::string_view text) {
  sqlite3* db = nullptr;
  if (sqlite3_open_v2(path.string().c_str(), &db, SQLITE_OPEN_READWRITE,
                      nullptr) != SQLITE_OK) {
    sqlite3_close(db);
    return;
  }
  std::ignore = sqlite3_exec(db, "PRAGMA max_page_count = 1024;", nullptr,
                             nullptr, nullptr);
  sqlite3_limit(db, SQLITE_LIMIT_LENGTH, 1 << 20);
  sqlite3_set_authorizer(db, &authorize, nullptr);

  std::size_t start = 0;
  while (start < text.size()) {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos) {
      end = text.size();
    }
    const std::string line(text.substr(start, end - start));
    int steps = 0;
    sqlite3_progress_handler(db, 1000, &stop_long_statements, &steps);
    std::ignore = sqlite3_exec(db, line.c_str(), nullptr, nullptr, nullptr);
    start = end + 1;
  }
  sqlite3_close(db);
}

void visit_transaction(const TransactionData& data, void* /*unused*/) {
  TransactionData copy;
  std::ignore = database().get_transaction(data.get_id(), copy);
  if (data.get_account() != nullptr) {
    std::ignore = database().get_transfer_destination(
        data.get_id(), data.get_account()->get_id());
  }
}

// Reads what the application reads after opening a ledger: the accounts
// with their balances, transactions and autocompletion, the categories,
// the budget and the scheduled transactions.
void read_ledger() {
  handle_scheduled_transactions();

  const time_t now = 1750000000;
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    std::ignore = account->balance();
    std::ignore = account->balance_at(now);
    std::ignore = account->balance_at_transaction(now, "Grocer");
    std::ignore = account->count_transactions();
    std::ignore = account->autocomplete_payee("G");
    std::ignore = Account::autocomplete_category("F");
    std::ignore = account->get_locale();
    account->do_for_each_transaction(&visit_transaction, nullptr);
    std::ignore = database().count_scheduled_transactions(
        static_cast<int>(account->get_id()));
  }

  CppSQLite3Query categories =
      database().db_query("SELECT name FROM categorylist", "fuzz");
  while (!categories.eof()) {
    const std::string name = categories.get_string_field(0);
    std::ignore = database().is_category_expense(name.c_str());
    categories.next_row();
  }
  categories.finalize();

  std::ignore = database().count_budget_entries();
  CppSQLite3Query budget =
      database().db_query("SELECT category FROM budgetlist", "fuzz");
  while (!budget.eof()) {
    BudgetEntry entry;
    std::ignore =
        database().get_budget_entry(budget.get_string_field(0), entry);
    budget.next_row();
  }
  budget.finalize();

  std::ignore = database().count_scheduled_transactions();
  CppSQLite3Query scheduled =
      database().db_query("SELECT transid FROM scheduledlist", "fuzz");
  while (!scheduled.eof()) {
    ScheduledTransData data;
    std::ignore = database().get_scheduled_transaction(
        static_cast<std::uint32_t>(scheduled.get_int64_field(0)), data);
    scheduled.next_row();
  }
  scheduled.finalize();
}

// Aborts on a broken invariant: a finding in the fuzz build, a failed test
// in the regression run.
void check(bool invariant,
           std::source_location where = std::source_location::current()) {
  if (!invariant) {
    std::cerr << where.file_name() << ':' << where.line()
              << ": fuzz invariant failed\n";
    std::abort();
  }
}

}  // namespace

}  // namespace capitalbe_app

using namespace capitalbe_app;

// libFuzzer's entry point; the name is fixed by libFuzzer.
// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  // What is tested: opening a ledger (Database::open_file()) that a
  //   line-by-line SQL input changed after CapitalBe wrote it (accounts of
  //   three types, a split, a closed account, a budget entry, a scheduled
  //   transaction), then what the application reads from it: the scheduled
  //   transactions that are due, the accounts with their balances, transactions
  //   and transfer destinations, the categories and the budget.
  // Success criteria: the ledger as CapitalBe wrote it (the empty input) opens
  //   and reads without a database error (show_bug()); with any input, opening
  //   and reading end, without a crash and, under the sanitizers of the
  //   libFuzzer build, without a memory error or undefined behavior.
  // Why it matters: a ledger file can come from elsewhere (a backup, a
  //   download, a file written by another version) and is read without further
  //   checks; its content decides the queries and the amounts CapitalBe works
  //   with.
  set_bug_handler(&record_bug);
  const std::filesystem::path& source = template_ledger();
  const std::filesystem::path ledger = work_directory() / "ledger";
  clear_work_directory(source);
  std::error_code error;
  std::filesystem::copy_file(source, ledger, error);
  check(!error);

  // libFuzzer's bytes, read as the text of SQL statements.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  prepare(ledger, std::string_view(reinterpret_cast<const char*>(data), size));

  bug_reported() = false;
  if (database().open_file(ledger.string().c_str()) == Status::ok) {
    // speed only: no waiting for the disk while due transactions are booked
    database().db_command("PRAGMA synchronous = OFF;", "fuzz");
    read_ledger();
  }
  if (size == 0) {
    check(!bug_reported());
  }

  database().close_file();
  set_bug_handler(nullptr);
  return 0;
}
