/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/transaction.hpp>

#include <cstdio>
#include <cstdlib>

// #define DEBUG_TRANS
#ifdef DEBUG_TRANS
#define STRACE(x) printf x
#else
#define STRACE(x) /* nothing */
#endif

namespace capitalbe_app {

Transaction::Transaction() = default;

void TransactionType::set_type(const char* data) {
  if (data == nullptr) {
    type_code_ = TransactionTypeCode::init;
    type_data_ = "";
    return;
  }

  type_data_ = data;
  if (i_compare(type_data_, "ATM") == 0) {
    type_code_ = TransactionTypeCode::atm;
  } else if (i_compare(type_data_, "DEP") == 0) {
    type_code_ = TransactionTypeCode::dep;
  } else if (i_compare(type_data_, "XFER") == 0) {
    type_code_ = TransactionTypeCode::xfer;
  } else {
    type_code_ = TransactionTypeCode::other;
  }
}

}  // namespace capitalbe_app
