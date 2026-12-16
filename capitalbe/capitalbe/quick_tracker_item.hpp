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

#include <libngui/widgets/text_view.hpp>

namespace capitalbe_app {

class QuickTrackerItem : public ngui::widgets::TextView, public Observer {
 public:
  QuickTrackerItem(const char* name,
                   ngui::ViewFlags flags = ngui::ViewFlag::will_draw);
  ~QuickTrackerItem() override;
  QuickTrackerItem(const QuickTrackerItem&) = delete;
  QuickTrackerItem(QuickTrackerItem&&) = delete;
  QuickTrackerItem& operator=(const QuickTrackerItem&) = delete;
  QuickTrackerItem& operator=(QuickTrackerItem&&) = delete;

  void attached_to_window() override;
  void message_received(ngui::Message* message) override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  virtual void configure();
};

class QTNetWorthItem : public QuickTrackerItem {
 public:
  QTNetWorthItem(const char* name,
                 ngui::ViewFlags flags = ngui::ViewFlag::will_draw);
  ~QTNetWorthItem() override;
  QTNetWorthItem(const QTNetWorthItem&) = delete;
  QTNetWorthItem(QTNetWorthItem&&) = delete;
  QTNetWorthItem& operator=(const QTNetWorthItem&) = delete;
  QTNetWorthItem& operator=(QTNetWorthItem&&) = delete;

  void attached_to_window() override;

  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_{false};
};

class QTBudgetCategoryItem : public QuickTrackerItem {
 public:
  QTBudgetCategoryItem(const char* category, const char* name,
                       ngui::ViewFlags flags = ngui::ViewFlag::will_draw);
  ~QTBudgetCategoryItem() override;
  QTBudgetCategoryItem(const QTBudgetCategoryItem&) = delete;
  QTBudgetCategoryItem(QTBudgetCategoryItem&&) = delete;
  QTBudgetCategoryItem& operator=(const QTBudgetCategoryItem&) = delete;
  QTBudgetCategoryItem& operator=(QTBudgetCategoryItem&&) = delete;

  void attached_to_window() override;
  void handle_notify(const std::uint64_t& value,
                     const ngui::Message* msg) override;
  void set_observing(const bool& value) override;

 protected:
  void calculate();
  bool ignore_{false};
  BudgetEntry entry_;
};

}  // namespace capitalbe_app
