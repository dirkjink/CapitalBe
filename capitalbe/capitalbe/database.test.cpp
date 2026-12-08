/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include <capitalbe/account.hpp>
#include <capitalbe/budget.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/transaction_data.hpp>

#include <gtest/gtest.h>
#include <sqlite3.h>

#include <filesystem>
#include <string>

namespace {

// A new database file in its own temporary directory for each test, in the
// global gDatabase, which Account and TransactionData use.
class DatabaseTest : public testing::Test {
 protected:
  void SetUp() override {
    const testing::TestInfo* info =
        testing::UnitTest::GetInstance()->current_test_info();
    fDirectory = std::filesystem::temp_directory_path() /
                 (std::string("CapitalBe-") + info->name() + "-" +
                  std::to_string(real_time_clock_usecs()));
    std::filesystem::create_directories(fDirectory);
    fPath = fDirectory / "MyAccountData";
    gDatabase.CreateFile(fPath.string().c_str());
  }

  void TearDown() override {
    gDatabase.CloseFile();
    std::error_code error;
    std::filesystem::remove_all(fDirectory, error);
  }

  // A one-category expense of \a amount (premultiplied) in \a account.
  static TransactionData MakeExpense(Account* account, const char* payee,
                                     long amount, const char* category,
                                     time_t date = 1700000000) {
    TransactionData data;
    data.SetAccount(account);
    data.SetDate(date);
    data.SetType("ATM");
    data.SetPayee(payee);
    data.AddCategory(category, Fixed(amount, true), true);
    data.SetMemo("memo");
    return data;
  }

  std::filesystem::path fDirectory;
  std::filesystem::path fPath;
};

}  // namespace

// Creating a file writes an SQLite database with no accounts.
TEST_F(DatabaseTest, CreatesAnEmptyFile) {
  // What is tested: Database::CreateFile() on a new path in a temporary
  //   directory.
  // Success criteria: the file exists, there are no accounts, no current
  //   account, and AccountAt(0) is nullptr.
  // Why it matters: a new ledger is an SQLite file that starts empty; it is
  //   where every new user starts.
  EXPECT_TRUE(std::filesystem::exists(fPath));
  EXPECT_EQ(gDatabase.CountAccounts(), 0);
  EXPECT_EQ(gDatabase.CurrentAccount(), nullptr);
  EXPECT_EQ(gDatabase.AccountAt(0), nullptr);
}

// An added account gets an ID, is found by name and ID and becomes the current
// one.
TEST_F(DatabaseTest, AddsAccounts) {
  // What is tested: two added accounts (bank "Checking", cash "Wallet"), their
  //   lookups, switching the current account, renaming and closing.
  // Success criteria: there are 2 accounts with different IDs; the first is
  //   current; the lookups
  // by name, ID and index find the right one; SetCurrentAccount() returns index
  // 1 and switches;
  // the rename gives "Purse" and CloseAccount() marks the account closed.
  // Why it matters: the account list and the register work through these calls;
  //   a lookup that found the wrong account would show or change another
  //   account's money.
  Account* checking = gDatabase.AddAccount("Checking", ACCOUNT_BANK);
  Account* cash = gDatabase.AddAccount("Wallet", ACCOUNT_CASH);
  ASSERT_NE(checking, nullptr);
  ASSERT_NE(cash, nullptr);

  EXPECT_EQ(gDatabase.CountAccounts(), 2);
  EXPECT_EQ(gDatabase.CurrentAccount(), checking);
  EXPECT_EQ(gDatabase.AccountByName("Wallet"), cash);
  EXPECT_EQ(gDatabase.AccountByID(checking->GetID()), checking);
  EXPECT_EQ(gDatabase.IndexOf(cash), 1);
  EXPECT_NE(checking->GetID(), cash->GetID());

  EXPECT_EQ(gDatabase.SetCurrentAccount(cash), 1);
  EXPECT_EQ(gDatabase.CurrentAccount(), cash);

  gDatabase.RenameAccount(cash, "Purse");
  EXPECT_STREQ(cash->Name(), "Purse");
  gDatabase.CloseAccount(cash);
  EXPECT_TRUE(cash->IsClosed());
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
  Account* account = gDatabase.AddAccount("Checking", ACCOUNT_BANK);
  ASSERT_NE(account, nullptr);

  const uint32 id = gDatabase.NextTransactionID();
  TransactionData data = MakeExpense(account, "Grocer", -1234, "Groceries");
  ASSERT_TRUE(gDatabase.AddTransaction(data));
  EXPECT_TRUE(gDatabase.HasTransaction(id));
  EXPECT_TRUE(gDatabase.HasCategory("Groceries"));

  TransactionData read;
  ASSERT_TRUE(gDatabase.GetTransaction(id, read));
  EXPECT_EQ(read.GetAccount(), account);
  EXPECT_EQ(read.GetID(), id);
  EXPECT_EQ(read.Date(), 1700000000);
  EXPECT_STREQ(read.Payee(), "Grocer");
  EXPECT_STREQ(read.Type().Type(), "ATM");
  EXPECT_EQ(read.Amount(), Fixed(-1234L, true));
  ASSERT_EQ(read.CountCategories(), 1);
  EXPECT_STREQ(read.NameAt(0), "Groceries");
  EXPECT_STREQ(read.Memo(), "memo");

  EXPECT_EQ(account->CountTransactions(), 1u);
  EXPECT_EQ(account->Balance(), Fixed(-1234L, true));
  EXPECT_EQ(account->AutocompletePayee("Gro"), "Grocer");
  EXPECT_EQ(account->AutocompleteCategory("Groc"), "Groceries");
  EXPECT_EQ(account->AutocompletePayee("xyz"), "");
}

