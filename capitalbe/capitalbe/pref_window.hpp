/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 *  Thomas Schmidt
 */
#pragma once

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/fixed.hpp>

#include <libngui/gfx/color.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/color_control.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/spinner.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

namespace capitalbe_app {

class DatePrefView;
class CurrencyPrefView;
class NegativeNumberView;

// PrefWindow
inline constexpr std::uint32_t m_edit_options = ngui::four_char_code("edop");
inline constexpr std::uint32_t m_neg_color_changed = m_edit_options + 1;

// CurrencyPrefView
inline constexpr std::uint32_t m_new_currency_symbol = 0;
inline constexpr std::uint32_t m_toggle_prefix = m_new_currency_symbol + 1;
inline constexpr std::uint32_t m_currency_updated = m_toggle_prefix + 1;
inline constexpr std::uint32_t m_currency_decimal_place =
    m_currency_updated + 1;

// NegativeNumberView
inline constexpr std::uint32_t m_update_color = 0;

// NewGUI port: M_NEG_COLOR_CHANGED to the target also carries the new color
// in "color".
class PrefWindow : public ngui::Window {
 public:
  PrefWindow(const ngui::gfx::Rect& frame, ngui::Messenger target);

  void message_received(ngui::Message* msg) override;

 private:
  ngui::Messenger target_;
  NegativeNumberView* neg_number_view_;
};

class CurrencyPrefView : public ngui::View {
 public:
  CurrencyPrefView(const char* name, Locale* locale = nullptr,
                   ngui::ViewFlags flags = ngui::ViewFlag::will_draw);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

  void get_settings(Locale& locale);

 private:
  void update_currency_label();

  ngui::widgets::GroupBox* currency_box_;
  AutoTextControl* currency_symbol_box_;
  ngui::widgets::CheckBox* currency_symbol_prefix_;
  ngui::widgets::Spinner* decimal_spinner_;
  Locale locale_;
  Fixed sample_amount_;
};

class NegativeNumberView : public ngui::View {
 public:
  NegativeNumberView(const char* name, ngui::gfx::Color neg_color);

  void attached_to_window() override;
  void message_received(ngui::Message* msg) override;

  void get_color(ngui::gfx::Color& color);

 private:
  void update_color(ngui::gfx::Color color);

  ngui::widgets::ColorControl* color_picker_;
  ngui::widgets::TextView *selected_preview_, *unselected_preview_,
      *closed_preview_;
};

}  // namespace capitalbe_app
