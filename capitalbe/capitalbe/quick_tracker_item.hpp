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

#include <ngui/TextView.h>

class QuickTrackerItem : public ngui::BTextView, public Observer {
 public:
  QuickTrackerItem(const char* name,
                   ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  virtual ~QuickTrackerItem();

  virtual void AttachedToWindow() override;
  virtual void MessageReceived(ngui::BMessage* message) override;

  virtual void handle_notify(const uint64& value,
                             const ngui::BMessage* msg) override;
  virtual void configure();
};

class QTNetWorthItem : public QuickTrackerItem {
 public:
  QTNetWorthItem(const char* name,
                 ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  ~QTNetWorthItem();

  void AttachedToWindow() override;

  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_;
};

class QTBudgetCategoryItem : public QuickTrackerItem {
 public:
  QTBudgetCategoryItem(const char* category, const char* name,
                       ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);
  ~QTBudgetCategoryItem();

  void AttachedToWindow() override;
  void handle_notify(const uint64& value, const ngui::BMessage* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_;
  BudgetEntry entry_;
};
