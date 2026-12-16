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
#include <capitalbe/schedule_add_window.hpp>

#include <capitalbe/calendar_button.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/num_box.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/scheduled_executor.hpp>
#include <capitalbe/scheduled_trans_data.hpp>
#include <capitalbe/transaction.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/menu_field.hpp>
#include <libngui/widgets/menu_item.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/widgets/separator.hpp>
#include <libngui/widgets/text_field.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "ScheduleAddWindow";

namespace capitalbe_app {

constexpr std::uint32_t m_scheduled_monthly = ngui::four_char_code("schm");
constexpr std::uint32_t m_scheduled_weekly = m_scheduled_monthly + 1;
constexpr std::uint32_t m_scheduled_quarterly = m_scheduled_weekly + 1;
constexpr std::uint32_t m_scheduled_annually = m_scheduled_quarterly + 1;
constexpr std::uint32_t m_date_changed = m_scheduled_annually + 1;
constexpr std::uint32_t m_count_changed = m_date_changed + 1;
constexpr std::uint32_t m_repeat_always = m_count_changed + 1;
constexpr std::uint32_t m_repeat_limited = m_repeat_always + 1;
constexpr std::uint32_t m_schedule_transaction = m_repeat_limited + 1;

ScheduleAddWindow::ScheduleAddWindow(const gfx::Rect& window_frame,
                                     const TransactionData& data)
    : Window(window_frame, LIBNGUI_TRANSLATE("Schedule transaction"),
             WindowLook::titled, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      trans_data_(data) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  const text::Font plain_font = text::Font::plain();

  // NewGUI port: the text controls show only their text views; the layout
  // item of each takes the control (take_view())
  auto text_item = [](std::unique_ptr<widgets::TextField> control) {
    auto item = control->create_text_view_layout_item();
    std::ignore = item->take_view(std::move(control));
    return item;
  };

  // Payee
  auto payee_label = std::make_unique<widgets::Label>(
      "payeelabel", LIBNGUI_TRANSLATE_CONTEXT("Payee", "CommonTerms"));
  payee_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  payee_label->set_explicit_min_size(gfx::Size{
      plain_font.string_width("anAveragelyLongPayee"), layout::size_unset});
  auto payee =
      std::make_unique<widgets::TextField>("payee", "", data.payee(), nullptr);
  payee->set_enabled(false);

  // Amount
  auto amount_label = std::make_unique<widgets::Label>(
      "amountlabel", LIBNGUI_TRANSLATE_CONTEXT("Amount", "CommonTerms"));
  amount_label->set_explicit_size(gfx::Size{
      plain_font.string_width("$10,000,000,000.00"), layout::size_unset});
  std::string temp;
  current_locale().currency_to_string(data.amount().absolute_value(), temp);
  auto amount =
      std::make_unique<widgets::TextField>("amount", "", temp, nullptr);
  amount->set_enabled(false);

  // Category
  auto category_label = std::make_unique<widgets::Label>(
      "categorylabel", LIBNGUI_TRANSLATE_CONTEXT("Category", "CommonTerms"));
  category_label->set_explicit_size(gfx::Size{
      plain_font.string_width("aLongCategoryName"), layout::size_unset});
  std::string label;
  if (data.count_categories() > 1) {
    label += LIBNGUI_TRANSLATE_ALL(
        "Split", "CommonTerms", "The noun 'split', as in 'a split-category'");
  } else {
    label += data.name_at(0);
  }

  auto category =
      std::make_unique<widgets::TextField>("category", "", label, nullptr);
  category->set_enabled(false);

  // Memo
  auto memo_label = std::make_unique<widgets::Label>(
      "memolabel", LIBNGUI_TRANSLATE_CONTEXT("Memo", "CommonTerms"));
  memo_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  memo_label->set_explicit_min_size(gfx::Size{
      plain_font.string_width("$10,000,000,000.00"), layout::size_unset});
  auto memo =
      std::make_unique<widgets::TextField>("memo", "", data.memo(), nullptr);
  memo->set_enabled(false);

  auto interval_menu = std::make_unique<widgets::Menu>("Frequency");
  interval_menu_ = interval_menu.get();
  interval_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Weekly"),
      std::make_unique<Message>(m_scheduled_weekly)));
  interval_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Monthly"),
      std::make_unique<Message>(m_scheduled_monthly)));
  interval_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Quarterly"),
      std::make_unique<Message>(m_scheduled_quarterly)));
  interval_menu_->add_item(std::make_unique<widgets::MenuItem>(
      LIBNGUI_TRANSLATE("Annually"),
      std::make_unique<Message>(m_scheduled_annually)));
  interval_menu_->item_at(1)->set_marked(true);
  interval_menu_->set_label_from_marked(true);

  auto intervalfield = std::make_unique<widgets::MenuField>(
      "intervalfield", LIBNGUI_TRANSLATE("Frequency:"),
      std::move(interval_menu));

  auto start_label = std::make_unique<widgets::Label>(
      "startlabel", LIBNGUI_TRANSLATE("Starting date:"));
  start_label->set_explicit_min_size(gfx::Size{
      plain_font.string_width(LIBNGUI_TRANSLATE("Starting date:")) + 10,
      layout::size_unset});
  auto start_date = std::make_unique<DateBox>(
      "startdate", nullptr, "", std::make_unique<Message>(m_date_changed));
  start_date_ = start_date.get();
  start_date_->use_tab_filtering(false);
  Locale::date_to_string(data.date(), temp);
  start_date_->set_text(temp);
  start_date_->set_date(data.date());

  auto calendar_button = std::make_unique<CalendarButton>(start_date_);

  auto repeat_always = std::make_unique<widgets::RadioButton>(
      "inftimes", LIBNGUI_TRANSLATE("Indefinitely"),
      std::make_unique<Message>(m_repeat_always));
  repeat_always_ = repeat_always.get();
  repeat_always_->set_value(widgets::control_on);

  auto repeat_limited = std::make_unique<widgets::RadioButton>(
      "limitedtimes", " ", std::make_unique<Message>(m_repeat_limited));
  repeat_limited_ = repeat_limited.get();

  auto repeat_count =
      std::make_unique<NumBox>("repeatcount", nullptr, "999",
                               std::make_unique<Message>(m_count_changed));
  repeat_count_ = repeat_count.get();
  repeat_count_->use_tab_filtering(false);
  repeat_count_->set_enabled(false);
  temp = " ";
  temp += LIBNGUI_TRANSLATE("times");
  auto times_label = std::make_unique<widgets::Label>("timeslabel", temp);
  times_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto repeat_label = std::make_unique<widgets::Label>(
      "repeatlabel", LIBNGUI_TRANSLATE("Repeat:"));
  repeat_label->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});
  auto dummy = std::make_unique<widgets::Label>(
      "dummy", "");  // used to align "Repeat" label
  dummy->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto ok_button = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_schedule_transaction));
  ok_button->make_default(true);

  auto cancel_button = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));

  auto help_button = std::make_unique<HelpButton>("menus.html", "#schedule");

  auto calendar_start_widget =
      std::make_unique<View>("calendarstartwidget", ViewFlag::will_draw);
  layout::builder::Group<>(calendar_start_widget.get(),
                           layout::Orientation::horizontal, -2)
      .add(text_item(std::move(start_date)))
      .add(std::move(calendar_button));

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(layout::use_window_spacing)
      .add_grid(1.0F, 0.0F)
      .add(std::move(payee_label), 0, 0)
      .add(text_item(std::move(payee)), 0, 1)
      .add(std::move(amount_label), 1, 0)
      .add(text_item(std::move(amount)), 1, 1)
      .end()
      .add_grid(1.0F, 0.0F)
      .add(std::move(category_label), 0, 0)
      .add(text_item(std::move(category)), 0, 1)
      .add(std::move(memo_label), 1, 0)
      .add(text_item(std::move(memo)), 1, 1)
      .end()
      .add_strut(layout::use_default_spacing)
      .add(std::make_unique<widgets::Separator>(layout::Orientation::horizontal,
                                                BorderStyle::plain))
      .add_strut(layout::use_default_spacing)
      .add_grid(1.0F, layout::use_default_spacing)
      .set_column_weight(1, 2.0F)
      .add_menu_field(std::move(intervalfield), 0, 0)
      .add(std::move(start_label), 0, 1)
      .add(std::move(calendar_start_widget), 1, 1)
      .add(std::move(repeat_label), 0, 2)
      .add(std::move(dummy), 0, 3)
      .add_group(layout::Orientation::vertical, 1.0F, 1, 2, 1, 2)
      .add(std::move(repeat_always))
      .add_group(layout::Orientation::horizontal, 0)
      .add(std::move(repeat_limited))
      .add(std::move(repeat_count))
      .add(std::move(times_label))
      .end()
      .end()
      .add_glue(4, 0, 4)
      .end()
      .add_strut(layout::use_big_spacing)
      .add_group(layout::Orientation::horizontal, layout::use_default_spacing)
      .add_glue(0)
      .add(std::move(help_button))
      .add_glue(1)
      .add(std::move(cancel_button))
      .add(std::move(ok_button))
      .end();

  center_in(frame());
}

void ScheduleAddWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_repeat_always: {
      repeat_count_->set_enabled(false);
      break;
    }
    case m_repeat_limited: {
      repeat_count_->set_enabled(true);
      break;
    }
    case m_count_changed: {
      if (repeat_limited_->value() == widgets::control_on) {
        if (repeat_count_->text().empty()) {
          repeat_count_->set_text("1");
        }

        if (atoi(std::string(repeat_count_->text()).c_str()) < 1) {
          repeat_count_->set_text("1");
        }
      }
      break;
    }
    case m_schedule_transaction: {
      ScheduledTransData stdata(trans_data_);

      widgets::MenuItem* intervalitem = interval_menu_->find_marked();
      if (intervalitem == nullptr) {
        show_bug("NULL menu item in ScheduleAddWindow");
        break;
      }

      switch (interval_menu_->index_of(intervalitem)) {
        case 0: {
          stdata.set_interval(TransactionInterval::weekly);
          break;
        }
        case 1: {
          stdata.set_interval(TransactionInterval::monthly);
          break;
        }
        case 2: {
          stdata.set_interval(TransactionInterval::quarterly);
          break;
        }
        case 3: {
          stdata.set_interval(TransactionInterval::annually);
          break;
        }
        default: {
          show_bug("Bad Interval index in ScheduleAddWindow");
          break;
        }
      }

      if (repeat_count_->is_enabled()) {
        stdata.set_count(atoi(std::string(repeat_count_->text()).c_str()));
      }

      time_t tempdate = 0;
      const std::string datestr(start_date_->text());
      if (count_chars(datestr) < 3 ||
          Locale::string_to_date(datestr.c_str(), tempdate) != Status::ok) {
        show_alert(
            LIBNGUI_TRANSLATE_CONTEXT(
                "CapitalBe didn't understand the date you entered",
                "TextInput"),
            LIBNGUI_TRANSLATE_CONTEXT("CapitalBe understands lots of different "
                                      "ways of entering dates. "
                                      "Apparently, this wasn't one of them. "
                                      "You'll need to change how you "
                                      "entered this date. Sorry.",
                                      "TextInput"));
        break;
      }

      stdata.set_date(tempdate);

      // TODO(after-port): show an error when the counterpart of a transfer
      // cannot be found
      if (trans_data_.type().type_code() == TransactionTypeCode::xfer) {
        stdata.set_destination(database().get_transfer_destination(
            stdata.get_id(), stdata.get_account()->get_id()));
      }

      database().add_scheduled_transaction(stdata);

      handle_scheduled_transactions();

      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default:
      Window::message_received(msg);
  }
}

}  // namespace capitalbe_app
