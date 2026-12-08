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
#include <capitalbe/preferences.hpp>

#include <ngui/AppDefs.h>
#include <ngui/Box.h>
#include <ngui/Catalog.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Palette.h>

#include <memory>
#include <string>

#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PrefWindow"

PrefWindow::PrefWindow(const gfx::Rect& frame, BMessenger target)
    : BWindow(frame, B_TRANSLATE("Settings"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotResizable | BWindowFlag::NotZoomable |
                  BWindowFlag::AutoUpdateSizeLimits),
      fTarget(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('Q', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto negNumberView =
      std::make_unique<NegativeNumberView>("negcolor", gNegativeColor);
  fNegNumberView = negNumberView.get();

  auto helpButton = std::make_unique<HelpButton>("menus.html", "#app-settings");
  auto cancel =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));
  auto ok =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(M_EDIT_OPTIONS));

  ok->MakeDefault(true);

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(negNumberView))
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue(0)
      .Add(std::move(helpButton))
      .AddGlue(1)
      .Add(std::move(cancel))
      .Add(std::move(ok))
      .End();
  ResizeToPreferred();
  CenterIn(frame);
}

void PrefWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_EDIT_OPTIONS: {
      fNegNumberView->GetColor(gNegativeColor);
      prefsLock.Lock();
      (void)gPreferences.SetColor("negativecolor", gNegativeColor);
      prefsLock.Unlock();

      BMessage changed(M_NEG_COLOR_CHANGED);
      (void)changed.AddColor("color", gNegativeColor);
      (void)fTarget.SendMessage(changed);
      (void)PostMessage(kQuitRequested);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

CurrencyPrefView::CurrencyPrefView(const char* name, Locale* locale,
                                   BViewFlags flags)
    : BView(name, flags), fSampleAmount((long)12345678, true) {
  if (locale) {
    fLocale = *locale;
  } else {
    fLocale = gDefaultLocale;
  }

  auto currencyBox = std::make_unique<BBox>("CurrencyBox");
  fCurrencyBox = currencyBox.get();

  auto currencySymbolBox = std::make_unique<AutoTextControl>(
      "moneysym", B_TRANSLATE("Symbol:"), fLocale.CurrencySymbol(),
      std::make_unique<BMessage>(M_NEW_CURRENCY_SYMBOL));
  fCurrencySymbolBox = currencySymbolBox.get();
  fCurrencySymbolBox->SetCharacterLimit(4);

  auto currencySymbolPrefix = std::make_unique<BCheckBox>(
      "prefixcheck", B_TRANSLATE("Appears before amount"),
      std::make_unique<BMessage>(M_NEW_CURRENCY_SYMBOL));
  fCurrencySymbolPrefix = currencySymbolPrefix.get();
  fCurrencySymbolPrefix->SetValue(
      (fLocale.IsCurrencySymbolPrefix()) ? kControlOn : kControlOff);

  auto decimalSpinner = std::make_unique<BSpinner>(
      "width", B_TRANSLATE("Decimals:"),
      std::make_unique<BMessage>(M_NEW_CURRENCY_SYMBOL));
  fDecimalSpinner = decimalSpinner.get();
  fDecimalSpinner->SetMinValue(0);
  fDecimalSpinner->SetMaxValue(3);
  // NewGUI port: fLocale (the original read locale, which may be NULL)
  fDecimalSpinner->SetValue(fLocale.CurrencyDecimalPlace());

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto symbolLabelItem = fCurrencySymbolBox->CreateLabelLayoutItem();
  (void)symbolLabelItem->TakeView(std::move(currencySymbolBox));

  BLayoutBuilder::Group<>(fCurrencyBox, BOrientation::Vertical,
                          kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .AddGlue()
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .AddGrid(kUseDefaultSpacing, kUseSmallSpacing)
      .Add(std::move(symbolLabelItem), 0, 2)
      .Add(fCurrencySymbolBox->CreateTextViewLayoutItem(), 1, 2)
      .Add(std::move(currencySymbolPrefix), 2, 2, 3, 1)
      .Add(std::move(decimalSpinner), 0, 3, 2)
      .End()
      .AddGlue()
      .End();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .Add(std::move(currencyBox));

  if (strcmp(fLocale.CurrencySymbol(), "") == 0) {
    fLocale.SetCurrencySymbol("$");
    fCurrencySymbolBox->SetText(fLocale.CurrencySymbol());
    _UpdateCurrencyLabel();
  }
}

void CurrencyPrefView::AttachedToWindow() {
  BView::AttachedToWindow();
  fCurrencySymbolBox->SetTarget(this);
  fCurrencySymbolPrefix->SetTarget(this);
  fDecimalSpinner->SetTarget(this);

  _UpdateCurrencyLabel();
}

void CurrencyPrefView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_NEW_CURRENCY_SYMBOL: {
      if (fCurrencySymbolBox->Text().empty()) {
        break;
      }

      fLocale.SetCurrencySymbol(
          std::string(fCurrencySymbolBox->Text()).c_str());
      fLocale.SetCurrencySymbolPrefix(fCurrencySymbolPrefix->Value() ==
                                      kControlOn);
      fLocale.SetCurrencyDecimalPlace(
          static_cast<uint8>(fDecimalSpinner->Value()));
      _UpdateCurrencyLabel();
      break;
    }
    default:
      BView::MessageReceived(msg);
      break;
  }
}

