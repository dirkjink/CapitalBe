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
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/date_box.hpp>
#include <capitalbe/msg_defs.hpp>
#include <capitalbe/time_support.hpp>

#include <ngui/Catalog.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/TextView.h>

#include <string>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TextInput"

DateBoxFilter::DateBoxFilter(DateBox* box) : AutoTextControlFilter(box) {}

BFilterResult DateBoxFilter::KeyFilter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (HasModifier(mod, BModifier::Command)) {
    return BFilterResult::Dispatch;
  }

  if (key == keys::kTab) {
    if (!((DateBox*)TextControl())->IsTabFiltering()) {
      return BFilterResult::Dispatch;
    }

    if (HasModifier(mod, BModifier::Shift)) {
      SendMessage(BMessage(M_PREVIOUS_FIELD));
    } else {
      SendMessage(BMessage(M_NEXT_FIELD));
    }
    return BFilterResult::Skip;
  }

#ifdef ENTER_NAVIGATION
  if (key == keys::kEnter) {
    SendMessage(BMessage(M_ENTER_NAVIGATION));
    return BFilterResult::Skip;
  }
#endif

  // Weed out navigation keys
  if (key < 32 && key != keys::kPageUp && key != keys::kPageDown &&
      key != keys::kUpArrow && key != keys::kDownArrow) {
    return BFilterResult::Dispatch;
  }

  int32 start, end;
  DateBox* box = (DateBox*)TextControl();
  box->TextView()->GetSelection(&start, &end);

  std::string string;
  if (key == keys::kUpArrow) {
    if (!box->Text().empty()) {
      if (HasModifier(mod, BModifier::Shift)) {
        box->fCurrentDate = IncrementDateByMonth(box->fCurrentDate);
      } else {
        box->fCurrentDate = IncrementDateByDay(box->fCurrentDate);
      }
    }
  } else if (key == keys::kDownArrow) {
    if (!box->Text().empty()) {
      if (HasModifier(mod, BModifier::Shift)) {
        box->fCurrentDate = DecrementDateByMonth(box->fCurrentDate);
      } else {
        box->fCurrentDate = DecrementDateByDay(box->fCurrentDate);
      }
    }
  } else if (key == keys::kPageUp) {
    if (!box->Text().empty()) {
      box->fCurrentDate = IncrementDateByYear(box->fCurrentDate);
    }
  } else if (key == keys::kPageDown) {
    if (!box->Text().empty()) {
      box->fCurrentDate = DecrementDateByYear(box->fCurrentDate);
    }
  } else {
    return BFilterResult::Dispatch;
  }

  gDefaultLocale.DateToString(box->fCurrentDate, string);
  box->SetText(string);
  box->TextView()->SelectAll();
  (void)TextControl()->Invoke();
  return BFilterResult::Skip;
}

DateBox::DateBox(const char* name, const char* label, const char* text,
                 std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      fFilterTab(true) {
  SetFilter(std::make_unique<DateBoxFilter>(this));
  fCurrentDate = GetCurrentDate();

  const char date_disallowed[] =
      "`~!@#$%^&*()_=QWERTYUIOP{[}]|\\ASDFGHJKL;:'\""
      "ZXCVBNM,<>?qwertyuiopasdfghjklzxcvbnm";
  int32 i = 0;
  while (date_disallowed[i]) {
    TextView()->DisallowChar(static_cast<unsigned char>(date_disallowed[i]));
    i++;
  }

  // Even though dates should have a limit of 10 characters, we want to give
  // the user a little elbow room. ;^)
  SetCharacterLimit(15);
}

bool DateBox::Validate(const bool& alert) {
  std::string date;
  time_t tdate;
  if (Text().empty()) {
    std::string date;
    gDefaultLocale.DateToString(fCurrentDate, date);
    SetText(date);
  } else if (gDefaultLocale.StringToDate(std::string(Text()).c_str(), tdate) !=
             B_OK) {
    if (alert) {
      ShowAlert(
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
    fCurrentDate = tdate;
    gDefaultLocale.DateToString(fCurrentDate, date);
    SetText(date);
  }

  bool valid = fCurrentDate > GetCurrentDate();
  MarkAsInvalid(valid);

  return true;
}
