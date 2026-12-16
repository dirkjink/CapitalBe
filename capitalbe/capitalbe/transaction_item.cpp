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
#include <capitalbe/transaction_item.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/time_support.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_data.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TransactionEdit"

namespace capitalbe_app {

namespace {

// NewGUI port: Haiku's StrokeLine() of a one pixel wide horizontal or vertical
// line between the pixels \a a and \a b (both included, as in Haiku)
void stroke_line(DrawContext& context, gfx::Point a, gfx::Point b,
                 const gfx::Color& color) {
  context.canvas.FillRect(gfx::Rect{.x0 = std::min(a.x, b.x),
                                    .y0 = std::min(a.y, b.y),
                                    .x1 = std::max(a.x, b.x) + 1,
                                    .y1 = std::max(a.y, b.y) + 1},
                          gfx::Paint{.color = color});
}

// NewGUI port: Haiku's DrawString() at the baseline point \a where
void draw_string(BView* owner, DrawContext& context, const std::string& text,
                 gfx::Point where, const gfx::Color& color) {
  owner->Look().DrawLabel(context, text, ui_color(BColorWhich::ListBackground),
                          {}, where, &color);
}

// NewGUI port: Haiku's ConstrainClippingRegion() with the pixels of \a left
// to \a right and \a top to \a bottom (all included); Restore() ends it
void clip_to(DrawContext& context, float left, float top, float right,
             float bottom) {
  context.canvas.Save();
  context.canvas.ClipRect(
      gfx::Rect{.x0 = left, .y0 = top, .x1 = right + 1, .y1 = bottom + 1});
}

}  // namespace

TransactionItem::TransactionItem(const TransactionData& trans)
    : account_(trans.get_account()),

