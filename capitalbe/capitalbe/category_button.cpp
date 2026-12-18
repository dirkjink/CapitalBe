/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 */
#include <capitalbe/category_button.hpp>

#include <capitalbe/category_window.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/split_view.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "CategoryButton";

namespace capitalbe_app {

constexpr std::uint32_t m_show_popup = 0;
constexpr std::uint32_t m_close_popup = m_show_popup + 1;
constexpr std::uint32_t m_category_chosen = m_close_popup + 1;
constexpr std::uint32_t m_open_category_window = m_category_chosen + 1;

CategoryButton::CategoryButton(CategoryBox* categorybox)
    : widgets::Button("calenderbutton", "",
                      std::make_unique<Message>(m_show_popup)),
      category_box_(categorybox) {
  float width = 0.0F;
  float height = 0.0F;
  category_box_->get_preferred_size(&width, &height);
  const gfx::Size size{height - 2, height};
  set_explicit_size(size);
}

void CategoryButton::attached_to_window() {
  widgets::Button::attached_to_window();
  std::ignore = set_target(this);
}

void CategoryButton::message_received(Message* msg) {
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
      const std::string category(msg->get_string("category", ""));
      category_box_->set_text(category);
      // NewGUI port: if the box has to ask for the type, it sends the
      // notice itself once the user answered
      const bool success = category_box_->validate(
          std::make_unique<Message>(m_split_category_changed));

      if (success) {
        Messenger* msgr(category_box_->get_filter()->get_messenger());
        const Message notice(m_split_category_changed);
        if (msgr != nullptr) {
          std::ignore = msgr->send_message(notice);
        }
      }
      break;
    }
    case m_open_category_window: {
      auto catwin =
          std::make_unique<CategoryWindow>(gfx::Rect{100, 100, 601, 426});
      // NewGUI port: centered on this button's window (Haiku: on the
      // button's frame, in its parent's coordinates)
      catwin->center_in(window()->frame());
      catwin->show();
      std::ignore = Looper::run(std::move(catwin));
      break;
    }
    default: {
      widgets::Button::message_received(msg);
    }
  }
}

void CategoryButton::draw(look::DrawContext& context) {
  widgets::Button::draw(context);

  const text::FontHeight fh = font_height();
  const float font_height = floorf(fh.ascent + fh.descent + fh.leading);
  // Haiku's BRect(0, 0, fontHeight - 2, fontHeight), centered on the button
  const gfx::Rect button = bounds();
  const gfx::Size size{font_height - 1, font_height + 1};
  const gfx::Rect rect = gfx::Rect::from_size(
      gfx::Point{floorf(button.x0 + ((button.width() - size.w) / 2)),
                 floorf(button.y0 + ((button.height() - size.h) / 2))},
      size);
  draw_icon(context, rect);
}

void CategoryButton::draw_icon(look::DrawContext& context, gfx::Rect rect) {
  // NewGUI port: drawn over the button instead of into a bitmap; the plus
  // and the minus (Haiku: the characters "+" and U+0335 in the bold font)
  // are drawn as bars.
  const gfx::Color background =
      context.palette.get(look::ColorRole::panel_background);
  const gfx::Color high = context.palette.get(look::ColorRole::control_text);
  gfx::Canvas& canvas = context.canvas;

  canvas.fill_rect(rect, gfx::Paint{.color = background});
  canvas.stroke_rect(rect, gfx::Paint{.color = high, .stroke_width = 1.0});
  const std::array<gfx::Point, 3> triangle{
      {{rect.x0, rect.y1}, {rect.x1, rect.y0}, {rect.x0, rect.y0}}};
  canvas.fill_convex_polygon(triangle, gfx::Paint{.color = high});

  const float bar = std::max(1.0F, roundf(rect.width() / 10));
  const float arm = roundf(rect.width() / 6);

  // the minus in the lower right half
  const gfx::Point minus{roundf(rect.x0 + (rect.width() * 0.72F)),
                         roundf(rect.y0 + (rect.height() * 0.72F))};
  canvas.fill_rect(gfx::Rect{minus.x - arm, minus.y - (bar / 2), minus.x + arm,
                             minus.y + (bar / 2)},
                   gfx::Paint{.color = high});

  // the plus in the upper left half
  const gfx::Point plus{roundf(rect.x0 + (rect.width() * 0.3F)),
                        roundf(rect.y0 + (rect.height() * 0.3F))};
  canvas.fill_rect(gfx::Rect{plus.x - arm, plus.y - (bar / 2), plus.x + arm,
                             plus.y + (bar / 2)},
                   gfx::Paint{.color = background});
  canvas.fill_rect(gfx::Rect{plus.x - (bar / 2), plus.y - arm,
                             plus.x + (bar / 2), plus.y + arm},
                   gfx::Paint{.color = background});
}

void CategoryButton::show_pop_up_menu() {
  if (showing_pop_up_menu_) {
    return;
  }

  auto menu = std::make_unique<CategoryPopUp>("PopUpMenu", Messenger(this));
  auto expenses_menu = std::make_unique<widgets::Menu>(
      LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  auto income_menu = std::make_unique<widgets::Menu>(
      LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  auto edit_categories = std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Edit categories…"),
      std::make_unique<Message>(m_open_category_window));

  CppSQLite3Query query =
      database().db_query("SELECT * FROM categorylist ORDER BY name ASC",
                          "CategoryView::CategoryView");
  while (!query.eof()) {
    const auto expense = static_cast<CategoryType>(query.get_int_field(1));
    const std::string name =
        deescape_illegal_characters(query.get_string_field(0));
    if (is_internal_category(name.c_str())) {
      query.next_row();
      continue;
    }
    auto msg = std::make_unique<Message>(m_category_chosen);
    std::ignore = msg->add_string("category", name);

    if (expense == CategoryType::expenses) {
      expenses_menu->add_item(
          std::make_unique<widgets::MenuItem>(name, std::move(msg)));
    } else if (expense == CategoryType::income) {
      income_menu->add_item(
          std::make_unique<widgets::MenuItem>(name, std::move(msg)));
    }

    query.next_row();
  }

  std::ignore = income_menu->set_target_for_items(this);
  std::ignore = expenses_menu->set_target_for_items(this);
  std::ignore = edit_categories->set_target(this);

  menu->add_item(std::move(expenses_menu));
  menu->add_item(std::move(income_menu));
  menu->add_separator_item();
  menu->add_item(std::move(edit_categories));

  gfx::Point where = bounds().left_top();
  where.x += 10;
  where.y += 10;
  where = convert_to_screen(where);
  if (widgets::PopUpMenu::go(std::move(menu), where,
                             {.auto_invoke = true, .keep_open = true})
          .has_value()) {
    showing_pop_up_menu_ = true;
  }
}

CategoryPopUp::CategoryPopUp(const char* name, Messenger target)
    : widgets::PopUpMenu(name, false, false), target_(std::move(target)) {
  // NewGUI port: Haiku's SetAsyncAutoDestruct(true) is the PopUpMenu::go()
  // that takes the menu.
}

CategoryPopUp::~CategoryPopUp() {
  std::ignore = target_.send_message(m_close_popup);
}

}  // namespace capitalbe_app
