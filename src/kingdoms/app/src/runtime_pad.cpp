// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A gamepad in the menus: the stops the pad moves between, its keys and the
// pad's own menu.

#include "runtime_calls.hpp"

#include "oa/ui/pad_controls.hpp"

#include <ranges>

namespace oa::kingdoms::app {

namespace pads = oa::ui::pad_controls;

namespace {

/// Adds the buttons Open Annihilation puts over the menu that takes input now.
void add_marks(Runtime& runtime, std::vector<pad_menus::Stop>& stops) {
    const bool marks = !setup_visible(runtime) && !runtime.in_setup && !runtime.in_multiplayer &&
                       runtime.destination == menu::Destination::none && !runtime.story &&
                       !runtime.opponents;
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
}

/// The controls the gamepad's focus walks on the screen that takes input now:
/// its panel's, then the marks Open Annihilation adds over the menu.
std::vector<pad_menus::Stop> pad_stops(Runtime& runtime) {
    std::vector<pad_menus::Stop> stops;
    const auto shown = shown_panels(runtime);
    for (const auto& panel : shown.panels)
        pad_menus::add_stops(panel, stops);
    if (!shown.over)
        add_marks(runtime, stops);
    return stops;
}

/// Returns whether a network battle room takes the keys: its panel is up with nothing over it.
bool network_room(const Runtime& runtime) {
    return runtime.room_open() && !runtime.oa_screens->modal() && !shown_panels(runtime).over &&
           runtime.menu->chatting();
}

/// Returns whether Space and Enter press a control.
bool takes_press(formats::gui::Kind kind) {
    using formats::gui::Kind;
    return kind == Kind::button || kind == Kind::check_box || kind == Kind::plain_button ||
           kind == Kind::scroll_button || kind == Kind::radio_button || kind == Kind::stage_button;
}

/// Finds the control under a point as the toolkit does: the last one that is shown and holds
/// it, looked for among a control's own children first. Labels and groups have no presses.
const formats::gui::Widget* control_under(const formats::gui::Widget& root, int32_t x, int32_t y) {
    using formats::gui::Kind;
    for (const auto& child : root.children | std::views::reverse) {
        if (!child.enabled || x < child.x || x > child.x + child.width || y < child.y ||
            y > child.y + child.height)
            continue;
        if (const auto* inner = control_under(child, x, y))
            return inner;
        if (child.kind != Kind::static_widget && child.kind != Kind::group_box &&
            child.kind != Kind::panel && child.kind != Kind::window)
            return &child;
    }
    return nullptr;
}

/// Gives the focus to the control under a pointer press, or takes it away over none.
void focus_pressed(Runtime& runtime, int32_t x, int32_t y) {
    const auto under = [&](const pad_menus::Stop& stop) {
        return x >= stop.x && x < stop.x + stop.width && y >= stop.y && y < stop.y + stop.height;
    };
    if (runtime.pad_focus && under(*runtime.pad_focus))
        return;
    const auto stops = pad_stops(runtime);
    const auto found = std::ranges::find_if(stops, under);
    runtime.pad_focus = found == stops.end() ? std::nullopt : std::optional(*found);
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

ShownPanels shown_panels(const Runtime& runtime) {
    if (runtime.requester && runtime.behind_dialog)
        return {{runtime.message_box.root}, true, true};
    if (runtime.match)
        return {{runtime.match->view()}, true, false};
    if (runtime.chooser)
        return {{runtime.chooser->panel()}, true, true};
    if (runtime.options_dialog)
        return {{shown_options(runtime)}, true, true};
    if (runtime.skirmish && !runtime.paused)
        return {{runtime.skirmish->panel()}, false, runtime.skirmish->page() != setup::Page::room};
    if (runtime.caller && !runtime.paused)
        return {{*runtime.caller}};
    if (runtime.story)
        return {{runtime.story->journal.root}};
    if (runtime.destination != menu::Destination::none && runtime.panels && runtime.panels->root)
        return {{*runtime.panels->root}};
    if (runtime.opponents) {
        const auto panels = runtime.opponents->panels();
        return {{panels.begin(), panels.end()}};
    }
    if (runtime.paused)
        return {{runtime.panel_root}, false, true};
    return {{runtime.covered_menu ? runtime.panel_root : runtime.root}};
}

bool button_at(Runtime& runtime, int32_t x, int32_t y) {
    const auto shown = shown_panels(runtime);
    std::vector<pad_menus::Stop> marks;
    if (!shown.over)
        add_marks(runtime, marks);
    if (std::ranges::any_of(marks, [&](const auto& mark) {
            return x >= mark.x && x < mark.x + mark.width && y >= mark.y &&
                   y < mark.y + mark.height;
        }))
        return true;
    if (shown.panels.empty())
        return false;
    const auto* control = control_under(shown.panels.back(), x, y);
    return control != nullptr && takes_press(control->kind);
}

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
    case Move::default_button: {
        // The room's Enter would press the control in focus.
        std::optional<pad_menus::Stop> kept;
        if (network_room(runtime))
            kept = std::exchange(runtime.pad_focus, {});
        const bool changed = pad_key(runtime, menu_keys::enter);
        if (kept && runtime.room_open())
            runtime.pad_focus = std::move(kept);
        return changed;
    }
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

BattleRoom drawn_room(const Runtime& runtime) {
    if (runtime.showing_battle || runtime.match || runtime.paused || runtime.story ||
        runtime.behind_dialog || runtime.requester || runtime.opponents)
        return BattleRoom::none;
    if (runtime.skirmish)
        return runtime.in_setup && runtime.skirmish->page() == setup::Page::room
                   ? BattleRoom::skirmish
                   : BattleRoom::none;
    // A battle the War Room launched has its mutators from the launch.
    if (runtime.in_room && runtime.lan && !runtime.lan_background &&
        !runtime.war_room_launch_active && runtime.lan->stage() < LanStage::starting)
        return BattleRoom::network;
    return BattleRoom::none;
}

BattleRoom shown_room(const Runtime& runtime) {
    return runtime.options_dialog || runtime.chooser ? BattleRoom::none : drawn_room(runtime);
}

std::span<const pad_menus::Stop> setup_buttons(const Runtime& runtime) {
    if (shown_room(runtime) == BattleRoom::none)
        return {};
    return runtime.setup_stops;
}

std::optional<bool> take_setup_button_key(Runtime& runtime, const MenuEvent& event) {
    const bool network = network_room(runtime);
    const auto on_button = [&] {
        return runtime.pad_focus &&
               std::ranges::any_of(setup_buttons(runtime), [&](const auto& stop) {
                   return stop.name == runtime.pad_focus->name;
               });
    };
    if (event.kind == MenuEvent::Kind::press) {
        // A press on another control takes the focus from a button, and Enter with it.
        if (network)
            focus_pressed(runtime, event.x, event.y);
        else if (on_button())
            runtime.pad_focus.reset();
    }
    if (event.kind != MenuEvent::Kind::key || (!network && setup_buttons(runtime).empty()) ||
        (runtime.menu && runtime.menu->chatting() && !network))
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
    } else if (network && !runtime.menu->edit_text().empty()) {
        // A line takes the keys from the control last used. The Enter that sends it, pressed
        // once too often, then changes no setting.
        runtime.pad_focus.reset();
        return std::nullopt;
    } else if (
        network ? (event.key == menu_keys::enter || event.key == ' ') && runtime.pad_focus &&
                      takes_press(runtime.pad_focus->kind)
                : event.key == menu_keys::enter && on_button()
    ) {
        if (network && event.repeat)
            return false;
        move.key = pads::gamepad_south;
    } else {
        return std::nullopt;
    }
    return take_pad_menu(runtime, move);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
