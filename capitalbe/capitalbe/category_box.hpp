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

namespace capitalbe_app {

class CategoryBox;

inline constexpr std::uint32_t m_category_autocomplete =
    ngui::FourCharCode("cata");

class CategoryBoxFilter : public AutoTextControlFilter {
 public:
  CategoryBoxFilter(CategoryBox* box);
  ngui::BFilterResult key_filter(const int32& key, const int32& mod) override;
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
  // so that the caller can do again what needed the category; validate()
  // then returns true for that text. Cancel sends nothing.
  bool validate(std::unique_ptr<ngui::BMessage> retry = nullptr);
  void set_type(std::string type) { type_ = std::move(type); }
  std::string get_type() { return type_; }

  // Forgets the type the user chose for the old text.
  void SetText(std::string_view text) override;
  void MessageReceived(ngui::BMessage* message) override;

 private:
  bool set_type_from_category(const std::string& category);
  bool add_new_category(const std::string& category);
  void ask_for_type(const char* title, const std::string& text,
                    bool uncategorized);
  friend CategoryBoxFilter;
  std::string type_;

  // the text for which the user chose type_ in the alert
  std::string answered_category_;
  // sent when the user answered, see validate()
  std::unique_ptr<ngui::BMessage> retry_message_;
  bool asking_{false};
};

}  // namespace capitalbe_app
