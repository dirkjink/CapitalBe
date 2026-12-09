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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#define DEBUG_IMPORT

#ifdef DEBUG_IMPORT
#define STRACE(x) printf x
#else
#define STRACE(x) /* */
#endif

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Import"

namespace capitalbe_app {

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
static std::string read_line(std::istream& file) {
  std::string line;
  std::getline(file, line);
  return line;
}

static bool is_eof(std::istream& file) { return !file.good(); }

// BString::ReplaceFirst()
static void replace_first(std::string& string, const char* from,
                          const char* to) {
  if (const auto at = string.find(from); at != std::string::npos) {
    string.replace(at, strlen(from), to);
  }
}

std::string read_categories(std::vector<std::unique_ptr<Category>>& list,
                            std::istream& file);
std::string read_transactions(Account* account, std::istream& file);
std::string read_accounts(std::vector<Account*>& list, std::istream& file);

std::string date_to_qif_date(const time_t& date);
time_t qif_date_to_date(const std::string& date);
std::string make_category_string(const std::vector<std::string>& list,
                                 const bool& isexpense);

bool import_qif(const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  return import_qif(file);
}

// NewGUI port: from a stream, so that the fuzz target (import.fuzz.cpp)
// can feed it without a file
bool import_qif(std::istream& file) {
  STRACE(("Importing QIF file\n"));
  std::vector<std::unique_ptr<Category>> catlist;
  const std::vector<Account*> accountlist;
  int32 accountindex = 0;
  bool import_success = false;

  std::string string = read_line(file);

  while (!is_eof(file)) {
    Account* currentaccount = nullptr;
    std::string accountname;

    if (count_chars(string) < 1) {
      break;
    }

    remove_all(string, "\r");

    if (string.find("!Type:Cat") != std::string::npos) {
      string = read_categories(catlist, file);
      import_success = true;
    } else if (string.find("!Type:Bank") != std::string::npos) {
      STRACE(("Bank Account\n"));
      accountindex++;
      accountname =
          format("<%s %i>", B_TRANSLATE("Bank account"), accountindex);

      currentaccount =
          database.add_account(accountname.c_str(), AccountType::bank, "Open");
      string = read_transactions(currentaccount, file);
      import_success = true;
    } else if (string.find("!Type:Cash") != std::string::npos) {
      accountindex++;
      accountname =
          format("<%s %i>", B_TRANSLATE("Cash account"), accountindex);

      currentaccount =
          database.add_account(accountname.c_str(), AccountType::cash, "Open");
      string = read_transactions(currentaccount, file);
      import_success = true;
    } else if (string.find("!Type:CCard") != std::string::npos) {
      accountindex++;
      accountname =
          format("<%s %i>", B_TRANSLATE("Credit card account"), accountindex);

      currentaccount = database.add_account(accountname.c_str(),
                                            AccountType::credit, "Open");
      string = read_transactions(currentaccount, file);
      import_success = true;
    } else {
      //          STRACE(("Line %s\n",string.String()));
      string = read_line(file);
    }
  }

  return import_success;
}

std::string read_categories(
    [[maybe_unused]] std::vector<std::unique_ptr<Category>>& list,
    std::istream& file) {
  STRACE(("Importing category list\n"));
  std::string catdata = read_line(file);
  remove_all(catdata, "\r");

  auto* cat = new Category();
  while (catdata[0] != '!' && !is_eof(file)) {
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
    catdata = read_line(file);
    remove_all(catdata, "\r");
  }
  delete cat;
  // STRACE(("Added %i categories\n", list.CountItems()));
  return catdata;
}

std::string read_accounts(std::vector<Account*>& list, std::istream& file) {
  STRACE(("Importing accounts\n"));
  std::string accdata = read_line(file);

  std::string accname;

  while (accdata[0] != '!' && !is_eof(file)) {
    remove_all(accdata, "\r");
    switch (accdata[0]) {
      case 'N': {
        accname = accdata.c_str() + 1;
        break;
      }
      case '^': {
        if (count_chars(accname) < 1) {
          break;
        }

        Account* acc = database.add_account(accname.c_str(), AccountType::bank);
        list.push_back(acc);
        accname = "";
        break;
      }
      default:
        break;
    }

    accdata = read_line(file);
  }
  return accdata;
}

std::string read_transactions(Account* account, std::istream& file) {
  database.set_notify(false);
  database.db_command("BEGIN EXCLUSIVE", "Import:Turn off autocommit");
  STRACE(("Importing bank transactions to %s\n",
          account ? account->name() : "<unnamed>"));

  TransactionData data;
  data.set_account(account);

  std::string transdata = read_line(file);

  bool splitmode = false;
  while (transdata[0] != '!' && !is_eof(file)) {
    remove_all(transdata, "\r");

    switch (transdata[0]) {
      case 'D': {
        // Date. Note that there are two formats.
        // The antequated format is immediately compatible with
        // StringToDate - MM/DD/YY. The other is downright
        // funky: MM/DD/' F . F is an offset from the year 2000,
        // so a line reading D1/23' 5 is 1/23/2005.
        remove_first(transdata, "D");
        replace_first(transdata, "' ", "/200");
        replace_first(transdata, "'", "/20");
        data.set_date(qif_date_to_date(transdata));
        break;
      }
      case 'C': {
        // apparently a check can be cleared or not - no reconciliation
        // done :/
        data.set_status(TransactionStatus::reconciled);
        break;
      }
      case 'M': {
        data.set_memo(transdata.c_str() + 1);
        break;
      }
      case 'N': {
        data.set_type(transdata.c_str() + 1);
        break;
      }
      case 'P': {
        // Payee
        data.set_payee(transdata.c_str() + 1);
        break;
      }
      case 'S': {
        if (splitmode == false) {
          data.set_category("");
          splitmode = true;
        }

        std::string splitamount = read_line(file);
        std::string splitmemo;
        if (splitamount[0] == 'E') {
          splitmemo = splitamount.c_str() + 1;
          remove_all(splitmemo, "\r");

          splitamount = read_line(file);
          remove_all(splitamount, "\r");
        }

        if (splitamount[0] != '$') {
          break;
        }

        Fixed splitfixed;
        if (current_locale.string_to_currency(splitamount.c_str() + 1,
                                              splitfixed) != Status::ok) {
          break;
        }

        data.add_category(transdata.c_str() + 1, splitfixed, false);
        if (count_chars(splitmemo) > 0) {
          data.set_memo_at(data.count_categories() - 1, splitmemo.c_str());
        }

        break;
      }
      case 'U':
      case 'T': {
        Fixed amount;
        if (current_locale.string_to_currency(transdata.c_str() + 1, amount) ==
            Status::ok) {
          data.set_amount(amount);
        }

        if (amount.is_positive()) {
          data.set_type("DEP");
        } else if (data.type().type_code() == TransactionTypeCode::init) {
          data.set_type("ATM");
        }
        break;
      }
      case 'L': {
        // Category
        data.set_category(transdata.c_str() + 1);
        break;
      }
      case '^': {
        if (strlen(data.payee()) < 1) {
          // There shouldn't be a transaction without a payee. Apparently,
          // though, things aren't so pretty, necessarily. We will handle this
          // with two conditions - skip the thing entirely if the amount is 0
          // and use [No Payee Entered] otherwise
          if (data.amount().as_long() == 0) {
            break;
          }
          data.set_payee(B_TRANSLATE("<No payee entered>"));
        }

        if (data.count_categories() < 1) {
          data.set_category(
              B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
        }

        database.add_transaction(data);
        STRACE(("Added transaction %s\n", data.payee()));
        data.make_empty();
        data.set_account(account);
        splitmode = false;
        break;
      }
      default:
        break;
    }
    transdata = read_line(file);
  }
  database.set_notify(true);
  database.db_command("COMMIT", "turn on autocommit");
  return transdata;
}

bool export_qif(const std::filesystem::path& path) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!file) {
    return false;
  }

