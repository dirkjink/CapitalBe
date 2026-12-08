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
#include <capitalbe/scheduled_trans_item.hpp>
#include <capitalbe/transaction_data.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <ngui/Catalog.h>
#include <ngui/ListView.h>
#include <ngui/Palette.h>
#include <ngui/View.h>
#include <ngui/gfx/Canvas.h>

#include <stdio.h>
#include <array>
#include <ctime>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ScheduledTransItem"

namespace {

// NewGUI port: Haiku's BRect with its inclusive right and bottom, to keep the
// coordinates of the original; Frame() is the half-open gfx::Rect.
struct HaikuRect {
  float left = 0;
  float top = 0;
  float right = -1;
  float bottom = -1;

  gfx::Rect Frame() const {
    return gfx::Rect{left, top, right + 1, bottom + 1};
  }
};

// Haiku's StrokeLine() of a pixel wide line from pixel \a start to pixel \a
// end, both included.
void StrokeLine(gfx::Canvas& canvas, gfx::Point start, gfx::Point end,
                const gfx::Color& color) {
  const std::array<gfx::Line, 1> line = {
      {{gfx::Point{start.x + 0.5f, start.y + 0.5f},
        gfx::Point{end.x + 0.5f, end.y + 0.5f}, color}}};
  canvas.DrawLines(line, 1.0f, gfx::Paint::Cap::Square);
}

}  // namespace

ScheduledTransItem::ScheduledTransItem(const ScheduledTransData& data)
    : BListItem(),
      fAccount(data.GetAccount()),
      fType(data.Type().Type()),
      fPayee(data.Payee()),
      fAmount(""),
      fCategory(""),
      fMemo(data.Memo()),
      fDate(""),
      fID(data.GetID()) {
  Locale locale = data.GetAccount()->GetLocale();
  locale.CurrencyToString(data.Amount().AbsoluteValue(), fAmount);
  gDefaultLocale.DateToString(data.Date(), fDate);

  if (data.CountCategories() > 1) {
    fCategory = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    fCategory = data.NameAt(0);
  }
}

