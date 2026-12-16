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
#include <capitalbe/split_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/calendar_button.hpp>
#include <capitalbe/category_box.hpp>
#include <capitalbe/category_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/check_view.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/currency_box.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/nav_text_box.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/payee_box.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/preferences.hpp>
#include <capitalbe/split_item.hpp>
#include <capitalbe/split_view_filter.hpp>

#include <libngui/AppDefs.hpp>
#include <libngui/Catalog.hpp>
#include <libngui/CheckBox.hpp>
#include <libngui/Control.hpp>
#include <libngui/ControlLook.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/LayoutBuilder.hpp>
#include <libngui/LayoutUtils.hpp>
#include <libngui/ListView.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/Messenger.hpp>
#include <libngui/Palette.hpp>
#include <libngui/SeparatorView.hpp>
#include <libngui/StringView.hpp>
#include <libngui/TextControl.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>
#include <libngui/Window.hpp>
#include <libngui/gfx/Color.hpp>
#include <libngui/gfx/Size.hpp>

#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "SplitView"

namespace capitalbe_app {

// NewGUI port: Haiku's BStringView drew in its high color, which the split
// total set to the failure color when the splits don't add up. NewGUI's
// BStringView has no text color, so this one draws its text itself.
class SplitTotalView : public BStringView {
 public:
  SplitTotalView(const char* name, const char* text)
      : BStringView(name, text), color_(ui_color(BColorWhich::PanelText)) {}

  void set_high_color(const gfx::Color& color) {
    color_ = color;
    Invalidate();
  }

  void Draw(DrawContext& context) override {
    Look().DrawLabel(context, Text(), Bounds(),
                     ui_color(BColorWhich::PanelBackground), {},
                     BAlignment{.horizontal = BHorizontalAlignment::Left,
                                .vertical = BVerticalAlignment::Middle},
                     &color_);
  }

 private:
  gfx::Color color_;
};

SplitView::SplitView(const char* name, const TransactionData& trans,
                     const BViewFlags& flags)
    : BView(name, flags | BViewFlag::FrameEvents),
      Observer(watch_select | watch_transaction | watch_account),

