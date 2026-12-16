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
#include <capitalbe/scheduled_trans_item.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/transaction_data.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/Palette.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Line.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <array>
#include <cstdio>
#include <ctime>
#include <string_view>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "ScheduledTransItem"

namespace capitalbe_app {

namespace {

// NewGUI port: Haiku's BRect with its inclusive right and bottom, to keep the
// coordinates of the original; frame() is the half-open gfx::Rect.
struct HaikuRect {
  float left = 0;
  float top = 0;
  float right = -1;
  float bottom = -1;

  [[nodiscard]] gfx::Rect frame() const {
    return gfx::Rect{.x0 = left, .y0 = top, .x1 = right + 1, .y1 = bottom + 1};
  }
};

// Haiku's StrokeLine() of a pixel wide line from pixel \a start to pixel \a
// end, both included.
void stroke_line(gfx::Canvas& canvas, gfx::Point start, gfx::Point end,
                 const gfx::Color& color) {
  const std::array<gfx::Line, 1> line = {
      {{.p0 = gfx::Point{.x = start.x + 0.5F, .y = start.y + 0.5F},
        .p1 = gfx::Point{.x = end.x + 0.5F, .y = end.y + 0.5F},
        .color = color}}};
  canvas.DrawLines(line, 1.0F, gfx::Paint::Cap::Square);
}

}  // namespace

ScheduledTransItem::ScheduledTransItem(const ScheduledTransData& data)
    : account_(data.get_account()),
      type_(data.type().type()),
      payee_(data.payee()),

      memo_(data.memo()),

