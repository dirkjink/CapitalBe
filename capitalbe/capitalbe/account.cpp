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
#include <capitalbe/database.hpp>

#include <ngui/Catalog.h>

#include <stdlib.h>
#include <string.h>

using namespace ngui;

Account::Account(const char* name, const bool& isclosed)
    : fName(name != NULL ? name : ""),
      fID(0),
      fClosed(isclosed),
      fCurrentTransaction(0),
      fUseDefaultLocale(true) {}

Account::~Account() {}

void Account::SetName(const char* name) { fName = name != NULL ? name : ""; }

bool Account::SetCurrentTransaction(const uint32& id) {
  if (gDatabase.HasTransaction(id)) {
    if (id != fCurrentTransaction) {
      BMessage msg;
      (void)msg.AddInt32("id", static_cast<int32>(id));
      Notify(WATCH_TRANSACTION | WATCH_SELECT, &msg);
    }
    fCurrentTransaction = id;
    return true;
  }
  return false;
}

Fixed Account::Balance() {
  std::string command;
  command = Format("SELECT SUM(amount) FROM account_%u;", fID);
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Account::Balance");

  int64 amount = 0;
  if (!query.eof()) {
    amount = query.getInt64Field(0);
  }

  Fixed f;
  f.SetPremultiplied(amount);
  return f;
}

Fixed Account::BalanceAt(const time_t& date) {
  std::string command;
  command = Format(
      "SELECT SUM(amount) FROM account_%u WHERE date <= %lld ORDER BY payee;",
      fID, static_cast<long long>(date));
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Account::BalanceAt");

  int64 amount = 0;
  if (query.eof()) {
    return Fixed();
  }

  amount = query.getInt64Field(0);

  Fixed f;
  f.SetPremultiplied(amount);
  return f;
}

Fixed Account::BalanceAtTransaction(const time_t& time, const char* payee) {
  if (!payee) {
    return Fixed();
  }

  std::string command;
  command = Format(
      "SELECT date,payee,amount FROM account_%u WHERE date <= %lld ORDER BY "
      "date,payee;",
      fID, static_cast<long long>(time));
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Account::BalanceAt");

  // NewGUI port: summed as a Fixed, which saturates; the int64 sum of the
  // amounts of a ledger changed elsewhere overflowed
  // (database.fuzz.cpp)
  Fixed f;
  time_t date = 0;

  while (!query.eof()) {
    date = query.getInt64Field(0);
    if (date < time) {
      f.AddPremultiplied(query.getInt64Field(2));
    } else {
      if (strcmp(query.getStringField(1), payee) <= 0) {
        f.AddPremultiplied(query.getInt64Field(2));
      }
    }
    query.nextRow();
  }

  return f;
}

std::string Account::AutocompleteCategory(const char* input) {
  if (!input) {
    return std::string();
  }

  CppSQLite3Buffer bufSQL;
  std::string searchString;
  searchString += std::string(input) + "%";
  bufSQL.format("SELECT name FROM categorylist WHERE name LIKE %Q",
                searchString.c_str());
  CppSQLite3Query query =
      gDatabase.DBQuery(bufSQL, "Account::AutocompleteCategory");

  if (query.eof()) {
    return std::string();
  }

  return query.getStringField(0);
}

std::string Account::AutocompletePayee(const char* input) {
  if (!input) {
    return std::string();
  }

  CppSQLite3Buffer bufSQL;
  std::string searchString;
  searchString += std::string(input) + "%";
  bufSQL.format("SELECT payee FROM account_%i WHERE payee LIKE %Q", fID,
                searchString.c_str());
  CppSQLite3Query query =
      gDatabase.DBQuery(bufSQL, "Account::AutocompletePayee");

  if (query.eof()) {
    return std::string();
  }

  return query.getStringField(0);
}

Locale Account::GetLocale() const {
  return fUseDefaultLocale ? gDefaultLocale : fLocale;
}

