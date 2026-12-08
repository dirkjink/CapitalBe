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
#include <capitalbe/transaction_view.hpp>

#include <ngui/Catalog.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MenuItem.h>
#include <ngui/ScrollBar.h>
#include <ngui/StringView.h>
#include <ngui/Window.h>
#include <ngui/gfx/Canvas.h>

#include <memory>
#include <vector>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <capitalbe/database.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_item.hpp>
#include <capitalbe/transaction_layout.hpp>

using namespace ngui;

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON, which NewGUI's public
// headers lack (its sources use the value of the "buttons" field, 2)
static constexpr int32 kSecondaryMouseButton = 2;

TransactionView::TransactionView()
    : BView("transactionview", BViewFlag::WillDraw | BViewFlag::FrameEvents) {
  InitTransactionItemLayout(this);

  auto listView = std::make_unique<TransactionList>();
  fListView = listView.get();
  fListView->SetSelectionMessage(
      std::make_unique<BMessage>(M_TRANSACTION_SELECTED));
  fListView->SetInvocationMessage(
      std::make_unique<BMessage>(M_TRANSACTION_INVOKED));
  auto scrollView = std::make_unique<BScrollView>(
      "scrollregister", std::move(listView), BViewFlags(), false, true);
  fScrollView = scrollView.get();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(0)
      .Add(std::move(scrollView));
}

TransactionView::~TransactionView() { fListView->MakeEmpty(); }

void TransactionView::AttachedToWindow() {
  SetViewColor(Parent()->ViewColor());
  fListView->SetTarget(this);
  SetNotifyTarget(this);

  // So the scrollbar initially starts with the proper steps
  BScrollBar* bar = fScrollView->ScrollBar(BOrientation::Vertical);

  float big, small;
  bar->GetSteps(&small, &big);
  big = static_cast<float>(
      static_cast<int32>(fScrollView->Frame().Height() * .9));
  bar->SetSteps(small, big);

  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    account->AddObserver(this);
  }
}

void TransactionView::DetachedFromWindow() {
  for (int32 i = 0; i < gDatabase.CountAccounts(); i++) {
    Account* account = gDatabase.AccountAt(i);
    account->RemoveObserver(this);
  }
}

void TransactionView::SetAccount(Account* acc, BMessage* msg) {
  // We accept NULL pointers because sometimes we're given them

  // NewGUI port: BListView::MakeEmpty() destroys the items
  fListView->MakeEmpty();

  if (!acc) {
    return;
  }

  std::vector<std::unique_ptr<BListItem>> itemlist;
  std::string command;
  command = _GenerateQueryCommand(static_cast<int32>(acc->GetID()), msg);

  CppSQLite3Query query =
      gDatabase.DBQuery(command.c_str(), "TransactionView::SetAccount");

  Locale locale = acc->GetLocale();

  uint32 currentid = 0, newid = 0;
  if (!query.eof()) {
    TransactionData data;

    currentid = static_cast<uint32>(query.getIntField(1));
    newid = static_cast<uint32>(query.getIntField(1));
    data.SetID(currentid);
    data.SetDate(query.getInt64Field(2));
    data.SetType(query.getStringField(3));
    data.SetPayee(query.getStringField(4));
    data.SetAccount(acc);

    Fixed f;
    f.SetPremultiplied(query.getInt64Field(5));
    data.AddCategory(query.getStringField(6), f, true);

    if (!query.fieldIsNull(7)) {
      data.SetMemoAt(data.CountCategories() - 1, query.getStringField(7));
    }

    std::string status = query.getStringField(8);
    if (ICompare(status, "Reconciled") == 0) {
      data.SetStatus(TRANS_RECONCILED);
    } else if (ICompare(status, "Cleared") == 0) {
      data.SetStatus(TRANS_CLEARED);
    } else {
      data.SetStatus(TRANS_OPEN);
    }

    query.nextRow();

    while (!query.eof()) {
      newid = static_cast<uint32>(query.getIntField(1));

      if (currentid != newid) {
        if (data.CountCategories() == 1) {
          data.SetMemo(data.MemoAt(0));
        }

        itemlist.push_back(std::make_unique<TransactionItem>(data));
        data.MakeEmpty();

        currentid = newid;
        newid = static_cast<uint32>(query.getIntField(1));
        data.SetID(currentid);
        data.SetDate(query.getInt64Field(2));
        data.SetType(query.getStringField(3));
        data.SetPayee(query.getStringField(4));
        data.SetAccount(acc);
      }

      f.SetPremultiplied(query.getInt64Field(5));
      data.AddCategory(query.getStringField(6), f, true);

      if (!query.fieldIsNull(7)) {
        data.SetMemoAt(data.CountCategories() - 1, query.getStringField(7));
      }

      status = query.getStringField(8);
      if (ICompare(status, "Reconciled") == 0) {
        data.SetStatus(TRANS_RECONCILED);
      } else if (ICompare(status, "Cleared") == 0) {
        data.SetStatus(TRANS_CLEARED);
      } else {
        data.SetStatus(TRANS_OPEN);
      }

      query.nextRow();
    }

    // Add the last transaction data to the item list
    if (data.CountCategories() == 1) {
      data.SetMemo(data.MemoAt(0));
    }

    itemlist.push_back(std::make_unique<TransactionItem>(data));
    fListView->AddList(std::move(itemlist));
  }

  if (fListView->CurrentSelection() < 0) {
    fListView->Select(fListView->CountItems() - 1);
    fListView->ScrollToSelection();
  }
}

