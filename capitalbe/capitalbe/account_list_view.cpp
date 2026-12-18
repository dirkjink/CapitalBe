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
#include <capitalbe/preferences.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "MainWindow";

namespace capitalbe_app {

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON, which NewGUI's public
// headers lack (its sources use the value of the "buttons" field, 2)
static constexpr std::int32_t secondary_mouse_button = 2;

AccountListItem::AccountListItem(Account* acc) : account_(acc) {}

void AccountListItem::set_enabled(bool enabled) { enabled_ = enabled; }

void AccountListItem::draw_item(View* owner, look::DrawContext& context,
                                gfx::Rect frame,
                                const gfx::Color& /*textColor*/,
                                bool /*complete*/) {
  // Draw item background
  context.canvas.fill_rect(
      frame,
      gfx::Paint{.color = ui_color(
                     is_selected() ? look::ColorRole::list_selected_background
                                   : look::ColorRole::list_background)});

  // Draw item border
  if (is_selected()) {
    context.canvas.stroke_rect(
        frame,
        gfx::Paint{.color = account_->is_closed()
                                ? failure_color()
                                : ui_color(look::ColorRole::control_mark)});
  }

  // Draw account title
  // NewGUI port: the title in the bold font, by a DrawContext with it
  // (Haiku: owner->SetFont(be_bold_font))
  const text::Font bold_font = text::Font::bold();
  look::DrawContext bold_context{.canvas = context.canvas,
                                 .caps = context.caps,
                                 .palette = context.palette,
                                 .text = context.text,
                                 .scale = context.scale,
                                 .font = &bold_font};
  gfx::Color high_color{};
  if (is_selected()) {
    high_color = look::tint_color(
        ui_color(look::ColorRole::list_selected_item_text),
        account_->is_closed()
            ? get_muted_tint(
                  ui_color(look::ColorRole::list_selected_background),
                  CapitalBeMuted::text)
            : look::no_tint);
  } else {
    high_color = look::tint_color(
        ui_color(look::ColorRole::list_item_text),
        account_->is_closed()
            ? get_muted_tint(ui_color(look::ColorRole::list_background),
                             CapitalBeMuted::text)
            : look::no_tint);
  }

  // Vertically center the two lines of text
  // NewGUI port: Haiku's frame.Height() of the inclusive frame is one less
  const text::FontHeight fh = owner->font_height();
  const float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  const float top =
      frame.y0 +
      ((frame.height() - 1 - font_height * 2 + floorf(fh.descent - 1)) / 2);

  const gfx::Color base = ui_color(look::ColorRole::list_background);
  const text::Font font;
  owner->look().draw_label(bold_context, account_->name(), base, {},
                           gfx::Point{frame.x0 + 5, top + (font.size())},
                           &high_color);

  // Draw Balance (or "Closed")
  if (account_->is_closed()) {
    owner->look().draw_label(
        context, LIBNGUI_TRANSLATE_CONTEXT("Closed", "Account"), base, {},
        gfx::Point{frame.x0 + 5, top + (font.size() * 2)}, &high_color);
  } else {
    std::string text;
    account_->get_locale().currency_to_string(account_->balance(), text);
    owner->look().draw_label(context, text, base, {},
                             gfx::Point{frame.x0 + 5, top + (font.size() * 2)},
                             &high_color);
  }
}

void AccountListItem::update(View* owner, const text::TextSystem& text,
                             const text::Font* font) {
  widgets::ListItem::update(owner, text, font);

  // We can afford to make this call because the row height is just a sane
  // value based on the height of be_plain_font, which we are also using here
  set_height(t_row_height() * 2);
}

AccountList::AccountList() : widgets::ListView("AccountList") {}

void AccountList::message_received(Message* message) {
  switch (message->what) {
    case m_context_close: {
      showing_pop_up_menu_ = false;
      break;
    }
    default: {
      widgets::ListView::message_received(message);
      break;
    }
  }
}

void AccountList::mouse_down(gfx::Point position) {
  std::uint32_t buttons = 0;
  if (window() != nullptr && window()->current_message() != nullptr) {
    buttons = static_cast<std::uint32_t>(
        window()->current_message()->get_int32("buttons", 0));
  }

  if ((buttons & secondary_mouse_button) != 0) {
    select(index_of(position));
    show_pop_up_menu(position);
    return;
  }

  // NewGUI port: ListView::mouse_down() (Haiku: BView::MouseDown()), as
  // NewGUI's list view selects the clicked item there
  widgets::ListView::mouse_down(position);
}

void AccountList::show_pop_up_menu(gfx::Point position) {
  if (showing_pop_up_menu_ || is_empty() || index_of(position) < 0) {
    return;
  }

  auto menu = std::make_unique<AccountContext>("PopUpMenu", Messenger(this));

  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Reconcile…"),
      std::make_unique<Message>(m_show_reconcile_window), 'R'));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("New…"), std::make_unique<Message>(m_show_new_account),
      'N'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Delete…"),
      std::make_unique<Message>(m_delete_account)));

  auto* item = dynamic_cast<AccountListItem*>(item_at(index_of(position)));
  Account* acc = item->get_account();
  const std::string label = acc->is_closed() ? LIBNGUI_TRANSLATE("Reopen")
                                             : LIBNGUI_TRANSLATE("Close");
  menu->add_item(std::make_unique<widgets::MenuItem>(
      label, std::make_unique<Message>(m_close_account)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Settings…"),
      std::make_unique<Message>(m_show_account_settings)));

  std::ignore = menu->set_target_for_items(window());
  // NewGUI port: go() is asynchronous; the menu sends M_CONTEXT_CLOSE when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (widgets::PopUpMenu::go(std::move(menu), convert_to_screen(position),
                             {.auto_invoke = true})) {
    showing_pop_up_menu_ = true;
  }
}

AccountContext::~AccountContext() {
  std::ignore = target_.send_message(m_context_close);
}

AccountContext::AccountContext(const char* name, Messenger target)
    : widgets::PopUpMenu(name, false, false), target_(std::move(target)) {}

}  // namespace capitalbe_app
