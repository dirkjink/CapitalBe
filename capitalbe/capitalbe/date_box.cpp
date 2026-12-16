/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/date_box.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/port_support.hpp>
#include <capitalbe/time_support.hpp>

#include <libngui/interface_defs.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/message_filter.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/text_view.hpp>

#include <cstdint>
#include <ctime>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "TextInput";

namespace capitalbe_app {

namespace {

// The date that the key moves to: the arrow keys step by a day (with Shift,
// by a month), the page keys by a year
time_t stepped_date(const time_t date, const std::int32_t key,
                    const bool shift) {
  switch (key) {
    case keys::up_arrow:
      return shift ? increment_date_by_month(date)
                   : increment_date_by_day(date);
    case keys::down_arrow:
      return shift ? decrement_date_by_month(date)
                   : decrement_date_by_day(date);
    case keys::page_up:
      return increment_date_by_year(date);
    case keys::page_down:
      return decrement_date_by_year(date);
    default:
      return date;
  }
}

}  // namespace

DateBoxFilter::DateBoxFilter(DateBox* box) : AutoTextControlFilter(box) {}

FilterResult DateBoxFilter::key_filter(const std::int32_t& key,
                                       const std::int32_t& mod) {
  // Here is where all the *real* work for a date box is done.
  if (has_modifier(mod, Modifier::command)) {
    return FilterResult::dispatch;
  }

  if (key == keys::tab) {
    if (!(dynamic_cast<DateBox*>(text_control()))->is_tab_filtering()) {
      return FilterResult::dispatch;
    }

    if (has_modifier(mod, Modifier::shift)) {
      send_message(Message(m_previous_field));
    } else {
      send_message(Message(m_next_field));
    }
    return FilterResult::skip;
  }

  // Weed out navigation keys
  if (key < 32 && key != keys::page_up && key != keys::page_down &&
      key != keys::up_arrow && key != keys::down_arrow) {
    return FilterResult::dispatch;
  }

  std::int32_t start = 0;
  std::int32_t end = 0;
  auto* box = dynamic_cast<DateBox*>(text_control());
  box->text_view()->get_selection(&start, &end);

  if (key != keys::up_arrow && key != keys::down_arrow &&
      key != keys::page_up && key != keys::page_down) {
    return FilterResult::dispatch;
  }

  if (!box->text().empty()) {
    box->current_date_ = stepped_date(box->current_date_, key,
                                      has_modifier(mod, Modifier::shift));
  }

  std::string string;
  Locale::date_to_string(box->current_date_, string);
  box->set_text(string);
  box->text_view()->select_all();
  std::ignore = text_control()->invoke();
  return FilterResult::skip;
}

DateBox::DateBox(const char* name, const char* label, const char* text,
                 std::unique_ptr<Message> msg, ViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      current_date_(get_current_date()) {
  set_filter(std::make_unique<DateBoxFilter>(this));

  constexpr std::string_view date_disallowed =
      "`~!@#$%^&*()_=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM,<>?qwertyuiopasdfghjklzxcvbnm";
  for (const char c : date_disallowed) {
    text_view()->disallow_char(static_cast<unsigned char>(c));
  }

  // Even though dates should have a limit of 10 characters, we want to give
  // the user a little elbow room. ;^)
  set_character_limit(15);
}

bool DateBox::validate(const bool& alert) {
  std::string date;
  time_t tdate = 0;
  if (text().empty()) {
    std::string date;
    Locale::date_to_string(current_date_, date);
    set_text(date);
  } else if (Locale::string_to_date(std::string(text()).c_str(), tdate) !=
             Status::ok) {
    if (alert) {
      show_alert(
          LIBNGUI_TRANSLATE("CapitalBe didn't understand the date you entered"),
          LIBNGUI_TRANSLATE(
              "CapitalBe understands lots of different ways of entering dates. "
              "Apparently, this wasn't one of them. You'll need to change how "
              "you "
              "entered this date. Sorry."));
      make_focus(true);
    }
    return false;
  } else {
    current_date_ = tdate;
    Locale::date_to_string(current_date_, date);
    set_text(date);
  }

  const bool valid = current_date_ > get_current_date();
  mark_as_invalid(valid);

  return true;
}

}  // namespace capitalbe_app
