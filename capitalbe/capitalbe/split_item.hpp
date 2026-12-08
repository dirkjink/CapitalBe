/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#pragma once

#include <capitalbe/fixed.hpp>

#include <ngui/StringItem.h>

#include <string>

class SplitItem : public ngui::BStringItem {
 public:
  SplitItem();
  ~SplitItem();
  //  void DrawItem(BView *owner, BRect frame, bool complete = false);

  void SetCategory(const char* value);
  const char* GetCategory() const;

  void SetAmount(const Fixed& fixed);
  Fixed GetAmount() const;

  void SetMemo(const char* value);
  const char* GetMemo() const;

 private:
  void _UpdateLabel();
  std::string fName;
  Fixed fAmount;
  std::string fMemo;
};
