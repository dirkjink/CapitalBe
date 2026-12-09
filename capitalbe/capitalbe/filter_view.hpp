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

#include <ngui/Button.h>
#include <ngui/Menu.h>
#include <ngui/Messenger.h>
#include <ngui/TextControl.h>
#include <ngui/View.h>

namespace capitalbe_app {

inline constexpr std::uint32_t m_filter_changed = ngui::FourCharCode("flch");
inline constexpr std::uint32_t m_clear_filter = ngui::FourCharCode("clar");
inline constexpr std::uint32_t m_start_filter = ngui::FourCharCode("strt");

class FilterView : public ngui::BView {
 public:
  FilterView(const char* name, ngui::BViewFlags flags);
  ~FilterView() override;

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

  void set_messenger(ngui::BMessenger msgr) { messenger_ = std::move(msgr); }
  bool is_empty();

 private:
  void make_empty();
  void send_filter_message();

  ngui::BMenu* period_menu_;
  ngui::BMenu* compare_menu_;

  ngui::BTextControl* payee_;
  ngui::BTextControl* category_;
  ngui::BTextControl* memo_;
  NumBox* amount_;

  ngui::BButton* clear_;
  ngui::BButton* filter_;

  ngui::BMessenger messenger_;
};

}  // namespace capitalbe_app
