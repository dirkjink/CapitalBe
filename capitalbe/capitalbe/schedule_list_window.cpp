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
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/scheduled_trans_item.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/column_list_view.hpp>
#include <libngui/widgets/column_types.hpp>
#include <libngui/widgets/menu.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/window.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "ScheduleListWindow";

using namespace ngui;

namespace capitalbe_app {

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON (the bits of "buttons"), which
// NewGUI does not name
static constexpr std::uint32_t secondary_mouse_button = 2;

ScheduleListView::ScheduleListView(const char* name, ViewFlags flags)
    : View(name, flags) {
  // the buttons
  auto remove_button = std::make_unique<widgets::Button>(
      "removebutton", LIBNGUI_TRANSLATE("Remove"),
      std::make_unique<Message>(m_remove_item));
  remove_button_ = remove_button.get();

  // the transaction list
  // NewGUI port: no SetEditMode() (NewGUI's list has no edit mode)
  auto list_view = std::make_unique<widgets::ColumnListView>(
      "listview", ViewFlags{}, BorderStyle::fancy);
  list_view_ = list_view.get();
  list_view_->set_selection_message(std::make_unique<Message>(m_selection));
  list_view_->set_sorting_enabled(false);

  const text::TruncationMode truncate = text::TruncationMode::middle;
  list_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"), 100, 25, 300,
          truncate, layout::HorizontalAlignment::left),
      0);

  const float amountwidth = string_width("$000,000.00");
  const float amountlabelwidth =
      string_width(LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  list_view_->add_column(std::make_unique<widgets::StringColumn>(
                             LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"),
                             std::max(amountwidth, amountlabelwidth) + 20, 25,
                             300, truncate, layout::HorizontalAlignment::left),
                         1);
  list_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Repeats"),
          string_width(LIBNGUI_TRANSLATE("Repeats")) + 30, 25, 300, truncate,
          layout::HorizontalAlignment::left),
      2);
  list_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Frequency"),
          string_width(LIBNGUI_TRANSLATE("Frequency")) + 30, 25, 300, truncate,
          layout::HorizontalAlignment::left),
      3);
  list_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Next payment"),
          string_width(LIBNGUI_TRANSLATE("Next payment")) + 20, 25, 300,
          truncate, layout::HorizontalAlignment::left),
      4);
  list_view_->add_column(
      std::make_unique<widgets::StringColumn>(
          LIBNGUI_TRANSLATE("Memo"),
          string_width("This is a relatively long memo text"), 25, 300,
          truncate, layout::HorizontalAlignment::left),
      5);
  const float maxwidth = refresh_schedule_list();
  best_width_ = (remove_button_->frame().width() * 2) + 45;
  best_width_ = std::max(best_width_, maxwidth + 35);
  best_width_ = std::max(best_width_, 400.0F);

  auto help_button =
      std::make_unique<HelpButton>("menus.html", "#scheduled-transactions");

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .set_insets(layout::use_default_spacing)
      .add(std::move(list_view))
      .add_group(layout::Orientation::horizontal)
      .add_glue()
      .add(std::move(help_button))
      .add(std::move(remove_button))
      .end();
}

void ScheduleListView::attached_to_window() {
  View::attached_to_window();
  std::ignore = list_view_->set_target(this);
  std::ignore = remove_button_->set_target(this);

  window()->resize_to(best_width_, window()->frame().height());
  list_view_->make_focus(true);
}

void ScheduleListView::message_received(Message* msg) {
  switch (msg->what) {
    case m_remove_item: {
      const std::int32_t selection =
          list_view_->index_of(list_view_->next_selected());
      if (selection < 0 ||
          std::cmp_greater_equal(selection, trans_list_.size())) {
        break;
      }

      ScheduledTransData* data =
          trans_list_[static_cast<size_t>(selection)].get();
      database().remove_scheduled_transaction(data->get_id());

      trans_list_.erase(trans_list_.begin() + selection);

      // NewGUI port: the list gives the row back; dropping it deletes it
      (void)list_view_->remove_row(list_view_->next_selected());
      break;
    }
    case m_selection: {
      const MouseState mouse = list_view_->mouse();
      gfx::Point where = mouse.location;
      const std::uint32_t buttons = mouse.buttons;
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
      View::message_received(msg);
      break;
    }
  }
}

