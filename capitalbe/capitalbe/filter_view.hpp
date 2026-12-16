/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#pragma once

#include <capitalbe/num_box.hpp>

#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/text_field.hpp>

namespace capitalbe_app {

inline constexpr std::uint32_t m_filter_changed = ngui::four_char_code("flch");
inline constexpr std::uint32_t m_clear_filter = ngui::four_char_code("clar");
inline constexpr std::uint32_t m_start_filter = ngui::four_char_code("strt");

class FilterView : public ngui::View {
 public:
  FilterView(const char* name, ngui::ViewFlags flags);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

  void set_messenger(ngui::Messenger msgr) { messenger_ = std::move(msgr); }
  bool is_empty();

 private:
  void make_empty();
  void send_filter_message();

  ngui::widgets::Menu* period_menu_;
  ngui::widgets::Menu* compare_menu_;

  ngui::widgets::TextField* payee_;
  ngui::widgets::TextField* category_;
  ngui::widgets::TextField* memo_;
  NumBox* amount_;

  ngui::widgets::Button* clear_;
  ngui::widgets::Button* filter_;

  ngui::Messenger messenger_;
};

}  // namespace capitalbe_app
