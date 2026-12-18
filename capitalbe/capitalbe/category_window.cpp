/*
 * Copyright 2009-2024. All rights reserved.
 * Distributed under the terms of the MIT license.
 *
 * Authors:
 *  darkwyrm (Jon Yoder)
 *  bitigchi (Emir Sari)
 *  humdinger (Joachim Seemer)
 *  dospuntos (Johan Wagenheim)
 *  raefaldhia
 */
#include <capitalbe/category_window.hpp>

#include <capitalbe/auto_text_control.hpp>
#include <capitalbe/cb_locale.hpp>
#include <capitalbe/cpp_sqlite3.hpp>
#include <capitalbe/database.hpp>
#include <capitalbe/help.hpp>
#include <capitalbe/port_support.hpp>

#include <libngui/app_defs.hpp>
#include <libngui/gfx/canvas.hpp>
#include <libngui/gfx/color.hpp>
#include <libngui/gfx/point.hpp>
#include <libngui/gfx/rect.hpp>
#include <libngui/gfx/size.hpp>
#include <libngui/interface_defs.hpp>
#include <libngui/layout/layout_builder.hpp>
#include <libngui/layout/layout_utils.hpp>
#include <libngui/layout/space_layout_item.hpp>
#include <libngui/locale/catalog.hpp>
#include <libngui/look/control_look.hpp>
#include <libngui/look/palette.hpp>
#include <libngui/looper.hpp>
#include <libngui/message.hpp>
#include <libngui/messenger.hpp>
#include <libngui/text/font.hpp>
#include <libngui/text/text_system.hpp>
#include <libngui/view.hpp>
#include <libngui/widgets/button.hpp>
#include <libngui/widgets/control.hpp>
#include <libngui/widgets/label.hpp>
#include <libngui/widgets/list_view.hpp>
#include <libngui/widgets/outline_list_view.hpp>
#include <libngui/widgets/radio_button.hpp>
#include <libngui/widgets/scroll_view.hpp>
#include <libngui/widgets/string_item.hpp>
#include <libngui/widgets/text_view.hpp>
#include <libngui/window.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

// The context of LIBNGUI_TRANSLATE() in this file.
constexpr const char* translation_context = "CategoryWindow";

using namespace ngui;

namespace capitalbe_app {

constexpr std::uint32_t m_show_add_window = ngui::four_char_code("shaw");
constexpr std::uint32_t m_show_remove_window = m_show_add_window + 1;
constexpr std::uint32_t m_show_edit_window = m_show_remove_window + 1;
constexpr std::uint32_t m_edit_category = m_show_edit_window + 1;
constexpr std::uint32_t m_add_category = m_edit_category + 1;
constexpr std::uint32_t m_remove_category = m_add_category + 1;
constexpr std::uint32_t m_name_changed = m_remove_category + 1;
constexpr std::uint32_t m_select_item = m_name_changed + 1;

class CategoryItem : public widgets::StringItem {
 public:
  CategoryItem(const std::string& name);
  void draw_item(View* owner, look::DrawContext& context, gfx::Rect frame,
                 const gfx::Color& text_color, bool complete = false) override;
};

class CategoryView : public View {
 public:
  CategoryView(const char* name, ViewFlags flags);
  void attached_to_window() override;
  void message_received(Message* msg) override;

 private:
  float refresh_category_list();
  void handle_select_item();
  void handle_show_remove_window();
  void handle_show_edit_window();
  void handle_add_category(const Message* msg);
  void handle_remove_category(const Message* msg);
  void handle_edit_category(const Message* msg);

  widgets::OutlineListView* list_view_;

  widgets::Button *add_button_, *remove_button_, *edit_button_;

  CategoryItem *income_item_{nullptr}, *expenses_item_{nullptr};
};

// NewGUI port: the windows below run on their own threads and report to
// their target through a messenger (was a BView*).
class CategoryInputWindow : public Window {
 public:
  CategoryInputWindow(Messenger target);
  void message_received(Message* msg) override;

 private:
  AutoTextControl* name_box_;

  widgets::Button* ok_button_;