      transaction_(trans) {
  // Date
  auto date_label = std::make_unique<BStringView>(
      "datelabel", B_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  date_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto date = std::make_unique<DateBox>(
      "dateentry", "", "text", std::make_unique<BMessage>(m_date_changed));
  date_ = date.get();
  date_->set_date(trans.date());
  std::string tempstr;
  Locale::date_to_string(transaction_.date(), tempstr);
  date_->SetText(tempstr);

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  // Payee
  auto payee_label = std::make_unique<BStringView>(
      "payeelabel", B_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto payee =
      std::make_unique<PayeeBox>("payeeentry", "", transaction_.payee(),
                                 std::make_unique<BMessage>(m_payee_changed));
  payee_ = payee.get();
  payee_->SetExplicitMinSize(
      gfx::Size{.w = StringWidth("QuiteLongPayeesName"), .h = kSizeUnset});

  // Amount
  auto amount_label = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("$10,000,000,000.00"), .h = kSizeUnset});

  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", nullptr, std::make_unique<BMessage>(m_amount_changed));
  amount_ = amount.get();
  current_locale().currency_to_string(
      (transaction_.amount() < 0) ? transaction_.amount().invert_as_copy()
                                  : transaction_.amount(),
      tempstr);
  amount_->SetText(tempstr);

  // Category
  auto category_label = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("aVeryLongCategoryName"), .h = kSizeUnset});

  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", transaction_.name_at(0),
      std::make_unique<BMessage>(m_category_changed));
  category_ = category.get();
  category_->set_type(transaction_.type().type());
  auto category_button = std::make_unique<CategoryButton>(category_);
  category_button_ = category_button.get();

  // Memo
  auto memo_label = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto memo =
      std::make_unique<NavTextBox>("memoentry", "", transaction_.memo(),
                                   std::make_unique<BMessage>(m_memo_changed));
  memo_ = memo.get();

  // Controls
  auto split = std::make_unique<BCheckBox>(
      "expander", B_TRANSLATE("Show split"),
      std::make_unique<BMessage>(m_expander_changed), BViewFlag::WillDraw);
  split_ = split.get();
  split_->SetExplicitMaxSize(gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto help_button = std::make_unique<HelpButton>("start.html", "#transaction");

  // SplitContainer
  auto split_container =
      std::make_unique<BView>("splitcontainer", BViewFlag::WillDraw);
  split_container_ = split_container.get();
  split_container_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  split_container_->Hide();

  auto add_split =
      std::make_unique<BButton>("addsplit", B_TRANSLATE("Add item"),
                                std::make_unique<BMessage>(m_add_split));
  add_split_ = add_split.get();
  auto remove_split =
      std::make_unique<BButton>("removesplit", B_TRANSLATE("Remove item"),
                                std::make_unique<BMessage>(m_remove_split));
  remove_split_ = remove_split.get();

  std::string total_label(B_TRANSLATE("Total:"));
  std::string temp_total;
  current_locale().currency_to_string(
      transaction_.amount().absolute_value().as_float(), temp_total);
  total_label += " " + temp_total;

  auto split_total =
      std::make_unique<SplitTotalView>("splittotal", total_label.c_str());
  split_total_ = split_total.get();
  split_total_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  auto enter = std::make_unique<BButton>(
      "enterbutton", B_TRANSLATE("Enter"),
      std::make_unique<BMessage>(m_enter_transaction));
  enter_ = enter.get();

  enter_->MakeDefault(true);

  // Split category
  auto split_category_label = std::make_unique<BStringView>(
      "categorylabel", B_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  split_category_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("aVeryLongCategoryName"), .h = kSizeUnset});
  auto split_category = std::make_unique<CategoryBox>(
      "splitcategory", "", transaction_.name_at(0), nullptr);
  split_category_ = split_category.get();
  // fSplitCategory = new BTextControl("splitcategory", NULL, NULL, NULL,
  // B_WILL_DRAW);
  auto split_category_button =
      std::make_unique<CategoryButton>(split_category_);

  // Split amount
  auto split_amount_label = std::make_unique<BStringView>(
      "amountlabel", B_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  split_amount_label->SetExplicitSize(
      gfx::Size{.w = StringWidth("$10,000,000,000.00"), .h = kSizeUnset});
  auto split_amount =
      std::make_unique<BTextControl>("splitamount", "", "", nullptr);
  split_amount_ = split_amount.get();

  // Split memo
  auto split_memo_label = std::make_unique<BStringView>(
      "memolabel", B_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  split_memo_label->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});
  auto split_memo =
      std::make_unique<BTextControl>("splitmemo", "", "", nullptr);
  split_memo_ = split_memo.get();

  // Split list
  auto split_items = std::make_unique<BListView>("splititems");
  split_items_ = split_items.get();
  split_items_->SetSelectionMessage(std::make_unique<BMessage>(m_select_split));
  auto split_scroller = std::make_unique<BScrollView>(
      "split scroller", std::move(split_items), BViewFlags(), false, true);
  split_scroller_ = split_scroller.get();
  split_scroller_->SetExplicitMaxSize(
      gfx::Size{.w = kSizeUnlimited, .h = kSizeUnset});

  // NewGUI port: the key filter is made when the view comes into a window
  // (AttachedToWindow()), which then owns it

  current_date_ = transaction_.date();

  const Locale locale = transaction_.get_account()->get_locale();

  const int32 count = transaction_.count_categories();
  for (int32 i = 0; i < count; i++) {
    auto item = std::make_unique<SplitItem>();
    item->set_category(transaction_.name_at(i));
    item->set_amount(transaction_.amount_at(i));
    item->set_memo(transaction_.memo_at(i));

    split_items_->AddItem(std::move(item));
  }

  if (transaction_.count_categories() > 1 ||
      strcmp(transaction_.name_at(0),
             B_TRANSLATE_ALL("Split", "CommonTerms",
                             "The noun 'split', as in 'a split-category'")) ==
          0) {
    category_->SetText(B_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    start_expanded_ = true;
  }

  auto calendar_widget =
      std::make_unique<BView>("calendarwidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(calendar_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(date))
      .Add(std::move(calendar_button));

  auto category_widget =
      std::make_unique<BView>("categorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(category_widget.get(), BOrientation::Horizontal, -2)
      .Add(std::move(category))
      .Add(std::move(category_button));

  auto split_category_widget =
      std::make_unique<BView>("splitcategorywidget", BViewFlag::WillDraw);
  BLayoutBuilder::Group<>(split_category_widget.get(), BOrientation::Horizontal,
                          -2)
      .Add(std::move(split_category))
      .Add(std::move(split_category_button));

  BLayoutBuilder::Group<>(split_container_, BOrientation::Vertical, 0)
      .SetInsets(0)
      .Add(std::make_unique<BSeparatorView>(BOrientation::Horizontal,
                                            BBorderStyle::Plain))
      .AddStrut(kUseSmallSpacing)
      .AddGrid(1.0F, 0.0F)
      .Add(std::move(add_split), 0, 0)
      .Add(std::move(remove_split), 1, 0)
      .AddGlue(2, 0)
      .Add(std::move(split_total), 3, 0)
      .AddGlue(4, 0)
      .End()
      .AddStrut(kUseSmallSpacing)
      .AddGrid(1.0F, 0.0F)
      .SetColumnWeight(2, 2.0F)
      .Add(std::move(split_category_label), 0, 0)
      .Add(std::move(split_category_widget), 0, 1)
      .Add(std::move(split_amount_label), 1, 0)
      .Add(std::move(split_amount), 1, 1)
      .Add(std::move(split_memo_label), 2, 0)
      .Add(std::move(split_memo), 2, 1)
      .End()
      .Add(std::move(split_scroller));

  BLayoutBuilder::Group<>(this, BOrientation::Vertical, kUseDefaultSpacing)
      .SetInsets(kUseWindowSpacing)
      .AddGrid(1.0F, 0.0F)
      // .SetColumnWeight(1, 0.5f)
      .SetColumnWeight(2, 2.0F)
      .SetColumnWeight(3, 1.0F)
      .Add(std::move(date_label), 0, 0)
      .Add(std::move(calendar_widget), 0, 1)
      .Add(std::move(payee_label), 1, 0)
      .Add(std::move(payee), 1, 1)
      .Add(std::move(amount_label), 2, 0)
      .Add(std::move(amount), 2, 1)
      .Add(std::move(category_label), 0, 2)
      .Add(std::move(category_widget), 0, 3)
      .Add(std::move(memo_label), 1, 2, 2)
      .Add(std::move(memo), 1, 3, 2)
      .End()
      .AddGroup(BOrientation::Horizontal)
      .Add(std::move(split))
      .AddGlue()
      .Add(std::move(help_button))
      .Add(std::move(enter))
      .End()
      .AddGroup(BOrientation::Vertical, 0.0F)
      .Add(std::move(split_container))
      .End();
}

void SplitView::AttachedToWindow() {
  SetViewUIColor(BColorWhich::PanelBackground);
  key_filter_ = dynamic_cast<SplitViewFilter*>(
      Window()->AddCommonFilter(std::make_unique<SplitViewFilter>(this)));
  messenger_ = BMessenger(this);
  set_notify_target(this);

  enter_->SetTarget(this);
  split_->SetTarget(this);
  add_split_->SetTarget(this);
  remove_split_->SetTarget(this);
  split_items_->SetTarget(this);
}

void SplitView::AllAttached() {
  BView::AllAttached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // AttachedToWindow(), and the focus once all views are in the window
  // (Haiku: in AttachedToWindow())
  date_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  payee_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  amount_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  category_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));
  memo_->get_filter()->set_messenger(std::make_unique<BMessenger>(this));

  date_->MakeFocus(true);

  if (start_expanded_) {
    //  fSplit->Invoke();
    toggle_split();
    split_category_->MakeFocus(true);
  }

  if (split_items_->CountItems() > 0) {
    split_items_->Select(0);
  }
}

