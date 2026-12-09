/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/category_button.hpp>
#include <capitalbe/category_window.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/split_view.hpp>

#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/Menu.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/Palette.h>
#include <ngui/Window.h>
#include <ngui/gfx/Canvas.h>

#include <cmath>
#include <string>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CategoryButton"

enum {
  m_show_popup,
  m_close_popup,
  m_category_chosen,
  m_open_category_window,
};

CategoryButton::CategoryButton(CategoryBox* categorybox)
    : BButton("calenderbutton", "", std::make_unique<BMessage>(m_show_popup)),
      category_box_(categorybox),
      showing_pop_up_menu_(false) {
  float width;
  float height;
  category_box_->GetPreferredSize(&width, &height);
  gfx::Size size{height - 2, height};
  SetExplicitSize(size);
}

void CategoryButton::AttachedToWindow() {
  BButton::AttachedToWindow();
  SetTarget(this);
}

void CategoryButton::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_show_popup: {
      show_pop_up_menu();
      break;
    }
    case m_close_popup: {
      showing_pop_up_menu_ = false;
      break;
    }
    case m_category_chosen: {
      std::string category(msg->GetString("category", ""));
      category_box_->SetText(category);
      // NewGUI port: if the box has to ask for the type, it sends the
      // notice itself once the user answered
      bool success = category_box_->validate(
          std::make_unique<BMessage>(m_split_category_changed));

      if (success) {
        BMessenger* msgr(category_box_->get_filter()->get_messenger());
        BMessage notice(m_split_category_changed);
        if (msgr != nullptr) {
          (void)msgr->SendMessage(notice);
        }
      }
      break;
    }
    case m_open_category_window: {
      auto catwin =
          std::make_unique<CategoryWindow>(gfx::Rect{100, 100, 601, 426});
      // NewGUI port: centered on this button's window (Haiku: on the
      // button's frame, in its parent's coordinates)
      catwin->CenterIn(Window()->Frame());
      catwin->Show();
      (void)BLooper::Run(std::move(catwin));
      break;
    }
    default: {
      BButton::MessageReceived(msg);
    }
  }
}

void CategoryButton::Draw(DrawContext& context) {
  BButton::Draw(context);

  FontHeight fh;
  GetFontHeight(&fh);
  float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  gfx::Rect bounds = Bounds();
  gfx::Size size{font_height - 1, font_height + 1};
  gfx::Rect rect = gfx::Rect::FromSize(
      gfx::Point{floorf(bounds.x0 + ((bounds.Width() - size.w) / 2)),
                 floorf(bounds.y0 + ((bounds.Height() - size.h) / 2))},
      size);
  draw_icon(context, rect);
}

void CategoryButton::draw_icon(DrawContext& context, gfx::Rect rect) {
  // NewGUI port: drawn over the button instead of into a bitmap; the plus
  // and the minus (Haiku: the characters "+" and U+0335 in the bold font)
  // are drawn as bars.
  const gfx::Color background =
      context.palette.Get(BColorWhich::PanelBackground);
  const gfx::Color high = context.palette.Get(BColorWhich::ControlText);
  gfx::Canvas& canvas = context.canvas;

  canvas.FillRect(rect, gfx::Paint{.color = background});
  canvas.StrokeRect(rect, gfx::Paint{.color = high, .strokeWidth = 1.0});
  const gfx::Point triangle[] = {
      {rect.x0, rect.y1}, {rect.x1, rect.y0}, {rect.x0, rect.y0}};
  canvas.FillConvexPolygon(triangle, gfx::Paint{.color = high});

  const float bar = std::max(1.0F, roundf(rect.Width() / 10));
  const float arm = roundf(rect.Width() / 6);

  // the minus in the lower right half
  const gfx::Point minus{roundf(rect.x0 + (rect.Width() * 0.72F)),
                         roundf(rect.y0 + (rect.Height() * 0.72F))};
  canvas.FillRect(gfx::Rect{minus.x - arm, minus.y - (bar / 2), minus.x + arm,
                            minus.y + (bar / 2)},
                  gfx::Paint{.color = high});

  // the plus in the upper left half
  const gfx::Point plus{roundf(rect.x0 + (rect.Width() * 0.3F)),
                        roundf(rect.y0 + (rect.Height() * 0.3F))};
  canvas.FillRect(gfx::Rect{plus.x - arm, plus.y - (bar / 2), plus.x + arm,
                            plus.y + (bar / 2)},
                  gfx::Paint{.color = background});
  canvas.FillRect(gfx::Rect{plus.x - (bar / 2), plus.y - arm,
                            plus.x + (bar / 2), plus.y + arm},
                  gfx::Paint{.color = background});
}

void CategoryButton::show_pop_up_menu() {
  if (showing_pop_up_menu_) {
    return;
  }

  auto menu = std::make_unique<CategoryPopUp>("PopUpMenu", BMessenger(this));
  auto expenses_menu =
      std::make_unique<BMenu>(B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  auto income_menu =
      std::make_unique<BMenu>(B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  auto edit_categories = std::make_unique<BMenuItem>(
      B_TRANSLATE("Edit categories…"),
      std::make_unique<BMessage>(m_open_category_window));

  CppSQLite3Query query =
      database.db_query("SELECT * FROM categorylist ORDER BY name ASC",
                        "CategoryView::CategoryView");
  while (!query.eof()) {
    int expense = query.get_int_field(1);
    std::string name = deescape_illegal_characters(query.get_string_field(0));
    if (is_internal_category(name.c_str())) {
      query.next_row();
      continue;
    }
    auto msg = std::make_unique<BMessage>(m_category_chosen);
    (void)msg->AddString("category", name);

    if (expense == expenses) {
      expenses_menu->AddItem(std::make_unique<BMenuItem>(name, std::move(msg)));
    } else if (expense == income) {
      income_menu->AddItem(std::make_unique<BMenuItem>(name, std::move(msg)));
    }

    query.next_row();
  }

  income_menu->SetTargetForItems(this);
  expenses_menu->SetTargetForItems(this);
  edit_categories->SetTarget(this);

  menu->AddItem(std::move(expenses_menu));
  menu->AddItem(std::move(income_menu));
  menu->AddSeparatorItem();
  menu->AddItem(std::move(edit_categories));

  gfx::Point where = Bounds().LeftTop();
  where.x += 10;
  where.y += 10;
  where = ConvertToScreen(where);
  if (BPopUpMenu::Go(std::move(menu), where,
                     {.autoInvoke = true, .keepOpen = true})
          .has_value()) {
    showing_pop_up_menu_ = true;
  }
}

CategoryPopUp::CategoryPopUp(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), target_(std::move(target)) {
  // NewGUI port: Haiku's SetAsyncAutoDestruct(true) is the BPopUpMenu::Go()
  // that takes the menu.
}

CategoryPopUp::~CategoryPopUp() { (void)target_.SendMessage(m_close_popup); }
