/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/reconcile_item.hpp>

#include <ngui/Font.h>
#include <ngui/ListView.h>
#include <ngui/Palette.h>
#include <ngui/TextSystem.h>
#include <ngui/View.h>
#include <ngui/gfx/Canvas.h>

#include <stdio.h>
#include <cmath>
#include <ctime>
#include <string>

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/transaction_data.hpp>

using namespace ngui;

ReconcileItem::ReconcileItem(const TransactionData& trans)
    : BStringItem(""), fTransaction(trans) {
  fValue = fTransaction.Status();
}

ReconcileItem::~ReconcileItem() {}

void ReconcileItem::DrawItem(BView* owner, DrawContext& context,
                             gfx::Rect frame, const gfx::Color& /*textColor*/,
                             bool /*complete*/) {
  BListView* list = (BListView*)owner;
  int32 index = list->IndexOf(this);
  gfx::Canvas& canvas = context.canvas;

  gfx::Color background;
  if (IsSelected()) {
    background = context.palette.Get(BColorWhich::ListSelectedBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    canvas.StrokeRect(frame, gfx::Paint{.color = context.palette.Get(
                                            BColorWhich::ControlHighlight)});
  } else {
    background = context.palette.Get(BColorWhich::ListBackground);
    if (index % 2 == 1) {  // darken odd row
      background = TintColor(background, GetMutedTint(background, CB_ALT_ROW));
    }

    canvas.FillRect(frame, gfx::Paint{.color = background});
  }

  // NewGUI port: no drawing state; the font goes with a DrawContext of its own
  BFont font = IsReconciled() ? BFont::Bold() : BFont::Plain();
  DrawContext textContext{context.canvas, context.caps,  context.palette,
                          context.text,   context.scale, &font};
  const gfx::Color textColor =
      context.palette.Get(IsSelected() ? BColorWhich::ListSelectedItemText
                                       : BColorWhich::ListItemText);

  // Compute vertical alignment factor
  FontHeight fh;
  font.GetHeight(&fh);
  float fontFactor = ceilf(fh.ascent + fh.descent + fh.leading) / 4 + 1;
  // Haiku's frame.bottom and frame.right are inside the frame
  const float bottom = frame.y1 - 1;
  const float right = frame.x1 - 1;

  // Draw amount first
  std::string string;

  if (fTransaction.Amount().IsNegative()) {
    gCurrentLocale.CurrencyToString(fTransaction.Amount().InvertAsCopy(),
                                    string);
  } else {
    gCurrentLocale.CurrencyToString(fTransaction.Amount(), string);
  }

  float width = font.StringWidth(string);
  owner->Look().DrawLabel(textContext, string, background, {},
                          gfx::Point{right - width - 5, bottom - fontFactor},
                          &textColor);

  // Draw Payee next
  gfx::Rect r(frame);
  r.x1 -= width + 5;
  canvas.Save();
  canvas.ClipRect(r);
  owner->Look().DrawLabel(textContext, fTransaction.Payee(), background, {},
                          gfx::Point{frame.x0 + 5, bottom - fontFactor},
                          &textColor);
  canvas.Restore();
}

void ReconcileItem::SetReconciled(bool value) {
  fTransaction.SetStatus(value ? TRANS_RECONCILED : TRANS_OPEN);
}

bool ReconcileItem::IsReconciled() const {
  return (fTransaction.Status() == TRANS_RECONCILED);
}

void ReconcileItem::SyncToTransaction() {
  if (fTransaction.Status() == TRANS_RECONCILED) {
    gDatabase.SetTransactionStatus(fTransaction.GetID(), TRANS_RECONCILED);
  } else {
    gDatabase.SetTransactionStatus(fTransaction.GetID(), TRANS_OPEN);
  }
}
