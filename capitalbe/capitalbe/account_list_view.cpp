/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account_list_view.hpp>

#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/ListView.h>
#include <ngui/MenuItem.h>
#include <ngui/Palette.h>
#include <ngui/View.h>
#include <ngui/Window.h>
#include <ngui/gfx/Canvas.h>

#include <cmath>
#include <memory>
#include <string>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_layout.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Account"

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON, which NewGUI's public
// headers lack (its sources use the value of the "buttons" field, 2)
static constexpr int32 kSecondaryMouseButton = 2;

AccountListItem::AccountListItem(Account* acc) : BListItem() {
  fAccount = acc;
  fEnabled = true;
}

void AccountListItem::SetEnabled(bool enabled) { fEnabled = enabled; }

void AccountListItem::DrawItem(BView* owner, DrawContext& context,
                               gfx::Rect frame, const gfx::Color& /*textColor*/,
                               bool /*complete*/) {
  // Draw item background
  context.canvas.FillRect(
      frame, gfx::Paint{.color = ui_color(
                            IsSelected() ? BColorWhich::ListSelectedBackground
                                         : BColorWhich::ListBackground)});

  // Draw item border
  if (IsSelected()) {
    context.canvas.StrokeRect(
        frame, gfx::Paint{.color = fAccount->IsClosed()
                                       ? FailureColor()
                                       : ui_color(BColorWhich::ControlMark)});
  }

  // Draw account title
  // NewGUI port: the title in the bold font, by a DrawContext with it
  // (Haiku: owner->SetFont(be_bold_font))
  const BFont boldFont = BFont::Bold();
  DrawContext boldContext{context.canvas, context.caps,  context.palette,
                          context.text,   context.scale, &boldFont};
  gfx::Color highColor;
  if (IsSelected()) {
    highColor = TintColor(
        ui_color(BColorWhich::ListSelectedItemText),
        fAccount->IsClosed()
            ? GetMutedTint(ui_color(BColorWhich::ListSelectedBackground),
                           CB_MUTED_TEXT)
            : kNoTint);
  } else {
    highColor = TintColor(
        ui_color(BColorWhich::ListItemText),
        fAccount->IsClosed()
            ? GetMutedTint(ui_color(BColorWhich::ListBackground), CB_MUTED_TEXT)
            : kNoTint);
  }

  // Vertically center the two lines of text
  // NewGUI port: Haiku's frame.Height() of the inclusive frame is one less
  FontHeight fh;
  owner->GetFontHeight(&fh);
  float fontHeight = floorf(fh.ascent + fh.descent + fh.leading);
  float top =
      frame.y0 +
      (frame.Height() - 1 - fontHeight * 2 + floorf(fh.descent - 1)) / 2;

  const gfx::Color base = ui_color(BColorWhich::ListBackground);
  BFont font;
  owner->Look().DrawLabel(boldContext, fAccount->Name(), base, {},
                          gfx::Point{frame.x0 + 5, top + (font.Size())},
                          &highColor);

  // Draw Balance (or "Closed")
  if (fAccount->IsClosed()) {
    owner->Look().DrawLabel(context, B_TRANSLATE("Closed"), base, {},
                            gfx::Point{frame.x0 + 5, top + (font.Size() * 2)},
                            &highColor);
  } else {
    std::string text;
    fAccount->GetLocale().CurrencyToString(fAccount->Balance(), text);
    owner->Look().DrawLabel(context, text, base, {},
                            gfx::Point{frame.x0 + 5, top + (font.Size() * 2)},
                            &highColor);
  }
}

void AccountListItem::Update(BView* owner, const TextSystem& text,
                             const BFont* font) {
  BListItem::Update(owner, text, font);

  // We can afford to make this call because the row height is just a sane
  // value based on the height of be_plain_font, which we are also using here
  SetHeight(TRowHeight() * 2);
}

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"

AccountList::AccountList()
    : BListView("AccountList"), fShowingPopUpMenu(false) {}

AccountList::~AccountList() {}

void AccountList::MessageReceived(BMessage* message) {
  switch (message->what) {
    case M_CONTEXT_CLOSE: {
      fShowingPopUpMenu = false;
      break;
    }
    default: {
      BListView::MessageReceived(message);
      break;
    }
  }
}

void AccountList::MouseDown(gfx::Point position) {
  uint32 buttons = 0;
  if (Window() != NULL && Window()->CurrentMessage() != NULL) {
    buttons =
        static_cast<uint32>(Window()->CurrentMessage()->GetInt32("buttons", 0));
  }

  if ((buttons & kSecondaryMouseButton) != 0) {
    Select(IndexOf(position));
    _ShowPopUpMenu(position);
    return;
  }

  // NewGUI port: BListView::MouseDown() (Haiku: BView::MouseDown()), as
  // NewGUI's list view selects the clicked item there
  BListView::MouseDown(position);
}

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"

void AccountList::_ShowPopUpMenu(gfx::Point position) {
  if (fShowingPopUpMenu || IsEmpty() || IndexOf(position) < 0) {
    return;
  }

  auto menu = std::make_unique<AccountContext>("PopUpMenu", BMessenger(this));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reconcile" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_RECONCILE_WINDOW), 'R'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("New" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_NEW_ACCOUNT), 'N'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_DELETE_ACCOUNT)));

  AccountListItem* item =
      dynamic_cast<AccountListItem*>(ItemAt(IndexOf(position)));
  Account* acc = item->GetAccount();
  std::string label =
      acc->IsClosed() ? B_TRANSLATE("Reopen") : B_TRANSLATE("Close");
  menu->AddItem(std::make_unique<BMenuItem>(
      label, std::make_unique<BMessage>(M_CLOSE_ACCOUNT)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Settings" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_ACCOUNT_SETTINGS)));

  menu->SetTargetForItems(Window());
  // NewGUI port: Go() is asynchronous; the menu sends M_CONTEXT_CLOSE when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (BPopUpMenu::Go(std::move(menu), ConvertToScreen(position),
                     {.autoInvoke = true})) {
    fShowingPopUpMenu = true;
  }
}

AccountContext::~AccountContext() {
  (void)fTarget.SendMessage(M_CONTEXT_CLOSE);
}

AccountContext::AccountContext(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), fTarget(std::move(target)) {}
