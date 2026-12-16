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

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Button.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/Control.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/Font.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListView.hpp>
#include <libngui/Looper.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/OutlineListView.hpp>
#include <libngui/Palette.hpp>
#include <libngui/RadioButton.hpp>
#include <libngui/ScrollView.hpp>
#include <libngui/SpaceLayoutItem.hpp>
#include <libngui/StringItem.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextSystem.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Canvas.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Point.hpp>
#include <libngui/gfx/Rect.hpp>
#include <libngui/gfx/Size.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "CategoryWindow"

using namespace ngui;

namespace capitalbe_app {

constexpr std::uint32_t m_show_add_window = ngui::FourCharCode("shaw");
constexpr std::uint32_t m_show_remove_window = m_show_add_window + 1;
constexpr std::uint32_t m_show_edit_window = m_show_remove_window + 1;
constexpr std::uint32_t m_edit_category = m_show_edit_window + 1;
constexpr std::uint32_t m_add_category = m_edit_category + 1;
constexpr std::uint32_t m_remove_category = m_add_category + 1;
constexpr std::uint32_t m_name_changed = m_remove_category + 1;
constexpr std::uint32_t m_select_item = m_name_changed + 1;

class CategoryItem : public BStringItem {
 public:
  CategoryItem(const std::string& name);
  void DrawItem(BView* owner, DrawContext& context, gfx::Rect frame,
                const gfx::Color& text_color, bool complete = false) override;
};

class CategoryView : public BView {
 public:
  CategoryView(const char* name, BViewFlags flags);
  void AttachedToWindow() override;
  void MessageReceived(BMessage* msg) override;

 private:
  float refresh_category_list();
  void handle_select_item();
  void handle_show_remove_window();
  void handle_show_edit_window();
  void handle_add_category(const BMessage* msg);
  void handle_remove_category(const BMessage* msg);
  void handle_edit_category(const BMessage* msg);

  BOutlineListView* list_view_;

  BButton *add_button_, *remove_button_, *edit_button_;

  CategoryItem *income_item_{nullptr}, *expenses_item_{nullptr};
};

// NewGUI port: the windows below run on their own threads and report to
// their target through a messenger (was a BView*).
class CategoryInputWindow : public BWindow {
 public:
  CategoryInputWindow(BMessenger target);
  void MessageReceived(BMessage* msg) override;

 private:
  AutoTextControl* name_box_;

  BButton* ok_button_;

  BRadioButton* expenses_;
  BRadioButton* income_;
  BMessenger target_;
};

class CategoryEditWindow : public BWindow {
 public:
  CategoryEditWindow(const char* oldname, BMessenger target);
  void MessageReceived(BMessage* msg) override;

 private:
  AutoTextControl* name_box_;

  BButton* ok_button_;
  std::string old_name_;
  BMessenger target_;
};

class CategoryRemoveWindow : public BWindow {
 public:
  CategoryRemoveWindow(const char* from, BMessenger target);
  void MessageReceived(BMessage* msg) override;
  void FrameResized(float w, float h) override;

 private:
  BOutlineListView* list_view_;

  CategoryItem *income_item_, *expenses_item_;

  BButton* ok_button_;
  BMessenger target_;
};

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// window->CenterIn(frame); window->Show()).
void show_centered(std::unique_ptr<BWindow> window, const gfx::Rect& frame) {
  window->CenterIn(frame);
  window->Show();
  std::ignore = BLooper::Run(std::move(window));
}

}  // namespace

