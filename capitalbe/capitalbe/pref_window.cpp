/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  dospuntos (Johan Wagenheim)
 *  humdinger (Joachim Seemer)
 *  raefaldhia (Raefaldhi Amartya Junior)
 */
#include <capitalbe/pref_window.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/preferences.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/check_box.hpp>
#include <libngui/widgets/color_control.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/group_box.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/spinner.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

using namespace ngui;

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "PrefWindow";

namespace capitalbe_app {

PrefWindow::PrefWindow(const gfx::Rect& frame, Messenger target)
    : Window(frame, LIBNGUI_TRANSLATE("Settings"), WindowLook::floating,
             WindowFeel::modal_app,
             WindowFlag::not_resizable | WindowFlag::not_zoomable |
                 WindowFlag::auto_update_size_limits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('Q', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto neg_number_view =
      std::make_unique<NegativeNumberView>("negcolor", negative_color());
  neg_number_view_ = neg_number_view.get();

  auto help_button =
      std::make_unique<HelpButton>("menus.html", "#app-settings");
  auto cancel = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));
  auto ok = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_edit_options));

  ok->make_default(true);

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing)
      .add(std::move(neg_number_view))
      .add_group(layout::Orientation::horizontal, layout::use_default_spacing)
      .add_glue(0)
      .add(std::move(help_button))
      .add_glue(1)
      .add(std::move(cancel))
      .add(std::move(ok))
      .end();
  resize_to_preferred();
  center_in(frame);
}

void PrefWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_edit_options: {
      neg_number_view_->get_color(negative_color());
      prefs_lock().lock();
      std::ignore = preferences().set_color("negativecolor", negative_color());
      prefs_lock().unlock();

      Message changed(m_neg_color_changed);
      std::ignore = changed.add_color("color", negative_color());
      std::ignore = target_.send_message(changed);
      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default:
      Window::message_received(msg);
  }
}

CurrencyPrefView::CurrencyPrefView(const char* name, Locale* locale,
                                   ViewFlags flags)
    : View(name, flags), sample_amount_(12345678L, true) {
  if (locale != nullptr) {
    locale_ = *locale;
  } else {
    locale_ = default_locale();
  }

  auto currency_box = std::make_unique<widgets::GroupBox>("CurrencyBox");
  currency_box_ = currency_box.get();

  auto currency_symbol_box = std::make_unique<AutoTextControl>(
      "moneysym", LIBNGUI_TRANSLATE("Symbol:"), locale_.currency_symbol(),
      std::make_unique<Message>(m_new_currency_symbol));
  currency_symbol_box_ = currency_symbol_box.get();
  currency_symbol_box_->set_character_limit(4);

  auto currency_symbol_prefix = std::make_unique<widgets::CheckBox>(
      "prefixcheck", LIBNGUI_TRANSLATE("Appears before amount"),
      std::make_unique<Message>(m_new_currency_symbol));
  currency_symbol_prefix_ = currency_symbol_prefix.get();
  currency_symbol_prefix_->set_value((locale_.is_currency_symbol_prefix())
                                         ? widgets::control_on
                                         : widgets::control_off);

  auto decimal_spinner = std::make_unique<widgets::Spinner>(
      "width", LIBNGUI_TRANSLATE("Decimals:"),
      std::make_unique<Message>(m_new_currency_symbol));
  decimal_spinner_ = decimal_spinner.get();
  decimal_spinner_->set_min_value(0);
  decimal_spinner_->set_max_value(3);
  // NewGUI port: locale_ (the original read locale, which may be NULL)
  decimal_spinner_->set_value(locale_.currency_decimal_place());

  // NewGUI port: the label's layout item takes the control (take_view())
  auto symbol_label_item = currency_symbol_box_->create_label_layout_item();
  std::ignore = symbol_label_item->take_view(std::move(currency_symbol_box));

  layout::builder::Group<>(currency_box_, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing)
      .add_glue()
      .add_group(layout::Orientation::horizontal)
      .add_glue()
      .add_grid(layout::use_default_spacing, layout::use_small_spacing)
      .add(std::move(symbol_label_item), 0, 2)
      .add(currency_symbol_box_->create_text_view_layout_item(), 1, 2)
      .add(std::move(currency_symbol_prefix), 2, 2, 3, 1)
      .add(std::move(decimal_spinner), 0, 3, 2)
      .end()
      .add_glue()
      .end();

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .add(std::move(currency_box));

  if (strcmp(locale_.currency_symbol(), "") == 0) {
    locale_.set_currency_symbol("$");
    currency_symbol_box_->set_text(locale_.currency_symbol());
    update_currency_label();
  }
}

void CurrencyPrefView::attached_to_window() {
  View::attached_to_window();
  std::ignore = currency_symbol_box_->set_target(this);
  std::ignore = currency_symbol_prefix_->set_target(this);
  std::ignore = decimal_spinner_->set_target(this);

  update_currency_label();
}

