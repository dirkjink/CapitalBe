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

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "TransactionEdit";

namespace capitalbe_app {

namespace {

// NewGUI port: Haiku's StrokeLine() of a one pixel wide horizontal or vertical
// line between the pixels \a a and \a b (both included, as in Haiku)
void stroke_line(look::DrawContext& context, gfx::Point a, gfx::Point b,
                 const gfx::Color& color) {
  context.canvas.fill_rect(
      gfx::Rect{std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.x, b.x) + 1,
                std::max(a.y, b.y) + 1},
      gfx::Paint{.color = color});
}

// NewGUI port: Haiku's DrawString() at the baseline point \a where
void draw_string(View* owner, look::DrawContext& context,
                 const std::string& text, gfx::Point where,
                 const gfx::Color& color) {
  owner->look().draw_label(context, text,
                           ui_color(look::ColorRole::list_background), {},
                           where, &color);
}

// NewGUI port: Haiku's ConstrainClippingRegion() with the pixels of \a left
// to \a right and \a top to \a bottom (all included); restore() ends it
void clip_to(look::DrawContext& context, float left, float top, float right,
             float bottom) {
  context.canvas.save();
  context.canvas.clip_rect(gfx::Rect{left, top, right + 1, bottom + 1});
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
    category_ = LIBNGUI_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'");
  } else {
    category_ = trans.name_at(0);
  }
}

