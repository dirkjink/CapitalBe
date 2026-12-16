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
#include <capitalbe/schedule_list_window.hpp>

#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/scheduled_trans_item.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/ColumnListView.hpp>
#include <libngui/ColumnTypes.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/Menu.hpp>
#include <libngui/MenuItem.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/PopUpMenu.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Point.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "ScheduleListWindow"

using namespace ngui;

namespace capitalbe_app {

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON (the bits of "buttons"), which
// NewGUI does not name
static constexpr uint32 secondary_mouse_button = 2;

ScheduleListView::ScheduleListView(const char* name, BViewFlags flags)
    : BView(name, flags) {
  // the buttons
  auto remove_button =
      std::make_unique<BButton>("removebutton", B_TRANSLATE("Remove"),
                                std::make_unique<BMessage>(m_remove_item));
  remove_button_ = remove_button.get();

  // the transaction list
  // NewGUI port: no SetEditMode() (NewGUI's list has no edit mode)
  auto list_view = std::make_unique<BColumnListView>("listview", BViewFlags{},
                                                     BBorderStyle::Fancy);
  list_view_ = list_view.get();
  list_view_->SetSelectionMessage(std::make_unique<BMessage>(m_selection));
  list_view_->SetSortingEnabled(false);

  const TruncationMode truncate = TruncationMode::Middle;
  list_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Payee", "CommonTerms"), 100,
                            25, 300, truncate, BHorizontalAlignment::Left),
                        0);

  const float amountwidth = StringWidth("$000,000.00");
  const float amountlabelwidth =
      StringWidth(B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  list_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                            std::max(amountwidth, amountlabelwidth) + 20, 25,
                            300, truncate, BHorizontalAlignment::Left),
                        1);
  list_view_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Repeats"), StringWidth(B_TRANSLATE("Repeats")) + 30, 25,
          300, truncate, BHorizontalAlignment::Left),
      2);
  list_view_->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Frequency"), StringWidth(B_TRANSLATE("Frequency")) + 30,
          25, 300, truncate, BHorizontalAlignment::Left),
      3);
  list_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE("Next payment"),
                            StringWidth(B_TRANSLATE("Next payment")) + 20, 25,
                            300, truncate, BHorizontalAlignment::Left),
                        4);
  list_view_->AddColumn(std::make_unique<BStringColumn>(
                            B_TRANSLATE("Memo"),
                            StringWidth("This is a relatively long memo text"),
                            25, 300, truncate, BHorizontalAlignment::Left),
                        5);
  const float maxwidth = refresh_schedule_list();
  best_width_ = (remove_button_->Frame().Width() * 2) + 45;
  best_width_ = std::max(best_width_, maxwidth + 35);
  best_width_ = std::max(best_width_, 400.0F);

  auto help_button =
      std::make_unique<HelpButton>("menus.html", "#scheduled-transactions");

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(list_view))
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .Add(std::move(help_button))
      .Add(std::move(remove_button))
      .End();
}

void ScheduleListView::AttachedToWindow() {
  BView::AttachedToWindow();
  list_view_->SetTarget(this);
  remove_button_->SetTarget(this);

  Window()->ResizeTo(best_width_, Window()->Frame().Height());
  list_view_->MakeFocus(true);
}

