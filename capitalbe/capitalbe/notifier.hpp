/*
 * Copyright 2009. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *
 * NewGUI port: an observer that lives in a window (a view or the window
 * itself) names its handler with SetNotifyTarget(); Notify() then posts the
 * notification to that handler's looper instead of calling handle_notify() on
 * the notifier's thread, which the original did after locking the observer's
 * window from outside. NewGUI's loopers belong to their thread (no
 * LockLooper()), so handle_notify() now runs in the observer's own thread,
 * after the notifier has moved on. The handler passes the message to
 * Observer::dispatch_notification() in its MessageReceived().
 */
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/Handler.hpp>
#include <libngui/Message.hpp>
#include <libngui/Messenger.hpp>

#include <algorithm>
#include <mutex>
#include <vector>

namespace capitalbe_app {

// What an observer watches: an action (low 32 bits) on a kind of object
// (high 32 bits).
inline constexpr std::uint64_t watch_create = 0x1;
inline constexpr std::uint64_t watch_delete = 0x2;
inline constexpr std::uint64_t watch_rename = 0x4;
inline constexpr std::uint64_t watch_change = 0x8;
inline constexpr std::uint64_t watch_select = 0x10;
inline constexpr std::uint64_t watch_redraw = 0x20;
inline constexpr std::uint64_t watch_mass_edit = 0x40;

inline constexpr std::uint64_t watch_account = 0x0000000100000000;
inline constexpr std::uint64_t watch_transaction = 0x0000000200000000;
inline constexpr std::uint64_t watch_budget = 0x0000000400000000;
inline constexpr std::uint64_t watch_sched_transaction = 0x0000000800000000;
inline constexpr std::uint64_t watch_locale = 0x0000001000000000;

inline constexpr std::uint64_t watch_events = 0xFFFFFFFF00000000;
inline constexpr std::uint64_t watch_actions = 0xFFFFFFFF;
inline constexpr std::uint64_t watch_all = 0xFFFFFFFFFFFFFFFF;

// The message a notification travels in to an observer with a target.
inline constexpr std::uint32_t m_observer_notify = ngui::FourCharCode("obnt");

void print_notification(const uint64& value, const ngui::BMessage* msg);

class Observer {
 public:
  Observer(const uint64& flags = watch_all) { add_watch(flags); }

  virtual ~Observer() = default;
  Observer(const Observer&) = delete;
  Observer(Observer&&) = delete;
  Observer& operator=(const Observer&) = delete;
  Observer& operator=(Observer&&) = delete;

  void add_watch(const uint64& flags) { flags_ |= flags; }
  void remove_watch(const uint64& flags) { flags_ &= ~flags; }
  [[nodiscard]] bool is_watching(const uint64& flags) const {
    return (flags_ & flags) != 0U;
  }

  // Implement this to do whatever you want it to.
  virtual void handle_notify(const uint64& /*value*/,
                             const ngui::BMessage* /*msg*/) {}
  virtual void set_observing(const bool& value) { enabled_ = value; }
  [[nodiscard]] bool is_observing() const { return enabled_; }

  // Notifications go to \a handler's looper (on its thread or before it runs).
  void set_notify_target(const ngui::BHandler* handler) {
    target_ = ngui::BMessenger(handler);
  }
  [[nodiscard]] const ngui::BMessenger& notify_target() const {
    return target_;
  }

  // In the target's MessageReceived(): calls handle_notify() if \a message
  // is a notification for this observer, and says whether it was one.
  bool dispatch_notification(const ngui::BMessage* message);

  // Called by Notifier::notify(): directly, or posted to the target.
  void deliver(const uint64& value, const ngui::BMessage* msg);

 private:
  uint64 flags_{0};
  bool enabled_{true};
  ngui::BMessenger target_;
};

class Notifier {
 public:
  Notifier() = default;

  virtual ~Notifier() = default;
  Notifier(const Notifier&) = delete;
  Notifier(Notifier&&) = delete;
  Notifier& operator=(const Notifier&) = delete;
  Notifier& operator=(Notifier&&) = delete;

  // If these methods are subclassed, please make sure that these versions
  // are also called.
  virtual void add_observer(Observer* obs) {
    const std::lock_guard lock(observer_lock_);
    observer_list_.push_back(obs);
  }
  virtual void remove_observer(Observer* obs) {
    const std::lock_guard lock(observer_lock_);
    std::erase(observer_list_, obs);
  }
  bool has_observer(Observer* obs) {
    const std::lock_guard lock(observer_lock_);
    return std::ranges::find(observer_list_, obs) != observer_list_.end();
  }

  virtual void notify(const uint64& value,
                      const ngui::BMessage* msg = nullptr) {
    if (!enabled_) {
      return;
    }

    std::vector<Observer*> observers;
    {
      const std::lock_guard lock(observer_lock_);
      observers = observer_list_;
    }

    for (Observer* obs : observers) {
      if (obs == nullptr) {
        continue;
      }

      if (obs->is_observing() && obs->is_watching(value)) {
        obs->deliver(value, msg);
      }
    }
  }

  void set_notify(const bool& value) { enabled_ = value; }
  [[nodiscard]] bool is_notifying() const { return enabled_; }

 private:
  std::mutex observer_lock_;
  std::vector<Observer*> observer_list_;
  bool enabled_{true};
};

}  // namespace capitalbe_app
