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
#include <capitalbe/budget.hpp>
#include <capitalbe/category.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/import.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <ngui/Catalog.h>

#include <algorithm>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DEBUG_IMPORT

#ifdef DEBUG_IMPORT
#define STRACE(x) printf x
#else
#define STRACE(x) /* */
#endif

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Import"

bool debuggerflag = false;

// These functions are called by the global database object to remove all the
// messy import code from the rest of the otherwise-clean OOP code. This code is
// not likely to be pretty, especially the code for importing BeFinancial files

/*
    Undocumented types:
        !Type:InvItem
        !Type:Template
    All I know is that they exist when Business Lists are exported from Q2004.
*/

// NewGUI port: TextFile's ReadLine() and IsEOF() for a std::istream. As
// with TextFile, the end of the file is reached once a line was read past it.
static std::string ReadLine(std::istream& file) {
  std::string line;
  std::getline(file, line);
  return line;
}

static bool IsEOF(std::istream& file) { return !file.good(); }

// BString::ReplaceFirst()
static void ReplaceFirst(std::string& string, const char* from,
                         const char* to) {
  if (const auto at = string.find(from); at != std::string::npos) {
    string.replace(at, strlen(from), to);
  }
}

std::string ReadCategories(std::vector<std::unique_ptr<Category>>& list,
                           std::istream& file);
std::string ReadTransactions(Account* account, std::istream& file);
std::string ReadAccounts(std::vector<Account*>& list, std::istream& file);

std::string DateToQIFDate(const time_t& date);
time_t QIFDateToDate(const std::string& date);
std::string MakeCategoryString(const std::vector<std::string>& list,
                               const bool& isexpense);

bool ImportQIF(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  return ImportQIF(file);
}

// NewGUI port: from a stream, so that the fuzz target (import.fuzz.cpp)
// can feed it without a file
bool ImportQIF(std::istream& file) {
  STRACE(("Importing QIF file\n"));
  std::vector<std::unique_ptr<Category>> catlist;
  std::vector<Account*> accountlist;
  int32 accountindex = 0;
  bool importSuccess = false;

  std::string string = ReadLine(file);

  while (!IsEOF(file)) {
    Account* currentaccount;
    std::string accountname;

    if (CountChars(string) < 1) {
      break;
    }

    RemoveAll(string, "\r");

    if (string.find("!Type:Cat") != std::string::npos) {
      string = ReadCategories(catlist, file);
      importSuccess = true;
    } else if (string.find("!Type:Bank") != std::string::npos) {
      STRACE(("Bank Account\n"));
      accountindex++;
      accountname =
          Format("<%s %i>", B_TRANSLATE("Bank account"), accountindex);

      currentaccount =
          gDatabase.AddAccount(accountname.c_str(), ACCOUNT_BANK, "Open");
      string = ReadTransactions(currentaccount, file);
      importSuccess = true;
    } else if (string.find("!Type:Cash") != std::string::npos) {
      accountindex++;
      accountname =
          Format("<%s %i>", B_TRANSLATE("Cash account"), accountindex);

      currentaccount =
          gDatabase.AddAccount(accountname.c_str(), ACCOUNT_CASH, "Open");
      string = ReadTransactions(currentaccount, file);
      importSuccess = true;
    } else if (string.find("!Type:CCard") != std::string::npos) {
      accountindex++;
      accountname =
          Format("<%s %i>", B_TRANSLATE("Credit card account"), accountindex);

      currentaccount =
          gDatabase.AddAccount(accountname.c_str(), ACCOUNT_CREDIT, "Open");
      string = ReadTransactions(currentaccount, file);
      importSuccess = true;
    } else {
      //          STRACE(("Line %s\n",string.String()));
      string = ReadLine(file);
    }
  }

  return importSuccess;
}

std::string ReadCategories(
    [[maybe_unused]] std::vector<std::unique_ptr<Category>>& list,
    std::istream& file) {
  STRACE(("Importing category list\n"));
  std::string catdata = ReadLine(file);
  RemoveAll(catdata, "\r");

  Category* cat = new Category();
  while (catdata[0] != '!' && !IsEOF(file)) {
    /*      switch(catdata.ByteAt(0))
                {
                    case 'N':
                    {
                        // Name
                        cat->SetNameAt(0,catdata.String()+1);
                        break;
                    }
                    case 'B':
                    {
                        // Budget amounts are listed in the file in order
                        // and for any category which is used for budgeting

                        // TODO: Implement Budget amounts in QIF import
                        break;
                    }
                    case '^':
                    {
                        list.AddItem(cat);
                        cat = new Category();
                        break;
                    }
                    case '!':
                    {
                        STRACE(("Added %ld categories\n",list.CountItems()));
                        delete cat;
                        return catdata;
                        break;
                    }
                    default:
                        break;
                }
        */
    catdata = ReadLine(file);
    RemoveAll(catdata, "\r");
  }
  delete cat;
  // STRACE(("Added %i categories\n", list.CountItems()));
  return catdata;
}

