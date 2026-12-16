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
#include <capitalbe/preferences.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/string_item.hpp>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>
#include <utility>

using namespace ngui;

namespace capitalbe_app {

ReconcileItem::ReconcileItem(TransactionData trans)
    : widgets::StringItem(""),
      transaction_(std::move(trans)),
      value_(transaction_.status()) {}

void ReconcileItem::draw_item(View* owner, look::DrawContext& context,
                              gfx::Rect frame, const gfx::Color& /*textColor*/,
                              bool /*complete*/) {
  auto* list = dynamic_cast<widgets::ListView*>(owner);
  const std::int32_t index = list->index_of(this);
  gfx::Canvas& canvas = context.canvas;

  gfx::Color background{};
  if (is_selected()) {
    background = context.palette.get(look::ColorRole::list_selected_background);
    canvas.fill_rect(frame, gfx::Paint{.color = background});
    canvas.stroke_rect(frame,
                       gfx::Paint{.color = context.palette.get(
                                      look::ColorRole::control_highlight)});
  } else {
    background = context.palette.get(look::ColorRole::list_background);
    if (index % 2 == 1) {  // darken odd row
      background = look::tint_color(
          background, get_muted_tint(background, CapitalBeMuted::alt_row));
    }

    canvas.fill_rect(frame, gfx::Paint{.color = background});
  }

  // NewGUI port: no drawing state; the font goes with a DrawContext of its own
  const text::Font font =
      is_reconciled() ? text::Font::bold() : text::Font::plain();
  look::DrawContext text_context{.canvas = context.canvas,
                                 .caps = context.caps,
                                 .palette = context.palette,
                                 .text = context.text,
                                 .scale = context.scale,
                                 .font = &font};
  const gfx::Color text_color = context.palette.get(
      is_selected() ? look::ColorRole::list_selected_item_text
                    : look::ColorRole::list_item_text);

  // Compute vertical alignment factor
  text::FontHeight fh{};
  font.get_height(&fh);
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

  const float width = font.string_width(string);
  owner->look().draw_label(text_context, string, background, {},
                           gfx::Point{right - width - 5, bottom - font_factor},
                           &text_color);

  // Draw Payee next
  gfx::Rect r(frame);
  r.x1 -= width + 5;
  canvas.save();
  canvas.clip_rect(r);
  owner->look().draw_label(text_context, transaction_.payee(), background, {},
                           gfx::Point{frame.x0 + 5, bottom - font_factor},
                           &text_color);
  canvas.restore();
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
