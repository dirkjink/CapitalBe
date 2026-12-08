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
#include <ngui/AppDefs.h>
#include <ngui/Box.h>
#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/MessageFilter.h>
#include <ngui/Messenger.h>
#include <ngui/SeparatorView.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/Window.h>
#include <capitalbe/split_view.hpp>

#include <string>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/payee_box.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/split_item.hpp>
#include <capitalbe/split_view_filter.hpp>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SplitView"

// NewGUI port: Haiku's BStringView drew in its high color, which the split
// total set to the failure color when the splits don't add up. NewGUI's
// BStringView has no text color, so this one draws its text itself.
class SplitTotalView : public BStringView {
 public:
  SplitTotalView(const char* name, const char* text)
      : BStringView(name, text), fColor(ui_color(BColorWhich::PanelText)) {}

  void SetHighColor(const gfx::Color& color) {
    fColor = color;
    Invalidate();
  }

  void Draw(DrawContext& context) override {
    Look().DrawLabel(
        context, Text(), Bounds(), ui_color(BColorWhich::PanelBackground), {},
        BAlignment{BHorizontalAlignment::Left, BVerticalAlignment::Middle},
        &fColor);
  }

 private:
  gfx::Color fColor;
};

SplitView::SplitView(const char* name, const TransactionData& trans,
                     const BViewFlags& flags)
    : BView(name, flags | BViewFlag::FrameEvents),
      Observer(WATCH_SELECT | WATCH_TRANSACTION | WATCH_ACCOUNT),
      fKeyFilter(NULL) {
  fTransaction = trans;

  fStartExpanded = false;

  // Date
  auto dateLabel = std::make_unique<BStringView>(
      "datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  dateLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto date = std::make_unique<DateBox>(
      "dateentry", "", "text", std::make_unique<BMessage>(M_DATE_CHANGED));
  fDate = date.get();
  fDate->SetDate(trans.Date());
  std::string tempstr;
  gDefaultLocale.DateToString(fTransaction.Date(), tempstr);
  fDate->SetText(tempstr);

  auto calendarButton = std::make_unique<CalendarButton>(fDate);

  // Payee
  auto payeeLabel = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payeeLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto payee =
      std::make_unique<PayeeBox>("payeeentry", "", fTransaction.Payee(),
                                 std::make_unique<BMessage>(M_PAYEE_CHANGED));
  fPayee = payee.get();
  fPayee->SetExplicitMinSize(
      gfx::Size{StringWidth("QuiteLongPayeesName"), kSizeUnset});

  // Amount
  auto amountLabel = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amountLabel->SetExplicitSize(
      gfx::Size{StringWidth("$10,000,000,000.00"), kSizeUnset});

  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", nullptr, std::make_unique<BMessage>(M_AMOUNT_CHANGED));
  fAmount = amount.get();
  gCurrentLocale.CurrencyToString((fTransaction.Amount() < 0)
                                      ? fTransaction.Amount().InvertAsCopy()
                                      : fTransaction.Amount(),
                                  tempstr);
  fAmount->SetText(tempstr);

  // Category
  auto categoryLabel = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  categoryLabel->SetExplicitSize(
      gfx::Size{StringWidth("aVeryLongCategoryName"), kSizeUnset});

  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", fTransaction.NameAt(0),
      std::make_unique<BMessage>(M_CATEGORY_CHANGED));
  fCategory = category.get();
  fCategory->SetType(fTransaction.Type().Type());
  auto categoryButton = std::make_unique<CategoryButton>(fCategory);
  fCategoryButton = categoryButton.get();

  // Memo
  auto memoLabel = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memoLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto memo =
      std::make_unique<NavTextBox>("memoentry", "", fTransaction.Memo(),
                                   std::make_unique<BMessage>(M_MEMO_CHANGED));
  fMemo = memo.get();

  // Controls
  auto split = std::make_unique<BCheckBox>(
      "expander", B_TRANSLATE("Show split"),
      std::make_unique<BMessage>(M_EXPANDER_CHANGED), BViewFlag::WillDraw);
  fSplit = split.get();
  fSplit->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto helpButton = std::make_unique<HelpButton>("start.html", "#transaction");

  // SplitContainer
  auto splitContainer =
      std::make_unique<BView>("splitcontainer", BViewFlag::WillDraw);
  fSplitContainer = splitContainer.get();
  fSplitContainer->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  fSplitContainer->Hide();

  auto addSplit =
      std::make_unique<BButton>("addsplit", B_TRANSLATE("Add item"),
                                std::make_unique<BMessage>(M_ADD_SPLIT));
  fAddSplit = addSplit.get();
  auto removeSplit =
      std::make_unique<BButton>("removesplit", B_TRANSLATE("Remove item"),
                                std::make_unique<BMessage>(M_REMOVE_SPLIT));
  fRemoveSplit = removeSplit.get();

  std::string totalLabel(B_TRANSLATE("Total:"));
  std::string tempTotal;
  gCurrentLocale.CurrencyToString(
      fTransaction.Amount().AbsoluteValue().AsFloat(), tempTotal);
  totalLabel += " " + tempTotal;

  auto splitTotal =
      std::make_unique<SplitTotalView>("splittotal", totalLabel.c_str());
  fSplitTotal = splitTotal.get();
  fSplitTotal->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto enter = std::make_unique<BButton>(
      "enterbutton", B_TRANSLATE("Enter"),
      std::make_unique<BMessage>(M_ENTER_TRANSACTION));
  fEnter = enter.get();