void SplitView::DetachedFromWindow() {
  // the window gives the filter back, which destroys it
  std::ignore = Window()->RemoveCommonFilter(key_filter_);
  key_filter_ = nullptr;
}

void SplitView::MessageReceived(BMessage* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_expander_changed: {
      toggle_split();
      break;
    }
    case m_payee_autocomplete: {
      const int32 start = msg->GetInt32("start", 0);
      const std::string string(msg->GetString("string", ""));
      payee_->SetText(string);
      payee_->TextView()->Select(start, static_cast<int32>(string.length()));
      break;
    }
    case m_category_autocomplete: {
      handle_category_autocomplete(msg);
      break;
    }
    case m_enter_transaction: {
      handle_enter_transaction();
      break;
    }
    case m_previous_field: {
      handle_previous_field();
      break;
    }
    case m_next_field: {
      handle_next_field();
      break;
    }
    case m_add_split: {
      handle_add_split();
      break;
    }
    case m_remove_split: {
      handle_remove_split();
      break;
    }
    case m_select_split: {
      handle_select_split();
      break;
    }
    case m_edit_key: {
      // we receive this message when the user uses an editing key, such as
      // backspace or delete. The reason we do this is to allow the textbox
      // filter to let the editing key pass through and still save the changes
      // to disk
      if (auto command = msg->FindInt32("command"); command.has_value()) {
        std::ignore = messenger_.SendMessage(static_cast<uint32>(*command));
      }
      break;
    }
    // These shouldn't even be necessary, but I guess for performance
    // reasons, BTextControls don't send update messages with every keystroke,
    // which, unfortunately, is what we want.
    case m_split_category_changed: {
      handle_split_category_changed();
      break;
    }
    case m_split_amount_changed: {
      handle_split_amount_changed();
      break;
    }
    case m_split_memo_changed: {
      handle_split_memo_changed();
      break;
    }
    case m_next_split: {
      handle_next_split();
      break;
    }
    case m_previous_split: {
      handle_previous_split();
      break;
    }
    default: {
      BView::MessageReceived(msg);
    }
  }
}