float ScheduleListView::refresh_schedule_list() {
  trans_list_.clear();
  list_view_->make_empty();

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

  std::vector<std::uint32_t> idlist(static_cast<size_t>(transcount));

  query = database().db_query(
      "SELECT a.transid FROM scheduledlist as a LEFT JOIN accountlist AS b ON "
      "a.accountid = "
      "b.accountid WHERE b.status = \"open\" OR b.status = \"Open\";",
      "ScheduleListView::RefreshScheduleList: get transids");
  std::uint32_t count = 0;
  idlist[count] = static_cast<std::uint32_t>(query.get_int64_field(0));
  query.next_row();

  while (!query.eof()) {
    const auto value = static_cast<std::uint32_t>(query.get_int64_field(0));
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

  for (std::uint32_t i = 0; i <= count; i++) {
    auto sdata = std::make_unique<ScheduledTransData>();
    if (!database().get_scheduled_transaction(idlist[i], *sdata)) {
      continue;
    }

    const float width = string_width(sdata->payee());
    maxwidth = std::max(maxwidth, width);

    trans_list_.push_back(std::move(sdata));
  }

  for (const auto& sdata : trans_list_) {
    auto new_row = std::make_unique<widgets::Row>();
    widgets::Row* row = new_row.get();
    list_view_->add_row(std::move(new_row));

    std::string string;
    Locale locale = sdata->get_account()->get_locale();
    locale.currency_to_string(sdata->amount().absolute_value(), string);

    (void)row->set_field(std::make_unique<widgets::StringField>(sdata->payee()),
                         0);
    (void)row->set_field(std::make_unique<widgets::StringField>(string), 1);

    if (sdata->get_count() > 0) {
      string = std::to_string(sdata->get_count());
    } else {
      string = LIBNGUI_TRANSLATE("Unlimited");
    }

    (void)row->set_field(std::make_unique<widgets::StringField>(string), 2);

    switch (sdata->get_interval()) {
      case TransactionInterval::weekly: {
        string = LIBNGUI_TRANSLATE("Weekly");
        break;
      }
      case TransactionInterval::monthly: {
        string = LIBNGUI_TRANSLATE("Monthly");
        break;
      }
      case TransactionInterval::quarterly: {
        string = LIBNGUI_TRANSLATE("Quarterly");
        break;
      }
      case TransactionInterval::annually: {
        string = LIBNGUI_TRANSLATE("Annually");
        break;
      }
      default: {
        string = LIBNGUI_TRANSLATE("Unknown");
        break;
      }
    }

    // frequency
    (void)row->set_field(std::make_unique<widgets::StringField>(string), 3);

    // next pay date
    Locale::date_to_string(sdata->get_next_due_date(), string);
    (void)row->set_field(std::make_unique<widgets::StringField>(string), 4);

    // memo
    (void)row->set_field(std::make_unique<widgets::StringField>(sdata->memo()),
                         5);
  }

  list_view_->column_at(0)->set_width(maxwidth + 30);
  return list_view_->preferred_size().w;
}

void ScheduleListView::show_pop_up_menu(gfx::Point position) {
  if (showing_pop_up_menu_ || list_view_->count_rows() == 0) {
    return;
  }

  auto menu = std::make_unique<ScheduleContext>("PopUpMenu", Messenger(this));

  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Remove"), std::make_unique<Message>(m_remove_item)));
  std::ignore = menu->set_target_for_items(this);
  // NewGUI port: go() is asynchronous; the menu sends M_CLOSE_CONTEXT when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (widgets::PopUpMenu::go(std::move(menu),
                             list_view_->convert_to_screen(position),
                             {.auto_invoke = true})) {
    showing_pop_up_menu_ = true;
  }
}

ScheduleListWindow::ScheduleListWindow(const gfx::Rect& window_frame)
    : Window(window_frame, LIBNGUI_TRANSLATE("Scheduled transactions"),
             WindowLook::document, WindowFeel::normal) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .set_insets(0)
      .add(
          std::make_unique<ScheduleListView>("schedview", ViewFlag::will_draw));
  center_in(frame());

  //  AddShortcut('A',B_COMMAND_KEY, new BMessage(M_SHOW_ADD_WINDOW),view);
  //  AddShortcut('R',B_COMMAND_KEY, new BMessage(M_REMOVE_CATEGORY),view);
}

ScheduleContext::ScheduleContext(const char* name, Messenger target)
    : widgets::PopUpMenu(name, false, false), target_(std::move(target)) {}

ScheduleContext::~ScheduleContext() {
  std::ignore = target_.send_message(m_close_context);
}

}  // namespace capitalbe_app
