/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/transaction_data.hpp>

#include <stdio.h>
#include <stdlib.h>

// #define DEBUG_TRANS
#ifdef DEBUG_TRANS
#define STRACE(x) printf x
#else
#define STRACE(x) /* nothing */
#endif

TransactionData::TransactionData()
    : fDate(0),
      fType(""),
      fAccount(NULL),
      fStatus(TRANS_OPEN),
      fID(0),
      fTimeStamp(0) {}

TransactionData::TransactionData(Account* account, const char* date,
                                 const char* type, const char* payee,
                                 const char* amount, const char* category,
                                 const char* memo, uint8 status)
    : fDate(0),
      fType(type),
      fAccount(NULL),
      fStatus(TRANS_OPEN),
      fID(0),
      fTimeStamp(0) {
  fCategory.MakeEmpty();
  Set(account, date, type, payee, amount, category, memo, status);
}

TransactionData::TransactionData(const TransactionData& trans)
    : fDate(0), fType(""), fStatus(TRANS_OPEN), fTimeStamp(0) {
  fCategory.MakeEmpty();
  *this = trans;
}

TransactionData::~TransactionData() {}

TransactionData& TransactionData::operator=(const TransactionData& from) {
  if (this == &from) {
    return *this;
  }
  fDate = from.fDate;
  fType = from.fType;

  fAccount = from.fAccount;
  fPayee = from.fPayee;
  fAmount = from.fAmount;
  fCategory = from.fCategory;

  fMemo = from.fMemo;
  fStatus = from.fStatus;
  fID = from.fID;
  fTimeStamp = from.fTimeStamp;

  return *this;
}

status_t TransactionData::Set(Account* account, const char* date,
                              const char* type, const char* payee,
                              const char* amount, const char* category,
                              const char* memo, uint8 status) {
  STRACE(("TransactionData(%s,%s,%s,%s,%s,%s,%s\n", date, type, payee, amount,
          category, memo, status ? "reconciled" : "not reconciled"));

  fAccount = account;

  fType.SetType(type);
  gDefaultLocale.StringToDate(date, fDate);

  fPayee = payee != NULL ? payee : "";
  if (gCurrentLocale.StringToCurrency(amount, fAmount) != B_OK) {
    fAmount = 0;
  }

  if (fType.TypeCode() == TRANS_DEP) {
    if (fAmount.IsNegative()) {
      fAmount.Invert();
    }
  } else {
    if (fAmount.IsPositive()) {
      fAmount.Invert();
    }
  }

  SetCategory(category);
  fMemo = memo != NULL ? memo : "";
  fStatus = status;

  return B_OK;
}

uint8 TransactionData::Month() {
  tm* t = localtime(&fDate);
  return static_cast<uint8>(t->tm_mon);
}

uint8 TransactionData::Year() {
  tm* t = localtime(&fDate);
  return static_cast<uint8>(t->tm_year);
}

void TransactionData::PrintToStream() {
  std::string str;
  gDefaultLocale.DateToString(fDate, str);

  str.insert(0, "<TRANS>");

  str += std::string("  ") + fType.Type() + "  " + fPayee + "  " +
         Format("%g", (float)(fAmount.AsFloat())) + "  ";
  printf("%s", str.c_str());

  fCategory.PrintToStream();

  str = "";
  str += "  " + fMemo + "  ";
  if (fStatus == TRANS_CLEARED) {
    str += "cleared";
  } else if (fStatus == TRANS_RECONCILED) {
    str += "reconciled";
  } else {
    str += "cpen";
  }

  str +=
      "  "
      "</TRANS>\n";
  printf("%s", str.c_str());
}

void TransactionData::SetType(const TransactionType& type) { fType = type; }

void TransactionData::SetType(const char* type) { fType.SetType(type); }

void TransactionData::SetCategory(const char* cat) {
  if (!cat) {
    fCategory.MakeEmpty();
    return;
  }

  if (fCategory.CountItems() > 0) {
    fCategory.MakeEmpty();
  }

  fCategory.AddItem(cat, fAmount);
}

void TransactionData::SetCategory(const Category& cat) { fCategory = cat; }

void TransactionData::AddCategory(const char* name, const Fixed& amount,
                                  const bool& recalculate) {
  if (!name) {
    return;
  }

  fCategory.AddItem(name, amount);
  if (recalculate) {
    Fixed total;
    for (int32 i = 0; i < fCategory.CountItems(); i++) {
      total += AmountAt(i);
    }
    fAmount = total;
  }
}

void TransactionData::MakeEmpty() {
  SetAccount(NULL);
  SetDate(0);
  SetType(TransactionType(NULL));
  SetPayee("");
  SetAmount(Fixed());
  SetCategory("");
  SetMemo("");
  SetStatus(TRANS_OPEN);
}

bool TransactionData::IsValid() const {
  if (fType.TypeCode() == TRANS_INIT) {
    return false;
  }

  if (!Payee()) {
    return false;
  }

  if (CountCategories() == 0 && fType.TypeCode() != TRANS_XFER) {
    return false;
  }

  return true;
}
