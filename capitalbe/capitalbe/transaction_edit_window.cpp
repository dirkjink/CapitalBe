/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/transaction_edit_window.hpp>

#include <capitalbe/split_view.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <memory>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "TransactionEdit";

namespace capitalbe_app {

constexpr std::uint32_t m_toggle_split = ngui::four_char_code("tspl");

TransactionEditWindow::TransactionEditWindow(const TransactionData& trans)
    : Window(gfx::Rect{}, LIBNGUI_TRANSLATE("Edit transaction"),
             WindowLook::document, WindowFeel::floating_app,
             WindowFlag::auto_update_size_limits) {
  auto split_view =
      std::make_unique<SplitView>("splitview", trans, ViewFlag::will_draw);
  split_view_ = split_view.get();
  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(0)
      .add(std::move(split_view));

  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE. Command+Q needs no shortcut: the
  // window quits the application with it before it looks at its shortcuts,
  // as Haiku's did, so the original's AddShortcut('Q') had no effect.
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('S', Modifier::command,
               std::make_unique<Message>(m_toggle_split));
  add_shortcut('A', Modifier::command, std::make_unique<Message>(m_add_split));
  add_shortcut('R', Modifier::command,
               std::make_unique<Message>(m_remove_split));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut(keys::up_arrow, Modifier::command,
               std::make_unique<Message>(m_previous_split));
  add_shortcut(keys::down_arrow, Modifier::command,
               std::make_unique<Message>(m_next_split));
}

void TransactionEditWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_toggle_split: {
      split_view_->toggle_split();
      break;
    }
    case m_add_split:
    case m_remove_split:
    case m_next_split:
    case m_previous_split: {
      split_view_->message_received(msg);
      break;
    }
    default:
      Window::message_received(msg);
  }
}

}  // namespace capitalbe_app