#ifndef ENTER_NAVIGATION
  fEnter->MakeDefault(true);
#endif

  // Split category
  auto splitCategoryLabel = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  splitCategoryLabel->SetExplicitSize(
      gfx::Size{StringWidth("aVeryLongCategoryName"), kSizeUnset});
  auto splitCategory = std::make_unique<CategoryBox>(
      "splitcategory", "", fTransaction.NameAt(0), nullptr);
  fSplitCategory = splitCategory.get();
  // fSplitCategory = new BTextControl("splitcategory", NULL, NULL, NULL,
  // B_WILL_DRAW);
  auto splitCategoryButton = std::make_unique<CategoryButton>(fSplitCategory);

  // Split amount
  auto splitAmountLabel = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  splitAmountLabel->SetExplicitSize(
      gfx::Size{StringWidth("$10,000,000,000.00"), kSizeUnset});
  auto splitAmount =
      std::make_unique<BTextControl>("splitamount", "", "", nullptr);
  fSplitAmount = splitAmount.get();

  // Split memo
  auto splitMemoLabel = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  splitMemoLabel->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});
  auto splitMemo = std::make_unique<BTextControl>("splitmemo", "", "", nullptr);
  fSplitMemo = splitMemo.get();

  // Split list
  auto splitItems = std::make_unique<BListView>("splititems");
  fSplitItems = splitItems.get();
  fSplitItems->SetSelectionMessage(std::make_unique<BMessage>(M_SELECT_SPLIT));
  auto splitScroller = std::make_unique<BScrollView>(
      "split scroller", std::move(splitItems), BViewFlags(), false, true);
  fSplitScroller = splitScroller.get();
  fSplitScroller->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  // NewGUI port: the key filter is made when the view comes into a window
  // (AttachedToWindow()), which then owns it

  fCurrentDate = fTransaction.Date();

  Locale locale = fTransaction.GetAccount()->GetLocale();

  int32 count = fTransaction.CountCategories();
  for (int32 i = 0; i < count; i++) {
    auto item = std::make_unique<SplitItem>();
    item->SetCategory(fTransaction.NameAt(i));
    item->SetAmount(fTransaction.AmountAt(i));
    item->SetMemo(fTransaction.MemoAt(i));

    fSplitItems->AddItem(std::move(item));
  }

  if (fTransaction.CountCategories() > 1 ||
      strcmp(fTransaction.NameAt(0),
             B_TRANSLATE_ALL("Split", "CommonTerms",
                             "The noun 'split', as in 'a split-category'")) ==
          0) {
    fCategory->SetText(B_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    fStartExpanded = true;
  }

  auto calendarWidget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendarWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date))
      .Add(std::move(calendarButton));

  auto categoryWidget =
      std::make_unique<BView>("categorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(categoryWidget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(category))
      .Add(std::move(categoryButton));

  auto splitCategoryWidget =
      std::make_unique<BView>("splitcategorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(splitCategoryWidget.get(), BOrientation::Horizontal,
                          -2)
      .Add(std::move(splitCategory))
      .Add(std::move(splitCategoryButton));

  BLayoutBuilder::Group<>(fSplitContainer, BOrientation::Vertical, 0)
      .SetInsets(0)
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddStrut(kUseSmallSpacing)
      .AddGrid(1.0f, 0.0f)
      .Add(std::move(addSplit), 0, 0)
      .Add(std::move(removeSplit), 1, 0)
      .AddGlue(2, 0)
      .Add(std::move(splitTotal), 3, 0)
      .AddGlue(4, 0)
      .End()
      .AddStrut(kUseSmallSpacing)
      .AddGrid(1.0f, 0.0f)
      .SetColumnWeight(2, 2.0f)
      .Add(std::move(splitCategoryLabel), 0, 0)
      .Add(std::move(splitCategoryWidget), 0, 1)
      .Add(std::move(splitAmountLabel), 1, 0)
      .Add(std::move(splitAmount), 1, 1)
      .Add(std::move(splitMemoLabel), 2, 0)
      .Add(std::move(splitMemo), 2, 1)
      .End()
      .Add(std::move(splitScroller));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseWindowSpacing)
      .AddGrid(1.0f, 0.0f)
      // .SetColumnWeight(1, 0.5f)
      .SetColumnWeight(2, 2.0f)
      .SetColumnWeight(3, 1.0f)
      .Add(std::move(dateLabel), 0, 0)
      .Add(std::move(calendarWidget), 0, 1)
      .Add(std::move(payeeLabel), 1, 0)
      .Add(std::move(payee), 1, 1)
      .Add(std::move(amountLabel), 2, 0)
      .Add(std::move(amount), 2, 1)
      .Add(std::move(categoryLabel), 0, 2)
      .Add(std::move(categoryWidget), 0, 3)
      .Add(std::move(memoLabel), 1, 2, 2)
      .Add(std::move(memo), 1, 3, 2)
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(split))
      .AddGlue()
      .Add(std::move(helpButton))
      .Add(std::move(enter))
      .End()
      .AddGroup(BOrientation::Vertical, 0.0f)
      .Add(std::move(splitContainer))
      .End();
}

