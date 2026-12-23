// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "menu_marks.hpp"

#include "input_events.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/ui/game_picker/shared_input.hpp"

#include <cstddef>
#include <string_view>
#include <utility>

namespace oa::kingdoms::app {

namespace kit = oa::ui::kit;
namespace game_switch = oa::ui::game_switch;
using oa::data::languages::interface_text;

std::optional<kit::Key> kit_key_of(const MenuEvent& event, bool shift) {
    using Button = oa::app::automation::PadButton;
    if (event.kind == MenuEvent::Kind::pad) {
        switch (static_cast<Button>(event.key)) {
        case Button::a:
            return kit::Key::enter;
        case Button::b:
            return kit::Key::escape;
        case Button::up:
            return kit::Key::up;
        case Button::down:
            return kit::Key::down;
        case Button::lb:
        case Button::left:
            return kit::Key::left;
        case Button::rb:
        case Button::right:
            return kit::Key::right;
        default:
            return std::nullopt;
        }
    }
    if (event.kind != MenuEvent::Kind::key)
        return std::nullopt;
    switch (event.key) {
    case menu_keys::left:
        return kit::Key::left;
    case menu_keys::right:
        return kit::Key::right;
    case menu_keys::up:
        return kit::Key::up;
    case menu_keys::down:
        return kit::Key::down;
    case menu_keys::tab:
        return shift ? kit::Key::back_tab : kit::Key::tab;
    case menu_keys::escape:
        return kit::Key::escape;
    case menu_keys::enter:
        return kit::Key::enter;
    case ' ':
        return kit::Key::space;
    default:
        return std::nullopt;
    }
}

void MenuMarks::open(const char* menu, kit::Point shift) {
    const auto request = game_switch::current_request();
    const std::string_view name(menu);
    in_battle_ = game_switch::f2_menu(name) || name == "singleplayerexitmenu" ||
                 name == "multiplayerexitmenu";
    menu_ = game_switch::open_menu(menu, request);
    for (int i = 0; i < menu_.control_count; ++i) {
        auto& mark = menu_.controls[static_cast<std::size_t>(i)];
        mark.x += shift.x;
        mark.y += shift.y;
    }
    menu_.focus = -1;
    relabel();
}

void MenuMarks::relabel() {
    list_ = {};
    if (!menu_.kingdoms_main_menu)
        return;
    for (int i = 0; i < menu_.control_count; ++i) {
        const auto& mark = menu_.controls[static_cast<std::size_t>(i)];
        kit::Control button;
        button.id = i;
        button.kind = kit::ControlKind::button;
        button.rect = {mark.x, mark.y, mark.width, mark.height};
        button.name = mark.id;
        button.text = interface_text(mark.label_key);
        if (mark.action == Action::confirm_switch)
            button.label = interface_text("Play Total Annihilation");
        else if (mark.action == Action::open_settings)
            button.label = interface_text("Open Annihilation settings");
        else
            button.label = button.text + " / " + std::string(interface_text("Games"));
        list_.tab_order.push_back(i);
        list_.controls.push_back(std::move(button));
    }
}

kit::Rect MenuMarks::place(Action action) const noexcept {
    for (int i = 0; i < menu_.control_count; ++i) {
        const auto& mark = menu_.controls[static_cast<std::size_t>(i)];
        if (mark.action == action)
            return {mark.x, mark.y, mark.width, mark.height};
    }
    return {};
}

bool MenuMarks::focused(Action action) const noexcept {
    return menu_.focus >= 0 && menu_.focus < menu_.control_count &&
           menu_.controls[static_cast<std::size_t>(menu_.focus)].action == action;
}

std::string MenuMarks::help_text(const std::string& fallback) const {
    if (menu_.focus < 0 || menu_.focus >= menu_.control_count)
        return fallback;
    const auto index = static_cast<std::size_t>(menu_.focus);
    if (!menu_.kingdoms_main_menu)
        return std::string(interface_text(menu_.controls[index].label_key));
    const auto& button = list_.controls.at(index);
    return menu_.controls[index].action == Action::open_library ? button.text : button.label;
}

bool MenuMarks::point(int x, int y) noexcept {
    const int before = menu_.focus;
    menu_.focus = -1;
    for (int i = 0; i < menu_.control_count; ++i) {
        const auto& mark = menu_.controls[static_cast<std::size_t>(i)];
        if (x >= mark.x && y >= mark.y && x < mark.x + mark.width && y < mark.y + mark.height) {
            menu_.focus = i;
            break;
        }
    }
    return menu_.focus != before;
}

MenuMarks::Answer MenuMarks::key(kit::Key key) {
    if (menu_.control_count == 0)
        return {};
    if (menu_.focus < 0) {
        const bool sideways = key == kit::Key::left || key == kit::Key::right;
        const bool backward =
            key == kit::Key::left || key == kit::Key::up || key == kit::Key::back_tab;
        const bool forward =
            key == kit::Key::right || key == kit::Key::down || key == kit::Key::tab;
        // A battle's menu keeps Up, Down and Tab for its own buttons.
        if (menu_.kingdoms_main_menu ? !backward && !forward : !sideways)
            return {};
        // The one button of a battle's menu is both its first and its last.
        menu_.focus = backward ? menu_.control_count - 1 : 0;
        return {true, Action::none};
    }
    const Action action = oa::ui::game_picker::shared::press_key(menu_, key);
    if (action == Action::cancel && menu_.kingdoms_main_menu)
        leave();
    return {true, action == Action::cancel ? Action::none : action};
}

} // namespace oa::kingdoms::app
