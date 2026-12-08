/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia
 */
#include <capitalbe/category_window.hpp>

#include <ngui/AppDefs.h>
#include <ngui/Button.h>
#include <ngui/Catalog.h>
#include <ngui/ControlLook.h>
#include <ngui/Font.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/LayoutBuilder.h>
#include <ngui/Looper.h>
#include <ngui/Message.h>
#include <ngui/Messenger.h>
#include <ngui/OutlineListView.h>
#include <ngui/Palette.h>
#include <ngui/RadioButton.h>
#include <ngui/ScrollView.h>
#include <ngui/SpaceLayoutItem.h>
#include <ngui/StringItem.h>
#include <ngui/StringView.h>
#include <ngui/TextView.h>
#include <ngui/View.h>
#include <ngui/gfx/Canvas.h>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CategoryWindow"

using namespace ngui;

enum {
  M_SHOW_ADD_WINDOW = 'shaw',
  M_SHOW_REMOVE_WINDOW,
  M_SHOW_EDIT_WINDOW,
  M_EDIT_CATEGORY,
  M_ADD_CATEGORY,
  M_REMOVE_CATEGORY,
  M_NAME_CHANGED,
  M_SELECT_ITEM
};

class CategoryItem : public BStringItem {
 public:
  CategoryItem(const std::string& name);
  void DrawItem(BView* owner, DrawContext& context, gfx::Rect frame,
                const gfx::Color& textColor, bool complete = false) override;
};

class CategoryView : public BView {
 public:
  CategoryView(const char* name, BViewFlags flags);
  void AttachedToWindow() override;
  void MessageReceived(BMessage* msg) override;

 private:
  float RefreshCategoryList();

  BOutlineListView* fListView;

  BButton *fAddButton, *fRemoveButton, *fEditButton;

  CategoryItem *fIncomeItem, *fExpensesItem;
};

// NewGUI port: the windows below run on their own threads and report to
// their target through a messenger (was a BView*).
class CategoryInputWindow : public BWindow {
 public:
  CategoryInputWindow(BMessenger target);
  void MessageReceived(BMessage* msg) override;

 private:
  AutoTextControl* fNameBox;

  BButton* fOKButton;

  BRadioButton* fExpenses;
  BRadioButton* fIncome;
  BMessenger fTarget;
};

class CategoryEditWindow : public BWindow {
 public:
  CategoryEditWindow(const char* oldname, BMessenger target);
  void MessageReceived(BMessage* msg) override;

 private:
  AutoTextControl* fNameBox;

  BButton* fOKButton;
  std::string fOldName;
  BMessenger fTarget;
};

class CategoryRemoveWindow : public BWindow {
 public:
  CategoryRemoveWindow(const char* from, BMessenger target);
  void MessageReceived(BMessage* msg) override;
  void FrameResized(float w, float h) override;

 private:
  BOutlineListView* fListView;

  CategoryItem *fIncomeItem, *fExpensesItem;

  BButton* fOKButton;
  BMessenger fTarget;
};

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// window->CenterIn(frame); window->Show()).
void ShowCentered(std::unique_ptr<BWindow> window, const gfx::Rect& frame) {
  window->CenterIn(frame);
  window->Show();
  (void)BLooper::Run(std::move(window));
}

}  // namespace

