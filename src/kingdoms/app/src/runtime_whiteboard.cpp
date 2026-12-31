// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.whiteboard in a battle: the pointer and the keys while the draw action
// is held, the text of a marker and the marks drawn over the battlefield.

#include "runtime_whiteboard.hpp"

#include "match_setup.hpp"

#include "runtime_camera.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/hud/whiteboard.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/dispatcher.hpp"
#include "oa/ui/player_mutes.hpp"

#include <algorithm>
#include <array>
#include <ranges>
#include <string>
#include <string_view>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace board = oa::ui::whiteboard;
namespace keys = oa::ui::key_bindings;

/// The most bytes a marker's text keeps, so that its record fits a batch.
constexpr std::size_t text_limit = 64;

/// Tells whether an event is one of an action's chords in the player's layout.
bool matches(
    Setup& state, const keys::InputEvent& input, std::string_view action, keys::Gesture gesture
) {
    const auto& map = state.battle_keys.keyboard();
    return std::ranges::any_of(state.battle_keys.bindings().actions, [&](const auto& bound) {
        return bound.id == action && std::ranges::any_of(bound.chords, [&](const auto& item) {
                   return item.chord.gesture == gesture &&
                          keys::match(item.chord, input, map, state.camera->platform()) !=
                              keys::Match::none;
               });
    });
}

/// Tells whether a key's press is one of an action's chords.
bool key_matches(Setup& state, const MenuEvent& event, std::string_view action) {
    auto input = chord_event(*state.walk_state.keyboard, event);
    input.kind = keys::InputKind::key;
    input.button = 0;
    input.down = true;
    return matches(state, input, action, keys::Gesture::press);
}

/// What the player's layout lets a mouse button do on the whiteboard.
board::WhiteboardButton button_of(Setup& state, const MenuEvent& event) {
    auto input = chord_event(*state.walk_state.keyboard, event);
    input.kind = keys::InputKind::button;
    input.down = true;
    // The key that is held for the whiteboard may be a modifier itself.
    input.modifiers = 0;
    const auto is = [&](std::string_view action, keys::Gesture gesture) {
        input.clicks = gesture == keys::Gesture::double_press ? 2 : 1;
        return matches(state, input, action, gesture);
    };
    const bool doubled = event.kind == MenuEvent::Kind::press && event.double_click;
    return {
        .line = is("whiteboard.line", keys::Gesture::press),
        .move = is("whiteboard.move", keys::Gesture::press),
        .wipe = is("whiteboard.wipe", keys::Gesture::press),
        .dot = is("whiteboard.dot", keys::Gesture::press),
        .text = doubled && is("whiteboard.text", keys::Gesture::double_press),
        .erase = doubled && is("whiteboard.erase", keys::Gesture::double_press)
    };
}

/// The local player's colour, by its number.
uint8_t own_colour(Setup& state) {
    const auto& game = state.game;
    if (game.local_seat >= OA_KINGDOMS_PLAYER_COUNT)
        return 0;
    const auto& player = game.players[game.local_seat];
    const auto* info = player.player_info ? player_info(&state, player.player_info) : nullptr;
    return info != nullptr ? info->colour : uint8_t{0};
}

/// Drops the last character of a UTF-8 text.
void drop_last(std::string& text) {
    constexpr uint8_t kind_bits = 0xc0, continuation = 0x80;
    while (!text.empty()) {
        const auto byte = static_cast<uint8_t>(text.back());
        text.pop_back();
        if ((byte & kind_bits) != continuation)
            return;
    }
}

/// Takes what is typed while a marker's text is open.
bool write_marker(Setup& state, const MenuEvent& event) {
    auto& input = state.whiteboard.input;
    if (event.kind == MenuEvent::Kind::text) {
        if (input.edit_text.size() + event.text.size() <= text_limit)
            input.edit_text += event.text;
        return true;
    }
    if (event.kind != MenuEvent::Kind::key)
        return false;
    constexpr int32_t backspace = 8;
    if (event.key == backspace)
        drop_last(input.edit_text);
    else if (event.key == menu_keys::enter || event.key == menu_keys::escape) {
        const auto text = input.edit_text;
        board::whiteboard_close_editor(state.whiteboard.marks, input, text, own_colour(state));
        *state.report << "Whiteboard text at tick " << state.game.sim_tick << ": " << text << ".\n";
    }
    return true;
}

/// Shows the newest marker another player placed.
void show_newest_marker(Setup& state) {
    const auto& marks = state.whiteboard.marks;
    constexpr int32_t fraction_bits = 16;
    if (marks.received_marker)
        state.camera->centre_on(
            marks.received_x << fraction_bits, marks.received_y << fraction_bits
        );
}