  std::string text;
  CppSQLite3Query query;
  std::string command;

  // Export categories and budget
  std::vector<std::string> incomelist;
  std::vector<std::string> expenselist;
  query = database.db_query("SELECT * FROM categorylist ORDER BY name",
                            "ExportQIF:get category list");
  while (!query.eof()) {
    if (query.get_int_field(1) == 1) {
      incomelist.emplace_back(query.get_string_field(0));
    } else {
      expenselist.emplace_back(query.get_string_field(0));
    }
    query.next_row();
  }
  query.finalize();

  if (!incomelist.empty() || !expenselist.empty()) {
    text += "!Type:Cat\n";
  }

  text += make_category_string(incomelist, false);
  text += make_category_string(expenselist, true);

  if (count_chars(text) > 0) {
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
  }
  text = "";

  // Export account list
  text += "!Account\n";
  for (int32 i = 0; i < database.count_accounts(); i++) {
    Account* account = database.account_at(i);
    text += std::string("N") + account->name() + "\nBank\n^\n";
  }

  file.write(text.data(), static_cast<std::streamsize>(text.size()));
  text = "";

  // Export accounts
  for (int32 i = 0; i < database.count_accounts(); i++) {
    Account* account = database.account_at(i);
    text += std::string("!Account\n") + "N" + account->name() +
            "\nTBank\n^\n!Type:Bank\n";

    command = "SELECT * FROM account_";
    command += std::to_string(account->get_id()) + " ORDER BY date;";
    query = database.db_query(command.c_str(),
                              "ExportQIF:get transactions from accounts");

    while (!query.eof()) {
      const time_t date = query.get_int64_field(2);
      text += "D" + date_to_qif_date(date) + "\n";

      const int64 amount = query.get_int64_field(5);
      const Fixed fixed(amount, true);
      std::string temp;
      default_locale.currency_to_string(fixed, temp);
      remove_first(temp, default_locale.currency_symbol());
      text.append("U").append(temp).append("\nT").append(temp).append("\n");

      text += std::string("N") + query.get_string_field(3) + "\n";
      text += std::string("P") + query.get_string_field(4) + "\n";

      temp = query.get_string_field(7);
      if (count_chars(temp) > 0) {
        text += "M" + temp + "\n";
      }

      text += std::string("L") + query.get_string_field(6) + "\n^\n";
      query.next_row();
    }
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    text = "";
  }
  query.finalize();