void Account::SetLocale(const Locale& locale) {
  if (fUseDefaultLocale) {
    ShowBug("Calling SetLocale on an account with default locale settings");
    return;
  }

  if (locale != fLocale) {
    fLocale = locale;
    gDatabase.SetAccountLocale(fID, fLocale);

    BMessage msg;
    (void)msg.AddPointer("item", this);
    Notify(WATCH_ACCOUNT | WATCH_LOCALE | WATCH_CHANGE, &msg);
  }
}

uint32 Account::CountTransactions() {
  std::string command;
  command += "SELECT COUNT(*) FROM account_" + std::to_string(GetID());
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Account::CountTransactions");

  if (query.eof()) {
    return 0;
  }

  return static_cast<uint32>(query.getIntField(0));
}

void Account::DoForEachTransaction(void (*func)(const TransactionData&, void*),
                                   void* ptr) {
  std::string command;
  command += "SELECT * FROM account_" + std::to_string(GetID()) +
             " ORDER BY date,transid";
  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "Account::DoForEachTransaction");

  uint32 currentid = 0, newid = 0;
  if (!query.eof()) {
    TransactionData data;

    currentid = static_cast<uint32>(query.getIntField(1));
    newid = static_cast<uint32>(query.getIntField(1));
    data.SetID(currentid);
    data.SetDate(query.getInt64Field(2));
    data.SetType(query.getStringField(3));
    data.SetPayee(query.getStringField(4));
    data.SetAccount(this);

    Fixed f;
    f.SetPremultiplied(query.getInt64Field(5));
    data.AddCategory(query.getStringField(6), f, true);

    if (!query.fieldIsNull(7)) {
      data.SetMemoAt(data.CountCategories() - 1, query.getStringField(7));
    }

    std::string status = query.getStringField(8);
    if (ICompare(status, "Reconciled") == 0) {
      data.SetStatus(TRANS_RECONCILED);
    } else if (ICompare(status, "Cleared") == 0) {
      data.SetStatus(TRANS_CLEARED);
    } else {
      data.SetStatus(TRANS_OPEN);
    }
    query.nextRow();

    while (!query.eof()) {
      newid = static_cast<uint32>(query.getIntField(1));

      if (currentid != newid) {
        if (data.CountCategories() == 1) {
          data.SetMemo(data.MemoAt(0));
        }

        func(data, ptr);
        data.MakeEmpty();

        currentid = newid;
        newid = static_cast<uint32>(query.getIntField(1));
        data.SetID(currentid);
        data.SetDate(query.getInt64Field(2));
        data.SetType(query.getStringField(3));
        data.SetPayee(query.getStringField(4));
        data.SetAccount(this);
      }

      f.SetPremultiplied(query.getInt64Field(5));
      data.AddCategory(query.getStringField(6), f, true);

      if (!query.fieldIsNull(7)) {
        data.SetMemoAt(data.CountCategories() - 1, query.getStringField(7));
      }

      status = query.getStringField(8);
      if (ICompare(status, "Reconciled") == 0) {
        data.SetStatus(TRANS_RECONCILED);
      } else if (ICompare(status, "Cleared") == 0) {
        data.SetStatus(TRANS_CLEARED);
      } else {
        data.SetStatus(TRANS_OPEN);
      }
      query.nextRow();
    }

    func(data, ptr);
  }
}

void Account::UseDefaultLocale(const bool& usedefault) {
  if (usedefault == fUseDefaultLocale) {
    return;
  }

  fUseDefaultLocale = usedefault;

  std::string command;
  if (fUseDefaultLocale) {
    command +=
        "DELETE FROM accountlocale WHERE accountid = " + std::to_string(fID) +
        ";";
    gDatabase.DBCommand(command.c_str(), "Account::UseDefaultLocale");
    gCurrentLocale = gDefaultLocale;
  } else {
    // update the local copy in case it changed since the program was opened
    fLocale = gCurrentLocale;
    gDatabase.SetAccountLocale(fID, fLocale);
  }

  BMessage msg;
  (void)msg.AddPointer("item", this);
  Notify(WATCH_ACCOUNT | WATCH_LOCALE | WATCH_CHANGE, &msg);
}