void SplitView::handle_category_autocomplete(const BMessage* msg) {
  const int32 start = msg->GetInt32("start", 0);
  const std::string string(msg->GetString("string", ""));
  if (split_container_->IsHidden()) {
    category_->SetText(string);
    category_->TextView()->Select(start, static_cast<int32>(string.length()));
  } else {
    split_category_->SetText(string);
    split_category_->TextView()->Select(start,
                                        static_cast<int32>(string.length()));
  }
}

void SplitView::handle_enter_transaction() {
  // The text filter sends this message whenever the user hits Enter
  // from the Memo field. The SplitView instance should do whatever is
  // needed to post the transaction into the register
  if (!date_->validate()) {
    return;
  }

  if (!payee_->validate()) {
    return;
  }

  if (!amount_->validate()) {
    return;
  }

  if (split_container_->IsHidden()) {
    // NewGUI port: CategoryBox::validate() may have to ask for the
    // type; then it sends this message again once the user answered
    if (!category_->validate(std::make_unique<BMessage>(m_enter_transaction))) {
      return;
    }
  } else {
    if (!validate_split_items()) {
      return;
    }
  }
  Account* account = transaction_.get_account();
  if (account == nullptr) {
    show_bug("NULL transaction account in SplitView::M_ENTER_TRANSACTION");
  }

  const std::unique_ptr<Category> cat = make_category();
  transaction_.set(account, std::string(date_->Text()).c_str(),
                   category_->get_type().c_str(),
                   std::string(payee_->Text()).c_str(),
                   std::string(amount_->Text()).c_str(), nullptr,
                   std::string(memo_->Text()).c_str(), transaction_.status());
  transaction_.set_category(*cat);

  try {
    database().remove_transaction(transaction_.get_id());

    // This adds the transaction data without generating a new transaction
    // id
    database().add_transaction(transaction_, false);
  } catch (CppSQLite3Exception& e) {
    show_bug(e.error_message());
  }
  std::ignore = Window()->PostMessage(kQuitRequested);
}