      id_(data.get_id()) {
  Locale locale = data.get_account()->get_locale();
  locale.currency_to_string(data.amount().absolute_value(), amount_);
  Locale::date_to_string(data.date(), date_);

  if (data.count_categories() > 1) {
    category_ = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    category_ = data.name_at(0);
  }
}

void ScheduledTransItem::DrawItem(BView* owner, DrawContext& context,
                                  gfx::Rect frame,
                                  const gfx::Color& /*textColor*/,
                                  bool /*complete*/) {
  const Locale locale = account_->get_locale();
  gfx::Canvas& canvas = context.canvas;
  const ControlLook& look = owner->Look();

  const gfx::Color border_color =
      context.palette.Get(BColorWhich::ControlBorder);
  const gfx::Color text_color = context.palette.Get(BColorWhich::ListItemText);
  gfx::Color background{};

  HaikuRect r{.left = frame.x0,
              .top = frame.y0,
              .right = frame.x1 - 1,
              .bottom = frame.y1 - 1};
  r.right--;

  if (IsSelected()) {
    background = context.palette.Get(BColorWhich::ListSelectedBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    canvas.StrokeRect(frame, gfx::Paint{.color = context.palette.Get(
                                            BColorWhich::ControlHighlight)});
  } else {
    background = context.palette.Get(BColorWhich::ListBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    stroke_line(canvas, gfx::Point{.x = r.left, .y = r.bottom},
                gfx::Point{.x = r.right, .y = r.bottom}, border_color);
  }

  // Draws \a text with its baseline at \a where, clipped to \a clip
  auto draw_string = [&](std::string_view text, gfx::Point where,
                         const gfx::Color& color,
                         const HaikuRect* clip = nullptr) {
    if (clip != nullptr) {
      canvas.Save();
      canvas.ClipRect(clip->frame());
    }
    look.DrawLabel(context, text, background, {}, where, &color);
    if (clip != nullptr) {
      canvas.Restore();
    }
  };

  HaikuRect cliprect;
  float xpos = t_left_padding();
  float ypos = r.top + t_row_height();

  // Date
  cliprect.left = xpos;
  cliprect.right = xpos + t_date_width();
  cliprect.top = ypos - t_row_height();
  cliprect.bottom = ypos;

  draw_string(date_, gfx::Point{.x = xpos, .y = ypos - 3}, text_color,
              &cliprect);

  xpos += t_date_width();

  // Line Between Date & Type
  stroke_line(canvas, gfx::Point{.x = xpos, .y = ypos - t_row_height()},
              gfx::Point{.x = xpos, .y = ypos}, border_color);

  stroke_line(canvas, gfx::Point{.x = 0, .y = ypos},
              gfx::Point{.x = r.right, .y = ypos}, border_color);

  // Type
  draw_string(type_, gfx::Point{.x = xpos + 5, .y = ypos - 3}, text_color);

  // Line between Type and Payee
  xpos += t_num_width();
  stroke_line(canvas, gfx::Point{.x = xpos, .y = ypos - t_row_height()},
              gfx::Point{.x = xpos, .y = ypos}, border_color);

  // Calculate the rectangle for the payee, but this field depends on the
  // width of the view, so we can't yet easily calculate the right coordinate
  // of the rectangle just yet
  HaikuRect payee_rect{.left = xpos,
                       .top = ypos,
                       .right = xpos,
                       .bottom = ypos - t_row_height()};

  // Balance
  xpos = r.right - t_amount_width();
  cliprect.right = r.right;
  cliprect.left = xpos;

  /*  Fixed balance = fAccount->BalanceAt(fDate);
        if(balance.AsFixed()<0)
            owner->SetHighColor(150, 0, 0);
        locale.CurrencyToString(balance,string);
        owner->DrawString(string.String(), BPoint(xpos + 5, ypos - 3));
    */
  // Line between Balance and Amount
  stroke_line(canvas, gfx::Point{.x = xpos, .y = ypos - t_row_height()},
              gfx::Point{.x = xpos, .y = ypos}, border_color);

  // Amount
  xpos -= t_amount_width();
  cliprect.right = cliprect.left;
  cliprect.left = xpos;

  draw_string(amount_, gfx::Point{.x = xpos + 5, .y = ypos - 3}, text_color,
              &cliprect);

  // Line between Amount and Payee
  stroke_line(canvas, gfx::Point{.x = xpos, .y = ypos - t_row_height()},
              gfx::Point{.x = xpos, .y = ypos}, border_color);

  // Payee
  payee_rect.right = xpos;
  payee_rect.top = ypos - t_row_height();
  payee_rect.bottom = ypos;
  xpos = payee_rect.left;

  draw_string(payee_, gfx::Point{.x = xpos + 5, .y = ypos - 3}, text_color,
              &payee_rect);

  stroke_line(canvas, gfx::Point{.x = r.left, .y = ypos},
              gfx::Point{.x = r.right, .y = ypos}, border_color);

  // Category
  ypos += t_row_height();
  xpos = t_left_padding();
  cliprect.left = t_left_padding();
  cliprect.right = r.right / 2;
  cliprect.top = cliprect.bottom;
  cliprect.bottom += t_row_height();
  draw_string(category_, gfx::Point{.x = xpos, .y = ypos - 3}, text_color,
              &cliprect);

  xpos = r.right / 2;
  cliprect.left = xpos;
  cliprect.right = r.right;

  // Line between Category and Memo
  stroke_line(canvas, gfx::Point{.x = xpos, .y = ypos - t_row_height()},
              gfx::Point{.x = xpos, .y = ypos}, border_color);

  // Memo
  if (count_chars(memo_) > 0) {
    draw_string(memo_, gfx::Point{.x = xpos + 5, .y = ypos - 3}, text_color,
                &cliprect);
  } else {
    const gfx::Color muted =
        TintColor(text_color, get_muted_tint(text_color, CapitalBeMuted::text));
    draw_string(B_TRANSLATE("No memo"),
                gfx::Point{.x = xpos + 5, .y = ypos - 3}, muted, &cliprect);
  }
}

void ScheduledTransItem::Update(BView* owner, const TextSystem& text,
                                const BFont* finfo) {
  BListItem::Update(owner, text, finfo);
  SetHeight(t_row_height() * 2);
}

void ScheduledTransItem::set_data(const TransactionData& trans) {
  account_ = trans.get_account();
  Locale locale = account_->get_locale();

  Locale::date_to_string(trans.date(), date_);
  type_ = trans.type().type();
  payee_ = trans.payee();
  locale.currency_to_string(trans.amount().absolute_value(), amount_);
  if (trans.count_categories() > 1) {
    category_ = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    category_ = trans.name_at(0);
  }

  memo_ = trans.memo();
  id_ = trans.get_id();
}

}  // namespace capitalbe_app
