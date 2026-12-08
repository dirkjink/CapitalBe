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

#include <ngui/AppDefs.h>
#include <ngui/Catalog.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MessageFilter.h>

#include <memory>
#include <string_view>

#include <capitalbe/auto_text_control.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransactionEdit"

#define M_TOGGLE_SPLIT 'tspl'

TransactionEditWindow::TransactionEditWindow(const TransactionData& trans)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Edit transaction"),
              BWindowLook::Document, BWindowFeel::FloatingApp,
              BWindowFlag::AutoUpdateSizeLimits) {
  auto splitView =
      std::make_unique<SplitView>("splitview", trans, BViewFlag::WillDraw);
  fSplitView = splitView.get();
  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .Add(std::move(splitView));

  // NewGUI port: NewGUI's windows have neither AddShortcut() nor
  // B_CLOSE_ON_ESCAPE; a filter of the key messages does the same as
  // Haiku's AddShortcut('S', B_COMMAND_KEY, M_TOGGLE_SPLIT), 'A' (M_ADD_SPLIT),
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
        if (!HasModifier(modifiers, BModifier::Command)) {
          if (bytes[0] == keys::kEscape) {
            command = kQuitRequested;
          }
        } else {
          switch (bytes[0]) {
            case 's':
            case 'S':
              command = M_TOGGLE_SPLIT;
              break;
            case 'a':
            case 'A':
              command = M_ADD_SPLIT;
              break;
            case 'r':
            case 'R':
              command = M_REMOVE_SPLIT;
              break;
            case 'q':
            case 'Q':
            case 'w':
            case 'W':
              command = kQuitRequested;
              break;
            case keys::kUpArrow:
              command = M_PREVIOUS_SPLIT;
              break;
            case keys::kDownArrow:
              command = M_NEXT_SPLIT;
              break;
            default:
              break;
          }
        }
        if (command == 0) {
          return BFilterResult::Dispatch;
        }

        (void)PostMessage(command);
        return BFilterResult::Skip;
      }));
}

void TransactionEditWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_TOGGLE_SPLIT: {
      fSplitView->ToggleSplit();
      break;
    }
    case M_ADD_SPLIT:
    case M_REMOVE_SPLIT:
    case M_NEXT_SPLIT:
    case M_PREVIOUS_SPLIT: {
      fSplitView->MessageReceived(msg);
      break;
    }
    default:
      BWindow::MessageReceived(msg);
  }
}
