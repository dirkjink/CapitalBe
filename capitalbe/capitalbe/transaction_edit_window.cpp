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

#include <capitalbe/auto_text_control.hpp>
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
#include <string_view>
#include <tuple>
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

  // NewGUI port: a filter of the key messages does the same as Haiku's
  // AddShortcut('S', B_COMMAND_KEY, m_toggle_split), 'A' (M_ADD_SPLIT),
  // 'R' (M_REMOVE_SPLIT), 'Q' and 'W' (B_QUIT_REQUESTED), B_UP_ARROW
  // (M_PREVIOUS_SPLIT) and B_DOWN_ARROW (M_NEXT_SPLIT), and Escape closes the
  // window, as Haiku's B_CLOSE_ON_ESCAPE, which NewGUI lacks. NewGUI's
  // Window::add_shortcut() would do the same, Escape included
  // (Modifier::no_command); the other windows use it.
  add_common_filter(std::make_unique<MessageFilter>(
      msg_key_down, [this](Message* message, Handler**, MessageFilter*) {
        const std::string_view bytes =
            message->get_string("bytes", std::string_view());
        const std::int32_t modifiers = message->get_int32("modifiers", 0);
        if (bytes.size() != 1) {
          return FilterResult::dispatch;
        }

        std::uint32_t command = 0;
        if (!has_modifier(modifiers, Modifier::command)) {
          if (bytes[0] == keys::escape) {
            command = msg_quit_requested;
          }
        } else {
          switch (bytes[0]) {
            case 's':
            case 'S':
              command = m_toggle_split;
              break;
            case 'a':
            case 'A':
              command = m_add_split;
              break;
            case 'r':
            case 'R':
              command = m_remove_split;
              break;
            case 'q':
            case 'Q':
            case 'w':
            case 'W':
              command = msg_quit_requested;
              break;
            case keys::up_arrow:
              command = m_previous_split;
              break;
            case keys::down_arrow:
              command = m_next_split;
              break;
            default:
              break;
          }
        }
        if (command == 0) {
          return FilterResult::dispatch;
        }

        std::ignore = post_message(command);
        return FilterResult::skip;
      }));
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