void CurrencyPrefView::message_received(Message* msg) {
  switch (msg->what) {
    case m_new_currency_symbol: {
      if (currency_symbol_box_->text().empty()) {
        break;
      }

      locale_.set_currency_symbol(
          std::string(currency_symbol_box_->text()).c_str());
      locale_.set_currency_symbol_prefix(currency_symbol_prefix_->value() ==
                                         widgets::control_on);
      locale_.set_currency_decimal_place(
          static_cast<std::uint8_t>(decimal_spinner_->value()));
      update_currency_label();
      break;
    }
    default:
      View::message_received(msg);
      break;
  }
}

void CurrencyPrefView::update_currency_label() {
  std::string temp;
  std::string label;
  label = LIBNGUI_TRANSLATE("Currency format");
  locale_.currency_to_string(sample_amount_, temp);
  label += ": " + temp;
  currency_box_->set_label(label);
}

void CurrencyPrefView::get_settings(Locale& locale) {
  locale.set_currency_symbol(std::string(currency_symbol_box_->text()).c_str());
  locale.set_currency_symbol_prefix(currency_symbol_prefix_->value() ==
                                    widgets::control_on);
  locale.set_currency_decimal_place(
      static_cast<std::uint8_t>(decimal_spinner_->value()));
}

NegativeNumberView::NegativeNumberView(const char* name, gfx::Color neg_color)
    : View(name, ViewFlag::will_draw) {
  auto neg_color_box = std::make_unique<widgets::GroupBox>("negativecolor");
  neg_color_box->set_label(LIBNGUI_TRANSLATE("Color for negative amounts"));

  // Color picker
  auto color_picker = std::make_unique<widgets::ColorControl>(
      gfx::Point{0, 0}, widgets::ColorControlLayout::cells32x8, 8.0,
      "colorpicker", std::make_unique<Message>(m_update_color));
  color_picker_ = color_picker.get();
  color_picker_->set_color(neg_color);

  // Preview of the colored text on different background colors
  const Fixed sample(-12345678L, true);
  std::string negative_amount;
  default_locale().currency_to_string(sample, negative_amount);

  auto label =
      std::make_unique<widgets::Label>("label", LIBNGUI_TRANSLATE("Preview:"));
  label->set_font(text::Font::bold());

  auto unselected_preview = std::make_unique<widgets::TextView>("unselected");
  unselected_preview_ = unselected_preview.get();
  unselected_preview_->set_alignment(layout::HorizontalAlignment::center);
  unselected_preview_->set_view_color(look::ColorRole::list_background);
  unselected_preview_->set_text(negative_amount);

  auto selected_preview = std::make_unique<widgets::TextView>("selected");
  selected_preview_ = selected_preview.get();
  selected_preview_->set_alignment(layout::HorizontalAlignment::center);
  selected_preview_->set_view_color(look::ColorRole::list_selected_background);
  selected_preview_->set_text(negative_amount);

  auto closed_preview =
      std::make_unique<widgets::TextView>("unselected-closed");
  closed_preview_ = closed_preview.get();
  closed_preview_->set_alignment(layout::HorizontalAlignment::center);
  closed_preview_->set_view_color(look::ColorRole::list_background);
  closed_preview_->set_text(negative_amount);

  update_color(neg_color);

  layout::builder::Group<>(neg_color_box.get(), layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing, layout::use_big_spacing,
                  layout::use_default_spacing, layout::use_default_spacing)
      .add(std::move(color_picker))
      .add(std::move(label))
      .add_grid(layout::use_small_spacing, layout::use_small_spacing)
      .add(std::make_unique<widgets::Label>("labelunselected",
                                            LIBNGUI_TRANSLATE("Unselected:")),
           0, 0)
      .add(std::move(unselected_preview), 2, 0)
      .add(std::make_unique<widgets::Label>("labelselected",
                                            LIBNGUI_TRANSLATE("Selected:")),
           0, 1)
      .add(std::move(selected_preview), 2, 1)
      .add(std::make_unique<widgets::Label>(
               "labelclosed", LIBNGUI_TRANSLATE("Closed account:")),
           0, 2)
      .add(std::move(closed_preview), 2, 2)
      .end();

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .add(std::move(neg_color_box));
}

void NegativeNumberView::attached_to_window() {
  std::ignore = color_picker_->set_target(this);

  View::attached_to_window();
}

void NegativeNumberView::message_received(Message* msg) {
  switch (msg->what) {
    case m_update_color:
      update_color(color_picker_->color());
      break;

    default:
      View::message_received(msg);
  }
}

void NegativeNumberView::get_color(gfx::Color& color) {
  color = color_picker_->color();
}

void NegativeNumberView::update_color(gfx::Color color) {
  const text::Font plain = text::Font::plain();
  unselected_preview_->set_font_and_color(&plain, text::font_all, &color);
  selected_preview_->set_font_and_color(&plain, text::font_all, &color);

  const float tint = get_muted_tint(ui_color(look::ColorRole::list_background),
                                    CapitalBeMuted::text);
  const gfx::Color closed = look::tint_color(color, tint);
  closed_preview_->set_font_and_color(&plain, text::font_all, &closed);
}

}  // namespace capitalbe_app
