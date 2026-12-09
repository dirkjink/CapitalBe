/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>

#include <string>

namespace capitalbe_app {

// This is ordered from smallest interval to largest for a reason. :^)
// Note that if this is changed, you need to also change the SUBTOTAL_ enum in
// ReportWindow.h. The BudgetReport code depends on them having the same values
// The period of a budget entry, as the database keeps it. The order is
// Subtotal's (report_window.hpp).
enum class BudgetPeriod : std::uint8_t {
  weekly,
  monthly,
  quarterly,
  annually,
  unknown
};

class BudgetEntry {
 public:
  BudgetEntry();
  BudgetEntry(const char* name, const Fixed& amount, const BudgetPeriod& period,
              const bool& isexpense);
  BudgetEntry(const BudgetEntry& from);
  BudgetEntry& operator=(const BudgetEntry& from);
  void set(const char* name, const Fixed& amount, const BudgetPeriod& period,
           const bool& isexpense);

  std::string name;
  Fixed amount;
  BudgetPeriod period;
  bool isexpense{};
};

std::string budget_period_to_string(const BudgetPeriod& period);
BudgetPeriod string_to_budget_period(const char* string);

}  // namespace capitalbe_app
