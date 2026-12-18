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

#include <capitalbe/account.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/main_window.hpp>
#include <capitalbe/notifier.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/transaction.hpp>
#include <capitalbe/transaction_item.hpp>
#include <capitalbe/transaction_layout.hpp>

#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/paint.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/list_item.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/pop_up_menu.hpp>
#include <libngui/widgets/scroll_bar.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace ngui;

namespace capitalbe_app {

// NewGUI port: Haiku's B_SECONDARY_MOUSE_BUTTON, which NewGUI's public
// headers lack (its sources use the value of the "buttons" field, 2)
static constexpr std::int32_t secondary_mouse_button = 2;

namespace {

// Reads the fields the splits of a transaction share from the query's
// current row
void read_transaction_fields(CppSQLite3Query& query, TransactionData& data,
                             std::uint32_t id, Account* acc) {
  data.set_id(id);
  data.set_date(query.get_int64_field(2));
  data.set_type(query.get_string_field(3));
  data.set_payee(query.get_string_field(4));
  data.set_account(acc);
}

// Adds the split in the query's current row to the transaction and takes
// over its status
void read_split(CppSQLite3Query& query, TransactionData& data) {
  Fixed f;
  f.set_premultiplied(query.get_int64_field(5));
  data.add_category(query.get_string_field(6), f, true);

  if (!query.field_is_null(7)) {
    data.set_memo_at(data.count_categories() - 1, query.get_string_field(7));
  }

  const std::string status = query.get_string_field(8);
  if (i_compare(status, "Reconciled") == 0) {
    data.set_status(TransactionStatus::reconciled);
  } else if (i_compare(status, "Cleared") == 0) {
    data.set_status(TransactionStatus::cleared);
  } else {
    data.set_status(TransactionStatus::open);
  }
}

}  // namespace

TransactionView::TransactionView()
    : View("transactionview", ViewFlag::will_draw | ViewFlag::frame_events) {
  init_transaction_item_layout(this);

  auto list_view = std::make_unique<TransactionList>();
  list_view_ = list_view.get();
  list_view_->set_selection_message(
      std::make_unique<Message>(m_transaction_selected));
  list_view_->set_invocation_message(
      std::make_unique<Message>(m_transaction_invoked));
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "scrollregister", std::move(list_view), ViewFlags(), false, true);
  scroll_view_ = scroll_view.get();

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(0)
      .add(std::move(scroll_view));
}

TransactionView::~TransactionView() { list_view_->make_empty(); }

void TransactionView::attached_to_window() {
  set_view_color(parent()->view_color());
  std::ignore = list_view_->set_target(this);
  set_notify_target(this);

  // So the scrollbar initially starts with the proper steps
  widgets::ScrollBar* bar =
      scroll_view_->scroll_bar(layout::Orientation::vertical);

  float big = 0.0F;
  float small = 0.0F;
  bar->get_steps(&small, &big);
  big = static_cast<float>(
      static_cast<std::int32_t>(scroll_view_->frame().height() * .9));
  bar->set_steps(small, big);

  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->add_observer(this);
  }
}

void TransactionView::detached_from_window() {
  for (std::int32_t i = 0; i < database().count_accounts(); i++) {
    Account* account = database().account_at(i);
    account->remove_observer(this);
  }
}

