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

#include <stdio.h>
#include <stdlib.h>

// #define DEBUG_TRANS
#ifdef DEBUG_TRANS
#define STRACE(x) printf x
#else
#define STRACE(x) /* nothing */
#endif

Transaction::Transaction() : fID(0) {}

void TransactionType::SetType(const char* data) {
  if (!data) {
    fTypeCode = TRANS_INIT;
    fTypeData = "";
    return;
  }

  fTypeData = data;
  if (ICompare(fTypeData, "ATM") == 0) {
    fTypeCode = TRANS_ATM;
  } else if (ICompare(fTypeData, "DEP") == 0) {
    fTypeCode = TRANS_DEP;
  } else if (ICompare(fTypeData, "XFER") == 0) {
    fTypeCode = TRANS_XFER;
  } else {
    fTypeCode = TRANS_OTHER;
  }
}
