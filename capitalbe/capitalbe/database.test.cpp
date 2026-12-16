/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <gtest/gtest.h>
#include <sqlite3.h>

#include <cstdint>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>

namespace capitalbe_app {

namespace {

// A new database file in its own temporary directory for each test, in the
// global database, which Account and TransactionData use.
class DatabaseTest : public testing::Test {
 protected:
  void SetUp() override {
    const testing::TestInfo* info =
        testing::UnitTest::GetInstance()->current_test_info();
    directory_ = std::filesystem::temp_directory_path() /
                 (std::string("CapitalBe-") + info->name() + "-" +
                  std::to_string(real_time_clock_usecs()));
    std::filesystem::create_directories(directory_);
    path_ = directory_ / "MyAccountData";
    database().create_file(path_.string().c_str());
  }

  void TearDown() override {
    database().close_file();
    std::error_code error;
    std::filesystem::remove_all(directory_, error);
  }

  // A one-category expense of \a amount (premultiplied) in \a account.
  static TransactionData make_expense(Account* account, const char* payee,
                                      long amount, const char* category,
                                      time_t date = 1700000000) {
    TransactionData data;
    data.set_account(account);
    data.set_date(date);
    data.set_type("ATM");
    data.set_payee(payee);
    data.add_category(category, Fixed(amount, true), true);
    data.set_memo("memo");
    return data;
  }

