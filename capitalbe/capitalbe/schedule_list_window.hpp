/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 */
#pragma once

#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <memory>
#include <vector>

namespace capitalbe_app {

class ScheduledTransData;

inline constexpr std::uint32_t m_remove_item = ngui::four_char_code("rmit");
inline constexpr std::uint32_t m_selection = m_remove_item + 1;
inline constexpr std::uint32_t m_close_context = m_selection + 1;

class ScheduleContext : public ngui::widgets::PopUpMenu {
 public:
  ScheduleContext(const char* name, ngui::Messenger target);
  ~ScheduleContext() override;
  ScheduleContext(const ScheduleContext&) = delete;
  ScheduleContext(ScheduleContext&&) = delete;
  ScheduleContext& operator=(const ScheduleContext&) = delete;
  ScheduleContext& operator=(ScheduleContext&&) = delete;

 private:
  ngui::Messenger target_;
};

class ScheduleListView : public ngui::View {
 public:
  ScheduleListView(const char* name, ngui::ViewFlags flags);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

 private:
  // This is a float so we can get the maximum string width for payees.
  float refresh_schedule_list();
  void show_pop_up_menu(ngui::gfx::Point position);

  ngui::widgets::ColumnListView* list_view_;
  bool showing_pop_up_menu_{false};

  ngui::widgets::Button* remove_button_;
  std::vector<std::unique_ptr<ScheduledTransData>> trans_list_;

  float best_width_;
};

class ScheduleListWindow : public ngui::Window {
 public:
  ScheduleListWindow(const ngui::gfx::Rect& window_frame);
};

}  // namespace capitalbe_app
