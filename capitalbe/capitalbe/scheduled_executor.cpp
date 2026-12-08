/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/database.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Catalog.h>

#include <string>
#include <vector>

void HandleScheduledTransactions() {
  // This function does one thing: enter any transactions which are
  // scheduled for entry

  CppSQLite3Query query = gDatabase.DBQuery(
      "SELECT COUNT(*) FROM scheduledlist",
      "ScheduleListView::RefreshScheduleList: count transactions");

  if (query.eof()) {
    return;
  }

  int transcount = query.getIntField(0);
  query.finalize();

  if (transcount < 1) {
    return;
  }

  std::vector<uint32> idlist(static_cast<size_t>(transcount));

  query = gDatabase.DBQuery(
      "SELECT a.transid FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: get transids");
  // NewGUI port: no scheduled transaction of an open account
  if (query.eof()) {
    return;
  }

  uint32 count = 0;
  idlist[count] = static_cast<uint32>(query.getInt64Field(0));
  query.nextRow();

  while (!query.eof()) {
    uint32 value = static_cast<uint32>(query.getInt64Field(0));
    if (value != idlist[count] && count + 1 < idlist.size()) {
      count++;
      idlist[count] = value;
    }
    query.nextRow();
  }
  query.finalize();

  // Now that we have obtained the transaction IDs of all the scheduled
  // transactions, we need to actually get them from the database and add them
  // to the list.
  time_t current = GetCurrentDate();
  for (uint32 i = 0; i <= count; i++) {
    ScheduledTransData sdata;

    if (!gDatabase.GetScheduledTransaction(idlist[i], sdata)) {
      continue;
    }
    // NewGUI port: found by database.fuzz.cpp in ledgers changed
    // elsewhere. An unknown interval never moved the due date on, and the
    // loop below booked without end; a transfer to an account that does
    // not exist was booked without an account and crashed.
    if (!sdata.IsValid()) {
      continue;
    }
    int32 destAccount = -1;
    destAccount = sdata.GetDestination();
    if (destAccount >= 0 &&
        gDatabase.AccountByID(static_cast<uint32>(destAccount)) == NULL) {
      continue;
    }

    time_t saved_date = sdata.Date();
    bool updated = false;
    while (sdata.GetNextDueDate() < current) {
      updated = true;
      sdata.SetDate(sdata.GetNextDueDate());
      gDatabase.AddTransaction(sdata);

      // If this is a transfer between accounts, duplicate the transaction
      // object and modify account ID, payee and amount
      if (destAccount >= 0) {
        ScheduledTransData ddata = sdata;
        ddata.SetAccount(
            gDatabase.AccountByID(static_cast<uint32>(destAccount)));
        std::string payee =
            B_TRANSLATE_CONTEXT("Transfer from '%%PAYEE%%'", "MainWindow");
        if (const auto at = payee.find("%%PAYEE%%"); at != std::string::npos) {
          payee.replace(at, 9, sdata.GetAccount()->Name());
        }
        ddata.SetPayee(payee.c_str());
        ddata.SetAmount(sdata.Amount().InvertAsCopy());
        gDatabase.AddTransaction(ddata);
      }

      // NewGUI port: a due date that does not move on would book without end
      const time_t previous = sdata.GetNextDueDate();
      sdata.CalculateNextDueDate();
      if (sdata.GetNextDueDate() <= previous) {
        break;
      }
    }

    if (updated) {
      gDatabase.RemoveScheduledTransaction(sdata.GetID());
      sdata.SetDate(saved_date);
      gDatabase.AddScheduledTransaction(sdata, false);
    }
  }
}
