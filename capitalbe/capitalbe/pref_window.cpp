/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/pref_window.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Box.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/ColorControl.hpp>
#include <libngui/Control.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/Spinner.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "PrefWindow"

namespace capitalbe_app {

PrefWindow::PrefWindow(const gfx::Rect& frame, BMessenger target)
    : BWindow(frame, B_TRANSLATE("Settings"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::AutoUpdateSizeLimits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto neg_number_view =
      std::make_unique<NegativeNumberView>("negcolor", negative_color());
  neg_number_view_ = neg_number_view.get();

  auto help_button =
      std::make_unique<HelpButton>("menus.html", "#app-settings");
  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));
  auto ok =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(m_edit_options));

  ok->MakeDefault(true);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(neg_number_view))
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(help_button))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .End();
  ResizeToPreferred();
  CenterIn(frame);
}

void PrefWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_edit_options: {
      neg_number_view_->get_color(negative_color());
      prefs_lock().Lock();
      std::ignore = preferences().SetColor("negativecolor", negative_color());
      prefs_lock().Unlock();

      BMessage changed(m_neg_color_changed);
      std::ignore = changed.AddColor("color", negative_color());
      std::ignore = target_.SendMessage(changed);
      std::ignore = PostMessage(kQuitRequested);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

CurrencyPrefView::CurrencyPrefView(const char* name, Locale* locale,
                                   BViewFlags flags)
    : BView(name, flags), sample_amount_(12345678L, true) {
  if (locale != nullptr) {
    locale_ = *locale;
  } else {
    locale_ = default_locale();
  }

  auto currency_box = std::make_unique<BBox>("CurrencyBox");
  currency_box_ = currency_box.get();

  auto currency_symbol_box = std::make_unique<AutoTextControl>(
      "moneysym", B_TRANSLATE("Symbol:"), locale_.currency_symbol(),
      std::make_unique<BMessage>(m_new_currency_symbol));
  currency_symbol_box_ = currency_symbol_box.get();
  currency_symbol_box_->set_character_limit(4);

  auto currency_symbol_prefix = std::make_unique<BCheckBox>(
      "prefixcheck", B_TRANSLATE("Appears before amount"),
      std::make_unique<BMessage>(m_new_currency_symbol));
  currency_symbol_prefix_ = currency_symbol_prefix.get();
  currency_symbol_prefix_->SetValue(
      (locale_.is_currency_symbol_prefix()) ? kControlOn : kControlOff);

  auto decimal_spinner = std::make_unique<BSpinner>(
      "width", B_TRANSLATE("Decimals:"),
      std::make_unique<BMessage>(m_new_currency_symbol));
  decimal_spinner_ = decimal_spinner.get();
  decimal_spinner_->SetMinValue(0);
  decimal_spinner_->SetMaxValue(3);
  // NewGUI port: locale_ (the original read locale, which may be NULL)
  decimal_spinner_->SetValue(locale_.currency_decimal_place());

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto symbol_label_item = currency_symbol_box_->CreateLabelLayoutItem();
  std::ignore = symbol_label_item->TakeView(std::move(currency_symbol_box));

  BLayoutBuilder::Group<>(currency_box_, BOrientation::Vertical,
                          kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .AddGlue()
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .AddGrid(kUseDefaultSpacing, kUseSmallSpacing)
      .Add(std::move(symbol_label_item), 0, 2)
      .Add(currency_symbol_box_->CreateTextViewLayoutItem(), 1, 2)
      .Add(std::move(currency_symbol_prefix), 2, 2, 3, 1)
      .Add(std::move(decimal_spinner), 0, 3, 2)
      .End()
      .AddGlue()
      .End();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .Add(std::move(currency_box));

  if (strcmp(locale_.currency_symbol(), "") == 0) {
    locale_.set_currency_symbol("$");
    currency_symbol_box_->SetText(locale_.currency_symbol());
    update_currency_label();
  }
}

void CurrencyPrefView::AttachedToWindow() {
  BView::AttachedToWindow();
  currency_symbol_box_->SetTarget(this);
  currency_symbol_prefix_->SetTarget(this);
  decimal_spinner_->SetTarget(this);

  update_currency_label();
}

void CurrencyPrefView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_new_currency_symbol: {
      if (currency_symbol_box_->Text().empty()) {
        break;
      }

      locale_.set_currency_symbol(
          std::string(currency_symbol_box_->Text()).c_str());
      locale_.set_currency_symbol_prefix(currency_symbol_prefix_->Value() ==
                                         kControlOn);
      locale_.set_currency_decimal_place(
          static_cast<uint8>(decimal_spinner_->Value()));
      update_currency_label();
      break;
    }
    default:
      BView::MessageReceived(msg);
      break;
  }
}