void ScheduleListView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_remove_item: {
      const int32 selection =
          list_view_->IndexOf(list_view_->CurrentSelection());
      if (selection < 0 ||
          std::cmp_greater_equal(selection, trans_list_.size())) {
        break;
      }

      ScheduledTransData* data =
          trans_list_[static_cast<size_t>(selection)].get();
      database().remove_scheduled_transaction(data->get_id());

      trans_list_.erase(trans_list_.begin() + selection);

      // NewGUI port: the list gives the row back; dropping it deletes it
      list_view_->RemoveRow(list_view_->CurrentSelection());
      break;
    }
    case m_selection: {
      gfx::Point where{};
      uint32 buttons = 0;
      list_view_->GetMouse(&where, &buttons);
      where.x += 2;  // to prevent occasional select
      if ((buttons & secondary_mouse_button) != 0U) {
        show_pop_up_menu(where);
      }

      break;
    }
    case m_close_context: {
      showing_pop_up_menu_ = false;
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

float ScheduleListView::refresh_schedule_list() {
  trans_list_.clear();
  list_view_->Clear();

  CppSQLite3Query query = database().db_query(
      "SELECT COUNT(*) FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: count transactions");

  if (query.eof()) {
    return 0;
  }

  const int transcount = query.get_int_field(0);
  query.finalize();

  if (transcount < 1) {
    return 0;
  }

  std::vector<uint32> idlist(static_cast<size_t>(transcount));

  query = database().db_query(
      "SELECT a.transid FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: get transids");
  uint32 count = 0;
  idlist[count] = static_cast<uint32>(query.get_int64_field(0));
  query.next_row();

  while (!query.eof()) {
    const auto value = static_cast<uint32>(query.get_int64_field(0));
    if (value != idlist[count]) {
      count++;
      idlist[count] = value;
    }
    query.next_row();
  }
  query.finalize();

  // Now that we have obtained the transaction IDs of all the scheduled
  // transactions, we need to actually get them from the database and add them
  // to the list.
  float maxwidth = 0;

  for (uint32 i = 0; i <= count; i++) {
    auto sdata = std::make_unique<ScheduledTransData>();
    if (!database().get_scheduled_transaction(idlist[i], *sdata)) {
      continue;
    }

    const float width = StringWidth(sdata->payee());
    maxwidth = std::max(maxwidth, width);

    trans_list_.push_back(std::move(sdata));
  }

  for (const auto& sdata : trans_list_) {
    auto new_row = std::make_unique<BRow>();
    BRow* row = new_row.get();
    list_view_->AddRow(std::move(new_row));

    std::string string;
    Locale locale = sdata->get_account()->get_locale();
    locale.currency_to_string(sdata->amount().absolute_value(), string);

    row->SetField(std::make_unique<BStringField>(sdata->payee()), 0);
    row->SetField(std::make_unique<BStringField>(string), 1);

    if (sdata->get_count() > 0) {
      string = std::to_string(sdata->get_count());
    } else {
      string = B_TRANSLATE("Unlimited");
    }

    row->SetField(std::make_unique<BStringField>(string), 2);

    switch (sdata->get_interval()) {
      case TransactionInterval::weekly: {
        string = B_TRANSLATE("Weekly");
        break;
      }
      case TransactionInterval::monthly: {
        string = B_TRANSLATE("Monthly");
        break;
      }
      case TransactionInterval::quarterly: {
        string = B_TRANSLATE("Quarterly");
        break;
      }
      case TransactionInterval::annually: {
        string = B_TRANSLATE("Annually");
        break;
      }
      default: {
        string = B_TRANSLATE("Unknown");
        break;
      }
    }

    // frequency
    row->SetField(std::make_unique<BStringField>(string), 3);

    // next pay date
    Locale::date_to_string(sdata->get_next_due_date(), string);
    row->SetField(std::make_unique<BStringField>(string), 4);

    // memo
    row->SetField(std::make_unique<BStringField>(sdata->memo()), 5);
  }

  list_view_->ColumnAt(0)->SetWidth(maxwidth + 30);
  return list_view_->PreferredSize().w;
}

void ScheduleListView::show_pop_up_menu(gfx::Point position) {
  if (showing_pop_up_menu_ || list_view_->CountRows() == 0) {
    return;
  }

  auto menu = std::make_unique<ScheduleContext>("PopUpMenu", BMessenger(this));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Remove"), std::make_unique<BMessage>(m_remove_item)));
  menu->SetTargetForItems(this);
  // NewGUI port: Go() is asynchronous; the menu sends M_CLOSE_CONTEXT when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (BPopUpMenu::Go(std::move(menu), list_view_->ConvertToScreen(position),
                     {.autoInvoke = true})) {
    showing_pop_up_menu_ = true;
  }
}

ScheduleListWindow::ScheduleListWindow(const gfx::Rect& frame)
    : BWindow(frame, B_TRANSLATE("Scheduled transactions"),
              BWindowLook::Document, BWindowFeel::Normal) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(0)
      .Add(
          std::make_unique<ScheduleListView>("schedview", BViewFlag::WillDraw));
  CenterIn(Frame());

  //  AddShortcut('A',B_COMMAND_KEY, new BMessage(M_SHOW_ADD_WINDOW),view);
  //  AddShortcut('R',B_COMMAND_KEY, new BMessage(M_REMOVE_CATEGORY),view);
}

ScheduleContext::ScheduleContext(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), target_(std::move(target)) {}

ScheduleContext::~ScheduleContext() {
  std::ignore = target_.SendMessage(m_close_context);
}

}  // namespace capitalbe_app