// A transaction split over categories keeps every part; removing it removes
// all.
TEST_F(DatabaseTest, SplitsAndRemovesTransactions) {
  // What is tested: a transaction split over Food -10.00 and Garden -5.00,
  //   marked reconciled and then removed.
  // Success criteria: it reads back with 2 categories and the total -15.00;
  //   after RemoveTransaction() it is gone and the account has no transactions.
  // Why it matters: a split's total must be the sum of its parts, and removing
  //   it must remove every part, so no orphaned line changes the balance.
  Account* account = gDatabase.AddAccount("Checking", ACCOUNT_BANK);
  ASSERT_NE(account, nullptr);

  TransactionData data = MakeExpense(account, "Store", -1000, "Food");
  data.AddCategory("Garden", Fixed(-500L, true), true);
  const uint32 id = gDatabase.NextTransactionID();
  ASSERT_TRUE(gDatabase.AddTransaction(data));

  TransactionData read;
  ASSERT_TRUE(gDatabase.GetTransaction(id, read));
  EXPECT_EQ(read.CountCategories(), 2);
  EXPECT_EQ(read.Amount(), Fixed(-1500L, true));

  gDatabase.SetTransactionStatus(id, TRANS_RECONCILED);
  EXPECT_TRUE(gDatabase.RemoveTransaction(id));
  EXPECT_FALSE(gDatabase.HasTransaction(id));
  EXPECT_EQ(account->CountTransactions(), 0u);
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
  Account* first = gDatabase.AddAccount("First", ACCOUNT_BANK);
  Account* second = gDatabase.AddAccount("Second", ACCOUNT_BANK);
  ASSERT_NE(first, nullptr);
  ASSERT_NE(second, nullptr);
  const uint32 id = first->GetID();
  TransactionData data = MakeExpense(first, "Payee", -100, "Misc");
  ASSERT_TRUE(gDatabase.AddTransaction(data));

  gDatabase.RemoveAccount(first);
  EXPECT_EQ(gDatabase.CountAccounts(), 1);
  EXPECT_EQ(gDatabase.AccountByID(id), nullptr);
  EXPECT_EQ(gDatabase.IndexOf(first), -1);
  EXPECT_EQ(gDatabase.CurrentAccount(), second);

  // still a valid object (AddressSanitizer would report a use after free)
  EXPECT_STREQ(first->Name(), "First");
  EXPECT_EQ(first->GetID(), id);

  EXPECT_FALSE(gDatabase.RemoveAccount(static_cast<int>(id)));
}