TransactionItem* TransactionView::AddTransaction(const TransactionData& trans,
                                                 const int32& index) {
  int32 itemindex = 0;
  if (index < 0) {
    itemindex = _FindIndexForDate(trans.Date(), trans.Payee());
  } else {
    itemindex = index;
  }

  auto item = std::make_unique<TransactionItem>(trans);
  TransactionItem* transitem = item.get();
  fListView->AddItem(std::move(item), itemindex);
  return (TransactionItem*)transitem;
}

void TransactionView::DeleteTransaction(const int32& index) {
  // This is totally bizarre. If we remove the first TransactionItem from the
  // actual fListView, it removes *all* of the items. Does commenting out the
  // line create a memory leak? BDB doesn't report any leaks FWIW. That won't
  // work as a fix, though, because whenever a transaction is deleted anywhere
  // else, it causes a segfault. Grrr.... NewGUI port: RemoveItem() gives the
  // item back, dropping it destroys it
  fListView->RemoveItem(index);
}

void TransactionView::Draw(DrawContext& context) {
  // NewGUI port: Haiku's inclusive BRect(0, 0, width, 46) is the half-open
  // one with one more pixel in each direction
  gfx::Rect frame = Bounds();
  frame.y1 = frame.y0 + 47;
  context.canvas.StrokeRect(
      frame, gfx::Paint{.color = gfx::Color::FromRgba8(156, 156, 156)});
}

void TransactionView::EditTransaction() {
  int32 cs = fListView->CurrentSelection();
  fListView->InvalidateItem(cs);
}

void TransactionView::MessageReceived(BMessage* message) {
  if (DispatchNotification(message)) {
    return;
  }

  switch (message->what) {
    case M_TRANSACTION_SELECTED: {
      Account* acc = gDatabase.CurrentAccount();
      if (acc) {
        TransactionItem* titem =
            (TransactionItem*)fListView->ItemAt(fListView->CurrentSelection());
        if (titem) {
          acc->SetCurrentTransaction(titem->GetID());
        }
      }
      break;
    }
    case M_TRANSACTION_INVOKED: {
      (void)Window()->PostMessage(M_EDIT_TRANSACTION);
      break;
    }
    case M_FILTER: {
      SetAccount(gDatabase.CurrentAccount(), message);
      fListView->Invalidate();
      break;
    }
    default: {
      BView::MessageReceived(message);
      break;
    }
  }
}