CategoryView::CategoryView(const char* name, BViewFlags flags)
    : BView(name, flags) {
  // the buttons
  auto help_button = std::make_unique<HelpButton>("menus.html", "#categories");

  auto edit_button =
      std::make_unique<BButton>("editbutton", B_TRANSLATE("Edit…"),
                                std::make_unique<BMessage>(m_show_edit_window));
  edit_button_ = edit_button.get();
  auto remove_button = std::make_unique<BButton>(
      "removebutton", B_TRANSLATE("Remove…"),
      std::make_unique<BMessage>(m_show_remove_window));
  remove_button_ = remove_button.get();

  auto add_button =
      std::make_unique<BButton>("addbutton", B_TRANSLATE("Add…"),
                                std::make_unique<BMessage>(m_show_add_window));
  add_button_ = add_button.get();

  edit_button_->SetEnabled(false);
  remove_button_->SetEnabled(false);

  // the category list
  auto list_view = std::make_unique<BOutlineListView>(
      "categorylist", BListViewType::SingleSelection,
      BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable |
          BViewFlag::FullUpdateOnResize);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<BScrollView>(
      "scrollview", std::move(list_view), BViewFlags{}, false, true);
  list_view_->SetSelectionMessage(std::make_unique<BMessage>(m_select_item));

  // NewGUI port: refresh_category_list() makes the income and expenses items
  refresh_category_list();

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(scroll_view))
      .AddGroup(BOrientation::Horizontal)
      .AddGlue(0)
      .Add(std::move(help_button))
      .AddGlue(1)
      .Add(std::move(edit_button))
      .Add(std::move(remove_button))
      .Add(std::move(add_button))
      .AddGlue()
      .End();
}

void CategoryView::AttachedToWindow() {
  BView::AttachedToWindow();
  list_view_->SetTarget(this);
  edit_button_->SetTarget(this);
  add_button_->SetTarget(this);
  remove_button_->SetTarget(this);

  list_view_->MakeFocus(true);
}

void CategoryView::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_select_item: {
      handle_select_item();
      break;
    }
    case m_show_add_window: {
      show_centered(std::make_unique<CategoryInputWindow>(BMessenger(this)),
                    Window()->Frame());
      break;
    }
    case m_show_remove_window: {
      handle_show_remove_window();
      break;
    }
    case m_show_edit_window: {
      handle_show_edit_window();
      break;
    }
    case m_add_category: {
      handle_add_category(msg);
      break;
    }
    case m_remove_category: {
      handle_remove_category(msg);
      break;
    }
    case m_edit_category: {
      handle_edit_category(msg);
      break;
    }
    default: {
      BView::MessageReceived(msg);
      break;
    }
  }
}

void CategoryView::handle_select_item() {
  const int32 index = list_view_->CurrentSelection();
  if (list_view_->CurrentSelection() < 0) {
    return;
  }

  auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    edit_button_->SetEnabled(false);
    remove_button_->SetEnabled(false);
  } else {
    edit_button_->SetEnabled(true);
    remove_button_->SetEnabled(true);
  }
}

void CategoryView::handle_show_remove_window() {
  const int32 index = list_view_->CurrentSelection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  show_centered(std::make_unique<CategoryRemoveWindow>(item->Text().c_str(),
                                                       BMessenger(this)),
                Window()->Frame());
}

void CategoryView::handle_show_edit_window() {
  const int32 index = list_view_->CurrentSelection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  show_centered(std::make_unique<CategoryEditWindow>(item->Text().c_str(),
                                                     BMessenger(this)),
                Window()->Frame());
}

void CategoryView::handle_add_category(const BMessage* msg) {
  auto found_name = msg->FindString("name");
  auto found_expense = msg->FindBool("expense");
  if (!found_name.has_value() || !found_expense.has_value()) {
    return;
  }
  const std::string name(*found_name);
  const bool expense = *found_expense;

  if (is_internal_category(name.c_str())) {
    show_alert(
        B_TRANSLATE("Can't use this category name"),
        B_TRANSLATE("CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                    "'Split', "
                    "'Transfer', and 'Uncategorized' for managing accounts, "
                    "so you can't use "
                    "them as category names.\n\n"
                    "Please choose a different name for your new category."));
    return;
  }

  database().add_category(name.c_str(), expense);
  refresh_category_list();
}