// Categories can be added, renamed, switched between income and expense, and
// removed.
TEST_F(DatabaseTest, ManagesCategories) {
  // What is tested: the income category Salary and the expense category Rent,
  //   renamed, switched to income and removed, and IsInternalCategory().
  // Success criteria: the types are as added; Rent is renamed to Housing, a
  //   rename onto the existing Salary is refused; Housing becomes income and is
  //   gone after removal; "Split" is internal, "Salary" is not.
  // Why it matters: categories classify every transaction for budgets and
  //   reports; a rename onto an existing name would merge two categories, and
  //   built-in names are reserved.
  gDatabase.AddCategory("Salary", false);
  gDatabase.AddCategory("Rent", true);
  EXPECT_TRUE(gDatabase.HasCategory("Salary"));
  EXPECT_FALSE(gDatabase.IsCategoryExpense("Salary"));
  EXPECT_TRUE(gDatabase.IsCategoryExpense("Rent"));

  EXPECT_TRUE(gDatabase.RenameCategory("Rent", "Housing"));
  EXPECT_FALSE(gDatabase.HasCategory("Rent"));
  EXPECT_TRUE(gDatabase.HasCategory("Housing"));
  EXPECT_FALSE(gDatabase.RenameCategory("Housing", "Salary"));

  gDatabase.SetCategoryExpense("Housing", false);
  EXPECT_FALSE(gDatabase.IsCategoryExpense("Housing"));

  gDatabase.RemoveCategory("Housing");
  EXPECT_FALSE(gDatabase.HasCategory("Housing"));

  EXPECT_TRUE(IsInternalCategory("Split"));
  EXPECT_FALSE(IsInternalCategory("Salary"));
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
  gDatabase.AddCategory("Rent", true);
  EXPECT_FALSE(gDatabase.HasBudgetEntry("Rent"));

  gDatabase.AddBudgetEntry(
      BudgetEntry("Rent", Fixed(500), BUDGET_MONTHLY, true));
  gDatabase.AddBudgetEntry(
      BudgetEntry("Unknown", Fixed(1), BUDGET_MONTHLY, true));
  EXPECT_TRUE(gDatabase.HasBudgetEntry("Rent"));
  EXPECT_EQ(gDatabase.CountBudgetEntries(), 1);

  gDatabase.AddBudgetEntry(
      BudgetEntry("Rent", Fixed(1500), BUDGET_QUARTERLY, true));
  EXPECT_EQ(gDatabase.CountBudgetEntries(), 1);

  BudgetEntry entry;
  ASSERT_TRUE(gDatabase.GetBudgetEntry("Rent", entry));
  EXPECT_EQ(entry.name, "Rent");
  EXPECT_EQ(entry.amount, Fixed(1500));
  EXPECT_EQ(entry.period, BUDGET_QUARTERLY);
  EXPECT_TRUE(entry.isexpense);

  EXPECT_TRUE(gDatabase.RemoveBudgetEntry("Rent"));
  EXPECT_FALSE(gDatabase.HasBudgetEntry("Rent"));
  EXPECT_EQ(gDatabase.CountBudgetEntries(), 0);
}

// A file written by one database opens again with its accounts.
TEST_F(DatabaseTest, ReopensAFile) {
  // What is tested: a ledger with the account Savings and a deposit of 250.00,
  //   closed and opened again, and opening a file that does not exist.
  // Success criteria: OpenFile() returns B_OK, there is one account named
  //   Savings with the balance 250.00; opening the missing file fails.
  // Why it matters: the user's data must survive closing CapitalBe, and a
  //   missing file must be reported rather than opened.
  Account* account = gDatabase.AddAccount("Savings", ACCOUNT_BANK);
  ASSERT_NE(account, nullptr);
  TransactionData data = MakeExpense(account, "Bank", 25000, "Interest");
  data.SetType("DEP");
  ASSERT_TRUE(gDatabase.AddTransaction(data));
  gDatabase.CloseFile();

  ASSERT_EQ(gDatabase.OpenFile(fPath.string().c_str()), B_OK);
  ASSERT_EQ(gDatabase.CountAccounts(), 1);
  EXPECT_STREQ(gDatabase.AccountAt(0)->Name(), "Savings");
  EXPECT_EQ(gDatabase.AccountAt(0)->Balance(), Fixed(25000L, true));

  EXPECT_NE(gDatabase.OpenFile((fDirectory / "missing").string().c_str()),
            B_OK);
}