void TransactionView::HandleNotify(const uint64& value, const BMessage* msg) {
  // NewGUI port: the notification arrives later, on this window's thread;
  // one that came while it watched it no more (during a mass edit) is
  // ignored, as Notifier::Notify() did before
  if (!IsWatching(value)) {
    return;
  }

  if (value & WATCH_MASS_EDIT) {
    if (IsWatching(WATCH_TRANSACTION)) {
      RemoveWatch(WATCH_ALL);
      AddWatch(WATCH_MASS_EDIT);
    } else {
      AddWatch(WATCH_ALL);

      // need to reset all transactions for the current account
      SetAccount(gDatabase.CurrentAccount());
    }
  }

  if (value & WATCH_TRANSACTION) {
    uint32 accountid = 0;
    if (auto id = msg->FindInt32("accountid"); id.has_value()) {
      accountid = static_cast<uint32>(*id);
    } else {
      return;
    }

    if (gDatabase.CurrentAccount() != NULL &&
        accountid == gDatabase.CurrentAccount()->GetID()) {
      // NewGUI port: the notifications carry the transaction's ID
      // instead of a pointer to its data, which is read here
      uint32 id = 0;
      if (auto found = msg->FindInt32("id"); found.has_value()) {
        id = static_cast<uint32>(*found);
      } else {
        return;
      }

      if (value & WATCH_CREATE) {
        TransactionData trans;
        if (!gDatabase.GetTransaction(id, accountid, trans)) {
          return;
        }

        // SetAccount() may have read it already since it was created
        int32 index = _FindItemForID(id);
        if (index >= 0) {
          ((TransactionItem*)fListView->ItemAt(index))->SetData(trans);
          fListView->InvalidateItem(index);
          return;
        }

        TransactionItem* item = AddTransaction(trans);
        fListView->Select(fListView->IndexOf(item));
        fListView->ScrollToSelection();
      } else if (value & WATCH_DELETE) {
        int32 index = _FindItemForID(id);
        if (index < 0) {
          return;
        }

        DeleteTransaction(index);
      } else if (value & WATCH_CHANGE) {
        TransactionData data;
        if (gDatabase.GetTransaction(id, accountid, data)) {
          int32 index = _FindItemForID(data.GetID());
          TransactionItem* item = (TransactionItem*)fListView->ItemAt(index);
          if (item) {
            item->SetData(data);
            fListView->InvalidateItem(index);
          }
        }
      }
        /*          else
                    if(value & WATCH_SELECT)
                    {
                        fListView->Select(index);
                        fListView->ScrollToSelection();
                    }
        */      }
  } else if (value & WATCH_ACCOUNT) {
    if (value & WATCH_REDRAW) {
      fListView->Invalidate();
    }

    if (msg == NULL || !msg->HasPointer("item")) {
      return;
    }
    Account* acc =
        static_cast<Account*>(const_cast<void*>(msg->GetPointer("item", NULL)));

    if (value & WATCH_SELECT) {
      SetAccount(gDatabase.CurrentAccount());
    } else if (value & WATCH_CREATE) {
      acc->AddObserver(this);
    } else if (value & (WATCH_CHANGE | WATCH_LOCALE)) {
      if (acc == gDatabase.CurrentAccount()) {
        fListView->Invalidate();
      }
    }
  } else if (value & (WATCH_CHANGE | WATCH_LOCALE)) {
    // this case handles updates to the default locale
    // when the default locale is updated
    if (msg != NULL) {
      const void* locale = msg->GetPointer("locale", NULL);
      if (locale == &gDefaultLocale) {
        fListView->Invalidate();
      }
    }
  }
}

void TransactionView::FrameResized(float /*width*/, float /*height*/) {
  BScrollBar* bar = fScrollView->ScrollBar(BOrientation::Vertical);

  float big, small;
  bar->GetSteps(&small, &big);
  big = static_cast<float>(
      static_cast<int32>(fScrollView->Frame().Height() * .9));
  bar->SetSteps(small, big);
}

bool TransactionView::SelectNext() {
  int32 index = fListView->CurrentSelection();
  if (index < 0 || index >= fListView->CountItems() - 1) {
    return false;
  }
  fListView->Select(index + 1);
  fListView->ScrollToSelection();
  return true;
}

bool TransactionView::SelectPrevious() {
  int32 index = fListView->CurrentSelection();
  if (index <= 0) {
    return false;
  }
  fListView->Select(index - 1);
  fListView->ScrollToSelection();
  return true;
}

