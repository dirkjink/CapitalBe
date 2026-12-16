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

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Palette.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

ReconcileItem::ReconcileItem(TransactionData trans)
    : BStringItem(""),
      transaction_(std::move(trans)),
      value_(transaction_.status()) {}

void ReconcileItem::DrawItem(BView* owner, DrawContext& context,
                             gfx::Rect frame, const gfx::Color& /*textColor*/,
                             bool /*complete*/) {
  auto* list = dynamic_cast<BListView*>(owner);
  const int32 index = list->IndexOf(this);
  gfx::Canvas& canvas = context.canvas;

  gfx::Color background{};
  if (IsSelected()) {
    background = context.palette.Get(BColorWhich::ListSelectedBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    canvas.StrokeRect(frame, gfx::Paint{.color = context.palette.Get(
                                            BColorWhich::ControlHighlight)});
  } else {
    background = context.palette.Get(BColorWhich::ListBackground);
    if (index % 2 == 1) {  // darken odd row
      background = TintColor(
          background, get_muted_tint(background, CapitalBeMuted::alt_row));
    }

    canvas.FillRect(frame, gfx::Paint{.color = background});
  }

  // NewGUI port: no drawing state; the font goes with a DrawContext of its own
  const BFont font = is_reconciled() ? BFont::Bold() : BFont::Plain();
  DrawContext text_context{.canvas = context.canvas,
                           .caps = context.caps,
                           .palette = context.palette,
                           .text = context.text,
                           .scale = context.scale,
                           .font = &font};
  const gfx::Color text_color =
      context.palette.Get(IsSelected() ? BColorWhich::ListSelectedItemText
                                       : BColorWhich::ListItemText);

  // Compute vertical alignment factor
  FontHeight fh{};
  font.GetHeight(&fh);
  const float font_factor =
      (ceilf(fh.ascent + fh.descent + fh.leading) / 4) + 1;
  // Haiku's frame.bottom and frame.right are inside the frame
  const float bottom = frame.y1 - 1;
  const float right = frame.x1 - 1;

  // Draw amount first
  std::string string;

  if (transaction_.amount().is_negative()) {
    current_locale().currency_to_string(transaction_.amount().invert_as_copy(),
                                        string);
  } else {
    current_locale().currency_to_string(transaction_.amount(), string);
  }

  const float width = font.StringWidth(string);
  owner->Look().DrawLabel(
      text_context, string, background, {},
      gfx::Point{.x = right - width - 5, .y = bottom - font_factor},
      &text_color);

  // Draw Payee next
  gfx::Rect r(frame);
  r.x1 -= width + 5;
  canvas.Save();
  canvas.ClipRect(r);
  owner->Look().DrawLabel(
      text_context, transaction_.payee(), background, {},
      gfx::Point{.x = frame.x0 + 5, .y = bottom - font_factor}, &text_color);
  canvas.Restore();
}

void ReconcileItem::set_reconciled(bool value) {
  transaction_.set_status(value ? TransactionStatus::reconciled
                                : TransactionStatus::open);
}

bool ReconcileItem::is_reconciled() const {
  return (transaction_.status() == TransactionStatus::reconciled);
}

void ReconcileItem::sync_to_transaction() {
  if (transaction_.status() == TransactionStatus::reconciled) {
    database().set_transaction_status(transaction_.get_id(),
                                      TransactionStatus::reconciled);
  } else {
    database().set_transaction_status(transaction_.get_id(),
                                      TransactionStatus::open);
  }
}

}  // namespace capitalbe_app
