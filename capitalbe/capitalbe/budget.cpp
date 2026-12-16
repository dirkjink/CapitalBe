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

#include <capitalbe/fixed.hpp>

#include <libngui/locale/catalog.hpp>

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "BudgetWindow";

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
      return LIBNGUI_TRANSLATE("Monthly");
    }
    case BudgetPeriod::weekly: {
      return LIBNGUI_TRANSLATE("Weekly");
    }
    case BudgetPeriod::quarterly: {
      return LIBNGUI_TRANSLATE("Quarterly");
    }
    case BudgetPeriod::annually: {
      return LIBNGUI_TRANSLATE("Annually");
    }
    default: {
      return LIBNGUI_TRANSLATE("Unknown");
    }
  }
}

}  // namespace capitalbe_app