void SplitView::handle_previous_field() {
  if (!focus_previous_from_entry() && !focus_previous_from_split()) {
    // We should *never* be here
    show_bug("M_PREVIOUS_FIELD received for unrecognized view");
  }
}

bool SplitView::focus_previous_from_entry() {
  if (date_->TextView()->IsFocus()) {
    if (date_->validate()) {
      enter_->MakeFocus(true);
    }
  } else if (payee_->TextView()->IsFocus()) {
    if (payee_->validate()) {
      date_->MakeFocus(true);
    }
  } else if (amount_->TextView()->IsFocus()) {
    if (amount_->validate()) {
      payee_->MakeFocus(true);
    }
  } else if (category_->TextView()->IsFocus()) {
    // NewGUI port: sent again once the user chose the type
    if (category_->validate(std::make_unique<BMessage>(m_previous_field))) {
      amount_->MakeFocus(true);
    }
  } else if (memo_->TextView()->IsFocus()) {
    if (split_container_->IsHidden()) {
      category_->MakeFocus(true);
    } else {
      amount_->MakeFocus(true);
    }
  } else {
    return false;
  }
  return true;
}

bool SplitView::focus_previous_from_split() {
  if (split_->IsFocus()) {
    memo_->MakeFocus(true);
  } else if (add_split_->IsFocus()) {
    split_->MakeFocus(true);
  } else if (remove_split_->IsFocus()) {
    add_split_->MakeFocus(true);
  } else if (split_category_->TextView()->IsFocus()) {
    remove_split_->MakeFocus(true);
  } else if (split_amount_->TextView()->IsFocus()) {
    if (validate_split_amount_field()) {
      split_category_->MakeFocus(true);
    }
  } else if (split_memo_->TextView()->IsFocus()) {
    split_amount_->MakeFocus(true);
  } else if (split_scroller_->IsFocus()) {
    split_memo_->MakeFocus();
  } else if (enter_->IsFocus()) {
    if (split_container_->IsHidden()) {
      split_->MakeFocus(true);
    } else {
      split_items_->MakeFocus(true);
    }
  } else {
    return false;
  }
  return true;
}

void SplitView::handle_next_field() {
  // This message is received from the text filter in order to
  // use the Enter key to change from one entry field to another
  if (!focus_next_from_entry() && !focus_next_from_split()) {
    // We should *never* be here
    show_bug("M_NEXT_FIELD received for unrecognized view");
  }
}

bool SplitView::focus_next_from_entry() {
  if (date_->TextView()->IsFocus()) {
    if (date_->validate()) {
      payee_->MakeFocus(true);
    }
  } else if (payee_->TextView()->IsFocus()) {
    if (payee_->validate()) {
      amount_->MakeFocus(true);
    }
  } else if (amount_->TextView()->IsFocus()) {
    if (amount_->validate()) {
      if (split_container_->IsHidden()) {
        category_->MakeFocus(true);
      } else {
        memo_->MakeFocus(true);
      }
    }
  } else if (category_->TextView()->IsFocus()) {
    // NewGUI port: sent again once the user chose the type
    if (category_->validate(std::make_unique<BMessage>(m_next_field))) {
      memo_->MakeFocus(true);
    }
  } else if (memo_->TextView()->IsFocus()) {
    split_->MakeFocus(true);
  } else {
    return false;
  }
  return true;
}