std::string ReadAccounts(std::vector<Account*>& list, std::istream& file) {
  STRACE(("Importing accounts\n"));
  std::string accdata = ReadLine(file);

  std::string accname = "";

  while (accdata[0] != '!' && !IsEOF(file)) {
    RemoveAll(accdata, "\r");
    switch (accdata[0]) {
      case 'N': {
        accname = accdata.c_str() + 1;
        break;
      }
      case '^': {
        if (CountChars(accname) < 1) {
          break;
        }

        Account* acc = gDatabase.AddAccount(accname.c_str(), ACCOUNT_BANK);
        list.push_back(acc);
        accname = "";
        break;
      }
      default:
        break;
    }

    accdata = ReadLine(file);
  }
  return accdata;
}

std::string ReadTransactions(Account* account, std::istream& file) {
  gDatabase.SetNotify(false);
  gDatabase.DBCommand("BEGIN EXCLUSIVE", "Import:Turn off autocommit");
  STRACE(("Importing bank transactions to %s\n",
          account ? account->Name() : "<unnamed>"));

  TransactionData data;
  data.SetAccount(account);

  std::string transdata = ReadLine(file);

  bool splitmode = false;
  while (transdata[0] != '!' && !IsEOF(file)) {
    RemoveAll(transdata, "\r");

    switch (transdata[0]) {
      case 'D': {
        // Date. Note that there are two formats.
        // The antequated format is immediately compatible with
        // StringToDate - MM/DD/YY. The other is downright
        // funky: MM/DD/' F . F is an offset from the year 2000,
        // so a line reading D1/23' 5 is 1/23/2005.
        RemoveFirst(transdata, "D");
        ReplaceFirst(transdata, "' ", "/200");
        ReplaceFirst(transdata, "'", "/20");
        data.SetDate(QIFDateToDate(transdata));
        break;
      }
      case 'C': {
        // apparently a check can be cleared or not - no reconciliation
        // done :/
        data.SetStatus(TRANS_RECONCILED);
        break;
      }
      case 'M': {
        data.SetMemo(transdata.c_str() + 1);
        break;
      }
      case 'N': {
        data.SetType(transdata.c_str() + 1);
        break;
      }
      case 'P': {
        // Payee
        data.SetPayee(transdata.c_str() + 1);
        break;
      }
      case 'S': {
        if (splitmode == false) {
          data.SetCategory("");
          splitmode = true;
        }

        std::string splitamount = ReadLine(file);
        std::string splitmemo;
        if (splitamount[0] == 'E') {
          splitmemo = splitamount.c_str() + 1;
          RemoveAll(splitmemo, "\r");

          splitamount = ReadLine(file);
          RemoveAll(splitamount, "\r");
        }

        if (splitamount[0] != '$') {
          break;
        }

        Fixed splitfixed;
        if (gCurrentLocale.StringToCurrency(splitamount.c_str() + 1,
                                            splitfixed) != B_OK) {
          break;
        }

        data.AddCategory(transdata.c_str() + 1, splitfixed, false);
        if (CountChars(splitmemo) > 0) {
          data.SetMemoAt(data.CountCategories() - 1, splitmemo.c_str());
        }

        break;
      }
      case 'U':
      case 'T': {
        Fixed amount;
        if (gCurrentLocale.StringToCurrency(transdata.c_str() + 1, amount) ==
            B_OK) {
          data.SetAmount(amount);
        }

        if (amount.IsPositive()) {
          data.SetType("DEP");
        } else if (data.Type().TypeCode() == TRANS_INIT) {
          data.SetType("ATM");
        }
        break;
      }
      case 'L': {
        // Category
        data.SetCategory(transdata.c_str() + 1);
        break;
      }
      case '^': {
        if (strlen(data.Payee()) < 1) {
          // There shouldn't be a transaction without a payee. Apparently,
          // though, things aren't so pretty, necessarily. We will handle this
          // with two conditions - skip the thing entirely if the amount is 0
          // and use [No Payee Entered] otherwise
          if (data.Amount().AsLong() == 0) {
            break;
          } else {
            data.SetPayee(B_TRANSLATE("<No payee entered>"));
          }
        }

        if (data.CountCategories() < 1) {
          data.SetCategory(B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
        }

        gDatabase.AddTransaction(data);
        STRACE(("Added transaction %s\n", data.Payee()));
        data.MakeEmpty();
        data.SetAccount(account);
        splitmode = false;
        break;
      }
      default:
        break;
    }
    transdata = ReadLine(file);
  }
  gDatabase.SetNotify(true);
  gDatabase.DBCommand("COMMIT", "turn on autocommit");
  return transdata;
}

bool ExportQIF(const std::filesystem::path& path) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    return false;
  }

  std::string text;
  CppSQLite3Query query;
  std::string command;

  // Export categories and budget
  std::vector<std::string> incomelist, expenselist;
  query = gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name",
                            "ExportQIF:get category list");
  while (!query.eof()) {
    if (query.getIntField(1) == 1) {
      incomelist.push_back(query.getStringField(0));
    } else {
      expenselist.push_back(query.getStringField(0));
    }
    query.nextRow();
  }
  query.finalize();

  if (incomelist.size() > 0 || expenselist.size() > 0) {
    text += "!Type:Cat\n";
  }

  text += MakeCategoryString(incomelist, false);
  text += MakeCategoryString(expenselist, true);

  if (CountChars(text) > 0) {
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
  }
  text = "";

  // Export account list
  text += "!Account\n";
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    text += std::string("N") + account->Name() + "\nBank\n^\n";
  }

  file.write(text.data(), static_cast<std::streamsize>(text.size()));
  text = "";

  // Export accounts
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    text += std::string("!Account\n") + "N" + account->Name() +
            "\nTBank\n^\n!Type:Bank\n";

    command = "SELECT * FROM account_";
    command += std::to_string(account->GetID()) + " ORDER BY date;";
    query = gDatabase.DBQuery(command.c_str(),
                              "ExportQIF:get transactions from accounts");

    while (!query.eof()) {
      time_t date = query.getInt64Field(2);
      text += "D" + DateToQIFDate(date) + "\n";

      int64 amount = query.getInt64Field(5);
      Fixed fixed(amount, true);
      std::string temp;
      gDefaultLocale.CurrencyToString(fixed, temp);
      RemoveFirst(temp, gDefaultLocale.CurrencySymbol());
      text.append("U").append(temp).append("\nT").append(temp).append("\n");

      text += std::string("N") + query.getStringField(3) + "\n";
      text += std::string("P") + query.getStringField(4) + "\n";

      temp = query.getStringField(7);
      if (CountChars(temp) > 0) {
        text += "M" + temp + "\n";
      }

      text += std::string("L") + query.getStringField(6) + "\n^\n";
      query.nextRow();
    }
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    text = "";
  }
  query.finalize();

  // TODO: Export memorized transactions

  return true;
}

