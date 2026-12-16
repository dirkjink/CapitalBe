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

#include <libngui/Box.hpp>
#include <libngui/Button.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/ColorControl.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Spinner.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>

namespace capitalbe_app {

class DatePrefView;
class CurrencyPrefView;
class NegativeNumberView;

// PrefWindow
inline constexpr std::uint32_t m_edit_options = ngui::FourCharCode("edop");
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
class PrefWindow : public ngui::BWindow {
 public:
  PrefWindow(const ngui::gfx::Rect& frame, ngui::BMessenger target);

  void MessageReceived(ngui::BMessage* msg) override;

 private:
  ngui::BMessenger target_;
  NegativeNumberView* neg_number_view_;
};

class CurrencyPrefView : public ngui::BView {
 public:
  CurrencyPrefView(const char* name, Locale* locale = nullptr,
                   ngui::BViewFlags flags = ngui::BViewFlag::WillDraw);

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

  void get_settings(Locale& locale);

 private:
  void update_currency_label();

  ngui::BBox* currency_box_;
  AutoTextControl* currency_symbol_box_;
  ngui::BCheckBox* currency_symbol_prefix_;
  ngui::BSpinner* decimal_spinner_;
  Locale locale_;
  Fixed sample_amount_;
};

class NegativeNumberView : public ngui::BView {
 public:
  NegativeNumberView(const char* name, ngui::gfx::Color neg_color);

  void AttachedToWindow() override;
  void MessageReceived(ngui::BMessage* msg) override;

  void get_color(ngui::gfx::Color& color);

 private:
  void update_color(ngui::gfx::Color color);

  ngui::BColorControl* color_picker_;
  ngui::BTextView *selected_preview_, *unselected_preview_, *closed_preview_;
};

}  // namespace capitalbe_app
