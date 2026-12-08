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

#include <ngui/AppDefs.h>
#include <ngui/Button.h>
#include <ngui/Catalog.h>
#include <ngui/ColumnTypes.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Menu.h>
#include <ngui/MenuItem.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>
#include <ngui/View.h>

#include <algorithm>
#include <string>
#include <vector>

#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/scheduled_trans_item.hpp>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ScheduleListWindow"

using namespace ngui;

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON (the bits of "buttons"), which
// NewGUI does not name
static constexpr uint32 kSecondaryMouseButton = 2;

ScheduleListView::ScheduleListView(const char* name, BViewFlags flags)
    : BView(name, flags), fShowingPopUpMenu(false) {
  // the buttons
  auto removeButton =
      std::make_unique<BButton>("removebutton", B_TRANSLATE("Remove"),
                                std::make_unique<BMessage>(M_REMOVE_ITEM));
  fRemoveButton = removeButton.get();

  // the transaction list
  // NewGUI port: no SetEditMode() (NewGUI's list has no edit mode)
  auto listView = std::make_unique<BColumnListView>("listview", BViewFlags{},
                                                    BBorderStyle::Fancy);
  fListView = listView.get();
  fListView->SetSelectionMessage(std::make_unique<BMessage>(M_SELECTION));
  fListView->SetSortingEnabled(false);

  const TruncationMode truncate = TruncationMode::Middle;
  fListView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Payee", "CommonTerms"), 100, 25,
                           300, truncate, BHorizontalAlignment::Left),
                       0);

  float amountwidth = StringWidth("$000,000.00");
  float amountlabelwidth =
      StringWidth(B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  fListView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                           std::max(amountwidth, amountlabelwidth) + 20, 25,
                           300, truncate, BHorizontalAlignment::Left),
                       1);
  fListView->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Repeats"), StringWidth(B_TRANSLATE("Repeats")) + 30, 25,
          300, truncate, BHorizontalAlignment::Left),
      2);
  fListView->AddColumn(
      std::make_unique<BStringColumn>(
          B_TRANSLATE("Frequency"), StringWidth(B_TRANSLATE("Frequency")) + 30,
          25, 300, truncate, BHorizontalAlignment::Left),
      3);
  fListView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE("Next payment"),
                           StringWidth(B_TRANSLATE("Next payment")) + 20, 25,
                           300, truncate, BHorizontalAlignment::Left),
                       4);
  fListView->AddColumn(std::make_unique<BStringColumn>(
                           B_TRANSLATE("Memo"),
                           StringWidth("This is a relatively long memo text"),
                           25, 300, truncate, BHorizontalAlignment::Left),
                       5);
  float maxwidth = _RefreshScheduleList();
  fBestWidth = (fRemoveButton->Frame().Width() * 2) + 45;
  fBestWidth = std::max(fBestWidth, maxwidth + 35);
  fBestWidth = std::max(fBestWidth, 400.0f);

  auto helpButton =
      std::make_unique<HelpButton>("menus.html", "#scheduled-transactions");

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(listView))
      .AddGroup(BOrientation::Horizontal)
      .AddGlue()
      .Add(std::move(helpButton))
      .Add(std::move(removeButton))
      .End();
}

ScheduleListView::~ScheduleListView() {}

void ScheduleListView::AttachedToWindow() {
  BView::AttachedToWindow();
  fListView->SetTarget(this);
  fRemoveButton->SetTarget(this);

  Window()->ResizeTo(fBestWidth, Window()->Frame().Height());
  fListView->MakeFocus(true);
}