CategoryView::CategoryView(const char* name, BViewFlags flags)
    : BView(name, flags), fIncomeItem(NULL), fExpensesItem(NULL) {
  // the buttons
  auto helpButton = std::make_unique<HelpButton>("menus.html", "#categories");

  auto editButton = std::make_unique<BButton>(
      "editbutton", B_TRANSLATE("Edit" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_EDIT_WINDOW));
  fEditButton = editButton.get();
  auto removeButton = std::make_unique<BButton>(
      "removebutton", B_TRANSLATE("Remove" B_UTF8_ELLIPSIS),
      std::make_unique<BMessage>(M_SHOW_REMOVE_WINDOW));
  fRemoveButton = removeButton.get();

  auto addButton =
      std::make_unique<BButton>("addbutton", B_TRANSLATE("Add" B_UTF8_ELLIPSIS),
                                std::make_unique<BMessage>(M_SHOW_ADD_WINDOW));
  fAddButton = addButton.get();

  fEditButton->SetEnabled(false);
  fRemoveButton->SetEnabled(false);

  // the category list
  auto listView = std::make_unique<BOutlineListView>(
      "categorylist", BListViewType::SingleSelection,
      BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable |
          BViewFlag::FullUpdateOnResize);
  fListView = listView.get();
  auto scrollView = std::make_unique<BScrollView>(
      "scrollview", std::move(listView), BViewFlags{}, false, true);
  fListView->SetSelectionMessage(std::make_unique<BMessage>(M_SELECT_ITEM));

  // NewGUI port: RefreshCategoryList() makes the income and expenses items
  RefreshCategoryList();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(scrollView))
      .AddGroup(BOrientation::Horizontal)
      .AddGlue(0)
      .Add(std::move(helpButton))
      .AddGlue(1)
      .Add(std::move(editButton))
      .Add(std::move(removeButton))
      .Add(std::move(addButton))
      .AddGlue()
      .End();
}

void CategoryView::AttachedToWindow() {
  BView::AttachedToWindow();
  fListView->SetTarget(this);
  fEditButton->SetTarget(this);
  fAddButton->SetTarget(this);
  fRemoveButton->SetTarget(this);

  fListView->MakeFocus(true);
}

void CategoryView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SELECT_ITEM: {
      int32 index = fListView->CurrentSelection();
      if (fListView->CurrentSelection() < 0) {
        break;
      }

      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        fEditButton->SetEnabled(false);
        fRemoveButton->SetEnabled(false);
      } else {
        fEditButton->SetEnabled(true);
        fRemoveButton->SetEnabled(true);
      }
      break;
    }
    case M_SHOW_ADD_WINDOW: {
      ShowCentered(std::make_unique<CategoryInputWindow>(BMessenger(this)),
                   Window()->Frame());
      break;
    }
    case M_SHOW_REMOVE_WINDOW: {
      int32 index = fListView->CurrentSelection();
      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        break;
      }

      ShowCentered(std::make_unique<CategoryRemoveWindow>(item->Text().c_str(),
                                                          BMessenger(this)),
                   Window()->Frame());
      break;
    }
    case M_SHOW_EDIT_WINDOW: {
      int32 index = fListView->CurrentSelection();
      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        break;
      }

      ShowCentered(std::make_unique<CategoryEditWindow>(item->Text().c_str(),
                                                        BMessenger(this)),
                   Window()->Frame());
      break;
    }
    case M_ADD_CATEGORY: {
      auto foundName = msg->FindString("name");
      auto foundExpense = msg->FindBool("expense");
      if (!foundName.has_value() || !foundExpense.has_value()) {
        break;
      }
      const std::string name(*foundName);
      const bool expense = *foundExpense;

      if (IsInternalCategory(name.c_str())) {
        ShowAlert(B_TRANSLATE("Can't use this category name"),
                  B_TRANSLATE(
                      "CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                      "'Split', "
                      "'Transfer', and 'Uncategorized' for managing accounts, "
                      "so you can't use "
                      "them as category names.\n\n"
                      "Please choose a different name for your new category."));
        break;
      }

      gDatabase.AddCategory(name.c_str(), expense);
      RefreshCategoryList();
      break;
    }
    case M_REMOVE_CATEGORY: {
      auto foundNewcat = msg->FindString("newcat");
      if (!foundNewcat.has_value()) {
        break;
      }
      const std::string newcat(*foundNewcat);

      int32 index = fListView->CurrentSelection();
      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        break;
      }

      gDatabase.RecategorizeTransactions(item->Text().c_str(), newcat.c_str());
      gDatabase.RemoveCategory(item->Text().c_str());
      RefreshCategoryList();

      break;
    }
    case M_EDIT_CATEGORY: {
      auto foundNewname = msg->FindString("newname");
      if (!foundNewname.has_value()) {
        break;
      }
      const std::string newname(*foundNewname);

      int32 index = fListView->CurrentSelection();
      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        break;
      }

      gDatabase.RecategorizeTransactions(item->Text().c_str(), newname.c_str());
      gDatabase.RemoveCategory(item->Text().c_str());
      RefreshCategoryList();
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