bool SplitView::focus_next_from_split() {
  if (split_->IsFocus()) {
    if (split_container_->IsHidden()) {
      enter_->MakeFocus(true);
    } else {
      add_split_->MakeFocus(true);
    }
  } else if (add_split_->IsFocus()) {
    remove_split_->MakeFocus(true);
  } else if (remove_split_->IsFocus()) {
    split_category_->MakeFocus(true);
  } else if (split_category_->TextView()->IsFocus()) {
    split_amount_->MakeFocus(true);
  } else if (split_amount_->TextView()->IsFocus()) {
    if (validate_split_amount_field()) {
      split_memo_->MakeFocus(true);
    }
  } else if (split_memo_->TextView()->IsFocus()) {
    split_items_->MakeFocus(true);
  } else if (split_items_->IsFocus()) {
    enter_->MakeFocus(true);
  } else if (enter_->IsFocus()) {
    date_->MakeFocus(true);
  } else {
    return false;
  }
  return true;
}

void SplitView::handle_add_split() {
  if (split_container_->IsHidden()) {
    toggle_split();
  }

  auto new_item = std::make_unique<SplitItem>();
  SplitItem* item = new_item.get();
  item->set_category(B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  item->set_amount(transaction_.amount().absolute_value() -
                   calculate_total().absolute_value());
  split_items_->AddItem(std::move(new_item));
  split_items_->Select(split_items_->IndexOf(item));
  split_category_->MakeFocus(true);
  split_category_->TextView()->SelectAll();
  std::ignore = messenger_.SendMessage(m_split_amount_changed);
}

void SplitView::handle_remove_split() {
  if (split_container_->IsHidden()) {
    return;
  }

  const int32 selection = split_items_->CurrentSelection();
  if (selection < 0) {
    return;
  }

  int32 newselection = 0;
  if (split_items_->CountItems() == 1) {
    newselection = -1;
  } else {
    newselection = (selection == 0) ? 0 : selection - 1;
  }

  // NewGUI port: remove_item() gives the item back, dropping it destroys it
  split_items_->RemoveItem(selection);
  split_items_->Select(newselection);
  split_category_->TextView()->SelectAll();

  std::ignore = messenger_.SendMessage(m_split_amount_changed);
}

void SplitView::handle_select_split() {
  const int32 selection = split_items_->CurrentSelection();
  if (selection < 0) {
    return;
  }

  auto* item = dynamic_cast<SplitItem*>(split_items_->ItemAt(selection));
  split_category_->SetText(item->get_category());

  std::string amount;
  current_locale().currency_to_string(item->get_amount().absolute_value(),
                                      amount);
  split_amount_->SetText(amount);

  split_memo_->SetText(item->get_memo());
  split_category_->TextView()->SelectAll();
}

void SplitView::handle_split_category_changed() {
  const int32 selection = split_items_->CurrentSelection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->ItemAt(selection));
  if (splititem == nullptr) {
    return;
  }

  const std::string category_text(split_category_->Text());
  splititem->set_category(category_text.c_str());
  split_items_->InvalidateItem(selection);

  if (category_text.empty()) {
    transaction_.set_name_at(
        selection, B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  } else {
    transaction_.set_name_at(selection, category_text.c_str());
  }
}

void SplitView::handle_split_amount_changed() {
  const int32 selection = split_items_->CurrentSelection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->ItemAt(selection));
  if (splititem == nullptr) {
    // Reset split_total_ if last split item is removed
    std::string total_label(B_TRANSLATE("Total:"));
    std::string temp_total;
    current_locale().currency_to_string(
        transaction_.amount().absolute_value().as_float(), temp_total);
    total_label += " " + temp_total;
    split_total_->set_high_color(ui_color(BColorWhich::PanelText));
    split_total_->SetText(total_label);
    split_amount_->SetText(temp_total);
    memo_->SetText(split_memo_->Text());
    category_->SetText(split_category_->Text());
    return;
  }

  Fixed fixed;
  if (current_locale().string_to_currency(
          std::string(split_amount_->Text()).c_str(), fixed) != Status::ok) {
    return;
  }

  splititem->set_amount(fixed);
  split_items_->InvalidateItem(selection);

  transaction_.set_amount_at(selection, fixed);

  std::string total_label(B_TRANSLATE("Total:"));
  std::string temp_total;
  const Fixed total_fixed(calculate_total().absolute_value());
  current_locale().currency_to_string(total_fixed, temp_total);
  total_label += " " + temp_total;
  split_total_->SetText(total_label);

  // Color total if the splits don't add up to the transaction amount
  const gfx::Color total_color =
      (total_fixed == transaction_.amount().absolute_value())
          ? ui_color(BColorWhich::PanelText)
          : failure_color();
  split_total_->set_high_color(total_color);
}

