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

BudgetEntry::BudgetEntry() { Set("", 0, BUDGET_MONTHLY, true); }

BudgetEntry::BudgetEntry(const char* nm, const Fixed& amt,
                         const BudgetPeriod& per, const bool& isexp) {
  Set(nm, amt, per, isexp);
}

BudgetEntry::BudgetEntry(const BudgetEntry& from) {
  Set(from.name.c_str(), from.amount, from.period, from.isexpense);
}

BudgetEntry& BudgetEntry::operator=(const BudgetEntry& from) {
  Set(from.name.c_str(), from.amount, from.period, from.isexpense);
  return *this;
}

void BudgetEntry::Set(const char* nm, const Fixed& amt, const BudgetPeriod& per,
                      const bool& isexp) {
  name = nm != NULL ? nm : "";
  amount = amt;
  period = per;
  isexpense = isexp;
}

std::string BudgetPeriodToString(const BudgetPeriod& period) {
  switch (period) {
    case BUDGET_MONTHLY: {
      return std::string(B_TRANSLATE("Monthly"));
      break;
    }
    case BUDGET_WEEKLY: {
      return std::string(B_TRANSLATE("Weekly"));
      break;
    }
    case BUDGET_QUARTERLY: {
      return std::string(B_TRANSLATE("Quarterly"));
      break;
    }
    case BUDGET_ANNUALLY: {
      return std::string(B_TRANSLATE("Annually"));
      break;
    }
    default: {
      return std::string(B_TRANSLATE("Unknown"));
      break;
    }
  }
}

BudgetPeriod StringToBudgetPeriod(const char* string) {
  // TODO: Does this need translated?
  std::string str(string != NULL ? string : "");
  if (CountChars(str) < 1) {
    return BUDGET_UNKNOWN;
  }

  if (ICompare(str, "monthly") == 0) {
    return BUDGET_MONTHLY;
  } else if (ICompare(str, "weekly") == 0) {
    return BUDGET_WEEKLY;
  } else if (ICompare(str, "quarterly") == 0) {
    return BUDGET_QUARTERLY;
  } else if (ICompare(str, "annually") == 0 || ICompare(str, "yearly") == 0) {
    return BUDGET_ANNUALLY;
  }

  return BUDGET_UNKNOWN;
}