  widgets::RadioButton* expenses_;
  widgets::RadioButton* income_;
  Messenger target_;
};

class CategoryEditWindow : public Window {
 public:
  CategoryEditWindow(const char* oldname, Messenger target);
  void message_received(Message* msg) override;

 private:
  AutoTextControl* name_box_;

  widgets::Button* ok_button_;
  std::string old_name_;
  Messenger target_;
};

class CategoryRemoveWindow : public Window {
 public:
  CategoryRemoveWindow(const char* from, Messenger target);
  void message_received(Message* msg) override;
  void frame_resized(float w, float h) override;

 private:
  widgets::OutlineListView* list_view_;

  CategoryItem *income_item_, *expenses_item_;

  widgets::Button* ok_button_;
  Messenger target_;
};

namespace {

// Shows \a window centered in \a frame on its own thread (Haiku:
// window->CenterIn(frame); window->Show()).
void show_centered(std::unique_ptr<Window> window, const gfx::Rect& frame) {
  window->center_in(frame);
  window->show();
  std::ignore = Looper::run(std::move(window));
}

}  // namespace

CategoryView::CategoryView(const char* name, ViewFlags flags)
    : View(name, flags) {
  // the buttons
  auto help_button = std::make_unique<HelpButton>("menus.html", "#categories");

  auto edit_button = std::make_unique<widgets::Button>(
      "editbutton", LIBNGUI_TRANSLATE("Edit…"),
      std::make_unique<Message>(m_show_edit_window));
  edit_button_ = edit_button.get();
  auto remove_button = std::make_unique<widgets::Button>(
      "removebutton", LIBNGUI_TRANSLATE("Remove…"),
      std::make_unique<Message>(m_show_remove_window));
  remove_button_ = remove_button.get();

  auto add_button = std::make_unique<widgets::Button>(
      "addbutton", LIBNGUI_TRANSLATE("Add…"),
      std::make_unique<Message>(m_show_add_window));
  add_button_ = add_button.get();

  edit_button_->set_enabled(false);
  remove_button_->set_enabled(false);

  // the category list
  auto list_view = std::make_unique<widgets::OutlineListView>(
      "categorylist", widgets::ListViewType::single_selection,
      ViewFlag::will_draw | ViewFlag::frame_events | ViewFlag::navigable |
          ViewFlag::full_update_on_resize);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "scrollview", std::move(list_view), ViewFlags{}, false, true);
  list_view_->set_selection_message(std::make_unique<Message>(m_select_item));

  // NewGUI port: refresh_category_list() makes the income and expenses items
  refresh_category_list();

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing)
      .add(std::move(scroll_view))
      .add_group(layout::Orientation::horizontal)
      .add_glue(0)
      .add(std::move(help_button))
      .add_glue(1)
      .add(std::move(edit_button))
      .add(std::move(remove_button))
      .add(std::move(add_button))
      .add_glue()
      .end();
}

void CategoryView::attached_to_window() {
  View::attached_to_window();
  std::ignore = list_view_->set_target(this);
  std::ignore = edit_button_->set_target(this);
  std::ignore = add_button_->set_target(this);
  std::ignore = remove_button_->set_target(this);

  list_view_->make_focus(true);
}

void CategoryView::message_received(Message* msg) {
  switch (msg->what) {
    case m_select_item: {
      handle_select_item();
      break;
    }
    case m_show_add_window: {
      show_centered(std::make_unique<CategoryInputWindow>(Messenger(this)),
                    window()->frame());
      break;
    }
    case m_show_remove_window: {
      handle_show_remove_window();
      break;
    }
    case m_show_edit_window: {
      handle_show_edit_window();
      break;
    }
    case m_add_category: {
      handle_add_category(msg);
      break;
    }
    case m_remove_category: {
      handle_remove_category(msg);
      break;
    }
    case m_edit_category: {
      handle_edit_category(msg);
      break;
    }
    default: {
      View::message_received(msg);
      break;
    }
  }
}

