/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction_data.hpp>
#include <capitalbe/transaction_item.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/ListView.h>
#include <ngui/Palette.h>
#include <ngui/View.h>
#include <ngui/gfx/Canvas.h>

#include <stdio.h>
#include <algorithm>
#include <ctime>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransactionEdit"

// NewGUI port: Haiku's StrokeLine() of a one pixel wide horizontal or vertical
// line between the pixels \a a and \a b (both included, as in Haiku)
static void StrokeLine(DrawContext& context, gfx::Point a, gfx::Point b,
                       const gfx::Color& color) {
  context.canvas.FillRect(
      gfx::Rect{std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x) + 1,
                std::max(a.y, b.y) + 1},
      gfx::Paint{.color = color});
}

// NewGUI port: Haiku's DrawString() at the baseline point \a where
static void DrawString(BView* owner, DrawContext& context,
                       const std::string& text, gfx::Point where,
                       const gfx::Color& color) {
  owner->Look().DrawLabel(context, text, ui_color(BColorWhich::ListBackground),
                          {}, where, &color);
}

// NewGUI port: Haiku's ConstrainClippingRegion() with the pixels of \a left
// to \a right and \a top to \a bottom (all included); Restore() ends it
static void ClipTo(DrawContext& context, float left, float top, float right,
                   float bottom) {
  context.canvas.Save();
  context.canvas.ClipRect(gfx::Rect{left, top, right + 1, bottom + 1});
}

TransactionItem::TransactionItem(const TransactionData& trans)
    : BListItem(),
      fAccount(trans.GetAccount()),
      fCategory(""),
      fMemo(trans.MemoAt(0)),
      fPayee(trans.Payee()),
      fType(trans.Type().Type()),
      fAmount(trans.Amount()),
      fTimeStamp(trans.GetTimeStamp()),
      fDate(trans.Date()),
      fStatus(trans.Status()),
      fID(trans.GetID()) {
  if (trans.CountCategories() > 1) {
    fCategory = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    fCategory = trans.NameAt(0);
  }
}

