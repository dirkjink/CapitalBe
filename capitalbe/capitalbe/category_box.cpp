/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 */
#include <capitalbe/category_box.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/msg_defs.hpp>

#include <ngui/Alert.h>
#include <ngui/Catalog.h>
#include <ngui/InterfaceDefs.h>
#include <ngui/Invoker.h>
#include <ngui/TextView.h>

#include <string>

using namespace ngui;

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CategoryWindow"

enum {
  // NewGUI port: the answer of the alert of _AskForType()
  M_CATEGORY_TYPE_CHOSEN = 'catc'
};

CategoryBoxFilter::CategoryBoxFilter(CategoryBox* box)
    : AutoTextControlFilter(box) {}

BFilterResult CategoryBoxFilter::KeyFilter(const int32& key, const int32& mod) {
  // Here is where all the *real* work for a date box is done.
  if (key == keys::kTab) {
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

  //  if(key == B_ESCAPE && !IsEscapeCancel())
  //      return B_SKIP_MESSAGE;

  if (key < 32 || (HasModifier(mod, BModifier::Command) &&
                   !HasModifier(mod, BModifier::Shift) &&
                   !HasModifier(mod, BModifier::Option) &&
                   !HasModifier(mod, BModifier::Control))) {
    return BFilterResult::Dispatch;
  }

  Account* acc = gDatabase.CurrentAccount();
  if (!acc) {
    return BFilterResult::Dispatch;
  }

  int32 start, end;
  TextControl()->TextView()->GetSelection(&start, &end);
  if (end == TextControl()->TextLength()) {
    TextControl()->TextView()->Delete(start, end);
    std::string string(GetCurrentMessage()->GetString("bytes", ""));
    int32 charLength = (int32)string.size();

    string.insert(0, TextControl()->Text());

    std::string autocomplete = acc->AutocompleteCategory(string.c_str());
    if (CountChars(autocomplete) == 0 ||
        IsInternalCategory(autocomplete.c_str())) {
      autocomplete = string;
    }

    BMessage automsg(M_CATEGORY_AUTOCOMPLETE);
    (void)automsg.AddInt32("start", TextControl()->TextLength() + charLength);
    (void)automsg.AddString("string", autocomplete);
    SendMessage(automsg);
  }

  return BFilterResult::Dispatch;
}

CategoryBox::CategoryBox(const char* name, const char* label, const char* text,
                         std::unique_ptr<BMessage> msg, BViewFlags flags)
    : AutoTextControl(name, label, text, std::move(msg), flags),
      fAsking(false) {
  SetFilter(std::make_unique<CategoryBoxFilter>(this));
  SetCharacterLimit(32);
}

bool CategoryBox::Validate(std::unique_ptr<BMessage> retry) {
  std::string category(Text());

  // NewGUI port: the user chose the type of this text in the alert
  if (!fAnsweredCategory.empty() && category == fAnsweredCategory) {
    return true;
  }
  if (fAsking) {
    return false;
  }
  fRetryMessage = std::move(retry);

  if (category == "") {
    _AskForType(
        B_TRANSLATE("Category is missing"),
        B_TRANSLATE(
            "Do you really want to add this transaction without a category?\n\n"
            "Even then, you need to select a transaction type, 'income' or "
            "'expenses'.\n"),
        true);
    // the answer arrives in MessageReceived()
    return false;
  }

  if (IsInternalCategory(category.c_str())) {
    ShowAlert(
        B_TRANSLATE("Can't use this category name"),
        B_TRANSLATE("CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                    "'Split', 'Transfer', "
                    "and 'Uncategorized' for managing accounts, so you can't "
                    "use them as category "
                    "names.\n\n"
                    "Please choose a different name for your new category."));
    return false;
  }

  SetText(category);
  bool success = _SetTypeFromCategory(category);

  return success;
}

void CategoryBox::SetText(std::string_view text) {
  fAnsweredCategory.clear();
  AutoTextControl::SetText(text);
}

void CategoryBox::MessageReceived(BMessage* message) {
  if (message->what != M_CATEGORY_TYPE_CHOSEN) {
    AutoTextControl::MessageReceived(message);
    return;
  }

  // the answer to _AskForType(): Income, Expenses or Cancel
  fAsking = false;
  int32 value = message->GetInt32("which", 2);
  std::unique_ptr<BMessage> retry = std::move(fRetryMessage);
  if (value != 0 && value != 1) {
    return;
  }

  if (message->GetBool("uncategorized", false)) {
    SetText(B_TRANSLATE_CONTEXT("Uncategorized", "CommonTerms"));
  }
  fType = value == 0 ? "DEP" : "ATM";
  fAnsweredCategory = std::string(Text());

  BMessenger* messenger =
      GetFilter() != nullptr ? GetFilter()->GetMessenger() : nullptr;
  if (retry != nullptr && messenger != nullptr) {
    (void)messenger->SendMessage(*retry);
  }
}

bool CategoryBox::_SetTypeFromCategory(const std::string& category) {
  CppSQLite3Query query =
      gDatabase.DBQuery("SELECT * FROM categorylist ORDER BY name ASC",
                        "CategoryView::CategoryView");

  bool categoryExists = false;
  while (!query.eof()) {
    category_type type = (category_type)query.getIntField(1);
    std::string name = DeescapeIllegalCharacters(query.getStringField(0));

    if (ICompare(name, category) == 0) {
      type == EXPENSES ? fType = "ATM" : fType = "DEP";
      categoryExists = true;
      break;
    }
    query.nextRow();
  }

  bool success = true;
  if (!categoryExists &&
      ICompare(category,
               B_TRANSLATE_ALL("Split", "CommonTerms",
                               "The noun 'split', as in 'a split-category'")) !=
          0) {
    success = _AddNewCategory(category);
  }

  return success;
}

bool CategoryBox::_AddNewCategory(const std::string& category) {
  std::string text(B_TRANSLATE(
      "You created the new category '%categoryname%'.\n\n"
      "Please select a transaction type for it, 'income' or 'expenses'."));
  ReplaceAll(text, "%categoryname%", category);

  _AskForType(B_TRANSLATE("New category"), text, false);
  // the answer arrives in MessageReceived()
  return false;
}

void CategoryBox::_AskForType(const char* title, const std::string& text,
                              bool uncategorized) {
  auto alert = std::make_unique<BAlert>(
      title, text, B_TRANSLATE_CONTEXT("Income", "CommonTerms"),
      B_TRANSLATE_CONTEXT("Expenses", "CommonTerms"), B_TRANSLATE("Cancel"),
      BButtonWidth::AsUsual, BAlertType::Warning);

  auto answer = std::make_unique<BMessage>(M_CATEGORY_TYPE_CHOSEN);
  (void)answer->AddBool("uncategorized", uncategorized);
  if (BAlert::Go(std::move(alert), std::make_unique<BInvoker>(std::move(answer),
                                                              BMessenger(this)))
          .has_value()) {
    fAsking = true;
  } else {
    fRetryMessage.reset();
  }
}
