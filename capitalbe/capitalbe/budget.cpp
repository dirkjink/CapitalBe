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

BudgetEntry::BudgetEntry() { set("", 0, budget_monthly, true); }

BudgetEntry::BudgetEntry(const char* nm, const Fixed& amt,
                         const BudgetPeriod& per, const bool& isexp) {
  set(nm, amt, per, isexp);
}

BudgetEntry::BudgetEntry(const BudgetEntry& from) {
  set(from.name.c_str(), from.amount, from.period, from.isexpense);
}

BudgetEntry& BudgetEntry::operator=(const BudgetEntry& from) {
  set(from.name.c_str(), from.amount, from.period, from.isexpense);
  return *this;
}

void BudgetEntry::set(const char* nm, const Fixed& amt, const BudgetPeriod& per,
                      const bool& isexp) {
  name = nm != nullptr ? nm : "";
  amount = amt;
  period = per;
  isexpense = isexp;
}

std::string budget_period_to_string(const BudgetPeriod& period) {
  switch (period) {
    case budget_monthly: {
      return std::string(B_TRANSLATE("Monthly"));
      break;
    }
    case budget_weekly: {
      return std::string(B_TRANSLATE("Weekly"));
      break;
    }
    case budget_quarterly: {
      return std::string(B_TRANSLATE("Quarterly"));
      break;
    }
    case budget_annually: {
      return std::string(B_TRANSLATE("Annually"));
      break;
    }
    default: {
      return std::string(B_TRANSLATE("Unknown"));
      break;
    }
  }
}

BudgetPeriod string_to_budget_period(const char* string) {
  // TODO: Does this need translated?
  const std::string str(string != nullptr ? string : "");
  if (count_chars(str) < 1) {
    return budget_unknown;
  }

  if (i_compare(str, "monthly") == 0) {
    return budget_monthly;
  }
  if (i_compare(str, "weekly") == 0) {
    return budget_weekly;
  }
  if (i_compare(str, "quarterly") == 0) {
    return budget_quarterly;
  }
  if (i_compare(str, "annually") == 0 || i_compare(str, "yearly") == 0) {
    return budget_annually;
  }

  return budget_unknown;
}

}  // namespace capitalbe_app
