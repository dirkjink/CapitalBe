/*
 * Copyright 2026. All rights reserved.
 * Distributed under the terms of the MIT license.
 */
#pragma once

#include <capitalbe/budget.hpp>
#include <capitalbe/fixed.hpp>
#include <capitalbe/report_window.hpp>

#include <ctime>
#include <optional>
#include <span>
#include <vector>

namespace capitalbe_app {

// One transaction of the budgeted category: its date and its amount.
struct DatedAmount {
  time_t date{};
  Fixed amount;
};

// One column of the budget report.
struct BudgetColumn {
  // The budget of the column; empty where the budget period is longer than
  // the column and begins in another column (a quarterly budget shows in the
  // first month of its quarter only).
  std::optional<Fixed> budget;
  // The absolute sum of the transactions dated in the column.
  Fixed actual;
  // The budget minus the actual amount, where the column has a budget.
  std::optional<Fixed> difference;
};

// The columns of the budget report for \a entry: one per period between two
// neighboring \a boundaries (the start of each column, then the end of the
// last). Each transaction counts in the column whose period contains its
// date. nullopt for a subtotal the report does not support (weeks).
std::optional<std::vector<BudgetColumn>> budget_columns(
    const BudgetEntry& entry, Subtotal subtotal,
    std::span<const time_t> boundaries,
    std::span<const DatedAmount> transactions);

}  // namespace capitalbe_app