void ScheduleListView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_REMOVE_ITEM: {
      int32 selection = fListView->IndexOf(fListView->CurrentSelection());
      if (selection < 0 || selection >= static_cast<int32>(fTransList.size())) {
        break;
      }

      ScheduledTransData* data =
          fTransList[static_cast<size_t>(selection)].get();
      gDatabase.RemoveScheduledTransaction(data->GetID());

      fTransList.erase(fTransList.begin() + selection);

      // NewGUI port: the list gives the row back; dropping it deletes it
      fListView->RemoveRow(fListView->CurrentSelection());
      break;
    }
    case M_SELECTION: {
      gfx::Point where;
      uint32 buttons;
      fListView->GetMouse(&where, &buttons);
      where.x += 2;  // to prevent occasional select
      if (buttons & kSecondaryMouseButton) {
        _ShowPopUpMenu(where);
      }

      break;
    }
    case M_CLOSE_CONTEXT: {
      fShowingPopUpMenu = false;
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

float ScheduleListView::_RefreshScheduleList() {
  fTransList.clear();
  fListView->Clear();

  CppSQLite3Query query = gDatabase.DBQuery(
      "SELECT COUNT(*) FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: count transactions");

  if (query.eof()) {
    return 0;
  }

  int transcount = query.getIntField(0);
  query.finalize();

  if (transcount < 1) {
    return 0;
  }

  std::vector<uint32> idlist(static_cast<size_t>(transcount));

  query = gDatabase.DBQuery(
      "SELECT a.transid FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: get transids");
  uint32 count = 0;
  idlist[count] = static_cast<uint32>(query.getInt64Field(0));
  query.nextRow();

  while (!query.eof()) {
    uint32 value = static_cast<uint32>(query.getInt64Field(0));
    if (value != idlist[count]) {
      count++;
      idlist[count] = value;
    }
    query.nextRow();
  }
  query.finalize();

  // Now that we have obtained the transaction IDs of all the scheduled
  // transactions, we need to actually get them from the database and add them
  // to the list.
  float maxwidth = 0;

  for (uint32 i = 0; i <= count; i++) {
    auto sdata = std::make_unique<ScheduledTransData>();
    if (!gDatabase.GetScheduledTransaction(idlist[i], *sdata)) {
      continue;
    }

    float width = StringWidth(sdata->Payee());
    maxwidth = std::max(maxwidth, width);

    fTransList.push_back(std::move(sdata));
  }

  for (const auto& sdata : fTransList) {
    auto newRow = std::make_unique<BRow>();
    BRow* row = newRow.get();
    fListView->AddRow(std::move(newRow));

    std::string string;
    Locale locale = sdata->GetAccount()->GetLocale();
    locale.CurrencyToString(sdata->Amount().AbsoluteValue(), string);

    row->SetField(std::make_unique<BStringField>(sdata->Payee()), 0);
    row->SetField(std::make_unique<BStringField>(string), 1);

    if (sdata->GetCount() > 0) {
      string = std::to_string(sdata->GetCount());
    } else {
      string = B_TRANSLATE("Unlimited");
    }

    row->SetField(std::make_unique<BStringField>(string), 2);

    switch (sdata->GetInterval()) {
      case SCHEDULED_WEEKLY: {
        string = B_TRANSLATE("Weekly");
        break;
      }
      case SCHEDULED_MONTHLY: {
        string = B_TRANSLATE("Monthly");
        break;
      }
      case SCHEDULED_QUARTERLY: {
        string = B_TRANSLATE("Quarterly");
        break;
      }
      case SCHEDULED_ANNUALLY: {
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
    gDefaultLocale.DateToString(sdata->GetNextDueDate(), string);
    row->SetField(std::make_unique<BStringField>(string), 4);

    // memo
    row->SetField(std::make_unique<BStringField>(sdata->Memo()), 5);
  }

  fListView->ColumnAt(0)->SetWidth(maxwidth + 30);
  return fListView->PreferredSize().w;
}

void ScheduleListView::_ShowPopUpMenu(gfx::Point position) {
  if (fShowingPopUpMenu || fListView->CountRows() == 0) {
    return;
  }

  auto menu = std::make_unique<ScheduleContext>("PopUpMenu", BMessenger(this));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Remove"), std::make_unique<BMessage>(M_REMOVE_ITEM)));
  menu->SetTargetForItems(this);
  // NewGUI port: Go() is asynchronous; the menu sends M_CLOSE_CONTEXT when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (BPopUpMenu::Go(std::move(menu), fListView->ConvertToScreen(position),
                     {.autoInvoke = true})) {
    fShowingPopUpMenu = true;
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
    : BPopUpMenu(name, false, false), fTarget(std::move(target)) {}

ScheduleContext::~ScheduleContext() {
  (void)fTarget.SendMessage(M_CLOSE_CONTEXT);
}
