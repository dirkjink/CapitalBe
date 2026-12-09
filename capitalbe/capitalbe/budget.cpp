/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/budget.hpp>

#include <ngui/Catalog.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BudgetWindow"

namespace capitalbe_app {

BudgetEntry::BudgetEntry(const char* new_name, const Fixed& new_amount,
                         BudgetPeriod new_period, bool new_isexpense) {
  set(new_name, new_amount, new_period, new_isexpense);
}

void BudgetEntry::set(const char* new_name, const Fixed& new_amount,
                      BudgetPeriod new_period, bool new_isexpense) {
  name = new_name != nullptr ? new_name : "";
  amount = new_amount;
  period = new_period;
  isexpense = new_isexpense;
}

std::string budget_period_to_string(const BudgetPeriod& period) {
  switch (period) {
    case BudgetPeriod::monthly: {
      return B_TRANSLATE("Monthly");
    }
    case BudgetPeriod::weekly: {
      return B_TRANSLATE("Weekly");
    }
    case BudgetPeriod::quarterly: {
      return B_TRANSLATE("Quarterly");
    }
    case BudgetPeriod::annually: {
      return B_TRANSLATE("Annually");
    }
    default: {
      return B_TRANSLATE("Unknown");
    }
  }
}

BudgetPeriod string_to_budget_period(const char* string) {
  // TODO: Does this need translated?
  const std::string str(string != nullptr ? string : "");
  if (count_chars(str) < 1) {
    return BudgetPeriod::unknown;
  }

  if (i_compare(str, "monthly") == 0) {
    return BudgetPeriod::monthly;
  }
  if (i_compare(str, "weekly") == 0) {
    return BudgetPeriod::weekly;
  }
  if (i_compare(str, "quarterly") == 0) {
    return BudgetPeriod::quarterly;
  }
  if (i_compare(str, "annually") == 0 || i_compare(str, "yearly") == 0) {
    return BudgetPeriod::annually;
  }

  return BudgetPeriod::unknown;
}

}  // namespace capitalbe_app
