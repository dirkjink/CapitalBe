/*
 * Copyright 2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/filter_view.hpp>

#include <capitalbe/account.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/num_box.hpp>
#include <capitalbe/register_view.hpp>
#include <capitalbe/transaction_data.hpp>

#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/grid_layout.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "FilterView";

namespace capitalbe_app {

FilterView::FilterView(const char* name, ViewFlags flags)
    : View(name, flags | ViewFlag::frame_events) {
  auto period_menu = std::make_unique<widgets::Menu>("timeperiod");
  period_menu_ = period_menu.get();
  // Important: keep the order according to filter_period_field in
  // RegisterView.h
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("All transactions"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("This month"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Last month"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("This quarter"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Last quarter"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("This year"),
      std::make_unique<Message>(m_filter_changed)));
  period_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Last year"),
      std::make_unique<Message>(m_filter_changed)));

  period_menu_->set_label_from_marked(true);
  period_menu_->set_radio_mode(true);
  period_menu_->item_at(0)->set_marked(true);

  auto period_field = std::make_unique<widgets::MenuField>(
      "periodfield", LIBNGUI_TRANSLATE("Period:"), std::move(period_menu));

  float maxwidth = 0;
  for (std::int32_t i = 0; i < period_menu_->count_items(); i++) {
    widgets::MenuItem* item = period_menu_->item_at(i);
    const float labelwidth = string_width(item->label());
    maxwidth = std::max(labelwidth, maxwidth);
  }
  maxwidth += string_width("XXXXXXX");

  std::string label(LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  label += ":";
  auto payee = std::make_unique<widgets::TextField>(
      "payee", label, "", std::make_unique<Message>(m_filter_changed));
  payee_ = payee.get();

  label = LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms");
  label += ":";
  auto category = std::make_unique<widgets::TextField>(
      "category", label, "", std::make_unique<Message>(m_filter_changed));
  category_ = category.get();

  label = LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms");
  label += ":";
  auto memo = std::make_unique<widgets::TextField>(
      "memo", label, "", std::make_unique<Message>(m_filter_changed));
  memo_ = memo.get();

  auto compare_menu = std::make_unique<widgets::Menu>("");
  compare_menu_ = compare_menu.get();
  compare_menu_->add_item(std::make_unique<widgets::MenuItem>(
      "≦", std::make_unique<Message>(m_filter_changed)));
  compare_menu_->add_item(std::make_unique<widgets::MenuItem>(
      "＝", std::make_unique<Message>(m_filter_changed)));
  compare_menu_->add_item(std::make_unique<widgets::MenuItem>(
      "≧", std::make_unique<Message>(m_filter_changed)));

  compare_menu_->set_label_from_marked(true);
  compare_menu_->set_radio_mode(true);
  compare_menu_->item_at(0)->set_marked(true);

  auto compare_field = std::make_unique<widgets::MenuField>(
      "compareField", "", std::move(compare_menu));
  compare_field->set_explicit_size(
      gfx::Size{string_width("≦") * 2, layout::size_unset});

  label = LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms");
  label += ":";
  auto amount =
      std::make_unique<NumBox>("amount", label.c_str(), nullptr,
                               std::make_unique<Message>(m_filter_changed));
  amount_ = amount.get();
  amount_->use_tab_filtering(false);
  amount_->allow_negatives(false);

  auto clear = std::make_unique<widgets::Button>(
      "clearbutton", LIBNGUI_TRANSLATE("Clear"),
      std::make_unique<Message>(m_clear_filter));
  clear_ = clear.get();
  auto filter = std::make_unique<widgets::Button>(
      "startbutton", LIBNGUI_TRANSLATE("Filter"),
      std::make_unique<Message>(m_start_filter));
  filter_ = filter.get();

  // NewGUI port: the layout item of the amount's text view takes the
  // control (take_view()), as only that item is in the layout
  auto amount_item = amount_->create_text_view_layout_item();
  std::ignore = amount_item->take_view(std::move(amount));

  auto amount_widget =
      std::make_unique<View>("amountWidget", ViewFlag::will_draw);
  layout::builder::Group<>(amount_widget.get(), layout::Orientation::horizontal,
                           -2)
      .add(std::move(compare_field))
      .add(std::move(amount_item));

  layout::GridLayout* filter_grid = nullptr;
  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(0)
      .add_grid(0.0F, layout::use_small_spacing)
      .get_layout(&filter_grid)
      .add_menu_field(std::move(period_field), 0, 0)
      .add_text_control(std::move(payee), 0, 1)
      .add_text_control(std::move(category), 0, 2)
      .add_text_control(std::move(memo), 0, 3)
      .add(std::make_unique<widgets::Label>("amountlabel", label), 0, 4)
      .add(std::move(amount_widget), 1, 4)
      .end()
      .add_strut(layout::use_big_spacing)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(clear))
      .add(std::move(filter))
      .end();

  filter_grid->set_min_column_width(1, maxwidth);
}

void FilterView::attached_to_window() {
  std::ignore = period_menu_->set_target_for_items(this);
  std::ignore = compare_menu_->set_target_for_items(this);
  std::ignore = payee_->set_target(this);
  std::ignore = category_->set_target(this);
  std::ignore = memo_->set_target(this);
  std::ignore = amount_->set_target(this);
  std::ignore = clear_->set_target(this);
  std::ignore = filter_->set_target(this);
}

void FilterView::message_received(Message* msg) {
  switch (msg->what) {
    case m_set_filter: {
      Account* acc = database().current_account();
      if (acc == nullptr) {
        break;
      }
      TransactionData data;
      database().get_transaction(acc->current_transaction(), acc->get_id(),
                                 data);

      std::string amount;
      current_locale().currency_to_string(data.amount().absolute_value(),
                                          amount);
      payee_->set_text(data.payee());
      category_->set_text(data.name_at(0));
      memo_->set_text(data.memo_at(0));
      compare_menu_->item_at(1)->set_marked(true);
      amount_->set_text(amount);

      payee_->make_focus(true);
      payee_->text_view()->select_all();
      send_filter_message();

      break;
    }
    case m_clear_filter: {
      make_empty();
      [[fallthrough]];
    }
    case m_start_filter:
    case m_filter_changed: {
      send_filter_message();
      break;
    }
    default: {
      View::message_received(msg);
    }
  }
}

void FilterView::make_empty() {
  period_menu_->item_at(0)->set_marked(true);
  payee_->set_text("");
  category_->set_text("");
  memo_->set_text("");
  compare_menu_->item_at(0)->set_marked(true);
  amount_->set_text("");
}

bool FilterView::is_empty() {
  return period_menu_->find_marked_index() == 0 && payee_->text().empty() &&
         category_->text().empty() && memo_->text().empty() &&
         compare_menu_->find_marked_index() == 0 && amount_->text().empty();
}

void FilterView::send_filter_message() {
  Message filter_msg(m_filter);
  std::ignore = filter_msg.add_string("payee", payee_->text());
  std::ignore = filter_msg.add_string("category", category_->text());
  std::ignore = filter_msg.add_string("memo", memo_->text());
  std::ignore = filter_msg.add_string("amount", amount_->text());
  std::ignore =
      filter_msg.add_int32("moreless", compare_menu_->find_marked_index());
  std::ignore =
      filter_msg.add_int32("period", period_menu_->find_marked_index());

  std::ignore = messenger_.send_message(filter_msg);
}

}  // namespace capitalbe_app