void CurrencyPrefView::_UpdateCurrencyLabel() {
  std::string temp, label;
  label = B_TRANSLATE("Currency format");
  fLocale.CurrencyToString(fSampleAmount, temp);
  label += ": " + temp;
  fCurrencyBox->SetLabel(label);
}

void CurrencyPrefView::GetSettings(Locale& locale) {
  locale.SetCurrencySymbol(std::string(fCurrencySymbolBox->Text()).c_str());
  locale.SetCurrencySymbolPrefix(fCurrencySymbolPrefix->Value() == kControlOn);
  locale.SetCurrencyDecimalPlace(static_cast<uint8>(fDecimalSpinner->Value()));
}

NegativeNumberView::NegativeNumberView(const char* name, gfx::Color negColor)
    : BView(name, BViewFlag::WillDraw) {
  auto negColorBox = std::make_unique<BBox>("negativecolor");
  negColorBox->SetLabel(B_TRANSLATE("Color for negative amounts"));

  // Color picker
  auto colorPicker = std::make_unique<BColorControl>(
      gfx::Point{0, 0}, BColorControlLayout::Cells32x8, 8.0, "colorpicker",
      std::make_unique<BMessage>(M_UPDATE_COLOR));
  fColorPicker = colorPicker.get();
  fColorPicker->SetValue(negColor);

  // Preview of the colored text on different background colors
  Fixed sample((long)-12345678, true);
  std::string negativeAmount;
  gDefaultLocale.CurrencyToString(sample, negativeAmount);

  auto label = std::make_unique<BStringView>("label", B_TRANSLATE("Preview:"));
  label->SetFont(BFont::Bold());

  auto unselectedPreview = std::make_unique<BTextView>("unselected");
  fUnselectedPreview = unselectedPreview.get();
  fUnselectedPreview->SetAlignment(BHorizontalAlignment::Center);
  fUnselectedPreview->SetViewUIColor(BColorWhich::ListBackground);
  fUnselectedPreview->SetText(negativeAmount);

  auto selectedPreview = std::make_unique<BTextView>("selected");
  fSelectedPreview = selectedPreview.get();
  fSelectedPreview->SetAlignment(BHorizontalAlignment::Center);
  fSelectedPreview->SetViewUIColor(BColorWhich::ListSelectedBackground);
  fSelectedPreview->SetText(negativeAmount);

  auto closedPreview = std::make_unique<BTextView>("unselected-closed");
  fClosedPreview = closedPreview.get();
  fClosedPreview->SetAlignment(BHorizontalAlignment::Center);
  fClosedPreview->SetViewUIColor(BColorWhich::ListBackground);
  fClosedPreview->SetText(negativeAmount);

  _UpdateColor(negColor);

  BLayoutBuilder::Group<>(negColorBox.get(), BOrientation::Vertical,
                          kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing, kUseBigSpacing, kUseDefaultSpacing,
                 kUseDefaultSpacing)
      .Add(std::move(colorPicker))
      .Add(std::move(label))
      .AddGrid(kUseSmallSpacing, kUseSmallSpacing)
      .Add(std::make_unique<BStringView>("labelunselected",
                                         B_TRANSLATE("Unselected:")),
           0, 0)
      .Add(std::move(unselectedPreview), 2, 0)
      .Add(std::make_unique<BStringView>("labelselected",
                                         B_TRANSLATE("Selected:")),
           0, 1)
      .Add(std::move(selectedPreview), 2, 1)
      .Add(std::make_unique<BStringView>("labelclosed",
                                         B_TRANSLATE("Closed account:")),
           0, 2)
      .Add(std::move(closedPreview), 2, 2)
      .End();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .Add(std::move(negColorBox));
}

void NegativeNumberView::AttachedToWindow() {
  fColorPicker->SetTarget(this);

  BView::AttachedToWindow();
}

void NegativeNumberView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_UPDATE_COLOR:
      _UpdateColor(fColorPicker->ValueAsColor());
      break;

    default:
      BView::MessageReceived(msg);
  }
}

void NegativeNumberView::GetColor(gfx::Color& color) {
  color = fColorPicker->ValueAsColor();
}

void NegativeNumberView::_UpdateColor(gfx::Color color) {
  const BFont plain = BFont::Plain();
  fUnselectedPreview->SetFontAndColor(&plain, kFontAll, &color);
  fSelectedPreview->SetFontAndColor(&plain, kFontAll, &color);

  float tint =
      GetMutedTint(ui_color(BColorWhich::ListBackground), CB_MUTED_TEXT);
  gfx::Color closed = TintColor(color, tint);
  fClosedPreview->SetFontAndColor(&plain, kFontAll, &closed);
}