float CategoryView::RefreshCategoryList() {
  // NewGUI port: the list owns its items; the income and expenses items are
  // made anew (Haiku took them out and put them back)
  fListView->MakeEmpty();
  auto incomeItem = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  fIncomeItem = incomeItem.get();
  auto expensesItem = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  fExpensesItem = expensesItem.get();
  fListView->AddItem(std::move(incomeItem));
  fListView->AddItem(std::move(expensesItem));

  int32 maxchars;
  float maxlength;
  if (strlen(B_TRANSLATE_CONTEXT("Income", "CommonTerms")) >
      strlen(B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"))) {
    maxchars = static_cast<int32>(
        strlen(B_TRANSLATE_CONTEXT("Income", "CommonTerms")));
    maxlength = StringWidth(B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  } else {
    maxchars = static_cast<int32>(
        strlen(B_TRANSLATE_CONTEXT("Expenses", "CommonTerms")));
    maxlength = StringWidth(B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  }

  CppSQLite3Query query =
      gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name DESC",
                        "CategoryView::CategoryView");
  while (!query.eof()) {
    std::string name = query.getStringField(0);
    if (IsInternalCategory(name.c_str())) {
      query.nextRow();
      continue;
    }

    int expense = query.getIntField(1);
    if (expense == EXPENSES) {
      fListView->AddUnder(std::make_unique<CategoryItem>(name), fExpensesItem);
    } else if (expense == INCOME) {
      fListView->AddUnder(std::make_unique<CategoryItem>(name), fIncomeItem);
    }

    if (CountChars(name) > maxchars) {
      maxchars = CountChars(name);
      maxlength = StringWidth(name);
    }

    query.nextRow();
  }

  return maxlength;
}

CategoryWindow::CategoryWindow(const gfx::Rect& frame)
    : BWindow(frame, B_TRANSLATE("Categories"), BWindowLook::Document,
              BWindowFeel::Normal, BWindowFlag::AutoUpdateSizeLimits) {
  auto view =
      std::make_unique<CategoryView>("categoryview", BViewFlag::WillDraw);

  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('A', BModifier::Command,
              std::make_unique<BMessage>(M_SHOW_ADD_WINDOW), view.get());
  AddShortcut('R', BModifier::Command,
              std::make_unique<BMessage>(M_REMOVE_CATEGORY), view.get());

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(0)
      .Add(std::move(view));
}

CategoryItem::CategoryItem(const std::string& name) : BStringItem(name) {}

void CategoryItem::DrawItem(BView* owner, DrawContext& context, gfx::Rect frame,
                            const gfx::Color& /*textColor*/,
                            bool /*complete*/) {
  gfx::Canvas& canvas = context.canvas;
  const gfx::Color background =
      context.palette.Get(IsSelected() ? BColorWhich::ListSelectedBackground
                                       : BColorWhich::ListBackground);
  canvas.FillRect(frame, gfx::Paint{.color = background});

  if (IsSelected()) {
    canvas.StrokeRect(frame, gfx::Paint{.color = context.palette.Get(
                                            BColorWhich::ControlHighlight)});
  }

  const gfx::Color textColor =
      context.palette.Get(IsSelected() ? BColorWhich::ListSelectedItemText
                                       : BColorWhich::ListItemText);

  // Compute vertical alignment factor
  FontHeight fh;
  owner->GetFontHeight(&fh);
  float fontFactor = ceilf(fh.ascent + fh.descent + fh.leading) / 4 + 1;

  // Haiku's frame.bottom is inside the frame
  canvas.Save();
  canvas.ClipRect(frame);
  owner->Look().DrawLabel(context, Text(), background, {},
                          gfx::Point{frame.x0 + 3, frame.y1 - 1 - fontFactor},
                          &textColor);
  canvas.Restore();
}

// NewGUI port: no B_NOT_MINIMIZABLE, B_NOT_V_RESIZABLE
CategoryInputWindow::CategoryInputWindow(BMessenger target)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Add category"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      fTarget(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto nameBox = std::make_unique<AutoTextControl>(
      "namebox", B_TRANSLATE("Name:"), "",
      std::make_unique<BMessage>(M_NAME_CHANGED));
  fNameBox = nameBox.get();
  fNameBox->SetCharacterLimit(32);

  auto expenses = std::make_unique<BRadioButton>(
      "expensesoption", B_TRANSLATE("Expenses category"), nullptr);
  fExpenses = expenses.get();
  auto income = std::make_unique<BRadioButton>(
      "incomeoption", B_TRANSLATE("Income category"), nullptr);
  fIncome = income.get();

  fExpenses->SetValue(kControlOn);

  auto okButton =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(M_ADD_CATEGORY));
  fOKButton = okButton.get();
  fOKButton->MakeDefault(true);
  fOKButton->SetEnabled(false);

  auto cancelButton =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto nameLabelItem = fNameBox->CreateLabelLayoutItem();
  (void)nameLabelItem->TakeView(std::move(nameBox));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(0.f, 0.f)
      .Add(std::move(nameLabelItem), 0, 0)
      .Add(fNameBox->CreateTextViewLayoutItem(), 1, 0)
      .Add(BSpaceLayoutItem::CreateVerticalStrut(kUseDefaultSpacing), 0, 1)
      .Add(std::move(expenses), 1, 2)
      .Add(std::move(income), 1, 3)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(cancelButton))
      .Add(std::move(okButton))
      .End();

  fNameBox->MakeFocus(true);
}

void CategoryInputWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_NAME_CHANGED: {
      if (!fNameBox->Text().empty()) {
        if (!fOKButton->IsEnabled()) {
          fOKButton->SetEnabled(true);
        }
      } else {
        if (fOKButton->IsEnabled()) {
          fOKButton->SetEnabled(false);
        }
      }
      break;
    }
    case M_ADD_CATEGORY: {
      (void)msg->AddString("name", fNameBox->Text());
      (void)msg->AddBool("expense", fExpenses->Value() == kControlOn);
      (void)fTarget.SendMessage(*msg);
      (void)PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

CategoryRemoveWindow::CategoryRemoveWindow(const char* from, BMessenger target)
    : BWindow(gfx::Rect{0, 0, 441, 381}, B_TRANSLATE("Remove category"),
              BWindowLook::Floating, BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      fTarget(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto directions = std::make_unique<BTextView>("directions");
  std::string text(B_TRANSLATE(
      "Please choose a new category for all transactions currently in the "
      "'%%CATEGORY_NAME%%' category."));
  if (size_t pos = text.find("%%CATEGORY_NAME%%"); pos != std::string::npos) {
    text.replace(pos, strlen("%%CATEGORY_NAME%%"), from);
  }
  directions->SetText(text);
  directions->SetViewUIColor(BColorWhich::PanelBackground);
  directions->SetWordWrap(true);
  directions->MakeEditable(false);
  directions->SetExplicitMaxSize(gfx::Size{kSizeUnlimited, kSizeUnset});

  auto okButton =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(M_REMOVE_CATEGORY));
  fOKButton = okButton.get();
  fOKButton->SetEnabled(false);

  auto cancelButton =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  auto listView = std::make_unique<BOutlineListView>(
      "categorylist", BListViewType::SingleSelection,
      BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable |
          BViewFlag::FullUpdateOnResize);
  fListView = listView.get();
  auto scrollView = std::make_unique<BScrollView>(
      "scrollview", std::move(listView), BViewFlags{}, false, true);
  fListView->SetSelectionMessage(std::make_unique<BMessage>(M_SELECT_ITEM));

  auto incomeItem = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  fIncomeItem = incomeItem.get();
  auto expensesItem = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  fExpensesItem = expensesItem.get();
  fListView->AddItem(std::move(incomeItem));
  fListView->AddItem(std::move(expensesItem));

  CppSQLite3Query query =
      gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name DESC",
                        "CategoryView::CategoryView");

  while (!query.eof()) {
    int expense = query.getIntField(1);
    std::string name = query.getStringField(0);

    if (name == from) {
      query.nextRow();
      continue;
    }

    if (expense == EXPENSES) {
      fListView->AddUnder(std::make_unique<CategoryItem>(name), fExpensesItem);
    } else if (expense == INCOME) {
      fListView->AddUnder(std::make_unique<CategoryItem>(name), fIncomeItem);
    }

    query.nextRow();
  }

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(directions), 0)
      .Add(std::move(scrollView), 5.0)
      // .AddStrut(B_USE_DEFAULT_SPACING)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue()
      .Add(std::move(cancelButton))
      .Add(std::move(okButton))
      .End();
}

void CategoryRemoveWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_SELECT_ITEM: {
      int32 index = fListView->CurrentSelection();
      if (fListView->CurrentSelection() < 0) {
        break;
      }

      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        fOKButton->SetEnabled(false);
      } else {
        fOKButton->SetEnabled(true);
      }
      break;
    }
    case M_REMOVE_CATEGORY: {
      int32 index = fListView->CurrentSelection();
      CategoryItem* item = (CategoryItem*)fListView->ItemAt(index);

      if (!item || item == fIncomeItem || item == fExpensesItem) {
        break;
      }

      (void)msg->AddString("newcat", item->Text());
      (void)fTarget.SendMessage(*msg);

      (void)PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

void CategoryRemoveWindow::FrameResized(float /*w*/, float /*h*/) {}

CategoryEditWindow::CategoryEditWindow(const char* oldname, BMessenger target)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Edit category"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::NotResizable |
                  BWindowFlag::AutoUpdateSizeLimits),
      fOldName(oldname),
      fTarget(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto oldLabel =
      std::make_unique<BStringView>("oldlabel", B_TRANSLATE("Name:"));
  auto oldName = std::make_unique<BStringView>("oldname", fOldName);
  oldName->SetExplicitMinSize(gfx::Size{
      BFont::Plain().StringWidth("aQuiteLongCategoryName"), kSizeUnset});

  auto nameBox = std::make_unique<AutoTextControl>(
      "namebox", B_TRANSLATE("New name:"), "",
      std::make_unique<BMessage>(M_NAME_CHANGED));
  fNameBox = nameBox.get();
  fNameBox->SetCharacterLimit(32);

  auto okButton =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(M_EDIT_CATEGORY));
  fOKButton = okButton.get();
  fOKButton->SetFlags(fOKButton->Flags() | BViewFlag::FrameEvents);
  fOKButton->MakeDefault(true);

  auto cancelButton =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  fOKButton->SetEnabled(false);

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto nameLabelItem = fNameBox->CreateLabelLayoutItem();
  (void)nameLabelItem->TakeView(std::move(nameBox));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(1.0f, kUseSmallSpacing)
      .Add(std::move(oldLabel), 0, 0)
      .Add(std::move(oldName), 1, 0)
      .Add(std::move(nameLabelItem), 0, 1)
      .Add(fNameBox->CreateTextViewLayoutItem(), 1, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .Add(std::move(cancelButton))
      .Add(std::move(okButton))
      .End();

  fNameBox->MakeFocus(true);
}

void CategoryEditWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case M_NAME_CHANGED: {
      if (!fNameBox->Text().empty()) {
        if (!fOKButton->IsEnabled()) {
          fOKButton->SetEnabled(true);
        }
      } else {
        if (fOKButton->IsEnabled()) {
          fOKButton->SetEnabled(false);
        }
      }
      break;
    }
    case M_EDIT_CATEGORY: {
      (void)msg->AddString("newname", fNameBox->Text());
      (void)fTarget.SendMessage(*msg);
      (void)PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}
