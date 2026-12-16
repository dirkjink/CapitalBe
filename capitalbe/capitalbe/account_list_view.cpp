/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/account_list_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <libngui/Catalog.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/ListItem.hpp>
#include <libngui/ListView.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "Account"

namespace capitalbe_app {

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON, which NewGUI's public
// headers lack (its sources use the value of the "buttons" field, 2)
static constexpr int32 secondary_mouse_button = 2;

AccountListItem::AccountListItem(Account* acc) : account_(acc) {}

void AccountListItem::SetEnabled(bool enabled) { enabled_ = enabled; }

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
        frame, gfx::Paint{.color = account_->is_closed()
                                       ? failure_color()
                                       : ui_color(BColorWhich::ControlMark)});
  }

  // Draw account title
  // NewGUI port: the title in the bold font, by a DrawContext with it
  // (Haiku: owner->SetFont(be_bold_font))
  const BFont bold_font = BFont::Bold();
  DrawContext bold_context{.canvas = context.canvas,
                           .caps = context.caps,
                           .palette = context.palette,
                           .text = context.text,
                           .scale = context.scale,
                           .font = &bold_font};
  gfx::Color high_color{};
  if (IsSelected()) {
    high_color = TintColor(
        ui_color(BColorWhich::ListSelectedItemText),
        account_->is_closed()
            ? get_muted_tint(ui_color(BColorWhich::ListSelectedBackground),
                             CapitalBeMuted::text)
            : kNoTint);
  } else {
    high_color =
        TintColor(ui_color(BColorWhich::ListItemText),
                  account_->is_closed()
                      ? get_muted_tint(ui_color(BColorWhich::ListBackground),
                                       CapitalBeMuted::text)
                      : kNoTint);
  }

  // Vertically center the two lines of text
  // NewGUI port: Haiku's frame.Height() of the inclusive frame is one less
  FontHeight fh{};
  owner->GetFontHeight(&fh);
  const float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  const float top =
      frame.y0 +
      ((frame.Height() - 1 - font_height * 2 + floorf(fh.descent - 1)) / 2);

  const gfx::Color base = ui_color(BColorWhich::ListBackground);
  const BFont font;
  owner->Look().DrawLabel(
      bold_context, account_->name(), base, {},
      gfx::Point{.x = frame.x0 + 5, .y = top + (font.Size())}, &high_color);

  // Draw Balance (or "Closed")
  if (account_->is_closed()) {
    owner->Look().DrawLabel(
        context, B_TRANSLATE("Closed"), base, {},
        gfx::Point{.x = frame.x0 + 5, .y = top + (font.Size() * 2)},
        &high_color);
  } else {
    std::string text;
    account_->get_locale().currency_to_string(account_->balance(), text);
    owner->Look().DrawLabel(
        context, text, base, {},
        gfx::Point{.x = frame.x0 + 5, .y = top + (font.Size() * 2)},
        &high_color);
  }
}

void AccountListItem::Update(BView* owner, const TextSystem& text,
                             const BFont* font) {
  BListItem::Update(owner, text, font);

  // We can afford to make this call because the row height is just a sane
  // value based on the height of be_plain_font, which we are also using here
  SetHeight(t_row_height() * 2);
}

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "MainWindow"

AccountList::AccountList() : BListView("AccountList") {}

void AccountList::MessageReceived(BMessage* message) {
  switch (message->what) {
    case m_context_close: {
      showing_pop_up_menu_ = false;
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
  if (Window() != nullptr && Window()->CurrentMessage() != nullptr) {
    buttons =
        static_cast<uint32>(Window()->CurrentMessage()->GetInt32("buttons", 0));
  }

  if ((buttons & secondary_mouse_button) != 0) {
    Select(IndexOf(position));
    show_pop_up_menu(position);
    return;
  }

  // NewGUI port: BListView::MouseDown() (Haiku: BView::MouseDown()), as
  // NewGUI's list view selects the clicked item there
  BListView::MouseDown(position);
}

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "MainWindow"

void AccountList::show_pop_up_menu(gfx::Point position) {
  if (showing_pop_up_menu_ || IsEmpty() || IndexOf(position) < 0) {
    return;
  }

  auto menu = std::make_unique<AccountContext>("PopUpMenu", BMessenger(this));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Reconcile…"),
      std::make_unique<BMessage>(m_show_reconcile_window), 'R'));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("New…"), std::make_unique<BMessage>(m_show_new_account),
      'N'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete…"), std::make_unique<BMessage>(m_delete_account)));

  auto* item = dynamic_cast<AccountListItem*>(ItemAt(IndexOf(position)));
  Account* acc = item->get_account();
  const std::string label =
      acc->is_closed() ? B_TRANSLATE("Reopen") : B_TRANSLATE("Close");
  menu->AddItem(std::make_unique<BMenuItem>(
      label, std::make_unique<BMessage>(m_close_account)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Settings…"),
      std::make_unique<BMessage>(m_show_account_settings)));

  menu->SetTargetForItems(Window());
  // NewGUI port: Go() is asynchronous; the menu sends M_CONTEXT_CLOSE when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (BPopUpMenu::Go(std::move(menu), ConvertToScreen(position),
                     {.autoInvoke = true})) {
    showing_pop_up_menu_ = true;
  }
}

AccountContext::~AccountContext() {
  std::ignore = target_.SendMessage(m_context_close);
}

AccountContext::AccountContext(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), target_(std::move(target)) {}

}  // namespace capitalbe_app