// A ledger of the old format is backed up beside itself before it is migrated.
TEST_F(DatabaseTest, BacksUpTheOpenedLedgerBeforeMigrating) {
  // What is tested: a ledger with an account, turned into the format before the
  //   first migration (no table db_version, the old columns of accountlocale,
  //   no destination of scheduled transactions), opened with OpenFile() while
  //   the settings directory has no default ledger.
  // Success criteria: OpenFile() returns B_OK without a bug report; the backup
  //   "<ledger>_backup_0" lies beside the opened file; the account is still
  //   there.
  // Why it matters: the migration changes the user's file in place; the
  //   original backed up the default ledger of the settings instead, so a
  //   ledger opened from elsewhere was migrated without a backup, and without a
  //   default ledger it could not be opened at all.
  //
  // Given
  ASSERT_NE(gDatabase.AddAccount("Checking", ACCOUNT_BANK), nullptr);
  gDatabase.CloseFile();
  sqlite3* db = nullptr;
  ASSERT_EQ(sqlite3_open(fPath.string().c_str(), &db), SQLITE_OK);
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
  static bool sBugReported;
  sBugReported = false;
  SetBugHandler([](const char*) { sBugReported = true; });

  // When
  const status_t status = gDatabase.OpenFile(fPath.string().c_str());
  SetBugHandler(nullptr);

  // Then
  EXPECT_EQ(status, B_OK);
  EXPECT_FALSE(sBugReported);
  std::filesystem::path backup = fPath;
  backup += "_backup_0";
  EXPECT_TRUE(std::filesystem::is_regular_file(backup));
  EXPECT_EQ(gDatabase.CountAccounts(), 1);
}

// A query that fails is reported and then reads as an empty result.
TEST_F(DatabaseTest, AFailedQueryIsReportedAndEmpty) {
  // What is tested: DBQuery() for a table that does not exist, then what
  //   callers do with its result: eof(), nextRow(), an integer, a string and a
  //   null check of a field.
  // Success criteria: ShowBug() is reached once; the result is at its end,
  //   nextRow() keeps it there, the fields read as NULL (0, "") and nothing
  //   throws.
  // Why it matters: after a database error the callers carry on with the
  //   result; reading it threw an exception nothing caught, which ended the
  //   application at once, before the bug report could be shown (a ledger whose
  //   amounts overflowed SUM() did so on opening).
  static int sBugs;
  sBugs = 0;
  SetBugHandler([](const char*) { sBugs++; });

  CppSQLite3Query query =
      gDatabase.DBQuery("SELECT amount FROM nowhere;", "test");
  SetBugHandler(nullptr);

  EXPECT_EQ(sBugs, 1);
  EXPECT_NO_THROW({
    EXPECT_TRUE(query.eof());
    query.nextRow();
    EXPECT_TRUE(query.eof());
    EXPECT_EQ(query.getInt64Field(0), 0);
    EXPECT_STREQ(query.getStringField(0), "");
    EXPECT_TRUE(query.fieldIsNull(0));
    query.finalize();
  });
}

// The escaping of the old storage format reverses.
TEST(DatabaseEscapeTest, EscapesAndDeescapes) {
  // What is tested: EscapeIllegalCharacters() and DeescapeIllegalCharacters()
  //   on a text with a single quote, double quotes, &, ; and %, and
  //   AccountTypeToString(ACCOUNT_CREDIT).
  // Success criteria: the escaped text has no single quote, deescaping gives
  //   the original back, and the credit type is "Credit".
  // Why it matters: older CapitalBe files store text in this escaped form and
  //   are deescaped on opening; the reverse must be exact, or payees and memos
  //   come out garbled.
  const char* text = "Tom's \"select\" & drop; 100%";
  const std::string escaped = EscapeIllegalCharacters(text);
  EXPECT_EQ(escaped.find('\''), std::string::npos);
  EXPECT_EQ(DeescapeIllegalCharacters(escaped.c_str()), text);
  EXPECT_EQ(AccountTypeToString(ACCOUNT_CREDIT), "Credit");
}

// What a bug report says about a failed statement: SQLite's message quotes
// the statement ('near "Lottery": syntax error'), so it may carry a payee,
// an amount or a memo. The report, meant for a public issue tracker, gets
// the error code and its name only.
TEST(DatabaseReportTest, ReportsTheErrorCodeButNoData) {
  // What is tested: ReportableError() for a failing INSERT in an in-memory
  //   SQLite database whose values look like ledger data ("Grocer", Lottery,
  //   1234).
  // Success criteria: SQLite's own message contains "Lottery", while
  //   ReportableError() gives only "SQLITE_ERROR[1]".
  // Why it matters: bug reports are meant for a public issue tracker; they must
  //   carry the error code but no payee, amount or memo from the user's ledger.
  CppSQLite3DB db;
  db.open(":memory:");
  std::string message;
  std::string reported;
  try {
    db.execDML("INSERT INTO account_1 VALUES('Grocer' Lottery 1234);");
  } catch (CppSQLite3Exception& e) {
    message = e.errorMessage();
    reported = ReportableError(e);
  }

  EXPECT_NE(message.find("Lottery"), std::string::npos);
  EXPECT_EQ(reported, "SQLITE_ERROR[1]");
}