void ScheduledTransItem::DrawItem(BView* owner, DrawContext& context,
                                  gfx::Rect frame,
                                  const gfx::Color& /*textColor*/,
                                  bool /*complete*/) {
  Locale locale = fAccount->GetLocale();
  gfx::Canvas& canvas = context.canvas;
  const ControlLook& look = owner->Look();

  const gfx::Color borderColor =
      context.palette.Get(BColorWhich::ControlBorder);
  const gfx::Color textColor = context.palette.Get(BColorWhich::ListItemText);
  gfx::Color background;

  HaikuRect r{frame.x0, frame.y0, frame.x1 - 1, frame.y1 - 1};
  r.right--;

  if (IsSelected()) {
    background = context.palette.Get(BColorWhich::ListSelectedBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    canvas.StrokeRect(frame, gfx::Paint{.color = context.palette.Get(
                                            BColorWhich::ControlHighlight)});
  } else {
    background = context.palette.Get(BColorWhich::ListBackground);
    canvas.FillRect(frame, gfx::Paint{.color = background});
    StrokeLine(canvas, gfx::Point{r.left, r.bottom},
               gfx::Point{r.right, r.bottom}, borderColor);
  }

  // Draws \a text with its baseline at \a where, clipped to \a clip
  auto drawString = [&](std::string_view text, gfx::Point where,
                        const gfx::Color& color,
                        const HaikuRect* clip = nullptr) {
    if (clip != nullptr) {
      canvas.Save();
      canvas.ClipRect(clip->Frame());
    }
    look.DrawLabel(context, text, background, {}, where, &color);
    if (clip != nullptr) {
      canvas.Restore();
    }
  };

  HaikuRect cliprect;
  float xpos = TLeftPadding();
  float ypos = r.top + TRowHeight();

  // Date
  cliprect.left = xpos;
  cliprect.right = xpos + TDateWidth();
  cliprect.top = ypos - TRowHeight();
  cliprect.bottom = ypos;

  drawString(fDate, gfx::Point{xpos, ypos - 3}, textColor, &cliprect);

  xpos += TDateWidth();

  // Line Between Date & Type
  StrokeLine(canvas, gfx::Point{xpos, ypos - TRowHeight()},
             gfx::Point{xpos, ypos}, borderColor);

  StrokeLine(canvas, gfx::Point{0, ypos}, gfx::Point{r.right, ypos},
             borderColor);

  // Type
  drawString(fType, gfx::Point{xpos + 5, ypos - 3}, textColor);

  // Line between Type and Payee
  xpos += TNumWidth();
  StrokeLine(canvas, gfx::Point{xpos, ypos - TRowHeight()},
             gfx::Point{xpos, ypos}, borderColor);

  // Calculate the rectangle for the payee, but this field depends on the
  // width of the view, so we can't yet easily calculate the right coordinate
  // of the rectangle just yet
  HaikuRect payee_rect{xpos, ypos, xpos, ypos - TRowHeight()};

  // Balance
  xpos = r.right - TAmountWidth();
  cliprect.right = r.right;
  cliprect.left = xpos;

  /*  Fixed balance = fAccount->BalanceAt(fDate);
        if(balance.AsFixed()<0)
            owner->SetHighColor(150, 0, 0);
        locale.CurrencyToString(balance,string);
        owner->DrawString(string.String(), BPoint(xpos + 5, ypos - 3));
    */
  // Line between Balance and Amount
  StrokeLine(canvas, gfx::Point{xpos, ypos - TRowHeight()},
             gfx::Point{xpos, ypos}, borderColor);

  // Amount
  xpos -= TAmountWidth();
  cliprect.right = cliprect.left;
  cliprect.left = xpos;

  drawString(fAmount, gfx::Point{xpos + 5, ypos - 3}, textColor, &cliprect);

  // Line between Amount and Payee
  StrokeLine(canvas, gfx::Point{xpos, ypos - TRowHeight()},
             gfx::Point{xpos, ypos}, borderColor);

  // Payee
  payee_rect.right = xpos;
  payee_rect.top = ypos - TRowHeight();
  payee_rect.bottom = ypos;
  xpos = payee_rect.left;

  drawString(fPayee, gfx::Point{xpos + 5, ypos - 3}, textColor, &payee_rect);

  StrokeLine(canvas, gfx::Point{r.left, ypos}, gfx::Point{r.right, ypos},
             borderColor);

  // Category
  ypos += TRowHeight();
  xpos = TLeftPadding();
  cliprect.left = TLeftPadding();
  cliprect.right = r.right / 2;
  cliprect.top = cliprect.bottom;
  cliprect.bottom += TRowHeight();
  drawString(fCategory, gfx::Point{xpos, ypos - 3}, textColor, &cliprect);

  xpos = r.right / 2;
  cliprect.left = xpos;
  cliprect.right = r.right;

  // Line between Category and Memo
  StrokeLine(canvas, gfx::Point{xpos, ypos - TRowHeight()},
             gfx::Point{xpos, ypos}, borderColor);

  // Memo
  if (CountChars(fMemo) > 0) {
    drawString(fMemo, gfx::Point{xpos + 5, ypos - 3}, textColor, &cliprect);
  } else {
    const gfx::Color muted =
        TintColor(textColor, GetMutedTint(textColor, CB_MUTED_TEXT));
    drawString(B_TRANSLATE("No memo"), gfx::Point{xpos + 5, ypos - 3}, muted,
               &cliprect);
  }
}

void ScheduledTransItem::Update(BView* owner, const TextSystem& text,
                                const BFont* finfo) {
  BListItem::Update(owner, text, finfo);
  SetHeight(TRowHeight() * 2);
}

void ScheduledTransItem::SetData(const TransactionData& trans) {
  fAccount = trans.GetAccount();
  Locale locale = fAccount->GetLocale();

  gDefaultLocale.DateToString(trans.Date(), fDate);
  fType = trans.Type().Type();
  fPayee = trans.Payee();
  locale.CurrencyToString(trans.Amount().AbsoluteValue(), fAmount);
  if (trans.CountCategories() > 1) {
    fCategory = B_TRANSLATE_ALL("Split", "CommonTerms",
                                "The noun 'split', as in 'a split-category'");
  } else {
    fCategory = trans.NameAt(0);
  }

  fMemo = trans.Memo();
  fID = trans.GetID();
}
