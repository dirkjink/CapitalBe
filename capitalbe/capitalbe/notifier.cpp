/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 */
#include <capitalbe/notifier.hpp>

#include <libngui/message.hpp>

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <string>
#include <tuple>

using namespace ngui;

namespace capitalbe_app {

void print_notification(const std::uint64_t& value, const Message* msg) {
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
    msg->print_to_stream();
  }
}

void Observer::deliver(const std::uint64_t& value, const Message* msg) {
  if (!target_.is_valid()) {
    handle_notify(value, msg);
    return;
  }

  Message notification(m_observer_notify);
  std::ignore = notification.add_pointer("observer", this);
  std::ignore = notification.add_uint64("value", value);
  if (msg != nullptr) {
    std::ignore = notification.add_message("message", *msg);
  }
  std::ignore = target_.send_message(notification);
}

bool Observer::dispatch_notification(const Message* message) {
  if (message == nullptr || message->what != m_observer_notify) {
    return false;
  }

  auto observer = message->find_pointer("observer");
  if (!observer.has_value() || *observer != static_cast<const void*>(this)) {
    return false;
  }

  const std::uint64_t value = message->get_uint64("value", 0);
  if (auto inner = message->find_message("message"); inner.has_value()) {
    handle_notify(value, &*inner);
  } else {
    handle_notify(value, nullptr);
  }
  return true;
}

}  // namespace capitalbe_app
