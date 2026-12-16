/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/scheduled_executor.hpp>

#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/locale/catalog.hpp>

#include <cstddef>
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace capitalbe_app {

namespace {

// The transaction IDs of the scheduled transactions of the open accounts.
std::vector<std::uint32_t> scheduled_ids() {
  CppSQLite3Query query = database().db_query(
      "SELECT COUNT(*) FROM scheduledlist",
      "ScheduleListView::RefreshScheduleList: count transactions");

  if (query.eof()) {
    return {};
  }

  const int transcount = query.get_int_field(0);
  query.finalize();

  if (transcount < 1) {
    return {};
  }

  std::vector<std::uint32_t> idlist(static_cast<size_t>(transcount));

  query = database().db_query(
      "SELECT a.transid FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: get transids");
  // NewGUI port: no scheduled transaction of an open account
  if (query.eof()) {
    return {};
  }

  std::uint32_t count = 0;
  idlist[count] = static_cast<std::uint32_t>(query.get_int64_field(0));
  query.next_row();

  while (!query.eof()) {
    const auto value = static_cast<std::uint32_t>(query.get_int64_field(0));
    if (value != idlist[count] && count + 1 < idlist.size()) {
      count++;
      idlist[count] = value;
    }
    query.next_row();
  }
  query.finalize();

  idlist.resize(static_cast<size_t>(count) + 1);
  return idlist;
}

// Books the counterpart of a transfer in the destination account.
void add_transfer(const ScheduledTransData& sdata, std::int32_t dest_account) {
  // If this is a transfer between accounts, duplicate the transaction
  // object and modify account ID, payee and amount
  ScheduledTransData ddata = sdata;
  ddata.set_account(
      database().account_by_id(static_cast<std::uint32_t>(dest_account)));
  std::string payee =
      LIBNGUI_TRANSLATE_CONTEXT("Transfer from '%%PAYEE%%'", "MainWindow");
  if (const auto at = payee.find("%%PAYEE%%"); at != std::string::npos) {
    payee.replace(at, 9, sdata.get_account()->name());
  }
  ddata.set_payee(payee.c_str());
  ddata.set_amount(sdata.amount().invert_as_copy());
  database().add_transaction(ddata);
}

// Enters every booking of a scheduled transaction that is due before the
// current date.
void enter_due_transactions(std::uint32_t id, time_t current) {
  ScheduledTransData sdata;

  if (!database().get_scheduled_transaction(id, sdata)) {
    return;
  }
  // NewGUI port: found by database.fuzz.cpp in ledgers changed
  // elsewhere. An unknown interval never moved the due date on, and the
  // loop below booked without end; a transfer to an account that does
  // not exist was booked without an account and crashed.
  if (!sdata.is_valid()) {
    return;
  }
  std::int32_t dest_account = -1;
  dest_account = sdata.get_destination();
  if (dest_account >= 0 && database().account_by_id(static_cast<std::uint32_t>(
                               dest_account)) == nullptr) {
    return;
  }

  const time_t saved_date = sdata.date();
  bool updated = false;
  while (sdata.get_next_due_date() < current) {
    updated = true;
    sdata.set_date(sdata.get_next_due_date());
    database().add_transaction(sdata);

    if (dest_account >= 0) {
      add_transfer(sdata, dest_account);
    }

    // NewGUI port: a due date that does not move on would book without end
    const time_t previous = sdata.get_next_due_date();
    sdata.calculate_next_due_date();
    if (sdata.get_next_due_date() <= previous) {
      break;
    }
  }

  if (updated) {
    database().remove_scheduled_transaction(sdata.get_id());
    sdata.set_date(saved_date);
    database().add_scheduled_transaction(sdata, false);
  }
}

}  // namespace

void handle_scheduled_transactions() {
  // This function does one thing: enter any transactions which are
  // scheduled for entry

  const std::vector<std::uint32_t> idlist = scheduled_ids();
  if (idlist.empty()) {
    return;
  }

  // Now that we have obtained the transaction IDs of all the scheduled
  // transactions, we need to actually get them from the database and add them
  // to the list.
  const time_t current = get_current_date();
  for (const std::uint32_t id : idlist) {
    enter_due_transactions(id, current);
  }
}

}  // namespace capitalbe_app