void TransactionItem::draw_item(View* owner, look::DrawContext& context,
                                gfx::Rect frame,
                                const gfx::Color& /*textColor*/,
                                bool /*complete*/) {
  std::string string;
  Locale locale = account_->get_locale();

  auto* list = dynamic_cast<widgets::ListView*>(owner);
  const std::int32_t index = list->index_of(this);

  // NewGUI port: the frame is half-open; r has Haiku's inclusive edges
  const struct {
    float left, top, right, bottom;
  } r = {.left = frame.x0,
         .top = frame.y0,
         .right = frame.x1 - 1,
         .bottom = frame.y1 - 1};

  if (is_selected()) {
    context.canvas.fill_rect(
        frame, gfx::Paint{.color = ui_color(
                              look::ColorRole::list_selected_background)});
    context.canvas.stroke_rect(
        gfx::Rect{frame.x0, frame.y0, frame.x1, frame.y1 - 1},
        gfx::Paint{.color =
                       ui_color(status_ == TransactionStatus::reconciled
                                    ? look::ColorRole::tool_tip_background
                                    : look::ColorRole::control_highlight)});
  } else if (status_ == TransactionStatus::reconciled) {
    const gfx::Color menu_background =
        ui_color(look::ColorRole::menu_background);
    context.canvas.fill_rect(
        frame, gfx::Paint{.color = look::tint_color(
                              menu_background,
                              get_muted_tint(menu_background,
                                             CapitalBeMuted::background))});
    stroke_line(context, {r.left, r.bottom}, {r.right, r.bottom},
                ui_color(look::ColorRole::control_text));
  } else {
    gfx::Color background = ui_color(look::ColorRole::list_background);
    if (index % 2 == 1) {  // darken odd row
      background = look::tint_color(
          background, get_muted_tint(background, CapitalBeMuted::alt_row));
    }

    context.canvas.fill_rect(frame, gfx::Paint{.color = background});
  }
  stroke_line(context, {r.left, r.bottom}, {r.right, r.bottom},
              ui_color(look::ColorRole::control_text));

  float text_tint = look::no_tint;
  gfx::Color text_color{};
  if (is_selected()) {
    text_color = ui_color(look::ColorRole::list_selected_item_text);
    if (account_->is_closed()) {
      // Gray out all transactions from closed accounts
      text_tint =
          get_muted_tint(ui_color(look::ColorRole::list_selected_background),
                         CapitalBeMuted::text);
    }
  } else {
    text_color = ui_color(look::ColorRole::list_item_text);
    if (account_->is_closed()) {
      text_tint = get_muted_tint(ui_color(look::ColorRole::list_background),
                                 CapitalBeMuted::text);
    }
  }

  gfx::Color high_color = look::tint_color(text_color, text_tint);
  const gfx::Color border_color = ui_color(look::ColorRole::control_border);

  float xpos = t_left_padding();
  float ypos = r.top + t_row_height();

  // Compute vertical alignment factor
  text::FontHeight fh{};
  owner->get_font_height(&fh);
  const float font_factor = ceilf(fh.ascent + fh.descent + fh.leading) / 4;

  // Date
  clip_to(context, xpos, ypos - t_row_height(), xpos + t_date_width(), ypos);
  Locale::date_to_string(date_, string);

  if (date_ > get_current_date()) {
    high_color = negative_color();
  }

  draw_string(owner, context, string, {xpos, ypos - font_factor}, high_color);
  context.canvas.restore();

  xpos += t_date_width();

  // Line Between Date & Payee
  stroke_line(context, {xpos, ypos - t_row_height()}, {xpos, ypos},
              border_color);

  // Calculate the rectangle for the payee, but this field depends on the
  // width of the view, so we can't yet easily calculate the right coordinate
  // of the rectangle just yet
  const float payee_left = xpos;

  // Balance
  xpos = r.right - t_amount_width();
  const float clip_right = xpos;

  high_color = look::tint_color(text_color, text_tint);
  const Fixed balance = account_->balance_at_transaction(date_, payee_.c_str());
  if (balance.as_fixed() < 0) {
    if (is_selected()) {
      high_color = negative_color();
    } else {
      high_color = look::tint_color(negative_color(), text_tint);
    }
  }
  locale.currency_to_string(balance, string);
  draw_string(owner, context, string, {xpos + 5, ypos - font_factor},
              high_color);

  // Line between Balance and Amount
  stroke_line(context, {xpos, ypos - t_row_height()}, {xpos, ypos},
              border_color);

  // Amount
  xpos -= t_amount_width();
  high_color = look::tint_color(text_color, text_tint);
  account_->get_locale().currency_to_string(amount_.absolute_value(), string);

  clip_to(context, xpos, ypos - t_row_height(), clip_right, ypos);
  draw_string(owner, context, string, {xpos + 5, ypos - font_factor},
              high_color);
  context.canvas.restore();

  // Line between Amount and Payee
  stroke_line(context, {xpos, ypos - t_row_height()}, {xpos, ypos},
              border_color);

  // Payee
  clip_to(context, payee_left, ypos - t_row_height(), xpos, ypos);
  xpos = payee_left;
  draw_string(owner, context, payee_, {xpos + 5, ypos - font_factor},
              high_color);
  context.canvas.restore();

  stroke_line(context, {r.left, ypos}, {r.right, ypos}, border_color);

  // Category
  ypos += t_row_height();
  xpos = t_left_padding();
  clip_to(context, t_left_padding(), ypos - t_row_height(), r.right / 2, ypos);
  draw_string(owner, context, category_, {xpos, ypos - font_factor},
              high_color);
  context.canvas.restore();

  xpos = r.right / 2;

  // Line between Category and Memo
  stroke_line(context, {xpos, ypos - t_row_height()}, {xpos, ypos - 2},
              border_color);

  // Memo
  clip_to(context, xpos, ypos - t_row_height(), r.right, ypos);

  if (count_chars(memo_) > 0) {
    draw_string(owner, context, memo_, {xpos + 5, ypos - font_factor},
                high_color);
  } else {  // Always mute "No memo"
    if (is_selected()) {
      text_tint =
          get_muted_tint(ui_color(look::ColorRole::list_selected_background),
                         CapitalBeMuted::text);
    } else {
      text_tint = get_muted_tint(ui_color(look::ColorRole::list_background),
                                 CapitalBeMuted::text);
    }
    draw_string(owner, context, LIBNGUI_TRANSLATE("No memo"),
                {xpos + 5, ypos - font_factor},
                look::tint_color(text_color, text_tint));
  }

  context.canvas.restore();
}

void TransactionItem::update(View* owner, const text::TextSystem& text,
                             const text::Font* font) {
  widgets::ListItem::update(owner, text, font);
  set_height(t_row_height() * 2);
}

void TransactionItem::set_data(const TransactionData& trans) {
  date_ = trans.date();
  account_ = trans.get_account();
  type_ = trans.type().type();
  payee_ = trans.payee();
  amount_ = trans.amount();
  if (trans.count_categories() > 1) {
    category_ = LIBNGUI_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'");
  } else {
    category_ = trans.name_at(0);
  }

  memo_ = trans.memo_at(0);
  status_ = trans.status();
  id_ = trans.get_id();
}

}  // namespace capitalbe_app
