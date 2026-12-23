// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A gamepad in the menus: the stops the pad moves between, its keys and the
// pad's own menu.

#include "runtime_calls.hpp"

#include "oa/ui/pad_controls.hpp"

namespace oa::kingdoms::app {

namespace pads = oa::ui::pad_controls;

namespace {

/// The controls the gamepad's focus walks on the screen that takes input now:
/// its panel's, then the marks Open Annihilation adds over the menu.
std::vector<pad_menus::Stop> pad_stops(Runtime& runtime) {
    std::vector<pad_menus::Stop> stops;
    if (runtime.requester && runtime.behind_dialog) {
        pad_menus::add_stops(runtime.message_box.root, stops);
        return stops;
    }
    if (runtime.match) {
        pad_menus::add_stops(runtime.match->view(), stops);
        return stops;
    }
    if (runtime.chooser) {
        pad_menus::add_stops(runtime.chooser->panel(), stops);
        return stops;
    }
    if (runtime.options_dialog) {
        pad_menus::add_stops(shown_options(runtime), stops);
        return stops;
    }
    const bool marks = !setup_visible(runtime) && !runtime.in_setup && !runtime.in_multiplayer &&
                       runtime.destination == menu::Destination::none && !runtime.story &&
                       !runtime.opponents;
    if (runtime.skirmish && !runtime.paused)
        pad_menus::add_stops(runtime.skirmish->panel(), stops);
    else if (runtime.caller && !runtime.paused)
        pad_menus::add_stops(*runtime.caller, stops);
    else if (runtime.story)
        pad_menus::add_stops(runtime.story->journal.root, stops);
    else if (
        runtime.destination != menu::Destination::none && runtime.panels && runtime.panels->root
    )
        pad_menus::add_stops(*runtime.panels->root, stops);
    else if (runtime.opponents)
        for (const auto& panel : runtime.opponents->panels())
            pad_menus::add_stops(panel, stops);
    else
        pad_menus::add_stops(
            runtime.paused || runtime.covered_menu ? runtime.panel_root : runtime.root, stops
        );
    if (marks)
        for (const auto& mark : runtime.oa_screens->marks.buttons().controls)
            stops.push_back(
                {"oa." + mark.name,
                 mark.rect.x,
                 mark.rect.y,
                 mark.rect.width,
                 mark.rect.height,
                 formats::gui::Kind::button}
            );
    std::ranges::copy(setup_buttons(runtime), std::back_inserter(stops));
    return stops;
}

/// Gives a menu a key as the keyboard does: pressed, then let go.
bool pad_key(Runtime& runtime, int32_t key) {
    MenuEvent press{};
    press.kind = MenuEvent::Kind::key;
    press.key = key;
    const bool changed = take_menu_input(runtime, press);
    MenuEvent release = press;
    release.kind = MenuEvent::Kind::key_up;
    return take_menu_input(runtime, release) || changed;
}

} // namespace

namespace runtime_calls {

std::optional<bool> take_pad_menu(Runtime& runtime, const MenuEvent& event) {
    using pad_menus::Move;
    if (event.kind != MenuEvent::Kind::pad || runtime.oa_screens->modal() ||
        (runtime.showing_battle && !runtime.chooser && !runtime.options_dialog))
        return std::nullopt;
    const Move chosen = pad_menus::move_of(event.key);
    if (chosen == Move::none)
        return std::nullopt;
    if (event.released)
        return false;
    const auto stops = pad_stops(runtime);
    // A mark the keys or the pointer focused is where the pad goes on from.
    const auto& marks = runtime.oa_screens->marks.menu();
    if (marks.focus >= 0 && marks.focus < marks.control_count &&
        (!runtime.pad_focus || runtime.pad_focus->name.starts_with("oa."))) {
        const std::string name = std::string("oa.") + marks.controls[marks.focus].id;
        for (const auto& stop : stops)
            if (stop.name == name)
                runtime.pad_focus = stop;
    }
    const pad_menus::Stop* focused = nullptr;
    if (runtime.pad_focus)
        for (const auto& stop : stops)
            if (stop.name == runtime.pad_focus->name && stop.x == runtime.pad_focus->x &&
                stop.y == runtime.pad_focus->y)
                focused = &stop;
    if (!focused)
        runtime.pad_focus.reset();
    const auto kind = focused ? focused->kind : formats::gui::Kind::window;
    const bool list = kind == formats::gui::Kind::list_box;
    const bool slider = kind == formats::gui::Kind::slider;
    switch (chosen) {
    case Move::back:
        return pad_key(runtime, menu_keys::escape);
    case Move::default_button:
        return pad_key(runtime, menu_keys::enter);
    case Move::press: {
        if (!focused)
            break;
        const int32_t x = focused->x + focused->width / 2;
        const int32_t y = focused->y + focused->height / 2;
        MenuEvent click{};
        click.kind = MenuEvent::Kind::press;
        click.x = x;
        click.y = y;
        bool changed = take_menu_input(runtime, click);
        click.kind = MenuEvent::Kind::release;
        changed = take_menu_input(runtime, click) || changed;
        return changed;
    }
    case Move::up:
    case Move::down:
        if (list)
            return pad_key(runtime, chosen == Move::up ? menu_keys::up : menu_keys::down);
        break;
    case Move::left:
    case Move::right:
        if (slider)
            return pad_key(runtime, chosen == Move::left ? menu_keys::left : menu_keys::right);
        break;
    default:
        break;
    }
    const bool backwards = chosen == Move::up || chosen == Move::left || chosen == Move::previous;
    const auto next = pad_menus::step(stops, runtime.pad_focus, backwards);
    if (!next)
        return false;
    const auto& stop = stops[*next];
    runtime.pad_focus = stop;
    // The menu's own control takes the focus from a mark.
    if (!stop.name.starts_with("oa."))
        runtime.oa_screens->marks.leave();
    runtime.pending.push_back("Pad focus " + stop.name);
    MenuEvent point{};
    point.kind = MenuEvent::Kind::move;
    point.x = stop.x + stop.width / 2;
    point.y = stop.y + stop.height / 2;
    (void)take_menu_input(runtime, point);
    return true;
}

BattleRoom shown_room(const Runtime& runtime) {
    if (runtime.showing_battle || runtime.match || runtime.paused || runtime.story ||
        runtime.behind_dialog || runtime.requester || runtime.options_dialog || runtime.chooser ||
        runtime.opponents)
        return BattleRoom::none;
    if (runtime.skirmish)
        return runtime.in_setup && runtime.skirmish->page() == setup::Page::room
                   ? BattleRoom::skirmish
                   : BattleRoom::none;
    if (runtime.in_setup)
        return runtime.room ? BattleRoom::score : BattleRoom::none;
    // A battle the War Room launched has its mutators from the launch.
    if (runtime.in_room && runtime.lan && !runtime.lan_background &&
        !runtime.war_room_launch_active && runtime.lan->stage() < LanStage::starting)
        return BattleRoom::network;
    return BattleRoom::none;
}

std::span<const pad_menus::Stop> setup_buttons(const Runtime& runtime) {
    if (shown_room(runtime) == BattleRoom::none)
        return {};
    return runtime.setup_stops;
}

std::optional<bool> take_setup_button_key(Runtime& runtime, const MenuEvent& event) {
    // A press on another control takes the focus from a button, and Enter with it.
    if (event.kind == MenuEvent::Kind::press && runtime.pad_focus &&
        std::ranges::any_of(setup_buttons(runtime), [&](const auto& stop) {
            return stop.name == runtime.pad_focus->name;
        }))
        runtime.pad_focus.reset();
    if (event.kind != MenuEvent::Kind::key || setup_buttons(runtime).empty() ||
        (runtime.menu && runtime.menu->chatting()))
        return std::nullopt;
    MenuEvent move{};
    move.kind = MenuEvent::Kind::pad;
    if (event.key == menu_keys::tab) {
        constexpr int32_t shift = 0x198;
        move.key = runtime.keyboard.held(shift) ? pads::gamepad_left_shoulder
                                                : pads::gamepad_right_shoulder;
        // A slider the pointer chose lets go of the arrow keys, as its own Tab does.
        if (runtime.skirmish)
            (void)runtime.skirmish->key(event.key);
    } else if (
        event.key == menu_keys::enter && runtime.pad_focus &&
        std::ranges::any_of(setup_buttons(runtime), [&](const auto& stop) {
            return stop.name == runtime.pad_focus->name;
        })
    ) {
        move.key = pads::gamepad_south;
    } else {
        return std::nullopt;
    }
    return take_pad_menu(runtime, move);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