bool TransactionView::SelectFirst() {
  if (fListView->CountItems() <= 0) {
    return false;
  }
  fListView->Select(0);
  fListView->ScrollToSelection();
  return true;
}

bool TransactionView::SelectLast() {
  if (fListView->CountItems() <= 0) {
    return false;
  }
  fListView->Select(fListView->CountItems() - 1);
  fListView->ScrollToSelection();
  return true;
}

int32 TransactionView::_FindItemForID(const uint32& id) {
  for (int32 i = 0; i < fListView->CountItems(); i++) {
    TransactionItem* item = (TransactionItem*)fListView->ItemAt(i);
    if (item->GetID() == id) {
      return i;
    }
  }
  return -1;
}

int32 TransactionView::_FindIndexForDate(const time_t& time,
                                         const char* payee) {
  // We need to find the appropriate index based on the date of
  // the transaction and insert it there
  int32 count = fListView->CountItems();

  if (count < 0) {
    return 0;
  }

  int32 i = 0;
  while (i < count) {
    TransactionItem* item = (TransactionItem*)fListView->ItemAt(i);

    if (time < item->GetDate() ||
        (time == item->GetDate() && strcmp(payee, item->GetPayee()) <= 0)) {
      return i;
    }

    i++;
  }
  return fListView->CountItems();
}

TransactionList::TransactionList()
    : BListView("TransactionList", BListViewType::SingleSelection,
                BViewFlag::WillDraw | BViewFlag::Navigable |
                    BViewFlag::FullUpdateOnResize),
      fShowingPopUpMenu(false) {}

TransactionList::~TransactionList() {}

void TransactionList::MessageReceived(BMessage* message) {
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

void TransactionList::MouseDown(gfx::Point position) {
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

  BListView::MouseDown(position);
}

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"

void TransactionList::_ShowPopUpMenu(gfx::Point position) {
  if (fShowingPopUpMenu || IsEmpty()) {
    return;
  }

  auto menu =
      std::make_unique<TransactionContext>("PopUpMenu", BMessenger(this));

  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Edit" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_EDIT_TRANSACTION), 'E'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as filter"),
      std::make_unique<BMessage>(M_USE_FOR_FILTER), 'U'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Use as new transaction"),
      std::make_unique<BMessage>(M_USE_TRANSACTION), 'N'));
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Schedule this transaction" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SCHEDULE_TRANSACTION)));
  menu->AddSeparatorItem();
  menu->AddItem(std::make_unique<BMenuItem>(
      B_TRANSLATE("Delete"), std::make_unique<BMessage>(M_DELETE_TRANSACTION)));

  menu->SetTargetForItems(Window());
  // NewGUI port: Go() is asynchronous; the menu sends M_CONTEXT_CLOSE when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (BPopUpMenu::Go(std::move(menu), ConvertToScreen(position),
                     {.autoInvoke = true})) {
    fShowingPopUpMenu = true;
  }
}

TransactionContext::TransactionContext(const char* name, BMessenger target)
    : BPopUpMenu(name, false, false), fTarget(std::move(target)) {}

TransactionContext::~TransactionContext() {
  (void)fTarget.SendMessage(M_CONTEXT_CLOSE);
}

