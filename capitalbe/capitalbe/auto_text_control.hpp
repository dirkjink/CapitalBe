/*
    AutoTextControl.h: A BTextControl which notifies on each keypress
    Written by DarkWyrm <darkwyrm@earthlink.net>, Copyright 2007
    Released under the MIT license.
*/
#pragma once

#include <capitalbe/port_support.hpp>

#include <libngui/message_filter.hpp>
#include <libngui/messenger.hpp>
#include <libngui/widgets/text_field.hpp>

#include <memory>

namespace capitalbe_app {

class AutoTextControlFilter;

// NewGUI port: whether the modifiers \a mod of a key message include \a key
// (Haiku: mod & B_SHIFT_KEY).
inline bool has_modifier(std::int32_t mod, ngui::Modifier key) {
  return ngui::ModifierFlags::from_raw(static_cast<std::uint32_t>(mod))
      .has(key);
}

/*
    The AutoTextControl provides realtime updates to any changes made to it.
    It also provides the ability to limit the text to a certain number of
    characters.

    If, for some reason, you want to disable the updates-per-keypress, pass
    a regular BMessageFilter to the SetFilter method.

    NewGUI port: the control owns its filter. While the control is in a window,
    a common filter of the window hands the window's key-down messages to it
    (NewGUI's key events go to the window, which gives them to its focus view).
*/

class AutoTextControl : public ngui::widgets::TextField {
 public:
  AutoTextControl(const char* name, const char* label, const char* text,
                  std::unique_ptr<ngui::Message> msg,
                  ngui::ViewFlags flags = ngui::ViewFlag::will_draw |
                                          ngui::ViewFlag::navigable);

  ~AutoTextControl() override;
  AutoTextControl(const AutoTextControl&) = delete;
  AutoTextControl(AutoTextControl&&) = delete;
  AutoTextControl& operator=(const AutoTextControl&) = delete;
  AutoTextControl& operator=(AutoTextControl&&) = delete;

  void attached_to_window() override;
  void detached_from_window() override;

  void set_filter(std::unique_ptr<AutoTextControlFilter> filter);

  AutoTextControlFilter* get_filter() { return filter_.get(); }

  void set_character_limit(const std::uint32_t& limit);
  [[nodiscard]] std::uint32_t get_character_limit(
      const std::uint32_t& limit) const;

 private:
  friend class AutoTextControlFilter;

  void install_filter();
  void uninstall_filter();

  std::unique_ptr<AutoTextControlFilter> filter_;
  // the window's common filter that hands key-down messages to filter_
  ngui::MessageFilter* window_filter_{nullptr};
  std::uint32_t char_limit_{0};
};

/*
    This class does all of the heavy lifting for AutoTextControl's realtime
    updates.

    You can further customize input and updates by subclassing the
    KeyFilter hook function. When doing so, the current key message can
    be accessed by way of GetCurrentMessage(). However, it will return NULL
    when called from any other method.

    NewGUI port: \a key of KeyFilter() is the first byte of the message's
    "bytes" (Haiku's "raw_char"; keys::kTab, keys::kUpArrow ... for the keys
    that type no text), \a mod its "modifiers" (ngui::BModifier bits).
*/
class AutoTextControlFilter : public ngui::MessageFilter {
 public:
  AutoTextControlFilter(AutoTextControl* box);
  ngui::FilterResult filter(ngui::Message* msg,
                            ngui::Handler** target) override;
  virtual ngui::FilterResult key_filter(const std::int32_t& key,
                                        const std::int32_t& mod);

  [[nodiscard]] AutoTextControl* text_control() const { return box_; }

  ngui::Message* get_current_message() { return current_message_; }

  void send_message(const ngui::Message& msg);
  void set_messenger(std::unique_ptr<ngui::Messenger> msgr);
  ngui::Messenger* get_messenger();

 private:
  AutoTextControl* box_;
  ngui::Message* current_message_{nullptr};
  std::unique_ptr<ngui::Messenger> messenger_;
};

}  // namespace capitalbe_app
