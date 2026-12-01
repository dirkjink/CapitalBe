/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#include "Account.h"
#include "Budget.h"
#include "Database.h"
#include "TransactionData.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>


namespace {

// A new database file in its own temporary directory for each test, in the
// global gDatabase, which Account and TransactionData use.
class DatabaseTest : public testing::Test {
protected:
	void SetUp() override
	{
		const testing::TestInfo* info = testing::UnitTest::GetInstance()->current_test_info();
		fDirectory = std::filesystem::temp_directory_path()
			/ (std::string("CapitalBe-") + info->name() + "-"
				+ std::to_string(real_time_clock_usecs()));
		std::filesystem::create_directories(fDirectory);
		fPath = fDirectory / "MyAccountData";
		gDatabase.CreateFile(fPath.string().c_str());
	}

	void TearDown() override
	{
		gDatabase.CloseFile();
		std::error_code error;
		std::filesystem::remove_all(fDirectory, error);
	}

	// A one-category expense of \a amount (premultiplied) in \a account.
	static TransactionData MakeExpense(Account* account, const char* payee, long amount,
		const char* category, time_t date = 1700000000)
	{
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

}	// namespace


// Creating a file writes an SQLite database with no accounts.
TEST_F(DatabaseTest, CreatesAnEmptyFile)
{
	EXPECT_TRUE(std::filesystem::exists(fPath));
	EXPECT_EQ(gDatabase.CountAccounts(), 0);
	EXPECT_EQ(gDatabase.CurrentAccount(), nullptr);
	EXPECT_EQ(gDatabase.AccountAt(0), nullptr);
}


// An added account gets an ID, is found by name and ID and becomes the current one.
TEST_F(DatabaseTest, AddsAccounts)
{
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
TEST_F(DatabaseTest, AddsAndReadsTransactions)
{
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


// A transaction split over categories keeps every part; removing it removes all.
TEST_F(DatabaseTest, SplitsAndRemovesTransactions)
{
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


// A removed account leaves the list, but its object stays valid for late notifications.
TEST_F(DatabaseTest, KeepsRemovedAccountsAlive)
{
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


// Categories can be added, renamed, switched between income and expense, and removed.
TEST_F(DatabaseTest, ManagesCategories)
{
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


// A budget entry is stored once per category, updated in place, read back and removed.
TEST_F(DatabaseTest, StoresBudgetEntries)
{
	gDatabase.AddCategory("Rent", true);
	EXPECT_FALSE(gDatabase.HasBudgetEntry("Rent"));

	gDatabase.AddBudgetEntry(BudgetEntry("Rent", Fixed(500), BUDGET_MONTHLY, true));
	gDatabase.AddBudgetEntry(BudgetEntry("Unknown", Fixed(1), BUDGET_MONTHLY, true));
	EXPECT_TRUE(gDatabase.HasBudgetEntry("Rent"));
	EXPECT_EQ(gDatabase.CountBudgetEntries(), 1);

	gDatabase.AddBudgetEntry(BudgetEntry("Rent", Fixed(1500), BUDGET_QUARTERLY, true));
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
TEST_F(DatabaseTest, ReopensAFile)
{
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

	EXPECT_NE(gDatabase.OpenFile((fDirectory / "missing").string().c_str()), B_OK);
}


// The escaping of the old storage format reverses.
TEST(DatabaseEscapeTest, EscapesAndDeescapes)
{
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
TEST(DatabaseReportTest, ReportsTheErrorCodeButNoData)
{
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