  // TODO: Export memorized transactions

  return true;
}

std::string date_to_qif_date(const time_t& date) {
  struct tm* timestruct = nullptr;

  timestruct = localtime(&date);

  std::string qifdate;
  if (timestruct != nullptr) {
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

time_t qif_date_to_date(const std::string& date) {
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

  const time_t time = ::time(nullptr);
  struct tm* timestruct = localtime(&time);
  timestruct->tm_mon = atoi(list[0].c_str()) - 1;
  timestruct->tm_mday = atoi(list[1].c_str());
  timestruct->tm_year = atoi(list[2].c_str()) - 1900;

  return mktime(timestruct);
}

std::string make_category_string(const std::vector<std::string>& list,
                                 const bool& isexpense) {
  std::string text;
  const CppSQLite3Query query;

  for (const auto& i : list) {
    const std::string* category = &i;
    const std::string unescaped(*category);
    text.append("N").append(unescaped).append("\nD").append(unescaped).append(
        "\n");
    text.append(isexpense ? "E" : "I").append("\n");

    // See if the category is in the budget and, if so, write it to disk if
    // nonzero
    BudgetEntry entry;
    if (database.get_budget_entry(unescaped.c_str(), entry)) {
      Fixed f = entry.amount;

      [[maybe_unused]] bool error = false;
      switch (entry.period) {
        case BudgetPeriod::weekly: {
          f *= 52;
          f /= 12;
          break;
        }
        case BudgetPeriod::monthly: {
          break;
        }
        case BudgetPeriod::quarterly: {
          f /= 3;
          break;
        }
        case BudgetPeriod::annually: {
          f /= 12;
          break;
        }
        default: {
          error = true;
          break;
        }
      }

      std::string temp;
      default_locale.currency_to_string(f, temp);
      remove_first(temp, default_locale.currency_symbol());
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

}  // namespace capitalbe_app