  std::filesystem::path directory_;
  std::filesystem::path path_;
};

// Turns the ledger at \a path into the format before the first migration: no
// table db_version, the old columns of accountlocale, no destination of
// scheduled transactions.
void make_unversioned(const std::filesystem::path& path) {
  sqlite3* db = nullptr;
  ASSERT_EQ(sqlite3_open(path.string().c_str(), &db), SQLITE_OK);
  for (const char* statement :
       {"DROP TABLE db_version;",
        "ALTER TABLE accountlocale ADD COLUMN dateformat;",
        "ALTER TABLE accountlocale ADD COLUMN dateseparator;",
        "ALTER TABLE accountlocale ADD COLUMN currencyseparator;",
        "ALTER TABLE scheduledlist DROP COLUMN destination;"}) {
    EXPECT_EQ(sqlite3_exec(db, statement, nullptr, nullptr, nullptr), SQLITE_OK)
        << statement;
  }
  sqlite3_close(db);
}

// Reads \a query as the callers do after a failed query and checks that it
// is an empty result whose fields are NULL.
void expect_empty_result(CppSQLite3Query& query) {
  EXPECT_TRUE(query.eof());
  query.next_row();
  EXPECT_TRUE(query.eof());
  EXPECT_EQ(query.get_int64_field(0), 0);
  EXPECT_STREQ(query.get_string_field(0), "");
  EXPECT_TRUE(query.field_is_null(0));
  query.finalize();
}

}  // namespace

// Creating a file writes an SQLite database with no accounts.
TEST_F(DatabaseTest, CreatesAnEmptyFile) {
  // What is tested: Database::create_file() on a new path in a temporary
  //   directory.
  // Success criteria: the file exists, there are no accounts, no current
  //   account, and account_at(0) is nullptr.
  // Why it matters: a new ledger is an SQLite file that starts empty; it is
  //   where every new user starts.
  EXPECT_TRUE(std::filesystem::exists(path_));
  EXPECT_EQ(database().count_accounts(), 0);
  EXPECT_EQ(database().current_account(), nullptr);
  EXPECT_EQ(database().account_at(0), nullptr);
}

// An added account gets an ID, is found by name and ID and becomes the current
// one.
TEST_F(DatabaseTest, AddsAccounts) {
  // What is tested: two added accounts (bank "Checking", cash "Wallet"), their
  //   lookups, switching the current account, renaming and closing.
  // Success criteria: there are 2 accounts with different IDs; the first is
  //   current; the lookups by name, ID and index find the right one;
  //   set_current_account() returns index
  // 1 and switches;
  // the rename gives "Purse" and close_account() marks the account closed.
  // Why it matters: the account list and the register work through these calls;
  //   a lookup that found the wrong account would show or change another
  //   account's money.
  Account* checking = database().add_account("Checking", AccountType::bank);
  Account* cash = database().add_account("Wallet", AccountType::cash);
  ASSERT_NE(checking, nullptr);
  ASSERT_NE(cash, nullptr);

  EXPECT_EQ(database().count_accounts(), 2);
  EXPECT_EQ(database().current_account(), checking);
  EXPECT_EQ(database().account_by_name("Wallet"), cash);
  EXPECT_EQ(database().account_by_id(checking->get_id()), checking);
  EXPECT_EQ(database().index_of(cash), 1);
  EXPECT_NE(checking->get_id(), cash->get_id());

  EXPECT_EQ(database().set_current_account(cash), 1);
  EXPECT_EQ(database().current_account(), cash);

  database().rename_account(cash, "Purse");
  EXPECT_STREQ(cash->name(), "Purse");
  database().close_account(cash);
  EXPECT_TRUE(cash->is_closed());
}

// A transaction reads back with its date, payee, amount, category and memo.
TEST_F(DatabaseTest, AddsAndReadsTransactions) {
  // What is tested: an ATM expense of -12.34 to "Grocer" in "Groceries" with a
  //   memo, added and read back by its ID.
  // Success criteria: the ID and the category exist; date, payee, type, amount,
  //   category and memo read back unchanged; the account has 1 transaction and
  //   the balance -12.34; payee and category autocomplete from a prefix, an
  //   unknown prefix gives "".
  // Why it matters: storing a transaction in SQLite without loss is the core of
  //   the ledger, and the register's autocompletion is fed from the stored
  //   data.
  Account* account = database().add_account("Checking", AccountType::bank);
  ASSERT_NE(account, nullptr);

  const std::uint32_t id = database().next_transaction_id();
  TransactionData data = make_expense(account, "Grocer", -1234, "Groceries");
  ASSERT_TRUE(database().add_transaction(data));
  EXPECT_TRUE(database().has_transaction(id));
  EXPECT_TRUE(database().has_category("Groceries"));

  TransactionData read;
  ASSERT_TRUE(database().get_transaction(id, read));
  EXPECT_EQ(read.get_account(), account);
  EXPECT_EQ(read.get_id(), id);
  EXPECT_EQ(read.date(), 1700000000);
  EXPECT_STREQ(read.payee(), "Grocer");
  EXPECT_STREQ(read.type().type(), "ATM");
  EXPECT_EQ(read.amount(), Fixed(-1234L, true));
  ASSERT_EQ(read.count_categories(), 1);
  EXPECT_STREQ(read.name_at(0), "Groceries");
  EXPECT_STREQ(read.memo(), "memo");

  EXPECT_EQ(account->count_transactions(), 1U);
  EXPECT_EQ(account->balance(), Fixed(-1234L, true));
  EXPECT_EQ(account->autocomplete_payee("Gro"), "Grocer");
  EXPECT_EQ(account->autocomplete_category("Groc"), "Groceries");
  EXPECT_EQ(account->autocomplete_payee("xyz"), "");
}

// A transaction split over categories keeps every part; removing it removes
// all.
TEST_F(DatabaseTest, SplitsAndRemovesTransactions) {
  // What is tested: a transaction split over Food -10.00 and Garden -5.00,
  //   marked reconciled and then removed.
  // Success criteria: it reads back with 2 categories and the total -15.00;
  //   after remove_transaction() it is gone and the account has no
  //   transactions.
  // Why it matters: a split's total must be the sum of its parts, and removing
  //   it must remove every part, so no orphaned line changes the balance.
  Account* account = database().add_account("Checking", AccountType::bank);
  ASSERT_NE(account, nullptr);

  TransactionData data = make_expense(account, "Store", -1000, "Food");
  data.add_category("Garden", Fixed(-500L, true), true);
  const std::uint32_t id = database().next_transaction_id();
  ASSERT_TRUE(database().add_transaction(data));

  TransactionData read;
  ASSERT_TRUE(database().get_transaction(id, read));
  EXPECT_EQ(read.count_categories(), 2);
  EXPECT_EQ(read.amount(), Fixed(-1500L, true));

  database().set_transaction_status(id, TransactionStatus::reconciled);
  EXPECT_TRUE(database().remove_transaction(id));
  EXPECT_FALSE(database().has_transaction(id));
  EXPECT_EQ(account->count_transactions(), 0U);
}

// A removed account leaves the list, but its object stays valid for late
// notifications.
TEST_F(DatabaseTest, KeepsRemovedAccountsAlive) {
  // What is tested: removing the first of two accounts, which has one
  //   transaction.
  // Success criteria: one account is left and becomes current; the removed one
  //   is no longer found by ID or index, its object still has its name and ID,
  //   and removing it again by ID fails.
  // Why it matters: windows can still get notifications about a removed
  //   account; a freed object would crash the app (AddressSanitizer reports a
  //   use after free).
  Account* first = database().add_account("First", AccountType::bank);
  Account* second = database().add_account("Second", AccountType::bank);
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  const std::uint32_t id = first->get_id();
  TransactionData data = make_expense(first, "Payee", -100, "Misc");
  ASSERT_TRUE(database().add_transaction(data));

  database().remove_account(first);
  EXPECT_EQ(database().count_accounts(), 1);
  EXPECT_EQ(database().account_by_id(id), nullptr);
  EXPECT_EQ(database().index_of(first), -1);
  EXPECT_EQ(database().current_account(), second);

  // still a valid object (AddressSanitizer would report a use after free)
  EXPECT_STREQ(first->name(), "First");
  EXPECT_EQ(first->get_id(), id);

  EXPECT_FALSE(database().remove_account(static_cast<int>(id)));
}

// Categories can be added, renamed, switched between income and expense, and
// removed.
TEST_F(DatabaseTest, ManagesCategories) {
  // What is tested: the income category Salary and the expense category Rent,
  //   renamed, switched to income and removed, and is_internal_category().
  // Success criteria: the types are as added; Rent is renamed to Housing, a
  //   rename onto the existing Salary is refused; Housing becomes income and is
  //   gone after removal; "Split" is internal, "Salary" is not.
  // Why it matters: categories classify every transaction for budgets and
  //   reports; a rename onto an existing name would merge two categories, and
  //   built-in names are reserved.
  database().add_category("Salary", false);
  database().add_category("Rent", true);
  EXPECT_TRUE(database().has_category("Salary"));
  EXPECT_FALSE(database().is_category_expense("Salary"));
  EXPECT_TRUE(database().is_category_expense("Rent"));

  EXPECT_TRUE(database().rename_category("Rent", "Housing"));
  EXPECT_FALSE(database().has_category("Rent"));
  EXPECT_TRUE(database().has_category("Housing"));
  EXPECT_FALSE(database().rename_category("Housing", "Salary"));

  database().set_category_expense("Housing", false);
  EXPECT_FALSE(database().is_category_expense("Housing"));

  database().remove_category("Housing");
  EXPECT_FALSE(database().has_category("Housing"));

  EXPECT_TRUE(is_internal_category("Split"));
  EXPECT_FALSE(is_internal_category("Salary"));
}

// A budget entry is stored once per category, updated in place, read back and
// removed.
TEST_F(DatabaseTest, StoresBudgetEntries) {
  // What is tested: budget entries for Rent (monthly 500, then quarterly 1500)
  //   and for a category that does not exist.
  // Success criteria: the unknown category gets no entry; the second Rent entry
  //   replaces the first (still 1 entry) and reads back as 1500, quarterly,
  //   expense; after removal there is none.
  // Why it matters: the budget holds one entry per category; a second entry
  //   would count the same budget twice.
  database().add_category("Rent", true);
  EXPECT_FALSE(database().has_budget_entry("Rent"));

  database().add_budget_entry(
      BudgetEntry("Rent", Fixed(500), BudgetPeriod::monthly, true));
  database().add_budget_entry(
      BudgetEntry("Unknown", Fixed(1), BudgetPeriod::monthly, true));
  EXPECT_TRUE(database().has_budget_entry("Rent"));
  EXPECT_EQ(database().count_budget_entries(), 1);

  database().add_budget_entry(
      BudgetEntry("Rent", Fixed(1500), BudgetPeriod::quarterly, true));
  EXPECT_EQ(database().count_budget_entries(), 1);

  BudgetEntry entry;
  ASSERT_TRUE(database().get_budget_entry("Rent", entry));
  EXPECT_EQ(entry.name, "Rent");
  EXPECT_EQ(entry.amount, Fixed(1500));
  EXPECT_EQ(entry.period, BudgetPeriod::quarterly);
  EXPECT_TRUE(entry.isexpense);

  EXPECT_TRUE(database().remove_budget_entry("Rent"));
  EXPECT_FALSE(database().has_budget_entry("Rent"));
  EXPECT_EQ(database().count_budget_entries(), 0);
}

// A file written by one database opens again with its accounts.
TEST_F(DatabaseTest, ReopensAFile) {
  // What is tested: a ledger with the account Savings and a deposit of 250.00,
  //   closed and opened again, and opening a file that does not exist.
  // Success criteria: open_file() returns Status::ok, there is one account
  //   named Savings with the balance 250.00; opening the missing file fails.
  // Why it matters: the user's data must survive closing CapitalBe, and a
  //   missing file must be reported rather than opened.
  Account* account = database().add_account("Savings", AccountType::bank);
  ASSERT_NE(account, nullptr);
  TransactionData data = make_expense(account, "Bank", 25000, "Interest");
  data.set_type("DEP");
  ASSERT_TRUE(database().add_transaction(data));
  database().close_file();

  ASSERT_EQ(database().open_file(path_.string().c_str()), Status::ok);
  ASSERT_EQ(database().count_accounts(), 1);
  EXPECT_STREQ(database().account_at(0)->name(), "Savings");
  EXPECT_EQ(database().account_at(0)->balance(), Fixed(25000L, true));

  EXPECT_NE(database().open_file((directory_ / "missing").string().c_str()),
            Status::ok);
}

// A ledger of the old format is backed up beside itself before it is migrated.
TEST_F(DatabaseTest, BacksUpTheOpenedLedgerBeforeMigrating) {
  // What is tested: a ledger with an account, turned into the format before the
  //   first migration (no table db_version, the old columns of accountlocale,
  //   no destination of scheduled transactions), opened with open_file() while
  //   the settings directory has no default ledger.
  // Success criteria: open_file() returns Status::ok without a bug report; the
  //   backup "<ledger>_backup_0" lies beside the opened file; the account is
  //   still there.
  // Why it matters: the migration changes the user's file in place; the
  //   original backed up the default ledger of the settings instead, so a
  //   ledger opened from elsewhere was migrated without a backup, and without a
  //   default ledger it could not be opened at all.
  //
  // Given
  ASSERT_NE(database().add_account("Checking", AccountType::bank), nullptr);
  database().close_file();
  ASSERT_NO_FATAL_FAILURE(make_unversioned(path_));
  static bool bug_reported;
  bug_reported = false;
  set_bug_handler([](const char*) { bug_reported = true; });

  // When
  const Status status = database().open_file(path_.string().c_str());
  set_bug_handler(nullptr);

  // Then
  EXPECT_EQ(status, Status::ok);
  EXPECT_FALSE(bug_reported);
  std::filesystem::path backup = path_;
  backup += "_backup_0";
  EXPECT_TRUE(std::filesystem::is_regular_file(backup));
  EXPECT_EQ(database().count_accounts(), 1);
}

// A query that fails is reported and then reads as an empty result.
TEST_F(DatabaseTest, AFailedQueryIsReportedAndEmpty) {
  // What is tested: db_query() for a table that does not exist, then what
  //   callers do with its result: eof(), next_row(), an integer, a string and a
  //   null check of a field.
  // Success criteria: show_bug() is reached once; the result is at its end,
  //   next_row() keeps it there, the fields read as NULL (0, "") and nothing
  //   throws.
  // Why it matters: after a database error the callers carry on with the
  //   result; reading it threw an exception nothing caught, which ended the
  //   application at once, before the bug report could be shown (a ledger whose
  //   amounts overflowed SUM() did so on opening).
  static int bugs;
  bugs = 0;
  set_bug_handler([](const char*) { bugs++; });

  CppSQLite3Query query =
      database().db_query("SELECT amount FROM nowhere;", "test");
  set_bug_handler(nullptr);

  EXPECT_EQ(bugs, 1);
  EXPECT_NO_THROW(expect_empty_result(query));
}

// The escaping of the old storage format reverses.
TEST(DatabaseEscapeTest, EscapesAndDeescapes) {
  // What is tested: escape_illegal_characters() and
  //   deescape_illegal_characters() on a text with a single quote, double
  //   quotes, &, ; and %, and account_type_to_string(ACCOUNT_CREDIT).
  // Success criteria: the escaped text has no single quote, deescaping gives
  //   the original back, and the credit type is "Credit".
  // Why it matters: older CapitalBe files store text in this escaped form and
  //   are deescaped on opening; the reverse must be exact, or payees and memos
  //   come out garbled.
  const char* text = "Tom's \"select\" & drop; 100%";
  const std::string escaped = escape_illegal_characters(text);
  EXPECT_EQ(escaped.find('\''), std::string::npos);
  EXPECT_EQ(deescape_illegal_characters(escaped.c_str()), text);
  EXPECT_EQ(account_type_to_string(AccountType::credit), "Credit");
}

// What a bug report says about a failed statement: SQLite's message quotes
// the statement ('near "Lottery": syntax error'), so it may carry a payee,
// an amount or a memo. The report, meant for a public issue tracker, gets
// the error code and its name only.
TEST(DatabaseReportTest, ReportsTheErrorCodeButNoData) {
  // What is tested: reportable_error() for a failing INSERT in an in-memory
  //   SQLite database whose values look like ledger data ("Grocer", Lottery,
  //   1234).
  // Success criteria: SQLite's own message contains "Lottery", while
  //   reportable_error() gives only "SQLITE_ERROR[1]".
  // Why it matters: bug reports are meant for a public issue tracker; they must
  //   carry the error code but no payee, amount or memo from the user's ledger.
  CppSQLite3DB db;
  db.open(":memory:");
  std::string message;
  std::string reported;
  try {
    db.exec_dml("INSERT INTO account_1 VALUES('Grocer' Lottery 1234);");
  } catch (CppSQLite3Exception& e) {
    message = e.error_message();
    reported = reportable_error(e);
  }

  EXPECT_NE(message.find("Lottery"), std::string::npos);
  EXPECT_EQ(reported, "SQLITE_ERROR[1]");
}

}  // namespace capitalbe_app
