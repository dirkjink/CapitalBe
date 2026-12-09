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

BudgetEntry::BudgetEntry() { set("", 0, BudgetPeriod::monthly, true); }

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
    case BudgetPeriod::monthly: {
      return std::string(B_TRANSLATE("Monthly"));
      break;
    }
    case BudgetPeriod::weekly: {
      return std::string(B_TRANSLATE("Weekly"));
      break;
    }
    case BudgetPeriod::quarterly: {
      return std::string(B_TRANSLATE("Quarterly"));
      break;
    }
    case BudgetPeriod::annually: {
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