SplitView::~SplitView() {}

void SplitView::AttachedToWindow() {
  SetViewUIColor(BColorWhich::PanelBackground);
  fKeyFilter = static_cast<SplitViewFilter*>(
      Window()->AddCommonFilter(std::make_unique<SplitViewFilter>(this)));
  fMessenger = BMessenger(this);
  SetNotifyTarget(this);

  fEnter->SetTarget(this);
  fSplit->SetTarget(this);
  fAddSplit->SetTarget(this);
  fRemoveSplit->SetTarget(this);
  fSplitItems->SetTarget(this);
}

void SplitView::AllAttached() {
  BView::AllAttached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // AttachedToWindow(), and the focus once all views are in the window
  // (Haiku: in AttachedToWindow())
  fDate->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fPayee->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fAmount->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fCategory->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));
  fMemo->GetFilter()->SetMessenger(std::make_unique<BMessenger>(this));

  fDate->MakeFocus(true);

  if (fStartExpanded) {
    //  fSplit->Invoke();
    ToggleSplit();
    fSplitCategory->MakeFocus(true);
  }

  if (fSplitItems->CountItems() > 0) {
    fSplitItems->Select(0);
  }
}

void SplitView::DetachedFromWindow() {
  // the window gives the filter back, which destroys it
  (void)Window()->RemoveCommonFilter(fKeyFilter);
  fKeyFilter = NULL;
}