void TransactionView::set_account(Account* acc, Message* msg) {
  // We accept NULL pointers because sometimes we're given them

  // NewGUI port: ListView::make_empty() destroys the items
  list_view_->make_empty();

  if (acc == nullptr) {
    return;
  }

  std::vector<std::unique_ptr<widgets::ListItem>> itemlist;
  std::string command;
  command =
      generate_query_command(static_cast<std::int32_t>(acc->get_id()), msg);

  CppSQLite3Query query =
      database().db_query(command.c_str(), "TransactionView::SetAccount");

  const Locale locale = acc->get_locale();

  std::uint32_t currentid = 0;
  if (!query.eof()) {
    TransactionData data;

    currentid = static_cast<std::uint32_t>(query.get_int_field(1));
    read_transaction_fields(query, data, currentid, acc);
    read_split(query, data);

    query.next_row();

    while (!query.eof()) {
      const auto newid = static_cast<std::uint32_t>(query.get_int_field(1));

      if (currentid != newid) {
        if (data.count_categories() == 1) {
          data.set_memo(data.memo_at(0));
        }

        itemlist.push_back(std::make_unique<TransactionItem>(data));
        data.make_empty();

        currentid = newid;
        read_transaction_fields(query, data, currentid, acc);
      }

      read_split(query, data);

      query.next_row();
    }

    // Add the last transaction data to the item list
    if (data.count_categories() == 1) {
      data.set_memo(data.memo_at(0));
    }

    itemlist.push_back(std::make_unique<TransactionItem>(data));
    list_view_->add_list(std::move(itemlist));
  }

  if (list_view_->current_selection() < 0) {
    list_view_->select(list_view_->count_items() - 1);
    list_view_->scroll_to_selection();
  }
}

TransactionItem* TransactionView::add_transaction(const TransactionData& trans,
                                                  const std::int32_t& index) {
  std::int32_t itemindex = 0;
  if (index < 0) {
    itemindex = find_index_for_date(trans.date(), trans.payee());
  } else {
    itemindex = index;
  }

  auto item = std::make_unique<TransactionItem>(trans);
  TransactionItem* transitem = item.get();
  list_view_->add_item(std::move(item), itemindex);
  return transitem;
}

void TransactionView::delete_transaction(const std::int32_t& index) {
  // This is totally bizarre. If we remove the first TransactionItem from the
  // actual list_view_, it removes *all* of the items. Does commenting out the
  // line create a memory leak? BDB doesn't report any leaks FWIW. That won't
  // work as a fix, though, because whenever a transaction is deleted anywhere
  // else, it causes a segfault. Grrr.... NewGUI port: remove_item() gives the
  // item back, dropping it destroys it
  (void)list_view_->remove_item(index);
}

void TransactionView::draw(look::DrawContext& context) {
  // NewGUI port: Haiku's inclusive BRect(0, 0, width, 46) is the half-open
  // one with one more pixel in each direction
  gfx::Rect frame = bounds();
  frame.y1 = frame.y0 + 47;
  context.canvas.stroke_rect(
      frame, gfx::Paint{.color = gfx::Color::from_rgba8(156, 156, 156)});
}

void TransactionView::edit_transaction() {
  const std::int32_t cs = list_view_->current_selection();
  list_view_->invalidate_item(cs);
}

void TransactionView::message_received(Message* message) {
  if (dispatch_notification(message)) {
    return;
  }

  switch (message->what) {
    case m_transaction_selected: {
      Account* acc = database().current_account();
      if (acc != nullptr) {
        auto* titem = dynamic_cast<TransactionItem*>(
            list_view_->item_at(list_view_->current_selection()));
        if (titem != nullptr) {
          acc->set_current_transaction(titem->get_id());
        }
      }
      break;
    }
    case m_transaction_invoked: {
      std::ignore = window()->post_message(m_edit_transaction);
      break;
    }
    case m_filter: {
      set_account(database().current_account(), message);
      list_view_->invalidate();
      break;
    }
    default: {
      View::message_received(message);
      break;
    }
  }
}

void TransactionView::handle_notify(const std::uint64_t& value,
                                    const Message* msg) {
  // NewGUI port: the notification arrives later, on this window's thread;
  // one that came while it watched it no more (during a mass edit) is
  // ignored, as Notifier::notify() did before
  if (!is_watching(value)) {
    return;
  }

  if ((value & watch_mass_edit) != 0U) {
    if (is_watching(watch_transaction)) {
      remove_watch(watch_all);
      add_watch(watch_mass_edit);
    } else {
      add_watch(watch_all);

      // need to reset all transactions for the current account
      set_account(database().current_account());
    }
  }

  if ((value & watch_transaction) != 0U) {
    handle_transaction_notify(value, msg);
  } else if ((value & watch_account) != 0U) {
    handle_account_notify(value, msg);
  } else if ((value & (watch_change | watch_locale)) != 0U) {
    // this case handles updates to the default locale
    // when the default locale is updated
    if (msg != nullptr) {
      const void* locale = msg->get_pointer("locale", nullptr);
      if (locale == &default_locale()) {
        list_view_->invalidate();
      }
    }
  }
}