void CurrencyPrefView::update_currency_label() {
  std::string temp;
  std::string label;
  label = B_TRANSLATE("Currency format");
  locale_.currency_to_string(sample_amount_, temp);
  label += ": " + temp;
  currency_box_->SetLabel(label);
}

void CurrencyPrefView::get_settings(Locale& locale) {
  locale.set_currency_symbol(std::string(currency_symbol_box_->Text()).c_str());
  locale.set_currency_symbol_prefix(currency_symbol_prefix_->Value() ==
                                    kControlOn);
  locale.set_currency_decimal_place(
      static_cast<uint8>(decimal_spinner_->Value()));
}

NegativeNumberView::NegativeNumberView(const char* name, gfx::Color neg_color)
    : BView(name, BViewFlag::WillDraw) {
  auto neg_color_box = std::make_unique<BBox>("negativecolor");
  neg_color_box->SetLabel(B_TRANSLATE("Color for negative amounts"));

  // Color picker
  auto color_picker = std::make_unique<BColorControl>(
      gfx::Point{.x = 0, .y = 0}, BColorControlLayout::Cells32x8, 8.0,
      "colorpicker", std::make_unique<BMessage>(m_update_color));
  color_picker_ = color_picker.get();
  color_picker_->SetValue(neg_color);

  // Preview of the colored text on different background colors
  const Fixed sample(-12345678L, true);
  std::string negative_amount;
  default_locale().currency_to_string(sample, negative_amount);

  auto label = std::make_unique<BStringView>("label", B_TRANSLATE("Preview:"));
  label->SetFont(BFont::Bold());

  auto unselected_preview = std::make_unique<BTextView>("unselected");
  unselected_preview_ = unselected_preview.get();
  unselected_preview_->SetAlignment(BHorizontalAlignment::Center);
  unselected_preview_->SetViewUIColor(BColorWhich::ListBackground);
  unselected_preview_->SetText(negative_amount);

  auto selected_preview = std::make_unique<BTextView>("selected");
  selected_preview_ = selected_preview.get();
  selected_preview_->SetAlignment(BHorizontalAlignment::Center);
  selected_preview_->SetViewUIColor(BColorWhich::ListSelectedBackground);
  selected_preview_->SetText(negative_amount);

  auto closed_preview = std::make_unique<BTextView>("unselected-closed");
  closed_preview_ = closed_preview.get();
  closed_preview_->SetAlignment(BHorizontalAlignment::Center);
  closed_preview_->SetViewUIColor(BColorWhich::ListBackground);
  closed_preview_->SetText(negative_amount);

  update_color(neg_color);

  BLayoutBuilder::Group<>(neg_color_box.get(), BOrientation::Vertical,
                          kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(color_picker))
      .Add(std::move(label))
      .AddGrid(kUseSmallSpacing, kUseSmallSpacing)
      .Add(std::make_unique<BStringView>("labelunselected",
                                         B_TRANSLATE("Unselected:")),
           0, 0)
      .Add(std::move(unselected_preview), 2, 0)
      .Add(std::make_unique<BStringView>("labelselected",
                                         B_TRANSLATE("Selected:")),
           0, 1)
      .Add(std::move(selected_preview), 2, 1)
      .Add(std::make_unique<BStringView>("labelclosed",
                                         B_TRANSLATE("Closed account:")),
           0, 2)
      .Add(std::move(closed_preview), 2, 2)
      .End();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .Add(std::move(neg_color_box));
}

void NegativeNumberView::AttachedToWindow() {
  color_picker_->SetTarget(this);

  BView::AttachedToWindow();
}

void NegativeNumberView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_update_color:
      update_color(color_picker_->ValueAsColor());
      break;

    default:
      BView::MessageReceived(msg);
  }
}

void NegativeNumberView::get_color(gfx::Color& color) {
  color = color_picker_->ValueAsColor();
}

void NegativeNumberView::update_color(gfx::Color color) {
  const BFont plain = BFont::Plain();
  unselected_preview_->SetFontAndColor(&plain, kFontAll, &color);
  selected_preview_->SetFontAndColor(&plain, kFontAll, &color);

  const float tint = get_muted_tint(ui_color(BColorWhich::ListBackground),
                                    CapitalBeMuted::text);
  const gfx::Color closed = TintColor(color, tint);
  closed_preview_->SetFontAndColor(&plain, kFontAll, &closed);
}

}  // namespace capitalbe_app
