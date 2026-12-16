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
#include <capitalbe/port_support.hpp>
#include <capitalbe/split_view.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/Message.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Rect.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TransactionEdit"

namespace capitalbe_app {

constexpr std::uint32_t m_toggle_split = ngui::FourCharCode("tspl");

TransactionEditWindow::TransactionEditWindow(const TransactionData& trans)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Edit transaction"),
              BWindowLook::Document, BWindowFeel::FloatingApp,
              BWindowFlag::AutoUpdateSizeLimits) {
  auto split_view =
      std::make_unique<SplitView>("splitview", trans, BViewFlag::WillDraw);
  split_view_ = split_view.get();
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .Add(std::move(split_view));

  // NewGUI port: NewGUI's windows have neither AddShortcut() nor
  // B_CLOSE_ON_ESCAPE; a filter of the key messages does the same as
  // Haiku's AddShortcut('S', B_COMMAND_KEY, m_toggle_split), 'A' (M_ADD_SPLIT),
  // 'R' (M_REMOVE_SPLIT), 'Q' and 'W' (B_QUIT_REQUESTED), B_UP_ARROW
  // (M_PREVIOUS_SPLIT) and B_DOWN_ARROW (M_NEXT_SPLIT), and Escape closes it.
  AddCommonFilter(std::make_unique<BMessageFilter>(
      kKeyDown, [this](BMessage* message, BHandler**, BMessageFilter*) {
        const std::string_view bytes =
            message->GetString("bytes", std::string_view());
        const int32 modifiers = message->GetInt32("modifiers", 0);
        if (bytes.size() != 1) {
          return BFilterResult::Dispatch;
        }

        uint32 command = 0;
        if (!has_modifier(modifiers, BModifier::Command)) {
          if (bytes[0] == keys::kEscape) {
            command = kQuitRequested;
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
              command = kQuitRequested;
              break;
            case keys::kUpArrow:
              command = m_previous_split;
              break;
            case keys::kDownArrow:
              command = m_next_split;
              break;
            default:
              break;
          }
        }
        if (command == 0) {
          return BFilterResult::Dispatch;
        }

        std::ignore = PostMessage(command);
        return BFilterResult::Skip;
      }));
}

void TransactionEditWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_toggle_split: {
      split_view_->toggle_split();
      break;
    }
    case m_add_split:
    case m_remove_split:
    case m_next_split:
    case m_previous_split: {
      split_view_->MessageReceived(msg);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}

}  // namespace capitalbe_app