void CategoryView::handle_select_item() {
  const std::int32_t index = list_view_->current_selection();
  if (list_view_->current_selection() < 0) {
    return;
  }

  auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    edit_button_->set_enabled(false);
    remove_button_->set_enabled(false);
  } else {
    edit_button_->set_enabled(true);
    remove_button_->set_enabled(true);
  }
}

void CategoryView::handle_show_remove_window() {
  const std::int32_t index = list_view_->current_selection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  show_centered(std::make_unique<CategoryRemoveWindow>(item->text().c_str(),
                                                       Messenger(this)),
                window()->frame());
}

void CategoryView::handle_show_edit_window() {
  const std::int32_t index = list_view_->current_selection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  show_centered(std::make_unique<CategoryEditWindow>(item->text().c_str(),
                                                     Messenger(this)),
                window()->frame());
}

void CategoryView::handle_add_category(const Message* msg) {
  auto found_name = msg->find_string("name");
  auto found_expense = msg->find_bool("expense");
  if (!found_name.has_value() || !found_expense.has_value()) {
    return;
  }
  const std::string name(*found_name);
  const bool expense = *found_expense;

  if (is_internal_category(name.c_str())) {
    show_alert(LIBNGUI_TRANSLATE("Can't use this category name"),
               LIBNGUI_TRANSLATE(
                   "CapitalBe uses 'Income', 'Expenses', 'Opening balance', "
                   "'Split', "
                   "'Transfer', and 'Uncategorized' for managing accounts, "
                   "so you can't use "
                   "them as category names.\n\n"
                   "Please choose a different name for your new category."));
    return;
  }

  database().add_category(name.c_str(), expense);
  refresh_category_list();
}

void CategoryView::handle_remove_category(const Message* msg) {
  auto found_newcat = msg->find_string("newcat");
  if (!found_newcat.has_value()) {
    return;
  }
  const std::string newcat(*found_newcat);

  const std::int32_t index = list_view_->current_selection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  database().recategorize_transactions(item->text().c_str(), newcat.c_str());
  database().remove_category(item->text().c_str());
  refresh_category_list();
}

void CategoryView::handle_edit_category(const Message* msg) {
  auto found_newname = msg->find_string("newname");
  if (!found_newname.has_value()) {
    return;
  }
  const std::string newname(*found_newname);

  const std::int32_t index = list_view_->current_selection();
  auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

  if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
    return;
  }

  database().recategorize_transactions(item->text().c_str(), newname.c_str());
  database().remove_category(item->text().c_str());
  refresh_category_list();
}

