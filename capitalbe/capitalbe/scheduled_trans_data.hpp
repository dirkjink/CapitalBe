/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 */
#pragma once

#include <capitalbe/transaction_data.hpp>

namespace capitalbe_app {

class ScheduledTransData : public TransactionData {
 public:
  ScheduledTransData();
  ScheduledTransData(Account* account, const char* date, const char* type,
                     const char* payee, const char* amount,
                     const char* category, const char* memo,
                     const TransactionInterval& interval,
                     const int32& count = 0);
  ScheduledTransData(const ScheduledTransData& trans);
  ScheduledTransData(const TransactionData& data,
                     const TransactionInterval& interval = scheduled_monthly,
                     const int32& count = 0);
  ~ScheduledTransData() override;

  ScheduledTransData& operator=(const ScheduledTransData& from);

  [[nodiscard]] TransactionInterval get_interval() const { return interval_; }
  void set_interval(const TransactionInterval& interval) {
    interval_ = interval;
  }

  [[nodiscard]] int32 get_count() const { return count_; }
  // count < 0 means repeat indefinitely
  void set_count(const int32 count) { count_ = count; }

  void set_next_due_date(const time_t& date) { next_date_ = date; }
  void calculate_next_due_date();
  [[nodiscard]] time_t get_next_due_date() const { return next_date_; }

  void set_destination(const int32 destination_account) {
    destination_ = destination_account;
  }
  [[nodiscard]] int32 get_destination() const { return destination_; }

  // If everything which needs to be in a transaction is there and valid, it
  // returns true
  [[nodiscard]] bool is_valid() const override;
  void make_empty() override;

 private:
  TransactionInterval interval_;
  int32 count_;
  time_t next_date_;
  int32 destination_;
};

}  // namespace capitalbe_app
