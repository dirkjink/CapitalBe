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

#include <libngui/app_defs.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/separator.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "SplitView";

namespace capitalbe_app {

// NewGUI port: Haiku's BStringView drew in its high color, which the split
// total set to the failure color when the splits don't add up. NewGUI's
// Label has no text color, so this one draws its text itself.
class SplitTotalView : public widgets::Label {
 public:
  SplitTotalView(const char* name, const char* text)
      : widgets::Label(name, text),
        color_(ui_color(look::ColorRole::panel_text)) {}

  void set_high_color(const gfx::Color& color) {
    color_ = color;
    invalidate();
  }

  void draw(look::DrawContext& context) override {
    look().draw_label(
        context, text(), bounds(), ui_color(look::ColorRole::panel_background),
        {},
        layout::Alignment{.horizontal = layout::HorizontalAlignment::left,
                          .vertical = layout::VerticalAlignment::middle},
        &color_);
  }

 private:
  gfx::Color color_;
};

SplitView::SplitView(const char* name, const TransactionData& trans,
                     const ViewFlags& flags)
    : View(name, flags | ViewFlag::frame_events),
      Observer(watch_select | watch_transaction | watch_account),

      transaction_(trans) {
  // Date
  auto date_label = std::make_unique<widgets::Label>(
      "datelabel", LIBNGUI_TRANSLATE_CONTEXT("Date", "CommonTerms"));
  date_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto date = std::make_unique<DateBox>(
      "dateentry", "", "text", std::make_unique<Message>(m_date_changed));
  date_ = date.get();
  date_->set_date(trans.date());
  std::string tempstr;
  Locale::date_to_string(transaction_.date(), tempstr);
  date_->set_text(tempstr);

  auto calendar_button = std::make_unique<CalendarButton>(date_);

  // Payee
  auto payee_label = std::make_unique<widgets::Label>(
      "payeelabel", LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto payee =
      std::make_unique<PayeeBox>("payeeentry", "", transaction_.payee(),
                                 std::make_unique<Message>(m_payee_changed));
  payee_ = payee.get();
  payee_->set_explicit_min_size(
      gfx::Size{string_width("QuiteLongPayeesName"), layout::size_unset});

  // Amount
  auto amount_label = std::make_unique<widgets::Label>(
      "amountlabel", LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->set_explicit_size(
      gfx::Size{string_width("$10,000,000,000.00"), layout::size_unset});

  auto amount = std::make_unique<CurrencyBox>(
      "amountentry", "", nullptr, std::make_unique<Message>(m_amount_changed));
  amount_ = amount.get();
  current_locale().currency_to_string(
      (transaction_.amount() < 0) ? transaction_.amount().invert_as_copy()
                                  : transaction_.amount(),
      tempstr);
  amount_->set_text(tempstr);

  // Category
  auto category_label = std::make_unique<widgets::Label>(
      "categorylabel", LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->set_explicit_size(
      gfx::Size{string_width("aVeryLongCategoryName"), layout::size_unset});

  auto category = std::make_unique<CategoryBox>(
      "categoryentry", "", transaction_.name_at(0),
      std::make_unique<Message>(m_category_changed));
  category_ = category.get();
  category_->set_type(transaction_.type().type());
  auto category_button = std::make_unique<CategoryButton>(category_);
  category_button_ = category_button.get();

  // Memo
  auto memo_label = std::make_unique<widgets::Label>(
      "memolabel", LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto memo =
      std::make_unique<NavTextBox>("memoentry", "", transaction_.memo(),
                                   std::make_unique<Message>(m_memo_changed));
  memo_ = memo.get();

  // Controls
  auto split = std::make_unique<widgets::CheckBox>(
      "expander", LIBNGUI_TRANSLATE("Show split"),
      std::make_unique<Message>(m_expander_changed), ViewFlag::will_draw);
  split_ = split.get();
  split_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto help_button = std::make_unique<HelpButton>("start.html", "#transaction");

  // SplitContainer
  auto split_container =
      std::make_unique<View>("splitcontainer", ViewFlag::will_draw);
  split_container_ = split_container.get();
  split_container_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  split_container_->hide();

  auto add_split = std::make_unique<widgets::Button>(
      "addsplit", LIBNGUI_TRANSLATE("Add item"),
      std::make_unique<Message>(m_add_split));
  add_split_ = add_split.get();
  auto remove_split = std::make_unique<widgets::Button>(
      "removesplit", LIBNGUI_TRANSLATE("Remove item"),
      std::make_unique<Message>(m_remove_split));
  remove_split_ = remove_split.get();

  std::string total_label(LIBNGUI_TRANSLATE("Total:"));
  std::string temp_total;
  current_locale().currency_to_string(
      transaction_.amount().absolute_value().as_float(), temp_total);
  total_label += " " + temp_total;

  auto split_total =
      std::make_unique<SplitTotalView>("splittotal", total_label.c_str());
  split_total_ = split_total.get();
  split_total_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto enter = std::make_unique<widgets::Button>(
      "enterbutton", LIBNGUI_TRANSLATE("Enter"),
      std::make_unique<Message>(m_enter_transaction));
  enter_ = enter.get();

  enter_->make_default(true);

  // Split category
  auto split_category_label = std::make_unique<widgets::Label>(
      "categorylabel", LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  split_category_label->set_explicit_size(
      gfx::Size{string_width("aVeryLongCategoryName"), layout::size_unset});
  auto split_category = std::make_unique<CategoryBox>(
      "splitcategory", "", transaction_.name_at(0), nullptr);
  split_category_ = split_category.get();
  // fSplitCategory = new BTextControl("splitcategory", NULL, NULL, NULL,
  // B_WILL_DRAW);
  auto split_category_button =
      std::make_unique<CategoryButton>(split_category_);

  // Split amount
  auto split_amount_label = std::make_unique<widgets::Label>(
      "amountlabel", LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  split_amount_label->set_explicit_size(
      gfx::Size{string_width("$10,000,000,000.00"), layout::size_unset});
  auto split_amount =
      std::make_unique<widgets::TextField>("splitamount", "", "", nullptr);
  split_amount_ = split_amount.get();

  // Split memo
  auto split_memo_label = std::make_unique<widgets::Label>(
      "memolabel", LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  split_memo_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto split_memo =
      std::make_unique<widgets::TextField>("splitmemo", "", "", nullptr);
  split_memo_ = split_memo.get();

  // Split list
  auto split_items = std::make_unique<widgets::ListView>("splititems");
  split_items_ = split_items.get();
  split_items_->set_selection_message(
      std::make_unique<Message>(m_select_split));
  auto split_scroller = std::make_unique<widgets::ScrollView>(
      "split scroller", std::move(split_items), ViewFlags(), false, true);
  split_scroller_ = split_scroller.get();
  split_scroller_->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  // NewGUI port: the key filter is made when the view comes into a window
  // (attached_to_window()), which then owns it

  current_date_ = transaction_.date();

  const Locale locale = transaction_.get_account()->get_locale();

  const std::int32_t count = transaction_.count_categories();
  for (std::int32_t i = 0; i < count; i++) {
    auto item = std::make_unique<SplitItem>();
    item->set_category(transaction_.name_at(i));
    item->set_amount(transaction_.amount_at(i));
    item->set_memo(transaction_.memo_at(i));

    split_items_->add_item(std::move(item));
  }

  if (transaction_.count_categories() > 1 ||
      strcmp(transaction_.name_at(0),
             LIBNGUI_TRANSLATE_ALL(
                 "Split", "CommonTerms",
                 "The noun 'split', as in 'a split-category'")) == 0) {
    category_->set_text(LIBNGUI_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    start_expanded_ = true;
  }

  auto calendar_widget =
      std::make_unique<View>("calendarwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(date))
      .add(std::move(calendar_button));

  auto category_widget =
      std::make_unique<View>("categorywidget", ViewFlag::will_draw);
  layout::builder::Group<>(category_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(category))
      .add(std::move(category_button));

  auto split_category_widget =
      std::make_unique<View>("splitcategorywidget", ViewFlag::will_draw);
  layout::builder::Group<>(split_category_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(std::move(split_category))
      .add(std::move(split_category_button));

  layout::builder::Group<>(split_container_, layout::Orientation::vertical, 0)
      .set_insets(0)
      .add(std::make_unique<widgets::Separator>(layout::Orientation::horizontal,
                                                BorderStyle::plain))
      .add_strut(layout::use_small_spacing)
      .add_grid(1.0F, 0.0F)
      .add(std::move(add_split), 0, 0)
      .add(std::move(remove_split), 1, 0)
      .add_glue(2, 0)
      .add(std::move(split_total), 3, 0)
      .add_glue(4, 0)
      .end()
      .add_strut(layout::use_small_spacing)
      .add_grid(1.0F, 0.0F)
      .set_column_weight(2, 2.0F)
      .add(std::move(split_category_label), 0, 0)
      .add(std::move(split_category_widget), 0, 1)
      .add(std::move(split_amount_label), 1, 0)
      .add(std::move(split_amount), 1, 1)
      .add(std::move(split_memo_label), 2, 0)
      .add(std::move(split_memo), 2, 1)
      .end()
      .add(std::move(split_scroller));

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_window_spacing)
      .add_grid(1.0F, 0.0F)
      // .SetColumnWeight(1, 0.5f)
      .set_column_weight(2, 2.0F)
      .set_column_weight(3, 1.0F)
      .add(std::move(date_label), 0, 0)
      .add(std::move(calendar_widget), 0, 1)
      .add(std::move(payee_label), 1, 0)
      .add(std::move(payee), 1, 1)
      .add(std::move(amount_label), 2, 0)
      .add(std::move(amount), 2, 1)
      .add(std::move(category_label), 0, 2)
      .add(std::move(category_widget), 0, 3)
      .add(std::move(memo_label), 1, 2, 2)
      .add(std::move(memo), 1, 3, 2)
      .end()
      .add_group(layout::Orientation::horizontal)
      .add(std::move(split))
      .add_glue()
      .add(std::move(help_button))
      .add(std::move(enter))
      .end()
      .add_group(layout::Orientation::vertical, 0.0F)
      .add(std::move(split_container))
      .end();
}

void SplitView::attached_to_window() {
  set_view_color(look::ColorRole::panel_background);
  key_filter_ = dynamic_cast<SplitViewFilter*>(
      window()->add_common_filter(std::make_unique<SplitViewFilter>(this)));
  messenger_ = Messenger(this);
  set_notify_target(this);

  std::ignore = enter_->set_target(this);
  std::ignore = split_->set_target(this);
  std::ignore = add_split_->set_target(this);
  std::ignore = remove_split_->set_target(this);
  std::ignore = split_items_->set_target(this);
}

void SplitView::all_attached() {
  View::all_attached();

  // NewGUI port: here, after the boxes set their own messengers in their
  // attached_to_window(), and the focus once all views are in the window
  // (Haiku: in AttachedToWindow())
  date_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  payee_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  amount_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  category_->get_filter()->set_messenger(std::make_unique<Messenger>(this));
  memo_->get_filter()->set_messenger(std::make_unique<Messenger>(this));

  date_->make_focus(true);

  if (start_expanded_) {
    //  fSplit->Invoke();
    toggle_split();
    split_category_->make_focus(true);
  }

  if (split_items_->count_items() > 0) {
    split_items_->select(0);
  }
}

void SplitView::detached_from_window() {
  // the window gives the filter back, which destroys it
  std::ignore = window()->remove_common_filter(key_filter_);
  key_filter_ = nullptr;
}

void SplitView::message_received(Message* msg) {
  if (dispatch_notification(msg)) {
    return;
  }

  switch (msg->what) {
    case m_expander_changed: {
      toggle_split();
      break;
    }
    case m_payee_autocomplete: {
      const std::int32_t start = msg->get_int32("start", 0);
      const std::string string(msg->get_string("string", ""));
      payee_->set_text(string);
      payee_->text_view()->select(start,
                                  static_cast<std::int32_t>(string.length()));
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
      if (auto command = msg->find_int32("command"); command.has_value()) {
        std::ignore =
            messenger_.send_message(static_cast<std::uint32_t>(*command));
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
      View::message_received(msg);
    }
  }
}

void SplitView::handle_category_autocomplete(const Message* msg) {
  const std::int32_t start = msg->get_int32("start", 0);
  const std::string string(msg->get_string("string", ""));
  if (split_container_->is_hidden()) {
    category_->set_text(string);
    category_->text_view()->select(start,
                                   static_cast<std::int32_t>(string.length()));
  } else {
    split_category_->set_text(string);
    split_category_->text_view()->select(
        start, static_cast<std::int32_t>(string.length()));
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

  if (split_container_->is_hidden()) {
    // NewGUI port: CategoryBox::validate() may have to ask for the
    // type; then it sends this message again once the user answered
    if (!category_->validate(std::make_unique<Message>(m_enter_transaction))) {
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
  transaction_.set(account, std::string(date_->text()).c_str(),
                   category_->get_type().c_str(),
                   std::string(payee_->text()).c_str(),
                   std::string(amount_->text()).c_str(), nullptr,
                   std::string(memo_->text()).c_str(), transaction_.status());
  transaction_.set_category(*cat);

  try {
    database().remove_transaction(transaction_.get_id());

    // This adds the transaction data without generating a new transaction
    // id
    database().add_transaction(transaction_, false);
  } catch (CppSQLite3Exception& e) {
    show_bug(e.error_message());
  }
  std::ignore = window()->post_message(msg_quit_requested);
}

void SplitView::handle_previous_field() {
  if (!focus_previous_from_entry() && !focus_previous_from_split()) {
    // We should *never* be here
    show_bug("M_PREVIOUS_FIELD received for unrecognized view");
  }
}

bool SplitView::focus_previous_from_entry() {
  if (date_->text_view()->is_focus()) {
    if (date_->validate()) {
      enter_->make_focus(true);
    }
  } else if (payee_->text_view()->is_focus()) {
    if (payee_->validate()) {
      date_->make_focus(true);
    }
  } else if (amount_->text_view()->is_focus()) {
    if (amount_->validate()) {
      payee_->make_focus(true);
    }
  } else if (category_->text_view()->is_focus()) {
    // NewGUI port: sent again once the user chose the type
    if (category_->validate(std::make_unique<Message>(m_previous_field))) {
      amount_->make_focus(true);
    }
  } else if (memo_->text_view()->is_focus()) {
    if (split_container_->is_hidden()) {
      category_->make_focus(true);
    } else {
      amount_->make_focus(true);
    }
  } else {
    return false;
  }
  return true;
}

bool SplitView::focus_previous_from_split() {
  if (split_->is_focus()) {
    memo_->make_focus(true);
  } else if (add_split_->is_focus()) {
    split_->make_focus(true);
  } else if (remove_split_->is_focus()) {
    add_split_->make_focus(true);
  } else if (split_category_->text_view()->is_focus()) {
    remove_split_->make_focus(true);
  } else if (split_amount_->text_view()->is_focus()) {
    if (validate_split_amount_field()) {
      split_category_->make_focus(true);
    }
  } else if (split_memo_->text_view()->is_focus()) {
    split_amount_->make_focus(true);
  } else if (split_scroller_->is_focus()) {
    split_memo_->make_focus();
  } else if (enter_->is_focus()) {
    if (split_container_->is_hidden()) {
      split_->make_focus(true);
    } else {
      split_items_->make_focus(true);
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
  if (date_->text_view()->is_focus()) {
    if (date_->validate()) {
      payee_->make_focus(true);
    }
  } else if (payee_->text_view()->is_focus()) {
    if (payee_->validate()) {
      amount_->make_focus(true);
    }
  } else if (amount_->text_view()->is_focus()) {
    if (amount_->validate()) {
      if (split_container_->is_hidden()) {
        category_->make_focus(true);
      } else {
        memo_->make_focus(true);
      }
    }
  } else if (category_->text_view()->is_focus()) {
    // NewGUI port: sent again once the user chose the type
    if (category_->validate(std::make_unique<Message>(m_next_field))) {
      memo_->make_focus(true);
    }
  } else if (memo_->text_view()->is_focus()) {
    split_->make_focus(true);
  } else {
    return false;
  }
  return true;
}

bool SplitView::focus_next_from_split() {
  if (split_->is_focus()) {
    if (split_container_->is_hidden()) {
      enter_->make_focus(true);
    } else {
      add_split_->make_focus(true);
    }
  } else if (add_split_->is_focus()) {
    remove_split_->make_focus(true);
  } else if (remove_split_->is_focus()) {
    split_category_->make_focus(true);
  } else if (split_category_->text_view()->is_focus()) {
    split_amount_->make_focus(true);
  } else if (split_amount_->text_view()->is_focus()) {
    if (validate_split_amount_field()) {
      split_memo_->make_focus(true);
    }
  } else if (split_memo_->text_view()->is_focus()) {
    split_items_->make_focus(true);
  } else if (split_items_->is_focus()) {
    enter_->make_focus(true);
  } else if (enter_->is_focus()) {
    date_->make_focus(true);
  } else {
    return false;
  }
  return true;
}

void SplitView::handle_add_split() {
  if (split_container_->is_hidden()) {
    toggle_split();
  }

  auto new_item = std::make_unique<SplitItem>();
  SplitItem* item = new_item.get();
  item->set_category(LIBNGUI_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  item->set_amount(transaction_.amount().absolute_value() -
                   calculate_total().absolute_value());
  split_items_->add_item(std::move(new_item));
  split_items_->select(split_items_->index_of(item));
  split_category_->make_focus(true);
  split_category_->text_view()->select_all();
  std::ignore = messenger_.send_message(m_split_amount_changed);
}

void SplitView::handle_remove_split() {
  if (split_container_->is_hidden()) {
    return;
  }

  const std::int32_t selection = split_items_->current_selection();
  if (selection < 0) {
    return;
  }

  std::int32_t newselection = 0;
  if (split_items_->count_items() == 1) {
    newselection = -1;
  } else {
    newselection = (selection == 0) ? 0 : selection - 1;
  }

  // NewGUI port: remove_item() gives the item back, dropping it destroys it
  (void)split_items_->remove_item(selection);
  split_items_->select(newselection);
  split_category_->text_view()->select_all();

  std::ignore = messenger_.send_message(m_split_amount_changed);
}

void SplitView::handle_select_split() {
  const std::int32_t selection = split_items_->current_selection();
  if (selection < 0) {
    return;
  }

  auto* item = dynamic_cast<SplitItem*>(split_items_->item_at(selection));
  split_category_->set_text(item->get_category());

  std::string amount;
  current_locale().currency_to_string(item->get_amount().absolute_value(),
                                      amount);
  split_amount_->set_text(amount);

  split_memo_->set_text(item->get_memo());
  split_category_->text_view()->select_all();
}

void SplitView::handle_split_category_changed() {
  const std::int32_t selection = split_items_->current_selection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->item_at(selection));
  if (splititem == nullptr) {
    return;
  }

  const std::string category_text(split_category_->text());
  splititem->set_category(category_text.c_str());
  split_items_->invalidate_item(selection);

  if (category_text.empty()) {
    transaction_.set_name_at(
        selection, LIBNGUI_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  } else {
    transaction_.set_name_at(selection, category_text.c_str());
  }
}

void SplitView::handle_split_amount_changed() {
  const std::int32_t selection = split_items_->current_selection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->item_at(selection));
  if (splititem == nullptr) {
    // Reset split_total_ if last split item is removed
    std::string total_label(LIBNGUI_TRANSLATE("Total:"));
    std::string temp_total;
    current_locale().currency_to_string(
        transaction_.amount().absolute_value().as_float(), temp_total);
    total_label += " " + temp_total;
    split_total_->set_high_color(ui_color(look::ColorRole::panel_text));
    split_total_->set_text(total_label);
    split_amount_->set_text(temp_total);
    memo_->set_text(split_memo_->text());
    category_->set_text(split_category_->text());
    return;
  }

  Fixed fixed;
  if (current_locale().string_to_currency(
          std::string(split_amount_->text()).c_str(), fixed) != Status::ok) {
    return;
  }

  splititem->set_amount(fixed);
  split_items_->invalidate_item(selection);

  transaction_.set_amount_at(selection, fixed);

  std::string total_label(LIBNGUI_TRANSLATE("Total:"));
  std::string temp_total;
  const Fixed total_fixed(calculate_total().absolute_value());
  current_locale().currency_to_string(total_fixed, temp_total);
  total_label += " " + temp_total;
  split_total_->set_text(total_label);

  // Color total if the splits don't add up to the transaction amount
  const gfx::Color total_color =
      (total_fixed == transaction_.amount().absolute_value())
          ? ui_color(look::ColorRole::panel_text)
          : failure_color();
  split_total_->set_high_color(total_color);
}

void SplitView::handle_split_memo_changed() {
  const std::int32_t selection = split_items_->current_selection();
  auto* splititem = dynamic_cast<SplitItem*>(split_items_->item_at(selection));
  if (splititem == nullptr) {
    return;
  }

  const std::string memo_text(split_memo_->text());
  splititem->set_memo(memo_text.c_str());
  split_items_->invalidate_item(selection);

  transaction_.set_memo_at(selection, memo_text.c_str());
}

void SplitView::handle_next_split() {
  if (split_container_->is_hidden()) {
    return;
  }

  const std::int32_t selection = split_items_->current_selection();
  if (selection == split_items_->count_items() - 1 || selection < 0) {
    return;
  }

  split_items_->select(selection + 1);
}

void SplitView::handle_previous_split() {
  if (split_container_->is_hidden()) {
    return;
  }

  const std::int32_t selection = split_items_->current_selection();
  if (selection < 1) {
    return;
  }

  split_items_->select(selection - 1);
}

void SplitView::set_fields(const char* date, const char* /*type*/,
                           const char* payee, const char* amount,
                           const char* category, const char* memo) {
  date_->set_text(date);
  payee_->set_text(payee);
  amount_->set_text(amount);
  category_->set_text(category);
  memo_->set_text(memo);
}

void SplitView::handle_notify(const std::uint64_t& value, const Message* msg) {
  if ((value & watch_select) != 0U) {
    if ((value & watch_account) != 0U) {
      make_empty();
    } else if ((value & watch_transaction) != 0U) {
      // NewGUI port: the notification carries the transaction's ID
      // instead of a pointer to its data
      TransactionData trans;
      if (auto id = msg->find_int32("id");
          id.has_value() &&
          database().get_transaction(static_cast<std::uint32_t>(*id), trans)) {
        current_date_ = trans.date();
      }
    }
  }
}

void SplitView::make_empty() {
  date_->set_text("");
  payee_->set_text("");
  amount_->set_text("");
  category_->set_text("");
  memo_->set_text("");
}

void SplitView::make_focus(bool value) { date_->make_focus(value); }

void SplitView::frame_resized(float /*width*/, float /*height*/) {}

bool SplitView::validate_split_amount_field() {
  if (split_amount_->text().empty()) {
    split_amount_->set_text("0");
  }

  Fixed amount;
  if (current_locale().string_to_currency(
          std::string(split_amount_->text()).c_str(), amount) != Status::ok) {
    show_alert(LIBNGUI_TRANSLATE_CONTEXT(
                   "CapitalBe didn't understand the amount", "TextInput"),
               LIBNGUI_TRANSLATE_CONTEXT(
                   "There may be a typo or the wrong kind of currency symbol "
                   "for this account.",
                   "TextInput"));
    split_amount_->make_focus(true);
    return false;
  }

  std::string string;
  current_locale().currency_to_string(amount, string);
  split_amount_->set_text(string);
  return true;
}

bool SplitView::validate_split_items() {
  if (split_items_->count_items() == 0) {
    return true;
  }

  Fixed total;
  for (std::int32_t i = 0; i < split_items_->count_items(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->item_at(i));
    total += item->get_amount().absolute_value();
  }

  Fixed amount;
  if (current_locale().string_to_currency(std::string(amount_->text()).c_str(),
                                          amount) != Status::ok) {
    amount_->make_focus(true);
    show_alert(LIBNGUI_TRANSLATE_CONTEXT(
                   "CapitalBe didn't understand the amount", "TextInput"),
               LIBNGUI_TRANSLATE_CONTEXT(
                   "There may be a typo or the wrong kind of currency symbol "
                   "for this account.",
                   "TextInput"));

    return false;
  }

  if (total != amount.absolute_value()) {
    std::string errormsg;
    std::string totalstr;
    current_locale().currency_to_string(total, totalstr);

    errormsg = LIBNGUI_TRANSLATE(
        "When the split items are added together, they need to add up "
        "to %%ENTERED_AMOUNT%%. Currently, they add up to %%TOTAL_AMOUNT%%");
    // NewGUI port: ReplaceAll() for BString::ReplaceFirst(); each occurs once
    replace_all(errormsg, "%%ENTERED_AMOUNT%%", amount_->text());
    replace_all(errormsg, "%%TOTAL_AMOUNT%%", totalstr);

    show_alert(LIBNGUI_TRANSLATE("The split total must match the amount box"),
               errormsg.c_str());
    split_amount_->make_focus(true);
    return false;
  }
  return true;
}

bool SplitView::validate_all_fields() {
  std::string date;
  if (date_->text().empty()) {
    Locale::date_to_string(current_date_, date);
    date_->set_text(date);
  } else if (!date_->validate()) {
    return false;
  }

  if (!payee_->validate()) {
    return false;
  }

  if (split_container_->is_hidden()) {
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
  if (split_container_->is_hidden()) {
    split_->set_value(widgets::control_on);

    split_container_->show();
    category_->set_enabled(false);
    category_->set_text(LIBNGUI_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'"));
    category_button_->set_enabled(false);
    amount_->set_enabled(false);
    memo_->set_enabled(false);
    if (category_->text_view()->is_focus()) {
      memo_->make_focus();
    }
  } else {
    split_->set_value(widgets::control_off);

    split_container_->hide();
    window()->resize_to_preferred();

    category_->set_enabled(true);
    category_->set_text(transaction_.name_at(0));
    category_button_->set_enabled(true);
    amount_->set_enabled(true);
    memo_->set_enabled(true);
  }
}

std::unique_ptr<Category> SplitView::make_category() {
  // This makes a category object from the existing data
  auto cat = std::make_unique<Category>();
  Locale locale = transaction_.get_account()->get_locale();
  if (split_container_->is_hidden() || split_items_->count_items() <= 1) {
    const std::string category_text(category_->text());
    if (!category_text.empty() && !amount_->text().empty()) {
      Fixed amt;
      if (locale.string_to_currency(std::string(amount_->text()).c_str(),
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

  for (std::int32_t i = 0; i < split_items_->count_items(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->item_at(i));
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

  for (std::int32_t i = 0; i < split_items_->count_items(); i++) {
    auto* item = dynamic_cast<SplitItem*>(split_items_->item_at(i));
    total += item->get_amount().absolute_value();
  }

  return total;
}

}  // namespace capitalbe_app
