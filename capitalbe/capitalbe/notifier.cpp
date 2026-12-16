/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/notifier.hpp>

#include <capitalbe/port_support.hpp>

#include <libngui/Message.hpp>

#include <cstdio>
#include <iostream>
#include <string>
#include <tuple>

using namespace ngui;

namespace capitalbe_app {

void print_notification(const uint64& value, const BMessage* msg) {
  std::string action;
  if ((value & watch_create) != 0U) {
    action += "WATCH_CREATE ";
  }

  if ((value & watch_delete) != 0U) {
    action += "WATCH_DELETE ";
  }

  if ((value & watch_change) != 0U) {
    action += "WATCH_CHANGE ";
  }

  if ((value & watch_rename) != 0U) {
    action += "WATCH_RENAME ";
  }

  if ((value & watch_select) != 0U) {
    action += "WATCH_SELECT ";
  }

  std::string target;

  if ((value & watch_account) != 0U) {
    target += "WATCH_ACCOUNT ";
  }

  if ((value & watch_transaction) != 0U) {
    target += "WATCH_TRANSACTION ";
  }

  std::cout << "Notify: " << action << " : " << target << '\n';
  if (msg != nullptr) {
    msg->PrintToStream();
  }
}

void Observer::deliver(const uint64& value, const BMessage* msg) {
  if (!target_.IsValid()) {
    handle_notify(value, msg);
    return;
  }

  BMessage notification(m_observer_notify);
  std::ignore = notification.AddPointer("observer", this);
  std::ignore = notification.AddUInt64("value", value);
  if (msg != nullptr) {
    std::ignore = notification.AddMessage("message", *msg);
  }
  std::ignore = target_.SendMessage(notification);
}

bool Observer::dispatch_notification(const BMessage* message) {
  if (message == nullptr || message->what != m_observer_notify) {
    return false;
  }

  auto observer = message->FindPointer("observer");
  if (!observer.has_value() || *observer != static_cast<const void*>(this)) {
    return false;
  }

  const uint64 value = message->GetUInt64("value", 0);
  if (auto inner = message->FindMessage("message"); inner.has_value()) {
    handle_notify(value, &*inner);
  } else {
    handle_notify(value, nullptr);
  }
  return true;
}

}  // namespace capitalbe_app