void CategoryView::handle_remove_category(const BMessage* msg) {
  auto found_newcat = msg->FindString("newcat");
  if (!found_newcat.has_value()) {
    return;
  }
  const std::string newcat(*found_newcat);

  const int32 index = list_view_->CurrentSelection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  database().recategorize_transactions(item->Text().c_str(), newcat.c_str());
  database().remove_category(item->Text().c_str());
  refresh_category_list();
}

void CategoryView::handle_edit_category(const BMessage* msg) {
  auto found_newname = msg->FindString("newname");
  if (!found_newname.has_value()) {
    return;
  }
  const std::string newname(*found_newname);

  const int32 index = list_view_->CurrentSelection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  database().recategorize_transactions(item->Text().c_str(), newname.c_str());
  database().remove_category(item->Text().c_str());
  refresh_category_list();
}

float CategoryView::refresh_category_list() {
  // NewGUI port: the list owns its items; the income and expenses items are
  // made anew (Haiku took them out and put them back)
  list_view_->MakeEmpty();
  auto income_item = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  income_item_ = income_item.get();
  auto expenses_item = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  expenses_item_ = expenses_item.get();
  list_view_->AddItem(std::move(income_item));
  list_view_->AddItem(std::move(expenses_item));

  int32 maxchars = 0;
  float maxlength = 0.0F;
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
      database().db_query("SELECT * FROM categorylist ORDER BY name DESC",
                          "CategoryView::CategoryView");
  while (!query.eof()) {
    const std::string name = query.get_string_field(0);
    if (is_internal_category(name.c_str())) {
      query.next_row();
      continue;
    }

    const auto expense = static_cast<CategoryType>(query.get_int_field(1));
    if (expense == CategoryType::expenses) {
      list_view_->AddUnder(std::make_unique<CategoryItem>(name),
                           expenses_item_);
    } else if (expense == CategoryType::income) {
      list_view_->AddUnder(std::make_unique<CategoryItem>(name), income_item_);
    }

    if (count_chars(name) > maxchars) {
      maxchars = count_chars(name);
      maxlength = StringWidth(name);
    }

    query.next_row();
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
              std::make_unique<BMessage>(m_show_add_window), view.get());
  AddShortcut('R', BModifier::Command,
              std::make_unique<BMessage>(m_remove_category), view.get());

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

  const gfx::Color text_color =
      context.palette.Get(IsSelected() ? BColorWhich::ListSelectedItemText
                                       : BColorWhich::ListItemText);

  // Compute vertical alignment factor
  FontHeight fh{};
  owner->GetFontHeight(&fh);
  const float font_factor =
      (ceilf(fh.ascent + fh.descent + fh.leading) / 4) + 1;

  // Haiku's frame.bottom is inside the frame
  canvas.Save();
  canvas.ClipRect(frame);
  owner->Look().DrawLabel(
      context, Text(), background, {},
      gfx::Point{.x = frame.x0 + 3, .y = frame.y1 - 1 - font_factor},
      &text_color);
  canvas.Restore();
}

// NewGUI port: no B_NOT_MINIMIZABLE, B_NOT_V_RESIZABLE
CategoryInputWindow::CategoryInputWindow(BMessenger target)
    : BWindow(gfx::Rect{}, B_TRANSLATE("Add category"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto name_box = std::make_unique<AutoTextControl>(
      "namebox", B_TRANSLATE("Name:"), "",
      std::make_unique<BMessage>(m_name_changed));
  name_box_ = name_box.get();
  name_box_->set_character_limit(32);

  auto expenses = std::make_unique<BRadioButton>(
      "expensesoption", B_TRANSLATE("Expenses category"), nullptr);
  expenses_ = expenses.get();
  auto income = std::make_unique<BRadioButton>(
      "incomeoption", B_TRANSLATE("Income category"), nullptr);
  income_ = income.get();

  expenses_->SetValue(kControlOn);

  auto ok_button =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(m_add_category));
  ok_button_ = ok_button.get();
  ok_button_->MakeDefault(true);
  ok_button_->SetEnabled(false);

  auto cancel_button =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto name_label_item = name_box_->CreateLabelLayoutItem();
  std::ignore = name_label_item->TakeView(std::move(name_box));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, 0)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(0.F, 0.F)
      .Add(std::move(name_label_item), 0, 0)
      .Add(name_box_->CreateTextViewLayoutItem(), 1, 0)
      .Add(BSpaceLayoutItem::CreateVerticalStrut(kUseDefaultSpacing), 0, 1)
      .Add(std::move(expenses), 1, 2)
      .Add(std::move(income), 1, 3)
      .End()
      .AddStrut(kUseBigSpacing)
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(cancel_button))
      .Add(std::move(ok_button))
      .End();

  name_box_->MakeFocus(true);
}

void CategoryInputWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_name_changed: {
      if (!name_box_->Text().empty()) {
        if (!ok_button_->IsEnabled()) {
          ok_button_->SetEnabled(true);
        }
      } else {
        if (ok_button_->IsEnabled()) {
          ok_button_->SetEnabled(false);
        }
      }
      break;
    }
    case m_add_category: {
      std::ignore = msg->AddString("name", name_box_->Text());
      std::ignore = msg->AddBool("expense", expenses_->Value() == kControlOn);
      std::ignore = target_.SendMessage(*msg);
      std::ignore = PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

CategoryRemoveWindow::CategoryRemoveWindow(const char* from, BMessenger target)
    : BWindow(gfx::Rect{.x0 = 0, .y0 = 0, .x1 = 441, .y1 = 381},
              B_TRANSLATE("Remove category"), BWindowLook::Floating,
              BWindowFeel::ModalApp,
              BWindowFlag::NotZoomable | BWindowFlag::AutoUpdateSizeLimits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto directions = std::make_unique<BTextView>("directions");
  std::string text(B_TRANSLATE(
      "Please choose a new category for all transactions currently in the "
      "'%%CATEGORY_NAME%%' category."));
  if (const size_t pos = text.find("%%CATEGORY_NAME%%");
      pos != std::string::npos) {
    text.replace(pos, strlen("%%CATEGORY_NAME%%"), from);
  }
  directions->SetText(text);
  directions->SetViewUIColor(BColorWhich::PanelBackground);
  directions->SetWordWrap(true);
  directions->MakeEditable(false);
  directions->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto ok_button =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(m_remove_category));
  ok_button_ = ok_button.get();
  ok_button_->SetEnabled(false);

  auto cancel_button =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  auto list_view = std::make_unique<BOutlineListView>(
      "categorylist", BListViewType::SingleSelection,
      BViewFlag::WillDraw | BViewFlag::FrameEvents | BViewFlag::Navigable |
          BViewFlag::FullUpdateOnResize);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<BScrollView>(
      "scrollview", std::move(list_view), BViewFlags{}, false, true);
  list_view_->SetSelectionMessage(std::make_unique<BMessage>(m_select_item));

  auto income_item = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  income_item_ = income_item.get();
  auto expenses_item = std::make_unique<CategoryItem>(
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  expenses_item_ = expenses_item.get();
  list_view_->AddItem(std::move(income_item));
  list_view_->AddItem(std::move(expenses_item));

  CppSQLite3Query query =
      database().db_query("SELECT * FROM categorylist ORDER BY name DESC",
                          "CategoryView::CategoryView");

  while (!query.eof()) {
    const auto expense = static_cast<CategoryType>(query.get_int_field(1));
    const std::string name = query.get_string_field(0);

    if (name == from) {
      query.next_row();
      continue;
    }

    if (expense == CategoryType::expenses) {
      list_view_->AddUnder(std::make_unique<CategoryItem>(name),
                           expenses_item_);
    } else if (expense == CategoryType::income) {
      list_view_->AddUnder(std::make_unique<CategoryItem>(name), income_item_);
    }

    query.next_row();
  }

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseDefaultSpacing)
      .Add(std::move(directions), 0)
      .Add(std::move(scroll_view), 5.0)
      // .AddStrut(B_USE_DEFAULT_SPACING)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .AddGlue()
      .Add(std::move(cancel_button))
      .Add(std::move(ok_button))
      .End();
}

void CategoryRemoveWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_select_item: {
      const int32 index = list_view_->CurrentSelection();
      if (list_view_->CurrentSelection() < 0) {
        break;
      }

      auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

      if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
        ok_button_->SetEnabled(false);
      } else {
        ok_button_->SetEnabled(true);
      }
      break;
    }
    case m_remove_category: {
      const int32 index = list_view_->CurrentSelection();
      auto* item = dynamic_cast<CategoryItem*>(list_view_->ItemAt(index));

      if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
        break;
      }

      std::ignore = msg->AddString("newcat", item->Text());
      std::ignore = target_.SendMessage(*msg);

      std::ignore = PostMessage(kQuitRequested);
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
      old_name_(oldname),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  AddShortcut(keys::kEscape, BModifier::NoCommand,
              std::make_unique<BMessage>(kQuitRequested));
  AddShortcut('W', BModifier::Command,
              std::make_unique<BMessage>(kQuitRequested));

  auto old_label =
      std::make_unique<BStringView>("oldlabel", B_TRANSLATE("Name:"));
  auto old_name = std::make_unique<BStringView>("oldname", old_name_);
  old_name->SetExplicitMinSize(
      gfx::Size{.w = BFont::Plain().StringWidth("aQuiteLongCategoryName"),
                .h = kSizeUnset});

  auto name_box = std::make_unique<AutoTextControl>(
      "namebox", B_TRANSLATE("New name:"), "",
      std::make_unique<BMessage>(m_name_changed));
  name_box_ = name_box.get();
  name_box_->set_character_limit(32);

  auto ok_button =
      std::make_unique<BButton>("okbutton", B_TRANSLATE("OK"),
                                std::make_unique<BMessage>(m_edit_category));
  ok_button_ = ok_button.get();
  ok_button_->SetFlags(ok_button_->Flags() | BViewFlag::FrameEvents);
  ok_button_->MakeDefault(true);

  auto cancel_button =
      std::make_unique<BButton>("cancelbutton", B_TRANSLATE("Cancel"),
                                std::make_unique<BMessage>(kQuitRequested));

  ok_button_->SetEnabled(false);

  // NewGUI port: the label's layout item takes the control (TakeView())
  auto name_label_item = name_box_->CreateLabelLayoutItem();
  std::ignore = name_label_item->TakeView(std::move(name_box));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical)
      .SetInsets(kUseDefaultSpacing)
      .AddGrid(1.0F, kUseSmallSpacing)
      .Add(std::move(old_label), 0, 0)
      .Add(std::move(old_name), 1, 0)
      .Add(std::move(name_label_item), 0, 1)
      .Add(name_box_->CreateTextViewLayoutItem(), 1, 1)
      .End()
      .AddStrut(kUseDefaultSpacing)
      .AddGroup(BOrientation::Horizontal, kUseDefaultSpacing)
      .Add(std::move(cancel_button))
      .Add(std::move(ok_button))
      .End();

  name_box_->MakeFocus(true);
}

void CategoryEditWindow::MessageReceived(BMessage* msg) {
  switch (msg->what) {
    case m_name_changed: {
      if (!name_box_->Text().empty()) {
        if (!ok_button_->IsEnabled()) {
          ok_button_->SetEnabled(true);
        }
      } else {
        if (ok_button_->IsEnabled()) {
          ok_button_->SetEnabled(false);
        }
      }
      break;
    }
    case m_edit_category: {
      std::ignore = msg->AddString("newname", name_box_->Text());
      std::ignore = target_.SendMessage(*msg);
      std::ignore = PostMessage(kQuitRequested);
      break;
    }
    default: {
      BWindow::MessageReceived(msg);
      break;
    }
  }
}

}  // namespace capitalbe_app
