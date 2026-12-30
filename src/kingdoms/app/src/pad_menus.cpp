// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "pad_menus.hpp"

#include "oa/kingdoms/app/menu_input.hpp"

#include <utility>

namespace oa::kingdoms::app::pad_menus {

namespace pc = oa::ui::pad_controls;
using formats::gui::Kind;

pc::Action action_of(int32_t sdl_button, const pc::MapContext& context) noexcept {
    if (sdl_button < 0 || sdl_button > UINT8_MAX)
        return pc::Action::none;
    const auto button = pc::button_of(static_cast<uint8_t>(sdl_button), pc::PadType::standard);
    if (!button)
        return pc::Action::none;
    return pc::binding_for(context, pc::Layer::menus, *button).action;
}

bool goes_back(const MenuEvent& event) noexcept {
    if (event.kind == MenuEvent::Kind::pad)
        return !event.released && move_of(event.key) == Move::back;
    return event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape && !event.repeat;
}

Move move_of(int32_t sdl_button) noexcept {
    const auto action = action_of(sdl_button, {});
    if (action == pc::Action::back)
        return Move::back;
    if (action == pc::Action::default_button)
        return Move::default_button;
    switch (pc::focus_step(action)) {
    case pc::FocusStep::up:
        return Move::up;
    case pc::FocusStep::down:
        return Move::down;
    case pc::FocusStep::left:
        return Move::left;
    case pc::FocusStep::right:
        return Move::right;
    case pc::FocusStep::previous:
        return Move::previous;
    case pc::FocusStep::next:
        return Move::next;
    case pc::FocusStep::press:
        return Move::press;
    default:
        return Move::none;
    }
}

void add_stops(const formats::gui::Widget& panel, std::vector<Stop>& stops) {
    const auto& children = panel.children;
    for (std::size_t index = 0; index < children.size(); ++index) {
        const auto& child = children[index];
        if (child.width <= 0 || child.height <= 0)
            continue;
        Stop stop{child.name.text, child.x, child.y, child.width, child.height, child.kind};
        switch (child.kind) {
        case Kind::button:
        case Kind::check_box:
        case Kind::plain_button:
        case Kind::scroll_button:
        case Kind::slider:
        case Kind::list_box:
        case Kind::radio_button:
        case Kind::stage_button:
        case Kind::edit_box:
        case Kind::single_edit:
            stops.push_back(std::move(stop));
            continue;
        case Kind::static_widget:
            break;
        default:
            continue;
        }
        // Rows of one template, each under the last, are a list the screen fills.
        std::size_t last = index;
        while (last + 1 < children.size()) {
            const auto& row = children[last + 1];
            const auto& above = children[last];
            if (row.kind != Kind::static_widget || row.name.text != child.name.text ||
                row.x != child.x || row.width != child.width || row.height != child.height ||
                row.y <= above.y)
                break;
            ++last;
        }
        if (last == index)
            continue;
        const auto& bottom = children[last];
        stop.kind = Kind::list_box;
        stop.height = bottom.y + bottom.height - child.y;
        stops.push_back(std::move(stop));
        index = last;
    }
}

std::optional<std::size_t>
step(std::span<const Stop> stops, const std::optional<Stop>& focused, bool backwards) noexcept {
    if (stops.empty())
        return std::nullopt;
    const std::size_t count = stops.size();
    for (std::size_t index = 0; focused && index < count; ++index) {
        const Stop& stop = stops[index];
        if (stop.name != focused->name || stop.x != focused->x || stop.y != focused->y)
            continue;
        return backwards ? (index + count - 1) % count : (index + 1) % count;
    }
    return backwards ? count - 1 : 0;
}

} // namespace oa::kingdoms::app::pad_menus
