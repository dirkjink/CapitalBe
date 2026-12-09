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

#include <cstdio>
#include <cstdlib>

// #define DEBUG_TRANS
#ifdef DEBUG_TRANS
#define STRACE(x) printf x
#else
#define STRACE(x) /* nothing */
#endif

namespace capitalbe_app {

TransactionData::TransactionData()
    : date_(0),
      type_(""),

      status_(TransactionStatus::open),

      time_stamp_(0) {}

TransactionData::TransactionData(Account* account, const char* date,
                                 const char* type, const char* payee,
                                 const char* amount, const char* category,
                                 const char* memo, TransactionStatus status)
    : date_(0),
      type_(type),

      status_(TransactionStatus::open),

      time_stamp_(0) {
  category_.make_empty();
  set(account, date, type, payee, amount, category, memo, status);
}

TransactionData::TransactionData(const TransactionData& trans)
    : date_(0), type_(""), status_(TransactionStatus::open), time_stamp_(0) {
  category_.make_empty();
  *this = trans;
}

TransactionData::~TransactionData() = default;

TransactionData& TransactionData::operator=(const TransactionData& from) {
  if (this == &from) {
    return *this;
  }
  date_ = from.date_;
  type_ = from.type_;

  account_ = from.account_;
  payee_ = from.payee_;
  amount_ = from.amount_;
  category_ = from.category_;

  memo_ = from.memo_;
  status_ = from.status_;
  id_ = from.id_;
  time_stamp_ = from.time_stamp_;

  return *this;
}

Status TransactionData::set(Account* account, const char* date,
                            const char* type, const char* payee,
                            const char* amount, const char* category,
                            const char* memo, TransactionStatus status) {
  STRACE(("TransactionData(%s,%s,%s,%s,%s,%s,%s\n", date, type, payee, amount,
          category, memo,
          status == TransactionStatus::reconciled ? "reconciled"
                                                  : "not reconciled"));

  account_ = account;

  type_.set_type(type);
  default_locale.string_to_date(date, date_);

  payee_ = payee != nullptr ? payee : "";
  if (current_locale.string_to_currency(amount, amount_) != Status::ok) {
    amount_ = 0;
  }

  if (type_.type_code() == TransactionTypeCode::dep) {
    if (amount_.is_negative()) {
      amount_.invert();
    }
  } else {
    if (amount_.is_positive()) {
      amount_.invert();
    }
  }

  set_category(category);
  memo_ = memo != nullptr ? memo : "";
  status_ = status;

  return Status::ok;
}

uint8 TransactionData::month() {
  tm* t = localtime(&date_);
  return static_cast<uint8>(t->tm_mon);
}

uint8 TransactionData::year() {
  tm* t = localtime(&date_);
  return static_cast<uint8>(t->tm_year);
}

void TransactionData::print_to_stream() {
  std::string str;
  default_locale.date_to_string(date_, str);

  str.insert(0, "<TRANS>");

  str += std::string("  ") + type_.type() + "  " + payee_ + "  " +
         format("%g", amount_.as_float()) + "  ";
  printf("%s", str.c_str());

  category_.print_to_stream();

  str = "";
  str += "  " + memo_ + "  ";
  if (status_ == TransactionStatus::cleared) {
    str += "cleared";
  } else if (status_ == TransactionStatus::reconciled) {
    str += "reconciled";
  } else {
    str += "cpen";
  }

  str +=
      "  "
      "</TRANS>\n";
  printf("%s", str.c_str());
}

void TransactionData::set_type(const TransactionType& type) { type_ = type; }

void TransactionData::set_type(const char* type) { type_.set_type(type); }

void TransactionData::set_category(const char* cat) {
  if (cat == nullptr) {
    category_.make_empty();
    return;
  }

  if (category_.count_items() > 0) {
    category_.make_empty();
  }

  category_.add_item(cat, amount_);
}

void TransactionData::set_category(const Category& cat) { category_ = cat; }

void TransactionData::add_category(const char* name, const Fixed& amount,
                                   const bool& recalculate) {
  if (name == nullptr) {
    return;
  }

  category_.add_item(name, amount);
  if (recalculate) {
    Fixed total;
    for (int32 i = 0; i < category_.count_items(); i++) {
      total += amount_at(i);
    }
    amount_ = total;
  }
}

void TransactionData::make_empty() {
  set_account(nullptr);
  set_date(0);
  set_type(TransactionType(nullptr));
  set_payee("");
  set_amount(Fixed());
  set_category("");
  set_memo("");
  set_status(TransactionStatus::open);
}

bool TransactionData::is_valid() const {
  if (type_.type_code() == TransactionTypeCode::init) {
    return false;
  }

  if (payee() == nullptr) {
    return false;
  }

  if (count_categories() == 0 &&
      type_.type_code() != TransactionTypeCode::xfer) {
    return false;
  }

  return true;
}

}  // namespace capitalbe_app
