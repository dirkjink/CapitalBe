/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <libngui/Button.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>

#include <memory>
#include <vector>

namespace capitalbe_app {

class ScheduledTransData;

inline constexpr std::uint32_t m_remove_item = ngui::FourCharCode("rmit");
inline constexpr std::uint32_t m_selection = m_remove_item + 1;
inline constexpr std::uint32_t m_close_context = m_selection + 1;

class ScheduleContext : public ngui::BPopUpMenu {
 public:
  ScheduleContext(const char* name, ngui::BMessenger target);
  ~ScheduleContext() override;
  ScheduleContext(const ScheduleContext&) = delete;
  ScheduleContext(ScheduleContext&&) = delete;
  ScheduleContext& operator=(const ScheduleContext&) = delete;
  ScheduleContext& operator=(ScheduleContext&&) = delete;

 private:
  ngui::BMessenger target_;
};

class ScheduleListView : public ngui::BView {
 public:
  ScheduleListView(const char* name, ngui::BViewFlags flags);

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

 private:
  // This is a float so we can get the maximum string width for payees.
  float refresh_schedule_list();
  void show_pop_up_menu(ngui::gfx::Point position);

  ngui::BColumnListView* list_view_;
  bool showing_pop_up_menu_{false};

  ngui::BButton* remove_button_;
  std::vector<std::unique_ptr<ScheduledTransData>> trans_list_;

  float best_width_;
};

class ScheduleListWindow : public ngui::BWindow {
 public:
  ScheduleListWindow(const ngui::gfx::Rect& frame);
};

}  // namespace capitalbe_app
