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

#include <libngui/Catalog.hpp>
#include <libngui/InterfaceDefs.hpp>
#include <libngui/MessageFilter.hpp>
#include <libngui/TextView.hpp>
#include <libngui/View.hpp>

#include <ctime>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

using namespace ngui;

// NewGUI's B_TRANSLATE() reads its catalog context from this macro.
#undef B_TRANSLATION_CONTEXT
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define B_TRANSLATION_CONTEXT "TextInput"

namespace capitalbe_app {

namespace {

// The date that the key moves to: the arrow keys step by a day (with Shift,
// by a month), the page keys by a year
time_t stepped_date(const time_t date, const int32 key, const bool shift) {
  switch (key) {
    case keys::kUpArrow:
      return shift ? increment_date_by_month(date)
                   : increment_date_by_day(date);
    case keys::kDownArrow:
      return shift ? decrement_date_by_month(date)
                   : decrement_date_by_day(date);
    case keys::kPageUp:
      return increment_date_by_year(date);
    case keys::kPageDown:
      return decrement_date_by_year(date);
    default:
      return date;
  }
}

}  // namespace

DateBoxFilter::DateBoxFilter(DateBox* box) : AutoTextControlFilter(box) {}

BFilterResult DateBoxFilter::key_filter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (has_modifier(mod, BModifier::Command)) {
    return BFilterResult::Dispatch;
  }

  if (key == keys::kTab) {
    if (!(dynamic_cast<DateBox*>(text_control()))->is_tab_filtering()) {
      return BFilterResult::Dispatch;
    }

    if (has_modifier(mod, BModifier::Shift)) {
      send_message(BMessage(m_previous_field));
    } else {
      send_message(BMessage(m_next_field));
    }
    return BFilterResult::Skip;
  }

  // Weed out navigation keys
  if (key < 32 && key != keys::kPageUp && key != keys::kPageDown &&
      key != keys::kUpArrow && key != keys::kDownArrow) {
    return BFilterResult::Dispatch;
  }

  int32 start = 0;
  int32 end = 0;
  auto* box = dynamic_cast<DateBox*>(text_control());
  box->TextView()->GetSelection(&start, &end);

  if (key != keys::kUpArrow && key != keys::kDownArrow &&
      key != keys::kPageUp && key != keys::kPageDown) {
    return BFilterResult::Dispatch;
  }

  if (!box->Text().empty()) {
    box->current_date_ = stepped_date(box->current_date_, key,
                                      has_modifier(mod, BModifier::Shift));
  }

  std::string string;
  Locale::date_to_string(box->current_date_, string);
  box->SetText(string);
  box->TextView()->SelectAll();
  std::ignore = text_control()->Invoke();
  return BFilterResult::Skip;
}

DateBox::DateBox(const char* name, const char* label, const char* text,
                 std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      current_date_(get_current_date()) {
  set_filter(std::make_unique<DateBoxFilter>(this));

  constexpr std::string_view date_disallowed =
      "`~!@#$%^&*()_=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM,<>?qwertyuiopasdfghjklzxcvbnm";
  for (const char c : date_disallowed) {
    TextView()->DisallowChar(static_cast<unsigned char>(c));
  }

  // Even though dates should have a limit of 10 characters, we want to give
  // the user a little elbow room. ;^)
  set_character_limit(15);
}

bool DateBox::validate(const bool& alert) {
  std::string date;
  time_t tdate = 0;
  if (Text().empty()) {
    std::string date;
    Locale::date_to_string(current_date_, date);
    SetText(date);
  } else if (Locale::string_to_date(std::string(Text()).c_str(), tdate) !=
             Status::ok) {
    if (alert) {
      show_alert(
          B_TRANSLATE("CapitalBe didn't understand the date you entered"),
          B_TRANSLATE(
              "CapitalBe understands lots of different ways of entering dates. "
              "Apparently, this wasn't one of them. You'll need to change how "
              "you "
              "entered this date. Sorry."));
      MakeFocus(true);
    }
    return false;
  } else {
    current_date_ = tdate;
    Locale::date_to_string(current_date_, date);
    SetText(date);
  }

  const bool valid = current_date_ > get_current_date();
  MarkAsInvalid(valid);

  return true;
}

}  // namespace capitalbe_app