void TransactionItem::DrawItem(BView* owner, DrawContext& context,
                               gfx::Rect frame, const gfx::Color& /*textColor*/,
                               bool /*complete*/) {
  std::string string;
  Locale locale = fAccount->GetLocale();

  BListView* list = (BListView*)owner;
  int32 index = list->IndexOf(this);

  // NewGUI port: the frame is half-open; r has Haiku's inclusive edges
  struct {
    float left, top, right, bottom;
  } r = {frame.x0, frame.y0, frame.x1 - 1, frame.y1 - 1};

  if (IsSelected()) {
    context.canvas.FillRect(
        frame,
        gfx::Paint{.color = ui_color(BColorWhich::ListSelectedBackground)});
    context.canvas.StrokeRect(
        gfx::Rect{frame.x0, frame.y0, frame.x1, frame.y1 - 1},
        gfx::Paint{.color = ui_color(fStatus == TRANS_RECONCILED
                                         ? BColorWhich::ToolTipBackground
                                         : BColorWhich::ControlHighlight)});
  } else if (fStatus == TRANS_RECONCILED) {
    gfx::Color menuBackground = ui_color(BColorWhich::MenuBackground);
    context.canvas.FillRect(
        frame, gfx::Paint{.color = TintColor(
                              menuBackground,
                              GetMutedTint(menuBackground, CB_MUTED_BG))});
    StrokeLine(context, {r.left, r.bottom}, {r.right, r.bottom},
               ui_color(BColorWhich::ControlText));
  } else {
    gfx::Color background = ui_color(BColorWhich::ListBackground);
    if (index % 2 == 1) {  // darken odd row
      background = TintColor(background, GetMutedTint(background, CB_ALT_ROW));
    }

    context.canvas.FillRect(frame, gfx::Paint{.color = background});
  }
  StrokeLine(context, {r.left, r.bottom}, {r.right, r.bottom},
             ui_color(BColorWhich::ControlText));

  float textTint = kNoTint;
  gfx::Color textColor;
  if (IsSelected()) {
    textColor = ui_color(BColorWhich::ListSelectedItemText);
    if (fAccount->IsClosed()) {
      // Gray out all transactions from closed accounts
      textTint = GetMutedTint(ui_color(BColorWhich::ListSelectedBackground),
                              CB_MUTED_TEXT);
    }
  } else {
    textColor = ui_color(BColorWhich::ListItemText);
    if (fAccount->IsClosed()) {
      textTint =
          GetMutedTint(ui_color(BColorWhich::ListBackground), CB_MUTED_TEXT);
    }
  }

  gfx::Color highColor = TintColor(textColor, textTint);
  const gfx::Color borderColor = ui_color(BColorWhich::ControlBorder);

  float xpos = TLeftPadding();
  float ypos = r.top + TRowHeight();

  // Compute vertical alignment factor
  FontHeight fh;
  owner->GetFontHeight(&fh);
  float fontFactor = ceilf(fh.ascent + fh.descent + fh.leading) / 4;

  // Date
  ClipTo(context, xpos, ypos - TRowHeight(), xpos + TDateWidth(), ypos);
  locale.DateToString(fDate, string);

  if (fDate > GetCurrentDate()) {
    highColor = gNegativeColor;
  }

  DrawString(owner, context, string, {xpos, ypos - fontFactor}, highColor);
  context.canvas.Restore();

  xpos += TDateWidth();

  // Line Between Date & Payee
  StrokeLine(context, {xpos, ypos - TRowHeight()}, {xpos, ypos}, borderColor);

  // Calculate the rectangle for the payee, but this field depends on the
  // width of the view, so we can't yet easily calculate the right coordinate
  // of the rectangle just yet
  float payeeLeft = xpos;

  // Balance
  xpos = r.right - TAmountWidth();
  float clipRight = xpos;

  highColor = TintColor(textColor, textTint);
  Fixed balance = fAccount->BalanceAtTransaction(fDate, fPayee.c_str());
  if (balance.AsFixed() < 0) {
    if (IsSelected()) {
      highColor = gNegativeColor;
    } else {
      highColor = TintColor(gNegativeColor, textTint);
    }
  }
  locale.CurrencyToString(balance, string);
  DrawString(owner, context, string, {xpos + 5, ypos - fontFactor}, highColor);

  // Line between Balance and Amount
  StrokeLine(context, {xpos, ypos - TRowHeight()}, {xpos, ypos}, borderColor);

  // Amount
  xpos -= TAmountWidth();
  highColor = TintColor(textColor, textTint);
  fAccount->GetLocale().CurrencyToString(fAmount.AbsoluteValue(), string);

  ClipTo(context, xpos, ypos - TRowHeight(), clipRight, ypos);
  DrawString(owner, context, string, {xpos + 5, ypos - fontFactor}, highColor);
  context.canvas.Restore();

  // Line between Amount and Payee
  StrokeLine(context, {xpos, ypos - TRowHeight()}, {xpos, ypos}, borderColor);

  // Payee
  ClipTo(context, payeeLeft, ypos - TRowHeight(), xpos, ypos);
  xpos = payeeLeft;
  DrawString(owner, context, fPayee, {xpos + 5, ypos - fontFactor}, highColor);
  context.canvas.Restore();

  StrokeLine(context, {r.left, ypos}, {r.right, ypos}, borderColor);

  // Category
  ypos += TRowHeight();
  xpos = TLeftPadding();
  ClipTo(context, TLeftPadding(), ypos - TRowHeight(), r.right / 2, ypos);
  DrawString(owner, context, fCategory, {xpos, ypos - fontFactor}, highColor);
  context.canvas.Restore();

  xpos = r.right / 2;

  // Line between Category and Memo
  StrokeLine(context, {xpos, ypos - TRowHeight()}, {xpos, ypos - 2},
             borderColor);

  // Memo
  ClipTo(context, xpos, ypos - TRowHeight(), r.right, ypos);

  if (CountChars(fMemo) > 0) {
    DrawString(owner, context, fMemo, {xpos + 5, ypos - fontFactor}, highColor);
  } else {  // Always mute "No memo"
    if (IsSelected()) {
      textTint = GetMutedTint(ui_color(BColorWhich::ListSelectedBackground),
                              CB_MUTED_TEXT);
    } else {
      textTint =
          GetMutedTint(ui_color(BColorWhich::ListBackground), CB_MUTED_TEXT);
    }
    DrawString(owner, context, B_TRANSLATE("No memo"),
               {xpos + 5, ypos - fontFactor}, TintColor(textColor, textTint));
  }

  context.canvas.Restore();
}

void TransactionItem::Update(BView* owner, const TextSystem& text,
                             const BFont* font) {
  BListItem::Update(owner, text, font);
  SetHeight(TRowHeight() * 2);
}

void TransactionItem::SetData(const TransactionData& trans) {
  fDate = trans.Date();
  fAccount = trans.GetAccount();
  fType = trans.Type().Type();
  fPayee = trans.Payee();
  fAmount = trans.Amount();
  if (trans.CountCategories() > 1) {
    fCategory = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    fCategory = trans.NameAt(0);
  }

  fMemo = trans.MemoAt(0);
  fStatus = trans.Status();
  fID = trans.GetID();
}
