// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "menu_marks.hpp"

#include "input_events.hpp"
#include "oa/kingdoms/app/menu_input.hpp"

namespace oa::kingdoms::app {

namespace kit = oa::ui::kit;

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

} // namespace oa::kingdoms::app