void SplitView::handle_split_memo_changed() {
  const int32 selection = split_items_->CurrentSelection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->ItemAt(selection));
  if (splititem == nullptr) {
    return;
  }

  const std::string memo_text(split_memo_->Text());
  splititem->set_memo(memo_text.c_str());
  split_items_->InvalidateItem(selection);

  transaction_.set_memo_at(selection, memo_text.c_str());
}

void SplitView::handle_next_split() {
  if (split_container_->IsHidden()) {
    return;
  }

  const int32 selection = split_items_->CurrentSelection();
  if (selection == split_items_->CountItems() - 1 || selection < 0) {
    return;
  }

  split_items_->Select(selection + 1);
}

void SplitView::handle_previous_split() {
  if (split_container_->IsHidden()) {
    return;
  }

  const int32 selection = split_items_->CurrentSelection();
  if (selection < 1) {
    return;
  }

  split_items_->Select(selection - 1);
}

void SplitView::set_fields(const char* date, const char* /*type*/,
                           const char* payee, const char* amount,
                           const char* category, const char* memo) {
  date_->SetText(date);
  payee_->SetText(payee);
  amount_->SetText(amount);
  category_->SetText(category);
  memo_->SetText(memo);
}

void SplitView::handle_notify(const uint64& value, const BMessage* msg) {
  if ((value & watch_select) != 0U) {
    if ((value & watch_account) != 0U) {
      make_empty();
    } else if ((value & watch_transaction) != 0U) {
      // NewGUI port: the notification carries the transaction's ID
      // instead of a pointer to its data
      TransactionData trans;
      if (auto id = msg->FindInt32("id");
          id.has_value() &&
          database().get_transaction(static_cast<uint32>(*id), trans)) {
        current_date_ = trans.date();
      }
    }
  }
}

void SplitView::make_empty() {
  date_->SetText("");
  payee_->SetText("");
  amount_->SetText("");
  category_->SetText("");
  memo_->SetText("");
}

void SplitView::MakeFocus(bool value) { date_->MakeFocus(value); }

void SplitView::FrameResized(float /*width*/, float /*height*/) {}

bool SplitView::validate_split_amount_field() {
  if (split_amount_->Text().empty()) {
    split_amount_->SetText("0");
  }

  Fixed amount;
  if (current_locale().string_to_currency(
          std::string(split_amount_->Text()).c_str(), amount) != Status::ok) {
    show_alert(B_TRANSLATE_CONTEXT("CapitalBe didn't understand the amount",
                                   "TextInput"),
               B_TRANSLATE_CONTEXT(
                   "There may be a typo or the wrong kind of currency symbol "
                   "for this account.",
                   "TextInput"));
    split_amount_->MakeFocus(true);
    return false;
  }

  std::string string;
  current_locale().currency_to_string(amount, string);
  split_amount_->SetText(string);
  return true;
}