/// Takes the draw key and the jump key.
bool take_key(Setup& state, const MenuEvent& event) {
    auto& held = state.whiteboard.held;
    if (event.kind == MenuEvent::Kind::key_up) {
        if (held == 0 || event.scancode != held)
            return false;
        held = 0;
        return true;
    }
    if (held != 0 && event.scancode == held)
        return true;
    if (event.repeat || dialog_open(state))
        return false;
    if (key_matches(state, event, "whiteboard.jump")) {
        show_newest_marker(state);
        return true;
    }
    if (!key_matches(state, event, "whiteboard.draw"))
        return false;
    held = event.scancode;
    return true;
}

/// Takes the pointer while the draw key is held or a stroke is under way.
bool take_pointer(Setup& state, const MenuEvent& event) {
    auto& input = state.whiteboard.input;
    const bool busy = board::whiteboard_busy(input);
    if (!busy && (state.whiteboard.held == 0 || dialog_open(state)))
        return false;
    MenuEvent placed = event;
    map_scaled_pointer(state, placed.x, placed.y);
    const auto& area = battle_screen_area(state);
    const bool field = state.battle_map->expanded == 0 && placed.x >= area.x1 &&
                       placed.x <= area.x2 && placed.y >= area.y1 && placed.y <= area.y2 &&
                       !on_battle_radar(nullptr, *state.battle_map, placed.x, placed.y);
    if (!busy && !field)
        return false;
    sample_battle_pointer(state, placed.x, placed.y, placed.focused);
    std::array<int32_t, 2> point{};
    {
        const MapPointer mapped(state);
        point = {state.game.view_x + state.game.mouse_x, state.game.view_y + state.game.mouse_y};
    }
    auto& marks = state.whiteboard.marks;
    if (event.kind == MenuEvent::Kind::move) {
        board::whiteboard_follow(marks, input, point[0], point[1], own_colour(state));
        return true;
    }
    const auto button = button_of(state, event);
    if (event.kind == MenuEvent::Kind::press)
        return board::whiteboard_press(marks, input, button, point[0], point[1]);
    return board::whiteboard_release(marks, input, button, point[0], point[1], own_colour(state));
}

} // namespace

bool take_whiteboard_input(Setup& state, const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    if (!state.whiteboard.enabled || !state.camera || !state.battle_map || state.recorded ||
        !state.battle_keys.ready())
        return false;
    if (!event.focused)
        state.whiteboard.held = 0;
    if (state.whiteboard.input.editing && write_marker(state, event))
        return true;
    switch (event.kind) {
    case Kind::key:
    case Kind::key_up:
        return take_key(state, event);
    case Kind::move:
    case Kind::press:
    case Kind::release:
        return take_pointer(state, event);
    default:
        return false;
    }
}

std::vector<uint8_t> take_whiteboard_batch(Setup& state) {
    auto& marks = state.whiteboard.marks;
    if (!state.whiteboard.enabled)
        return {};
    if (state.room)
        return board::whiteboard_take_batch(marks);
    marks.outgoing.clear();
    return {};
}

void take_whiteboard_message(Setup& state, uint8_t seat, std::span<const uint8_t> bytes) {
    if (!state.whiteboard.enabled || seat_muted(state, seat, oa::ui::player_mutes::mute_drawings))
        return;

    struct Sender {
        Setup& state;
        uint8_t seat{};
    } sender{state, seat};

    board::WhiteboardEcho echo{};
    echo.user = &sender;
    echo.marker = [](void* user, uint8_t, const char* text) {
        auto& [battle, from] = *static_cast<Sender*>(user);
        const auto line = board::whiteboard_echo(battle.game.players[from].name, text);
        battle.session.hooks.chat(&battle, line, 0, 0, from);
    };
    (void)board::whiteboard_apply_batch(state.whiteboard.marks, bytes, echo);
}

bool whiteboard_text_open(const Setup& state) {
    return state.whiteboard.enabled && state.whiteboard.input.editing;
}

void draw_whiteboard_marks(Setup& state) {
    if (!state.whiteboard.enabled)
        return;
    const auto colours = player_mark_colours(state);
    const auto own = std::min<std::size_t>(own_colour(state), colours.size() - 1);
    const auto edited = state.whiteboard.input.edit_text + '_';
    const present::view::OrderFrame frame{{}, state.game.view_x, state.game.view_y};
    ui::hud::draw_whiteboard(
        order_mark_view(state),
        frame,
        {state.whiteboard.marks, state.whiteboard.input, colours, colours[own], edited}
    );
}

} // namespace oa::kingdoms::app::match_calls