void TransactionView::handle_transaction_notify(const std::uint64_t& value,
                                                const Message* msg) {
  std::uint32_t accountid = 0;
  if (auto id = msg->find_int32("accountid"); id.has_value()) {
    accountid = static_cast<std::uint32_t>(*id);
  } else {
    return;
  }

  if (database().current_account() != nullptr &&
      accountid == database().current_account()->get_id()) {
    // NewGUI port: the notifications carry the transaction's ID
    // instead of a pointer to its data, which is read here
    std::uint32_t id = 0;
    if (auto found = msg->find_int32("id"); found.has_value()) {
      id = static_cast<std::uint32_t>(*found);
    } else {
      return;
    }

    if ((value & watch_create) != 0U) {
      transaction_created(id, accountid);
    } else if ((value & watch_delete) != 0U) {
      transaction_deleted(id);
    } else if ((value & watch_change) != 0U) {
      transaction_changed(id, accountid);
    }
    /*          else
                if(value & WATCH_SELECT)
                {
                    fListView->Select(index);
                    fListView->ScrollToSelection();
                }
    */
  }
}

void TransactionView::transaction_created(std::uint32_t id,
                                          std::uint32_t accountid) {
  TransactionData trans;
  if (!database().get_transaction(id, accountid, trans)) {
    return;
  }

  // set_account() may have read it already since it was created
  const std::int32_t index = find_item_for_id(id);
  if (index >= 0) {
    (dynamic_cast<TransactionItem*>(list_view_->item_at(index)))
        ->set_data(trans);
    list_view_->invalidate_item(index);
    return;
  }

  TransactionItem* item = add_transaction(trans);
  list_view_->select(list_view_->index_of(item));
  list_view_->scroll_to_selection();
}

void TransactionView::transaction_deleted(std::uint32_t id) {
  const std::int32_t index = find_item_for_id(id);
  if (index < 0) {
    return;
  }

  delete_transaction(index);
}

void TransactionView::transaction_changed(std::uint32_t id,
                                          std::uint32_t accountid) {
  TransactionData data;
  if (database().get_transaction(id, accountid, data)) {
    const std::int32_t index = find_item_for_id(data.get_id());
    auto* item = dynamic_cast<TransactionItem*>(list_view_->item_at(index));
    if (item != nullptr) {
      item->set_data(data);
      list_view_->invalidate_item(index);
    }
  }
}

void TransactionView::handle_account_notify(const std::uint64_t& value,
                                            const Message* msg) {
  if ((value & watch_redraw) != 0U) {
    list_view_->invalidate();
  }

  if (msg == nullptr || !msg->has_pointer("item")) {
    return;
  }
  auto* acc = account_from_pointer(msg->get_pointer("item", nullptr));

  if ((value & watch_select) != 0U) {
    set_account(database().current_account());
  } else if ((value & watch_create) != 0U) {
    acc->add_observer(this);
  } else if ((value & (watch_change | watch_locale)) != 0U) {
    if (acc == database().current_account()) {
      list_view_->invalidate();
    }
  }
}

void TransactionView::frame_resized(float /*width*/, float /*height*/) {
  widgets::ScrollBar* bar =
      scroll_view_->scroll_bar(layout::Orientation::vertical);

  float big = 0.0F;
  float small = 0.0F;
  bar->get_steps(&small, &big);
  big = static_cast<float>(
      static_cast<std::int32_t>(scroll_view_->frame().height() * .9));
  bar->set_steps(small, big);
}

bool TransactionView::select_next() {
  const std::int32_t index = list_view_->current_selection();
  if (index < 0 || index >= list_view_->count_items() - 1) {
    return false;
  }
  list_view_->select(index + 1);
  list_view_->scroll_to_selection();
  return true;
}