bool SplitView::validate_split_items() {
  if (split_items_->CountItems() == 0) {
    return true;
  }

  Fixed total;
  for (int32 i = 0; i < split_items_->CountItems(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->ItemAt(i));
    total += item->get_amount().absolute_value();
  }

  Fixed amount;
  if (current_locale().string_to_currency(std::string(amount_->Text()).c_str(),
                                          amount) != Status::ok) {
    amount_->MakeFocus(true);
    show_alert(B_TRANSLATE_CONTEXT("CapitalBe didn't understand the amount",
                                   "TextInput"),
               B_TRANSLATE_CONTEXT(
                   "There may be a typo or the wrong kind of currency symbol "
                   "for this account.",
                   "TextInput"));

    return false;
  }

  if (total != amount.absolute_value()) {
    std::string errormsg;
    std::string totalstr;
    current_locale().currency_to_string(total, totalstr);

    errormsg = B_TRANSLATE(
        "When the split items are added together, they need to add up "
        "to %%ENTERED_AMOUNT%%. Currently, they add up to %%TOTAL_AMOUNT%%");
    // NewGUI port: ReplaceAll() for BString::ReplaceFirst(); each occurs once
    replace_all(errormsg, "%%ENTERED_AMOUNT%%", amount_->Text());
    replace_all(errormsg, "%%TOTAL_AMOUNT%%", totalstr);

    show_alert(B_TRANSLATE("The split total must match the amount box"),
               errormsg.c_str());
    split_amount_->MakeFocus(true);
    return false;
  }
  return true;
}

bool SplitView::validate_all_fields() {
  std::string date;
  if (date_->Text().empty()) {
    Locale::date_to_string(current_date_, date);
    date_->SetText(date);
  } else if (!date_->validate()) {
    return false;
  }

  if (!payee_->validate()) {
    return false;
  }

  if (split_container_->IsHidden()) {
    if (!category_->validate()) {
      return false;
    }
  }

  if (!amount_->validate()) {
    return false;
  }

  if (!(validate_split_items())) {
    return false;
  }

  return true;
}

void SplitView::toggle_split() {
  if (split_container_->IsHidden()) {
    split_->SetValue(kControlOn);

    split_container_->Show();
    category_->SetEnabled(false);
    category_->SetText(B_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    category_button_->SetEnabled(false);
    amount_->SetEnabled(false);
    memo_->SetEnabled(false);
    if (category_->TextView()->IsFocus()) {
      memo_->MakeFocus();
    }
  } else {
    split_->SetValue(kControlOff);

    split_container_->Hide();
    Window()->ResizeToPreferred();

    category_->SetEnabled(true);
    category_->SetText(transaction_.name_at(0));
    category_button_->SetEnabled(true);
    amount_->SetEnabled(true);
    memo_->SetEnabled(true);
  }
}

std::unique_ptr<Category> SplitView::make_category() {
  // This makes a category object from the existing data
  auto cat = std::make_unique<Category>();
  Locale locale = transaction_.get_account()->get_locale();
  if (split_container_->IsHidden() || split_items_->CountItems() <= 1) {
    const std::string category_text(category_->Text());
    if (!category_text.empty() && !amount_->Text().empty()) {
      Fixed amt;
      if (locale.string_to_currency(std::string(amount_->Text()).c_str(),
                                    amt) == Status::ok) {
        const std::string typestr(category_->get_type());
        if (count_chars(typestr) < 1 ||
            (i_compare(typestr, "dep") != 0 && amt.is_positive())) {
          amt.invert();
        }

        cat->add_item(category_text.c_str(), amt);
      }
    }
    return cat;
  }

  for (int32 i = 0; i < split_items_->CountItems(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->ItemAt(i));
    if ((item == nullptr) || strlen(item->get_category()) < 1 ||
        item->get_amount().is_zero()) {
      continue;
    }

    Fixed fixed = item->get_amount();

    const std::string typestr(category_->get_type());
    if (count_chars(typestr) < 1 ||
        (i_compare(typestr, "dep") != 0 && fixed.is_positive())) {
      fixed.invert();
    }

    cat->add_item(item->get_category(), fixed, item->get_memo());
  }

  return cat;
}

Fixed SplitView::calculate_total() {
  Fixed total;

  for (int32 i = 0; i < split_items_->CountItems(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->ItemAt(i));
    total += item->get_amount().absolute_value();
  }

  return total;
}

}  // namespace capitalbe_app