float CategoryView::refresh_category_list() {
  // NewGUI port: the list owns its items; the income and expenses items are
  // made anew (Haiku took them out and put them back)
  list_view_->make_empty();
  auto income_item = std::make_unique<CategoryItem>(
      LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  income_item_ = income_item.get();
  auto expenses_item = std::make_unique<CategoryItem>(
      LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  expenses_item_ = expenses_item.get();
  list_view_->add_item(std::move(income_item));
  list_view_->add_item(std::move(expenses_item));

  std::int32_t maxchars = 0;
  float maxlength = 0.0F;
  if (strlen(LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")) >
      strlen(LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"))) {
    maxchars = static_cast<std::int32_t>(
        strlen(LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms")));
    maxlength =
        string_width(LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  } else {
    maxchars = static_cast<std::int32_t>(
        strlen(LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms")));
    maxlength =
        string_width(LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  }

  CppSQLite3Query query =
      database().db_query("SELECT * FROM categorylist ORDER BY name DESC",
                          "CategoryView::CategoryView");
  while (!query.eof()) {
    const std::string name = query.get_string_field(0);
    if (is_internal_category(name.c_str())) {
      query.next_row();
      continue;
    }

    const auto expense = static_cast<CategoryType>(query.get_int_field(1));
    if (expense == CategoryType::expenses) {
      list_view_->add_under(std::make_unique<CategoryItem>(name),
                            expenses_item_);
    } else if (expense == CategoryType::income) {
      list_view_->add_under(std::make_unique<CategoryItem>(name), income_item_);
    }

    if (count_chars(name) > maxchars) {
      maxchars = count_chars(name);
      maxlength = string_width(name);
    }

    query.next_row();
  }

  return maxlength;
}

CategoryWindow::CategoryWindow(const gfx::Rect& frame)
    : Window(frame, LIBNGUI_TRANSLATE("Categories"), WindowLook::document,
             WindowFeel::normal, WindowFlag::auto_update_size_limits) {
  auto view =
      std::make_unique<CategoryView>("categoryview", ViewFlag::will_draw);

  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('A', Modifier::command,
               std::make_unique<Message>(m_show_add_window), view.get());
  add_shortcut('R', Modifier::command,
               std::make_unique<Message>(m_remove_category), view.get());

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .set_insets(0)
      .add(std::move(view));
}

CategoryItem::CategoryItem(const std::string& name)
    : widgets::StringItem(name) {}

void CategoryItem::draw_item(View* owner, look::DrawContext& context,
                             gfx::Rect frame, const gfx::Color& /*textColor*/,
                             bool /*complete*/) {
  gfx::Canvas& canvas = context.canvas;
  const gfx::Color background = context.palette.get(
      is_selected() ? look::ColorRole::list_selected_background
                    : look::ColorRole::list_background);
  canvas.fill_rect(frame, gfx::Paint{.color = background});

  if (is_selected()) {
    canvas.stroke_rect(frame,
                       gfx::Paint{.color = context.palette.get(
                                      look::ColorRole::control_highlight)});
  }

  const gfx::Color text_color = context.palette.get(
      is_selected() ? look::ColorRole::list_selected_item_text
                    : look::ColorRole::list_item_text);

  // Compute vertical alignment factor
  const text::FontHeight fh = owner->font_height();
  const float font_factor =
      (ceilf(fh.ascent + fh.descent + fh.leading) / 4) + 1;

  // Haiku's frame.bottom is inside the frame
  canvas.save();
  canvas.clip_rect(frame);
  owner->look().draw_label(context, text(), background, {},
                           gfx::Point{frame.x0 + 3, frame.y1 - 1 - font_factor},
                           &text_color);
  canvas.restore();
}

// NewGUI port: no B_NOT_MINIMIZABLE, B_NOT_V_RESIZABLE
CategoryInputWindow::CategoryInputWindow(Messenger target)
    : Window(gfx::Rect{}, LIBNGUI_TRANSLATE("Add category"),
             WindowLook::floating, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto name_box = std::make_unique<AutoTextControl>(
      "namebox", LIBNGUI_TRANSLATE("Name:"), "",
      std::make_unique<Message>(m_name_changed));
  name_box_ = name_box.get();
  name_box_->set_character_limit(32);

  auto expenses = std::make_unique<widgets::RadioButton>(
      "expensesoption", LIBNGUI_TRANSLATE("Expenses category"), nullptr);
  expenses_ = expenses.get();
  auto income = std::make_unique<widgets::RadioButton>(
      "incomeoption", LIBNGUI_TRANSLATE("Income category"), nullptr);
  income_ = income.get();

  expenses_->set_value(widgets::control_on);

  auto ok_button = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_add_category));
  ok_button_ = ok_button.get();
  ok_button_->make_default(true);
  ok_button_->set_enabled(false);

  auto cancel_button = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));

  // NewGUI port: the label's layout item takes the control (take_view())
  auto name_label_item = name_box_->create_label_layout_item();
  std::ignore = name_label_item->take_view(std::move(name_box));

  layout::builder::Group<>(this, layout::Orientation::vertical, 0)
      .set_insets(layout::use_default_spacing)
      .add_grid(0.F, 0.F)
      .add(std::move(name_label_item), 0, 0)
      .add(name_box_->create_text_view_layout_item(), 1, 0)
      .add(layout::SpaceLayoutItem::create_vertical_strut(
               layout::use_default_spacing),
           0, 1)
      .add(std::move(expenses), 1, 2)
      .add(std::move(income), 1, 3)
      .end()
      .add_strut(layout::use_big_spacing)
      .add_group(layout::Orientation::horizontal)
      .add(std::move(cancel_button))
      .add(std::move(ok_button))
      .end();

  name_box_->make_focus(true);
}

void CategoryInputWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_name_changed: {
      if (!name_box_->text().empty()) {
        if (!ok_button_->is_enabled()) {
          ok_button_->set_enabled(true);
        }
      } else {
        if (ok_button_->is_enabled()) {
          ok_button_->set_enabled(false);
        }
      }
      break;
    }
    case m_add_category: {
      std::ignore = msg->add_string("name", name_box_->text());
      std::ignore =
          msg->add_bool("expense", expenses_->value() == widgets::control_on);
      std::ignore = target_.send_message(*msg);
      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

CategoryRemoveWindow::CategoryRemoveWindow(const char* from, Messenger target)
    : Window(gfx::Rect{0, 0, 441, 381}, LIBNGUI_TRANSLATE("Remove category"),
             WindowLook::floating, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::auto_update_size_limits),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto directions = std::make_unique<widgets::TextView>("directions");
  std::string text(LIBNGUI_TRANSLATE(
      "Please choose a new category for all transactions currently in the "
      "'%%CATEGORY_NAME%%' category."));
  if (const size_t pos = text.find("%%CATEGORY_NAME%%");
      pos != std::string::npos) {
    text.replace(pos, strlen("%%CATEGORY_NAME%%"), from);
  }
  directions->set_text(text);
  directions->set_view_color(look::ColorRole::panel_background);
  directions->set_word_wrap(true);
  directions->make_editable(false);
  directions->set_explicit_max_size(
      gfx::Size{layout::size_unlimited, layout::size_unset});

  auto ok_button = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_remove_category));
  ok_button_ = ok_button.get();
  ok_button_->set_enabled(false);

  auto cancel_button = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));

  auto list_view = std::make_unique<widgets::OutlineListView>(
      "categorylist", widgets::ListViewType::single_selection,
      ViewFlag::will_draw | ViewFlag::frame_events | ViewFlag::navigable |
          ViewFlag::full_update_on_resize);
  list_view_ = list_view.get();
  auto scroll_view = std::make_unique<widgets::ScrollView>(
      "scrollview", std::move(list_view), ViewFlags{}, false, true);
  list_view_->set_selection_message(std::make_unique<Message>(m_select_item));

  auto income_item = std::make_unique<CategoryItem>(
      LIBNGUI_TRANSLATE_CONTEXT("Income", "CommonTerms"));
  income_item_ = income_item.get();
  auto expenses_item = std::make_unique<CategoryItem>(
      LIBNGUI_TRANSLATE_CONTEXT("Expenses", "CommonTerms"));
  expenses_item_ = expenses_item.get();
  list_view_->add_item(std::move(income_item));
  list_view_->add_item(std::move(expenses_item));

  CppSQLite3Query query =
      database().db_query("SELECT * FROM categorylist ORDER BY name DESC",
                          "CategoryView::CategoryView");

  while (!query.eof()) {
    const auto expense = static_cast<CategoryType>(query.get_int_field(1));
    const std::string name = query.get_string_field(0);

    if (name == from) {
      query.next_row();
      continue;
    }

    if (expense == CategoryType::expenses) {
      list_view_->add_under(std::make_unique<CategoryItem>(name),
                            expenses_item_);
    } else if (expense == CategoryType::income) {
      list_view_->add_under(std::make_unique<CategoryItem>(name), income_item_);
    }

    query.next_row();
  }

  layout::builder::Group<>(this, layout::Orientation::vertical,
                           layout::use_default_spacing)
      .set_insets(layout::use_default_spacing)
      .add(std::move(directions), 0)
      .add(std::move(scroll_view), 5.0)
      // .AddStrut(B_USE_DEFAULT_SPACING)
      .add_group(layout::Orientation::horizontal, layout::use_default_spacing)
      .add_glue()
      .add(std::move(cancel_button))
      .add(std::move(ok_button))
      .end();
}

void CategoryRemoveWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_select_item: {
      const std::int32_t index = list_view_->current_selection();
      if (list_view_->current_selection() < 0) {
        break;
      }

      auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

      if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
        ok_button_->set_enabled(false);
      } else {
        ok_button_->set_enabled(true);
      }
      break;
    }
    case m_remove_category: {
      const std::int32_t index = list_view_->current_selection();
      auto* item = dynamic_cast<CategoryItem*>(list_view_->item_at(index));

      if ((item == nullptr) || item == income_item_ || item == expenses_item_) {
        break;
      }

      std::ignore = msg->add_string("newcat", item->text());
      std::ignore = target_.send_message(*msg);

      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

void CategoryRemoveWindow::frame_resized(float /*w*/, float /*h*/) {}

CategoryEditWindow::CategoryEditWindow(const char* oldname, Messenger target)
    : Window(gfx::Rect{}, LIBNGUI_TRANSLATE("Edit category"),
             WindowLook::floating, WindowFeel::modal_app,
             WindowFlag::not_zoomable | WindowFlag::not_resizable |
                 WindowFlag::auto_update_size_limits),
      old_name_(oldname),
      target_(std::move(target)) {
  // NewGUI port: Haiku's B_CLOSE_ON_ESCAPE; there is no B_NOT_MINIMIZABLE
  add_shortcut(keys::escape, Modifier::no_command,
               std::make_unique<Message>(msg_quit_requested));
  add_shortcut('W', Modifier::command,
               std::make_unique<Message>(msg_quit_requested));

  auto old_label =
      std::make_unique<widgets::Label>("oldlabel", LIBNGUI_TRANSLATE("Name:"));
  auto old_name = std::make_unique<widgets::Label>("oldname", old_name_);
  old_name->set_explicit_min_size(
      gfx::Size{text::Font::plain().string_width("aQuiteLongCategoryName"),
                layout::size_unset});

  auto name_box = std::make_unique<AutoTextControl>(
      "namebox", LIBNGUI_TRANSLATE("New name:"), "",
      std::make_unique<Message>(m_name_changed));
  name_box_ = name_box.get();
  name_box_->set_character_limit(32);

  auto ok_button = std::make_unique<widgets::Button>(
      "okbutton", LIBNGUI_TRANSLATE("OK"),
      std::make_unique<Message>(m_edit_category));
  ok_button_ = ok_button.get();
  ok_button_->set_flags(ok_button_->flags() | ViewFlag::frame_events);
  ok_button_->make_default(true);

  auto cancel_button = std::make_unique<widgets::Button>(
      "cancelbutton", LIBNGUI_TRANSLATE("Cancel"),
      std::make_unique<Message>(msg_quit_requested));

  ok_button_->set_enabled(false);

  // NewGUI port: the label's layout item takes the control (take_view())
  auto name_label_item = name_box_->create_label_layout_item();
  std::ignore = name_label_item->take_view(std::move(name_box));

  layout::builder::Group<>(this, layout::Orientation::vertical)
      .set_insets(layout::use_default_spacing)
      .add_grid(1.0F, layout::use_small_spacing)
      .add(std::move(old_label), 0, 0)
      .add(std::move(old_name), 1, 0)
      .add(std::move(name_label_item), 0, 1)
      .add(name_box_->create_text_view_layout_item(), 1, 1)
      .end()
      .add_strut(layout::use_default_spacing)
      .add_group(layout::Orientation::horizontal, layout::use_default_spacing)
      .add(std::move(cancel_button))
      .add(std::move(ok_button))
      .end();

  name_box_->make_focus(true);
}

void CategoryEditWindow::message_received(Message* msg) {
  switch (msg->what) {
    case m_name_changed: {
      if (!name_box_->text().empty()) {
        if (!ok_button_->is_enabled()) {
          ok_button_->set_enabled(true);
        }
      } else {
        if (ok_button_->is_enabled()) {
          ok_button_->set_enabled(false);
        }
      }
      break;
    }
    case m_edit_category: {
      std::ignore = msg->add_string("newname", name_box_->text());
      std::ignore = target_.send_message(*msg);
      std::ignore = post_message(msg_quit_requested);
      break;
    }
    default: {
      Window::message_received(msg);
      break;
    }
  }
}

}  // namespace capitalbe_app