bool TransactionView::select_previous() {
  const std::int32_t index = list_view_->current_selection();
  if (index <= 0) {
    return false;
  }
  list_view_->select(index - 1);
  list_view_->scroll_to_selection();
  return true;
}

bool TransactionView::select_first() {
  if (list_view_->count_items() <= 0) {
    return false;
  }
  list_view_->select(0);
  list_view_->scroll_to_selection();
  return true;
}

bool TransactionView::select_last() {
  if (list_view_->count_items() <= 0) {
    return false;
  }
  list_view_->select(list_view_->count_items() - 1);
  list_view_->scroll_to_selection();
  return true;
}

std::int32_t TransactionView::find_item_for_id(const std::uint32_t& id) {
  for (std::int32_t i = 0; i < list_view_->count_items(); i++) {
    auto* item = dynamic_cast<TransactionItem*>(list_view_->item_at(i));
    if (item->get_id() == id) {
      return i;
    }
  }
  return -1;
}

std::int32_t TransactionView::find_index_for_date(const time_t& time,
                                                  const char* payee) {
  // We need to find the appropriate index based on the date of
  // the transaction and insert it there
  const std::int32_t count = list_view_->count_items();

  if (count < 0) {
    return 0;
  }

  std::int32_t i = 0;
  while (i < count) {
    auto* item = dynamic_cast<TransactionItem*>(list_view_->item_at(i));

    if (time < item->get_date() ||
        (time == item->get_date() && strcmp(payee, item->get_payee()) <= 0)) {
      return i;
    }

    i++;
  }
  return list_view_->count_items();
}

TransactionList::TransactionList()
    : widgets::ListView("TransactionList",
                        widgets::ListViewType::single_selection,
                        ViewFlag::will_draw | ViewFlag::navigable |
                            ViewFlag::full_update_on_resize) {}

void TransactionList::message_received(Message* message) {
  switch (message->what) {
    case m_context_close: {
      showing_pop_up_menu_ = false;
      break;
    }
    default: {
      widgets::ListView::message_received(message);
      break;
    }
  }
}

void TransactionList::mouse_down(gfx::Point position) {
  std::uint32_t buttons = 0;
  if (window() != nullptr && window()->current_message() != nullptr) {
    buttons = static_cast<std::uint32_t>(
        window()->current_message()->get_int32("buttons", 0));
  }

  if ((buttons & secondary_mouse_button) != 0) {
    select(index_of(position));
    show_pop_up_menu(position);
    return;
  }

  widgets::ListView::mouse_down(position);
}

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "MainWindow";

void TransactionList::show_pop_up_menu(gfx::Point position) {
  if (showing_pop_up_menu_ || is_empty()) {
    return;
  }

  auto menu =
      std::make_unique<TransactionContext>("PopUpMenu", Messenger(this));

  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Edit…"), std::make_unique<Message>(m_edit_transaction),
      'E'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Use as filter"),
      std::make_unique<Message>(m_use_for_filter), 'U'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Use as new transaction"),
      std::make_unique<Message>(m_use_transaction), 'N'));
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Schedule this transaction…"),
      std::make_unique<Message>(m_schedule_transaction)));
  menu->add_separator_item();
  menu->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Delete"),
      std::make_unique<Message>(m_delete_transaction)));

  std::ignore = menu->set_target_for_items(window());
  // NewGUI port: go() is asynchronous; the menu sends M_CONTEXT_CLOSE when
  // it is destroyed after it closed (Haiku: SetAsyncAutoDestruct())
  if (widgets::PopUpMenu::go(std::move(menu), convert_to_screen(position),
                             {.auto_invoke = true})) {
    showing_pop_up_menu_ = true;
  }
}

TransactionContext::TransactionContext(const char* name, Messenger target)
    : widgets::PopUpMenu(name, false, false), target_(std::move(target)) {}

TransactionContext::~TransactionContext() {
  std::ignore = target_.send_message(m_context_close);
}

