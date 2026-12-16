/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#pragma once

#include <capitalbe/budget.hpp>
#include <capitalbe/notifier.hpp>

#include <libngui/TextView.hpp>

namespace capitalbe_app {

class QuickTrackerItem : public ngui::BTextView, public Observer {
 public:
  QuickTrackerItem(const char* name,
                   ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  ~QuickTrackerItem() override;
  QuickTrackerItem(const QuickTrackerItem&) = delete;
  QuickTrackerItem(QuickTrackerItem&&) = delete;
  QuickTrackerItem& operator=(const QuickTrackerItem&) = delete;
  QuickTrackerItem& operator=(QuickTrackerItem&&) = delete;

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* message) override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  virtual void configure();
};

class QTNetWorthItem : public QuickTrackerItem {
 public:
  QTNetWorthItem(const char* name,
                 ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  ~QTNetWorthItem() override;
  QTNetWorthItem(const QTNetWorthItem&) = delete;
  QTNetWorthItem(QTNetWorthItem&&) = delete;
  QTNetWorthItem& operator=(const QTNetWorthItem&) = delete;
  QTNetWorthItem& operator=(QTNetWorthItem&&) = delete;

  void AttachedToWindow() override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_{false};
};

class QTBudgetCategoryItem : public QuickTrackerItem {
 public:
  QTBudgetCategoryItem(const char* category, const char* name,
                       ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  ~QTBudgetCategoryItem() override;
  QTBudgetCategoryItem(const QTBudgetCategoryItem&) = delete;
  QTBudgetCategoryItem(QTBudgetCategoryItem&&) = delete;
  QTBudgetCategoryItem& operator=(const QTBudgetCategoryItem&) = delete;
  QTBudgetCategoryItem& operator=(QTBudgetCategoryItem&&) = delete;

  void AttachedToWindow() override;
  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_{false};
  BudgetEntry entry_;
};

}  // namespace capitalbe_app