void SplitView::MessageReceived(BMessage* msg) {
  if (DispatchNotification(msg)) {
    return;
  }

  int32 start;
  std::string string;
  switch (msg->what) {
    case M_EXPANDER_CHANGED: {
      ToggleSplit();
      break;
    }
    case M_PAYEE_AUTOCOMPLETE: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      fPayee->SetText(string);
      fPayee->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }
    case M_CATEGORY_AUTOCOMPLETE: {
      start = msg->GetInt32("start", 0);
      string = msg->GetString("string", "");
      if (fSplitContainer->IsHidden()) {
        fCategory->SetText(string);
        fCategory->TextView()->Select(start,
                                      static_cast<int32>(string.length()));
      } else {
        fSplitCategory->SetText(string);
        fSplitCategory->TextView()->Select(start,
                                           static_cast<int32>(string.length()));
      }
      break;
    }
    case M_ENTER_TRANSACTION: {
      // The text filter sends this message whenever the user hits Enter
      // from the Memo field. The SplitView instance should do whatever is
      // needed to post the transaction into the register
      if (!fDate->Validate()) {
        break;
      }

      if (!fPayee->Validate()) {
        break;
      }

      if (!fAmount->Validate()) {
        break;
      }

      if (fSplitContainer->IsHidden()) {
        // NewGUI port: CategoryBox::Validate() may have to ask for the
        // type; then it sends this message again once the user answered
        if (!fCategory->Validate(
                std::make_unique<BMessage>(M_ENTER_TRANSACTION))) {
          break;
        }
      } else {
        if (!_ValidateSplitItems()) {
          break;
        }
      }
      Account* account = fTransaction.GetAccount();
      if (!account) {
        ShowBug("NULL transaction account in SplitView::M_ENTER_TRANSACTION");
      }

      std::unique_ptr<Category> cat = _MakeCategory();
      fTransaction.Set(
          account, std::string(fDate->Text()).c_str(),
          fCategory->GetType().c_str(), std::string(fPayee->Text()).c_str(),
          std::string(fAmount->Text()).c_str(), NULL,
          std::string(fMemo->Text()).c_str(), fTransaction.Status());
      fTransaction.SetCategory(*cat);

      try {
        gDatabase.RemoveTransaction(fTransaction.GetID());

        // This adds the transaction data without generating a new transaction
        // id
        gDatabase.AddTransaction(fTransaction, false);
      } catch (CppSQLite3Exception& e) {
        ShowBug(e.errorMessage());
      }
      (void)Window()->PostMessage(kQuitRequested);
      break;
    }
    case M_PREVIOUS_FIELD: {
      if (fDate->TextView()->IsFocus()) {
        if (fDate->Validate()) {
          fEnter->MakeFocus(true);
        }
      } else if (fPayee->TextView()->IsFocus()) {
        if (fPayee->Validate()) {
          fDate->MakeFocus(true);
        }
      } else if (fAmount->TextView()->IsFocus()) {
        if (fAmount->Validate()) {
          fPayee->MakeFocus(true);
        }
      } else if (fCategory->TextView()->IsFocus()) {
        // NewGUI port: sent again once the user chose the type
        if (fCategory->Validate(std::make_unique<BMessage>(M_PREVIOUS_FIELD))) {
          fAmount->MakeFocus(true);
        }
      } else if (fMemo->TextView()->IsFocus()) {
        if (fSplitContainer->IsHidden()) {
          fCategory->MakeFocus(true);
        } else {
          fAmount->MakeFocus(true);
        }
      } else if (fSplit->IsFocus()) {
        fMemo->MakeFocus(true);
      } else if (fAddSplit->IsFocus()) {
        fSplit->MakeFocus(true);
      } else if (fRemoveSplit->IsFocus()) {
        fAddSplit->MakeFocus(true);
      } else if (fSplitCategory->TextView()->IsFocus()) {
        fRemoveSplit->MakeFocus(true);
      } else if (fSplitAmount->TextView()->IsFocus()) {
        if (_ValidateSplitAmountField()) {
          fSplitCategory->MakeFocus(true);
        }
      } else if (fSplitMemo->TextView()->IsFocus()) {
        fSplitAmount->MakeFocus(true);
      } else if (fSplitScroller->IsFocus()) {
        fSplitMemo->MakeFocus();
      } else if (fEnter->IsFocus()) {
        if (fSplitContainer->IsHidden()) {
          fSplit->MakeFocus(true);
        } else {
          fSplitItems->MakeFocus(true);
        }
      } else {
        // We should *never* be here
        ShowBug("M_PREVIOUS_FIELD received for unrecognized view");
      }
      break;
    }
    case M_NEXT_FIELD: {
      // This message is received from the text filter in order to
      // use the Enter key to change from one entry field to another
      if (fDate->TextView()->IsFocus()) {
        if (fDate->Validate()) {
          fPayee->MakeFocus(true);
        }
      } else if (fPayee->TextView()->IsFocus()) {
        if (fPayee->Validate()) {
          fAmount->MakeFocus(true);
        }
      } else if (fAmount->TextView()->IsFocus()) {
        if (fAmount->Validate()) {
          if (fSplitContainer->IsHidden()) {
            fCategory->MakeFocus(true);
          } else {
            fMemo->MakeFocus(true);
          }
        }
      } else if (fCategory->TextView()->IsFocus()) {
        // NewGUI port: sent again once the user chose the type
        if (fCategory->Validate(std::make_unique<BMessage>(M_NEXT_FIELD))) {
          fMemo->MakeFocus(true);
        }
      } else if (fMemo->TextView()->IsFocus()) {
        fSplit->MakeFocus(true);
      } else if (fSplit->IsFocus()) {
        if (fSplitContainer->IsHidden()) {
          fEnter->MakeFocus(true);
        } else {
          fAddSplit->MakeFocus(true);
        }
      } else if (fAddSplit->IsFocus()) {
        fRemoveSplit->MakeFocus(true);
      } else if (fRemoveSplit->IsFocus()) {
        fSplitCategory->MakeFocus(true);
      } else if (fSplitCategory->TextView()->IsFocus()) {
        fSplitAmount->MakeFocus(true);
      } else if (fSplitAmount->TextView()->IsFocus()) {
        if (_ValidateSplitAmountField()) {
          fSplitMemo->MakeFocus(true);
        }
      } else if (fSplitMemo->TextView()->IsFocus()) {
        fSplitItems->MakeFocus(true);
      } else if (fSplitItems->IsFocus()) {
        fEnter->MakeFocus(true);
      } else if (fEnter->IsFocus()) {
        fDate->MakeFocus(true);
      } else {
        // We should *never* be here
        ShowBug("M_NEXT_FIELD received for unrecognized view");
      }
      break;
    }
    case M_ADD_SPLIT: {
      if (fSplitContainer->IsHidden()) {
        ToggleSplit();
      }

      auto newItem = std::make_unique<SplitItem>();
      SplitItem* item = newItem.get();
      item->SetCategory(B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
      item->SetAmount(fTransaction.Amount().AbsoluteValue() -
                      _CalculateTotal().AbsoluteValue());
      fSplitItems->AddItem(std::move(newItem));
      fSplitItems->Select(fSplitItems->IndexOf(item));
      fSplitCategory->MakeFocus(true);
      fSplitCategory->TextView()->SelectAll();
      (void)fMessenger.SendMessage(M_SPLIT_AMOUNT_CHANGED);
      break;
    }
    case M_REMOVE_SPLIT: {
      if (fSplitContainer->IsHidden()) {
        break;
      }

      int32 selection = fSplitItems->CurrentSelection();
      if (selection < 0) {
        break;
      }

      int32 newselection;
      if (fSplitItems->CountItems() == 1) {
        newselection = -1;
      } else {
        newselection = (selection == 0) ? 0 : selection - 1;
      }

      // NewGUI port: RemoveItem() gives the item back, dropping it destroys it
      fSplitItems->RemoveItem(selection);
      fSplitItems->Select(newselection);
      fSplitCategory->TextView()->SelectAll();

      (void)fMessenger.SendMessage(M_SPLIT_AMOUNT_CHANGED);
      break;
    }
    case M_SELECT_SPLIT: {
      int32 selection = fSplitItems->CurrentSelection();
      if (selection < 0) {
        break;
      }

      SplitItem* item = (SplitItem*)fSplitItems->ItemAt(selection);
      fSplitCategory->SetText(item->GetCategory());

      std::string amount;
      gCurrentLocale.CurrencyToString(item->GetAmount().AbsoluteValue(),
                                      amount);
      fSplitAmount->SetText(amount);

      fSplitMemo->SetText(item->GetMemo());
      fSplitCategory->TextView()->SelectAll();
      break;
    }
    case M_EDIT_KEY: {
      // we receive this message when the user uses an editing key, such as
      // backspace or delete. The reason we do this is to allow the textbox
      // filter to let the editing key pass through and still save the changes
      // to disk
      if (auto command = msg->FindInt32("command"); command.has_value()) {
        (void)fMessenger.SendMessage(static_cast<uint32>(*command));
      }
      break;
    }
    // These shouldn't even be necessary, but I guess for performance
    // reasons, BTextControls don't send update messages with every keystroke,
    // which, unfortunately, is what we want.
    case M_SPLIT_CATEGORY_CHANGED: {
      int32 selection = fSplitItems->CurrentSelection();
      SplitItem* splititem = (SplitItem*)fSplitItems->ItemAt(selection);
      if (!splititem) {
        break;
      }

      const std::string categoryText(fSplitCategory->Text());
      splititem->SetCategory(categoryText.c_str());
      fSplitItems->InvalidateItem(selection);

      if (categoryText.empty()) {
        fTransaction.SetNameAt(
            selection, B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
      } else {
        fTransaction.SetNameAt(selection, categoryText.c_str());
      }
      break;
    }
    case M_SPLIT_AMOUNT_CHANGED: {
      int32 selection = fSplitItems->CurrentSelection();
      SplitItem* splititem = (SplitItem*)fSplitItems->ItemAt(selection);
      if (!splititem) {
        // Reset fSplitTotal if last split item is removed
        std::string totalLabel(B_TRANSLATE("Total:"));
        std::string tempTotal;
        gCurrentLocale.CurrencyToString(
            fTransaction.Amount().AbsoluteValue().AsFloat(), tempTotal);
        totalLabel += " " + tempTotal;
        fSplitTotal->SetHighColor(ui_color(BColorWhich::PanelText));
        fSplitTotal->SetText(totalLabel);
        fSplitAmount->SetText(tempTotal);
        fMemo->SetText(fSplitMemo->Text());
        fCategory->SetText(fSplitCategory->Text());
        break;
      }

      Fixed fixed;
      if (gCurrentLocale.StringToCurrency(
              std::string(fSplitAmount->Text()).c_str(), fixed) != B_OK) {
        break;
      }

      splititem->SetAmount(fixed);
      fSplitItems->InvalidateItem(selection);

      fTransaction.SetAmountAt(selection, fixed);

      std::string totalLabel(B_TRANSLATE("Total:"));
      std::string tempTotal;
      Fixed totalFixed(_CalculateTotal().AbsoluteValue());
      gCurrentLocale.CurrencyToString(totalFixed, tempTotal);
      totalLabel += " " + tempTotal;
      fSplitTotal->SetText(totalLabel);

      // Color total if the splits don't add up to the transaction amount
      gfx::Color totalColor =
          (totalFixed == fTransaction.Amount().AbsoluteValue())
              ? ui_color(BColorWhich::PanelText)
              : FailureColor();
      fSplitTotal->SetHighColor(totalColor);
      break;
    }
    case M_SPLIT_MEMO_CHANGED: {
      int32 selection = fSplitItems->CurrentSelection();
      SplitItem* splititem = (SplitItem*)fSplitItems->ItemAt(selection);
      if (!splititem) {
        break;
      }

      const std::string memoText(fSplitMemo->Text());
      splititem->SetMemo(memoText.c_str());
      fSplitItems->InvalidateItem(selection);

      fTransaction.SetMemoAt(selection, memoText.c_str());
      break;
    }
    case M_NEXT_SPLIT: {
      if (fSplitContainer->IsHidden()) {
        break;
      }

      int32 selection = fSplitItems->CurrentSelection();
      if (selection == fSplitItems->CountItems() - 1 || selection < 0) {
        break;
      }

      fSplitItems->Select(selection + 1);
      break;
    }
    case M_PREVIOUS_SPLIT: {
      if (fSplitContainer->IsHidden()) {
        break;
      }

      int32 selection = fSplitItems->CurrentSelection();
      if (selection < 1) {
        break;
      }

      fSplitItems->Select(selection - 1);
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void SplitView::SetFields(const char* date, const char* /*type*/,
                          const char* payee, const char* amount,
                          const char* category, const char* memo) {
  fDate->SetText(date);
  fPayee->SetText(payee);
  fAmount->SetText(amount);
  fCategory->SetText(category);
  fMemo->SetText(memo);
}

void SplitView::HandleNotify(const uint64& value, const BMessage* msg) {
  if (value & WATCH_SELECT) {
    if (value & WATCH_ACCOUNT) {
      MakeEmpty();
    } else if (value & WATCH_TRANSACTION) {
      // NewGUI port: the notification carries the transaction's ID
      // instead of a pointer to its data
      TransactionData trans;
      if (auto id = msg->FindInt32("id");
          id.has_value() &&
          gDatabase.GetTransaction(static_cast<uint32>(*id), trans)) {
        fCurrentDate = trans.Date();
      }
    }
  }
}

void SplitView::MakeEmpty() {
  fDate->SetText("");
  fPayee->SetText("");
  fAmount->SetText("");
  fCategory->SetText("");
  fMemo->SetText("");
}

void SplitView::MakeFocus(bool value) { fDate->MakeFocus(value); }

void SplitView::FrameResized(float /*width*/, float /*height*/) {}

bool SplitView::_ValidateSplitAmountField() {
  if (fSplitAmount->Text().empty()) {
    fSplitAmount->SetText("0");
  }

  Fixed amount;
  if (gCurrentLocale.StringToCurrency(std::string(fSplitAmount->Text()).c_str(),
                                      amount) != B_OK) {
    ShowAlert(B_TRANSLATE_CONTEXT("CapitalBe didn't understand the amount",
                                  "TextInput"),
              B_TRANSLATE_CONTEXT(
                  "There may be a typo or the wrong kind of currency symbol "
                  "for this account.",
                  "TextInput"));
    fSplitAmount->MakeFocus(true);
    return false;
  } else {
    std::string string;
    gCurrentLocale.CurrencyToString(amount, string);
    fSplitAmount->SetText(string);
  }

  return true;
}

bool SplitView::_ValidateSplitItems() {
  if (fSplitItems->CountItems() == 0) {
    return true;
  }

  Fixed total;
  for (int32 i = 0; i < fSplitItems->CountItems(); i++) {
    SplitItem* item = (SplitItem*)fSplitItems->ItemAt(i);
    total += item->GetAmount().AbsoluteValue();
  }

  Fixed amount;
  if (gCurrentLocale.StringToCurrency(std::string(fAmount->Text()).c_str(),
                                      amount) != B_OK) {
    fAmount->MakeFocus(true);
    ShowAlert(B_TRANSLATE_CONTEXT("CapitalBe didn't understand the amount",
                                  "TextInput"),
              B_TRANSLATE_CONTEXT(
                  "There may be a typo or the wrong kind of currency symbol "
                  "for this account.",
                  "TextInput"));

    return false;
  }

  if (total != amount.AbsoluteValue()) {
    std::string errormsg, totalstr;
    gCurrentLocale.CurrencyToString(total, totalstr);

    errormsg = B_TRANSLATE(
        "When the split items are added together, they need to add up "
        "to %%ENTERED_AMOUNT%%. Currently, they add up to %%TOTAL_AMOUNT%%");
    // NewGUI port: ReplaceAll() for BString::ReplaceFirst(); each occurs once
    ReplaceAll(errormsg, "%%ENTERED_AMOUNT%%", fAmount->Text());
    ReplaceAll(errormsg, "%%TOTAL_AMOUNT%%", totalstr);

    ShowAlert(B_TRANSLATE("The split total must match the amount box"),
              errormsg.c_str());
    fSplitAmount->MakeFocus(true);
    return false;
  }
  return true;
}

bool SplitView::_ValidateAllFields() {
  std::string date;
  if (fDate->Text().empty()) {
    gDefaultLocale.DateToString(fCurrentDate, date);
    fDate->SetText(date);
  } else if (!fDate->Validate()) {
    return false;
  }

  if (!fPayee->Validate()) {
    return false;
  }

  if (fSplitContainer->IsHidden()) {
    if (!fCategory->Validate()) {
      return false;
    }
  }

  if (!fAmount->Validate()) {
    return false;
  }

  if (!(_ValidateSplitItems())) {
    return false;
  }

  return true;
}

void SplitView::ToggleSplit() {
  if (fSplitContainer->IsHidden()) {
    fSplit->SetValue(kControlOn);

    fSplitContainer->Show();
    fCategory->SetEnabled(false);
    fCategory->SetText(B_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    fCategoryButton->SetEnabled(false);
    fAmount->SetEnabled(false);
    fMemo->SetEnabled(false);
    if (fCategory->TextView()->IsFocus()) {
      fMemo->MakeFocus();
    }
  } else {
    fSplit->SetValue(kControlOff);

    fSplitContainer->Hide();
    Window()->ResizeToPreferred();

    fCategory->SetEnabled(true);
    fCategory->SetText(fTransaction.NameAt(0));
    fCategoryButton->SetEnabled(true);
    fAmount->SetEnabled(true);
    fMemo->SetEnabled(true);
  }
}

std::unique_ptr<Category> SplitView::_MakeCategory() {
  // This makes a category object from the existing data
  auto cat = std::make_unique<Category>();
  Locale locale = fTransaction.GetAccount()->GetLocale();
  if (fSplitContainer->IsHidden() || fSplitItems->CountItems() <= 1) {
    const std::string categoryText(fCategory->Text());
    if (!categoryText.empty() && !fAmount->Text().empty()) {
      Fixed amt;
      if (locale.StringToCurrency(std::string(fAmount->Text()).c_str(), amt) ==
          B_OK) {
        std::string typestr(fCategory->GetType());
        if (CountChars(typestr) < 1 ||
            (ICompare(typestr, "dep") != 0 && amt.IsPositive())) {
          amt.Invert();
        }

        cat->AddItem(categoryText.c_str(), amt);
      }
    }
    return cat;
  }

  for (int32 i = 0; i < fSplitItems->CountItems(); i++) {
    SplitItem* item = (SplitItem*)fSplitItems->ItemAt(i);
    if (!item || strlen(item->GetCategory()) < 1 ||
        item->GetAmount().IsZero()) {
      continue;
    }

    Fixed fixed = item->GetAmount();

    std::string typestr(fCategory->GetType());
    if (CountChars(typestr) < 1 ||
        (ICompare(typestr, "dep") != 0 && fixed.IsPositive())) {
      fixed.Invert();
    }

    cat->AddItem(item->GetCategory(), fixed, item->GetMemo());
  }

  return cat;
}

Fixed SplitView::_CalculateTotal() {
  Fixed total;

  for (int32 i = 0; i < fSplitItems->CountItems(); i++) {
    SplitItem* item = (SplitItem*)fSplitItems->ItemAt(i);
    total += item->GetAmount().AbsoluteValue();
  }

  return total;
}