std::string DateToQIFDate(const time_t& date) {
  struct tm* timestruct;

  timestruct = localtime(&date);

  std::string qifdate;
  if (timestruct) {
    if (timestruct->tm_year < 100) {
      qifdate += std::to_string(timestruct->tm_mon + 1) + "/" +
                 std::to_string(timestruct->tm_mday) + "/" +
                 std::to_string(timestruct->tm_year);
    } else {
      qifdate += std::to_string(timestruct->tm_mon + 1) + "/";

      if (timestruct->tm_mday < 10) {
        qifdate += " ";
      }
      qifdate += std::to_string(timestruct->tm_mday) + "'";

      if ((timestruct->tm_year - 100) < 10) {
        qifdate += " ";
      }
      qifdate += std::to_string(timestruct->tm_year - 100);
    }
  }

  return qifdate;
}

time_t QIFDateToDate(const std::string& date) {
  // BString::Split("/", true, list): the parts between the slashes
  std::vector<std::string> list;
  std::string::size_type start = 0;
  while (true) {
    const std::string::size_type slash = date.find('/', start);
    list.push_back(date.substr(start, slash - start));
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }
  list.resize(std::max<std::size_t>(list.size(), 3));

  time_t time = ::time(NULL);
  struct tm* timestruct = localtime(&time);
  timestruct->tm_mon = atoi(list[0].c_str()) - 1;
  timestruct->tm_mday = atoi(list[1].c_str());
  timestruct->tm_year = atoi(list[2].c_str()) - 1900;

  return mktime(timestruct);
}

std::string MakeCategoryString(const std::vector<std::string>& list,
                               const bool& isexpense) {
  std::string text;
  CppSQLite3Query query;

  for (size_t i = 0; i < list.size(); i++) {
    const std::string* category = &list[i];
    std::string unescaped(*category);
    text.append("N").append(unescaped).append("\nD").append(unescaped).append(
        "\n");
    text.append(isexpense ? "E" : "I").append("\n");

    // See if the category is in the budget and, if so, write it to disk if
    // nonzero
    BudgetEntry entry;
    if (gDatabase.GetBudgetEntry(unescaped.c_str(), entry)) {
      Fixed f = entry.amount;

      [[maybe_unused]] bool error = false;
      switch (entry.period) {
        case BUDGET_WEEKLY: {
          f *= 52;
          f /= 12;
          break;
        }
        case BUDGET_MONTHLY: {
          break;
        }
        case BUDGET_QUARTERLY: {
          f /= 3;
          break;
        }
        case BUDGET_ANNUALLY: {
          f /= 12;
          break;
        }
        default: {
          error = true;
          break;
        }
      }

      std::string temp;
      gDefaultLocale.CurrencyToString(f, temp);
      RemoveFirst(temp, gDefaultLocale.CurrencySymbol());
      temp.insert(0, "B");
      temp += "\n";

      for (int32 i = 0; i < 12; i++) {
        text += temp;
      }
    }

    text += "^\n";
  }

  return text;
}
