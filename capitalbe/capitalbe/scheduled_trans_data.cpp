/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/time_support.hpp>

namespace capitalbe_app {

ScheduledTransData::ScheduledTransData()
    : interval_(scheduled_unknown),
      count_(0),
      next_date_(0),
      destination_(-1) {}

ScheduledTransData::ScheduledTransData(Account* account, const char* date,
                                       const char* type, const char* payee,
                                       const char* amount, const char* category,
                                       const char* memo,
                                       const TransactionInterval& interval,
                                       const int32& count)
    : TransactionData(account, date, type, payee, amount, category, memo,
                      TRANS_OPEN),
      interval_(interval),
      count_(count),
      next_date_(0),
      destination_(-1) {}

ScheduledTransData::ScheduledTransData(const ScheduledTransData& trans)
    : TransactionData(trans),
      interval_(scheduled_unknown),
      count_(0),
      next_date_(trans.get_next_due_date()),
      destination_(-1) {
  *this = trans;
}

ScheduledTransData::ScheduledTransData(const TransactionData& data,
                                       const TransactionInterval& interval,
                                       const int32& count)
    : TransactionData(data),
      interval_(interval),
      count_(count),
      next_date_(0),
      destination_(-1) {}

ScheduledTransData::~ScheduledTransData() = default;

ScheduledTransData& ScheduledTransData::operator=(
    const ScheduledTransData& from) {
  TransactionData::operator=(from);
  interval_ = from.get_interval();
  count_ = from.get_count();
  destination_ = from.get_destination();
  return *this;
}

void ScheduledTransData::calculate_next_due_date() {
  switch (get_interval()) {
    case scheduled_monthly: {
      next_date_ = increment_date_by_month(date());
      break;
    }
    case scheduled_weekly: {
      next_date_ = increment_date_by_week(date());
      break;
    }
    case scheduled_quarterly: {
      next_date_ = increment_date_by_quarter(date());
      break;
    }
    case scheduled_annually: {
      next_date_ = increment_date_by_year(date());
      break;
    }
    default: {
      show_bug(
          "Unknown scheduled value in Database::AddScheduledTransaction()");
      break;
    }
  }
}

bool ScheduledTransData::is_valid() const {
  if (!TransactionData::is_valid()) {
    return false;
  }

  if (interval_ == scheduled_unknown) {
    return false;
  }

  return true;
}

void ScheduledTransData::make_empty() {
  TransactionData::make_empty();
  interval_ = scheduled_unknown;
  count_ = 0;
  destination_ = -1;
}

}  // namespace capitalbe_app
