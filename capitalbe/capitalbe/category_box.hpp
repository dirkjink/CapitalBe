/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/database.hpp>

#include <memory>
#include <string>
#include <string_view>

class CategoryBox;

enum { M_CATEGORY_AUTOCOMPLETE = 'cata' };

class CategoryBoxFilter : public AutoTextControlFilter {
 public:
  CategoryBoxFilter(CategoryBox* box);
  ngui::BFilterResult KeyFilter(const int32& key, const int32& mod) override;
};

class CategoryBox : public AutoTextControl {
 public:
  CategoryBox(const char* name, const char* label, const char* text,
              std::unique_ptr<ngui::BMessage> msg,
              ngui::BViewFlags flags = ngui::BViewFlag::WillDraw |
                                       ngui::BViewFlag::Navigable);

  // NewGUI port: Haiku's alerts waited for the answer, NewGUI's do not
  // (BAlert::Go() is asynchronous). When Validate() has to ask whether an
  // empty or a new category is income or expenses, it shows the question
  // and returns false. Once the user chose a type, the box sends \a retry
  // (if given) to the messenger of its filter (GetFilter()->GetMessenger()),
  // so that the caller can do again what needed the category; Validate()
  // then returns true for that text. Cancel sends nothing.
  bool Validate(std::unique_ptr<ngui::BMessage> retry = nullptr);
  void SetType(std::string type) { fType = std::move(type); }
  std::string GetType() { return fType; }

  // Forgets the type the user chose for the old text.
  void SetText(std::string_view text) override;
  void MessageReceived(ngui::BMessage* message) override;

 private:
  bool _SetTypeFromCategory(const std::string& category);
  bool _AddNewCategory(const std::string& category);
  void _AskForType(const char* title, const std::string& text,
                   bool uncategorized);
  friend CategoryBoxFilter;
  std::string fType;

  // the text for which the user chose fType in the alert
  std::string fAnsweredCategory;
  // sent when the user answered, see Validate()
  std::unique_ptr<ngui::BMessage> fRetryMessage;
  bool fAsking;
};