void TransactionView::calculate_period(FilterPeriodField period, time_t& start,
                                       time_t& end) {
  const time_t now = time(nullptr);
  struct tm const tm_now = *localtime(&now);

  const int year = tm_now.tm_year + 1900;  // tm_year is years since 1900
  const int month = tm_now.tm_mon + 1;  // tm_mon is months since January [0-11]

  // Initialize start and end times
  struct tm tm_start = {};
  struct tm tm_end = {};

  switch (period) {
    case FilterPeriodField::this_month:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = month - 1;
      tm_start.tm_mday = 1;

      tm_end.tm_year = year - 1900;
      tm_end.tm_mon = month;
      tm_end.tm_mday = 1;
      break;

    case FilterPeriodField::last_month:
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

    case FilterPeriodField::this_quarter:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = (month - 1) / 3 * 3;
      tm_start.tm_mday = 1;

      tm_end = tm_start;
      tm_end.tm_mon += 3;
      break;

    case FilterPeriodField::last_quarter:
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

    case FilterPeriodField::this_year:
      tm_start.tm_year = year - 1900;
      tm_start.tm_mon = 0;
      tm_start.tm_mday = 1;

      tm_end.tm_year = year - 1900 + 1;
      tm_end.tm_mon = 0;
      tm_end.tm_mday = 1;
      break;

    case FilterPeriodField::last_year:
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

std::string TransactionView::generate_query_command(std::int32_t account_id,
                                                    Message* message) {
  std::string command;
  if (message == nullptr) {  // return default query
    command += "SELECT * FROM account_" + std::to_string(account_id) +
               " ORDER BY date,payee";
    return command;
  }

  // generate filtering query based on message content
  std::string payee;
  std::string category;
  std::string memo;
  std::string amount;
  CppSQLite3Buffer sql_buf;
  bool has_conditions = false;

  command += "SELECT * FROM account_" + std::to_string(account_id);

  payee = message->get_string("payee", "");
  if (!payee.empty()) {
    payee = "%" + payee + "%";
    sql_buf.format("%Q", payee.c_str());  // Make sure the string is escaped
    command += std::string(" WHERE LOWER(payee) LIKE LOWER(") +
               static_cast<const char*>(sql_buf) + ")";
    has_conditions = true;
  }

  category = message->get_string("category", "");
  if (!category.empty()) {
    command += (!has_conditions ? " WHERE " : " AND ");
    category = "%" + category + "%";
    sql_buf.format("%Q",
                   category.c_str());  // Make sure the string is escaped
    command += std::string(" LOWER(category) LIKE LOWER(") +
               static_cast<const char*>(sql_buf) + ")";
    has_conditions = true;
  }

  memo = message->get_string("memo", "");
  if (!memo.empty()) {
    command += (!has_conditions ? " WHERE " : " AND ");
    memo = "%" + memo + "%";
    sql_buf.format("%Q", memo.c_str());  // Make sure the string is escaped
    command += std::string(" LOWER(memo) LIKE LOWER(") +
               static_cast<const char*>(sql_buf) + ")";
    has_conditions = true;
  }

  amount = message->get_string("amount", "");
  if (!amount.empty()) {
    Fixed converted_amount;  // To match how numbers are stored in DB
    current_locale().string_to_currency(amount.c_str(), converted_amount);
    command += (!has_conditions ? " WHERE " : " AND ");
    std::string comp_symbol = "<=";
    const std::int32_t moreless = message->get_int32("moreless", 0);
    if (moreless != 0) {
      comp_symbol = moreless == 1 ? "=" : ">=";
    }

    command += "ABS(amount) " + comp_symbol + " ABS(" +
               std::to_string(converted_amount.as_fixed()) + ")";
    has_conditions = true;
  }

  const auto period =
      static_cast<FilterPeriodField>(message->get_int32("period", 0));
  if (period != FilterPeriodField::all_transactions) {
    time_t period_start = 0;
    time_t period_end = 0;
    // Calculate start and end timestamp for period
    calculate_period(period, period_start, period_end);

    command += (!has_conditions ? " WHERE " : " AND ");

    command += "date > " + std::to_string(period_start) + " AND date < " +
               std::to_string(period_end);
  }

  command += " ORDER BY date, payee;";

  return command;
}

}  // namespace capitalbe_app