void TransactionView::_CalculatePeriod(int32 period, time_t& start,
                                       time_t& end) {
  time_t now = time(NULL);
  struct tm tm_now = *localtime(&now);

  int year = tm_now.tm_year + 1900;  // tm_year is years since 1900
  int month = tm_now.tm_mon + 1;     // tm_mon is months since January [0-11]

  // Initialize start and end times
  struct tm tm_start = {};
  struct tm tm_end = {};

  switch (period) {
    case THIS_MONTH:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = month - 1;
      tm_start.tm_mday = 1;

      tm_end.tm_year = year - 1900;
      tm_end.tm_mon = month;
      tm_end.tm_mday = 1;
      break;

    case LAST_MONTH:
      if (month == 1) {
        tm_start.tm_year = year - 1900 - 1;
        tm_start.tm_mon = 11;
      } else {
        tm_start.tm_year = year - 1900;
        tm_start.tm_mon = month - 2;
      }
      tm_start.tm_mday = 1;

      tm_end = tm_start;
      tm_end.tm_mon += 1;
      break;

    case THIS_QUARTER:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = (month - 1) / 3 * 3;
      tm_start.tm_mday = 1;

      tm_end = tm_start;
      tm_end.tm_mon += 3;
      break;

    case LAST_QUARTER:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = ((month - 1) / 3 * 3) - 3;
      if (tm_start.tm_mon < 0) {
        tm_start.tm_mon += 12;
        tm_start.tm_year -= 1;
      }
      tm_start.tm_mday = 1;

      tm_end = tm_start;
      tm_end.tm_mon += 3;
      break;

    case THIS_YEAR:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = 0;
      tm_start.tm_mday = 1;

      tm_end.tm_year = year - 1900 + 1;
      tm_end.tm_mon = 0;
      tm_end.tm_mday = 1;
      break;

    case LAST_YEAR:
      tm_start.tm_year = year - 1900 - 1;
      tm_start.tm_mon = 0;
      tm_start.tm_mday = 1;

      tm_end.tm_year = year - 1900;
      tm_end.tm_mon = 0;
      tm_end.tm_mday = 1;
      break;

    default:
      // ALL_TRANSACTIONS: the caller asks for a period only when it
      // filters by one
      break;
  }

  start = mktime(&tm_start);
  end = mktime(&tm_end);
}

std::string TransactionView::_GenerateQueryCommand(int32 accountID,
                                                   BMessage* message) {
  std::string command;
  if (message == NULL) {  // return default query
    command += "SELECT * FROM account_" + std::to_string(accountID) +
               " ORDER BY date,payee";
    return command;
  } else {  // generate filtering query based on message content
    std::string payee, category, memo, amount;
    CppSQLite3Buffer sqlBuf;
    bool hasConditions = false;

    command += "SELECT * FROM account_" + std::to_string(accountID);

    payee = message->GetString("payee", "");
    if (payee.length() > 0) {
      payee = "%" + payee + "%";
      sqlBuf.format("%Q", payee.c_str());  // Make sure the string is escaped
      command += std::string(" WHERE LOWER(payee) LIKE LOWER(") +
                 (const char*)sqlBuf + ")";
      hasConditions = true;
    }

    category = message->GetString("category", "");
    if (category.length() > 0) {
      command += (!hasConditions ? " WHERE " : " AND ");
      category = "%" + category + "%";
      sqlBuf.format("%Q", category.c_str());  // Make sure the string is escaped
      command += std::string(" LOWER(category) LIKE LOWER(") +
                 (const char*)sqlBuf + ")";
      hasConditions = true;
    }

    memo = message->GetString("memo", "");
    if (memo.length() > 0) {
      command += (!hasConditions ? " WHERE " : " AND ");
      memo = "%" + memo + "%";
      sqlBuf.format("%Q", memo.c_str());  // Make sure the string is escaped
      command +=
          std::string(" LOWER(memo) LIKE LOWER(") + (const char*)sqlBuf + ")";
      hasConditions = true;
    }

    amount = message->GetString("amount", "");
    if (amount.length() > 0) {
      Fixed convertedAmount;  // To match how numbers are stored in DB
      gCurrentLocale.StringToCurrency(amount.c_str(), convertedAmount);
      command += (!hasConditions ? " WHERE " : " AND ");
      std::string compSymbol = "<=";
      int32 moreless = message->GetInt32("moreless", 0);
      if (moreless != 0) {
        compSymbol = moreless == 1 ? "=" : ">=";
      }

      command += "ABS(amount) " + compSymbol + " ABS(" +
                 std::to_string(convertedAmount.AsFixed()) + ")";
      hasConditions = true;
    }

    int32 period = message->GetInt32("period", 0);
    if (period != 0) {
      time_t periodStart, periodEnd;
      // Calculate start and end timestamp for period
      _CalculatePeriod(period, periodStart, periodEnd);

      command += (!hasConditions ? " WHERE " : " AND ");

      command += "date > " + std::to_string(periodStart) + " AND date < " +
                 std::to_string(periodEnd);
      hasConditions = true;
    }

    command += " ORDER BY date, payee;";
  }

  return command;
}
