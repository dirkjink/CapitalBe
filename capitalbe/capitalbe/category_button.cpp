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
  M_SHOW_POPUP,
  M_CLOSE_POPUP,
  M_CATEGORY_CHOSEN,
  M_OPEN_CATEGORY_WINDOW,
};

CategoryButton::CategoryButton(CategoryBox* categorybox)
    : BButton("calenderbutton", "", std::make_unique<BMessage>(M_SHOW_POPUP)),
      fCategoryBox(categorybox),
      fShowingPopUpMenu(false) {
  float width, height;
  fCategoryBox->GetPreferredSize(&width, &height);
  gfx::Size size{height - 2, height};
  SetExplicitSize(size);
}

void CategoryButton::AttachedToWindow() {
  BButton::AttachedToWindow();
  SetTarget(this);
}

void CategoryButton::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SHOW_POPUP: {
      _ShowPopUpMenu();
      break;
    }
    case M_CLOSE_POPUP: {
      fShowingPopUpMenu = false;
      break;
    }
    case M_CATEGORY_CHOSEN: {
      std::string category(msg->GetString("category", ""));
      fCategoryBox->SetText(category);
      // NewGUI port: if the box has to ask for the type, it sends the
      // notice itself once the user answered
      bool success = fCategoryBox->Validate(
          std::make_unique<BMessage>(M_SPLIT_CATEGORY_CHANGED));

      if (success) {
        BMessenger* msgr(fCategoryBox->GetFilter()->GetMessenger());
        BMessage notice(M_SPLIT_CATEGORY_CHANGED);
        if (msgr != nullptr) {
          (void)msgr->SendMessage(notice);
        }
      }
      break;
    }
    case M_OPEN_CATEGORY_WINDOW: {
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
  float fontHeight = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  gfx::Rect bounds = Bounds();
  gfx::Size size{fontHeight - 1, fontHeight + 1};
  gfx::Rect rect = gfx::Rect::FromSize(
      gfx::Point{floorf(bounds.x0 + (bounds.Width() - size.w) / 2),
                 floorf(bounds.y0 + (bounds.Height() - size.h) / 2)},
      size);
  _DrawIcon(context, rect);
}

void CategoryButton::_DrawIcon(DrawContext& context, gfx::Rect rect) {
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

  const float bar = std::max(1.0f, roundf(rect.Width() / 10));
  const float arm = roundf(rect.Width() / 6);

  // the minus in the lower right half
  const gfx::Point minus{roundf(rect.x0 + rect.Width() * 0.72f),
                         roundf(rect.y0 + rect.Height() * 0.72f)};
  canvas.FillRect(gfx::Rect{minus.x - arm, minus.y - bar / 2, minus.x + arm,
                            minus.y + bar / 2},
                  gfx::Paint{.color = high});

  // the plus in the upper left half
  const gfx::Point plus{roundf(rect.x0 + rect.Width() * 0.3f),
                        roundf(rect.y0 + rect.Height() * 0.3f)};
  canvas.FillRect(
      gfx::Rect{plus.x - arm, plus.y - bar / 2, plus.x + arm, plus.y + bar / 2},
      gfx::Paint{.color = background});
  canvas.FillRect(
      gfx::Rect{plus.x - bar / 2, plus.y - arm, plus.x + bar / 2, plus.y + arm},
      gfx::Paint{.color = background});
}

void CategoryButton::_ShowPopUpMenu() {
  if (fShowingPopUpMenu) {
    return;
  }

  auto menu = std::make_unique<CategoryPopUp>("PopUpMenu", BMessenger(this));
  auto expensesMenu =
      std::make_unique<BMenu>(B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  auto incomeMenu =
      std::make_unique<BMenu>(B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  auto editCategories = std::make_unique<BMenuItem>(
      B_TRANSLATE("Edit categories…"),
      std::make_unique<BMessage>(M_OPEN_CATEGORY_WINDOW));

  CppSQLite3Query query =
      gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name ASC",
                        "CategoryView::CategoryView");
  while (!query.eof()) {
    int expense = query.getIntField(1);
    std::string name = DeescapeIllegalCharacters(query.getStringField(0));
    if (IsInternalCategory(name.c_str())) {
      query.nextRow();
      continue;
    }
    auto msg = std::make_unique<BMessage>(M_CATEGORY_CHOSEN);
    (void)msg->AddString("category", name);

    if (expense == EXPENSES) {
      expensesMenu->AddItem(std::make_unique<BMenuItem>(name, std::move(msg)));
    } else if (expense == INCOME) {
      incomeMenu->AddItem(std::make_unique<BMenuItem>(name, std::move(msg)));
    }

    query.nextRow();
  }

  incomeMenu->SetTargetForItems(this);
  expensesMenu->SetTargetForItems(this);
  editCategories->SetTarget(this);

  menu->AddItem(std::move(expensesMenu));
  menu->AddItem(std::move(incomeMenu));
  menu->AddSeparatorItem();
  menu->AddItem(std::move(editCategories));

  gfx::Point where = Bounds().LeftTop();
  where.x += 10;
  where.y += 10;
  where = ConvertToScreen(where);
  if (BPopUpMenu::Go(std::move(menu), where,
                     {.autoInvoke = true, .keepOpen = true})
          .has_value()) {
    fShowingPopUpMenu = true;
  }
}

CategoryPopUp::CategoryPopUp(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), fTarget(std::move(target)) {
  // NewGUI port: Haiku's SetAsyncAutoDestruct(true) is the BPopUpMenu::Go()
  // that takes the menu.
}

CategoryPopUp::~CategoryPopUp() { (void)fTarget.SendMessage(M_CLOSE_POPUP); }