      memo_(trans.memo_at(0)),
      payee_(trans.payee()),
      type_(trans.type().type()),
      amount_(trans.amount()),
      time_stamp_(trans.get_time_stamp()),
      date_(trans.date()),
      status_(trans.status()),
      id_(trans.get_id()) {
  if (trans.count_categories() > 1) {
    category_ = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    category_ = trans.name_at(0);
  }
}

void TransactionItem::DrawItem(BView* owner, DrawContext& context,
                               gfx::Rect frame, const gfx::Color& /*textColor*/,
                               bool /*complete*/) {
  std::string string;
  Locale locale = account_->get_locale();

  auto* list = dynamic_cast<BListView*>(owner);
  const int32 index = list->IndexOf(this);

  // NewGUI port: the frame is half-open; r has Haiku's inclusive edges
  const struct {
    float left, top, right, bottom;
  } r = {.left = frame.x0,
         .top = frame.y0,
         .right = frame.x1 - 1,
         .bottom = frame.y1 - 1};

  if (IsSelected()) {
    context.canvas.FillRect(
        frame,
        gfx::Paint{.color = ui_color(BColorWhich::ListSelectedBackground)});
    context.canvas.StrokeRect(
        gfx::Rect{
            .x0 = frame.x0, .y0 = frame.y0, .x1 = frame.x1, .y1 = frame.y1 - 1},
        gfx::Paint{.color = ui_color(status_ == TransactionStatus::reconciled
                                         ? BColorWhich::ToolTipBackground
                                         : BColorWhich::ControlHighlight)});
  } else if (status_ == TransactionStatus::reconciled) {
    const gfx::Color menu_background = ui_color(BColorWhich::MenuBackground);
    context.canvas.FillRect(
        frame, gfx::Paint{.color = TintColor(
                              menu_background,
                              get_muted_tint(menu_background,
                                             CapitalBeMuted::background))});
    stroke_line(context, {.x = r.left, .y = r.bottom},
                {.x = r.right, .y = r.bottom},
                ui_color(BColorWhich::ControlText));
  } else {
    gfx::Color background = ui_color(BColorWhich::ListBackground);
    if (index % 2 == 1) {  // darken odd row
      background = TintColor(
          background, get_muted_tint(background, CapitalBeMuted::alt_row));
    }

    context.canvas.FillRect(frame, gfx::Paint{.color = background});
  }
  stroke_line(context, {.x = r.left, .y = r.bottom},
              {.x = r.right, .y = r.bottom},
              ui_color(BColorWhich::ControlText));

  float text_tint = kNoTint;
  gfx::Color text_color{};
  if (IsSelected()) {
    text_color = ui_color(BColorWhich::ListSelectedItemText);
    if (account_->is_closed()) {
      // Gray out all transactions from closed accounts
      text_tint = get_muted_tint(ui_color(BColorWhich::ListSelectedBackground),
                                 CapitalBeMuted::text);
    }
  } else {
    text_color = ui_color(BColorWhich::ListItemText);
    if (account_->is_closed()) {
      text_tint = get_muted_tint(ui_color(BColorWhich::ListBackground),
                                 CapitalBeMuted::text);
    }
  }

  gfx::Color high_color = TintColor(text_color, text_tint);
  const gfx::Color border_color = ui_color(BColorWhich::ControlBorder);

  float xpos = t_left_padding();
  float ypos = r.top + t_row_height();

  // Compute vertical alignment factor
  FontHeight fh{};
  owner->GetFontHeight(&fh);
  const float font_factor = ceilf(fh.ascent + fh.descent + fh.leading) / 4;

  // Date
  clip_to(context, xpos, ypos - t_row_height(), xpos + t_date_width(), ypos);
  Locale::date_to_string(date_, string);

  if (date_ > get_current_date()) {
    high_color = negative_color();
  }

  draw_string(owner, context, string, {.x = xpos, .y = ypos - font_factor},
              high_color);
  context.canvas.Restore();

  xpos += t_date_width();

  // Line Between Date & Payee
  stroke_line(context, {.x = xpos, .y = ypos - t_row_height()},
              {.x = xpos, .y = ypos}, border_color);

  // Calculate the rectangle for the payee, but this field depends on the
  // width of the view, so we can't yet easily calculate the right coordinate
  // of the rectangle just yet
  const float payee_left = xpos;

  // Balance
  xpos = r.right - t_amount_width();
  const float clip_right = xpos;

  high_color = TintColor(text_color, text_tint);
  const Fixed balance = account_->balance_at_transaction(date_, payee_.c_str());
  if (balance.as_fixed() < 0) {
    if (IsSelected()) {
      high_color = negative_color();
    } else {
      high_color = TintColor(negative_color(), text_tint);
    }
  }
  locale.currency_to_string(balance, string);
  draw_string(owner, context, string, {.x = xpos + 5, .y = ypos - font_factor},
              high_color);

  // Line between Balance and Amount
  stroke_line(context, {.x = xpos, .y = ypos - t_row_height()},
              {.x = xpos, .y = ypos}, border_color);

  // Amount
  xpos -= t_amount_width();
  high_color = TintColor(text_color, text_tint);
  account_->get_locale().currency_to_string(amount_.absolute_value(), string);

  clip_to(context, xpos, ypos - t_row_height(), clip_right, ypos);
  draw_string(owner, context, string, {.x = xpos + 5, .y = ypos - font_factor},
              high_color);
  context.canvas.Restore();

  // Line between Amount and Payee
  stroke_line(context, {.x = xpos, .y = ypos - t_row_height()},
              {.x = xpos, .y = ypos}, border_color);

  // Payee
  clip_to(context, payee_left, ypos - t_row_height(), xpos, ypos);
  xpos = payee_left;
  draw_string(owner, context, payee_, {.x = xpos + 5, .y = ypos - font_factor},
              high_color);
  context.canvas.Restore();

  stroke_line(context, {.x = r.left, .y = ypos}, {.x = r.right, .y = ypos},
              border_color);

  // Category
  ypos += t_row_height();
  xpos = t_left_padding();
  clip_to(context, t_left_padding(), ypos - t_row_height(), r.right / 2, ypos);
  draw_string(owner, context, category_, {.x = xpos, .y = ypos - font_factor},
              high_color);
  context.canvas.Restore();

  xpos = r.right / 2;

  // Line between Category and Memo
  stroke_line(context, {.x = xpos, .y = ypos - t_row_height()},
              {.x = xpos, .y = ypos - 2}, border_color);

  // Memo
  clip_to(context, xpos, ypos - t_row_height(), r.right, ypos);

  if (count_chars(memo_) > 0) {
    draw_string(owner, context, memo_, {.x = xpos + 5, .y = ypos - font_factor},
                high_color);
  } else {  // Always mute "No memo"
    if (IsSelected()) {
      text_tint = get_muted_tint(ui_color(BColorWhich::ListSelectedBackground),
                                 CapitalBeMuted::text);
    } else {
      text_tint = get_muted_tint(ui_color(BColorWhich::ListBackground),
                                 CapitalBeMuted::text);
    }
    draw_string(owner, context, B_TRANSLATE("No memo"),
                {.x = xpos + 5, .y = ypos - font_factor},
                TintColor(text_color, text_tint));
  }

  context.canvas.Restore();
}

void TransactionItem::Update(BView* owner, const TextSystem& text,
                             const BFont* font) {
  BListItem::Update(owner, text, font);
  SetHeight(t_row_height() * 2);
}

void TransactionItem::set_data(const TransactionData& trans) {
  date_ = trans.date();
  account_ = trans.get_account();
  type_ = trans.type().type();
  payee_ = trans.payee();
  amount_ = trans.amount();
  if (trans.count_categories() > 1) {
    category_ = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    category_ = trans.name_at(0);
  }

  memo_ = trans.memo_at(0);
  status_ = trans.status();
  id_ = trans.get_id();
}

}  // namespace capitalbe_app
