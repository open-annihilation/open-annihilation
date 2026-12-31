// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Repeat and Pause of the selected factories (orders.factory-repeat): the two
// buttons over the build pictures, the presses that turn them on and off, and
// what a match keeps of them.

#include "match_setup.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/sim/factory_controls.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::app::match_calls {

namespace {

namespace controls = oa::sim::factory_controls;
namespace gui = formats::gui;

/// The rows a button takes, and the columns round its word.
constexpr int32_t button_height = 13;
constexpr int32_t button_margin = 4;
constexpr int32_t letter_width = 6;
/// Empty rows between the buttons and the build pictures, and columns between the two.
constexpr int32_t button_gap = 2;
/// The colours of a button that is off, on for some of the factories, and on for all.
constexpr uint16_t face_off = 0x2104;
constexpr uint16_t face_some = 0x4a00;
constexpr uint16_t face_on = 0x9b20;
constexpr uint16_t edge = 0x8410;
constexpr uint16_t word_ink = 0xffff;
constexpr std::array<std::string_view, 2> words{"REPEAT", "PAUSE"};

/// How many factories the local player has selected, and how many of them have each control on.
struct Covered {
    std::size_t factories{};
    std::array<std::size_t, 2> lit{};
};

/// Calls a function with the slot of every selected factory of the local player.
template <class Take>
void each_factory(const Setup& state, Take&& take) {
    const auto& seat = state.game.players[state.game.local_seat];
    if (seat.units_begin > seat.units_end || seat.units_end >= state.slots.size())
        return;
    constexpr uint32_t wanted =
        OA_KINGDOMS_UNIT_ALIVE | OA_KINGDOMS_UNIT_STRUCTURE | sim::core::walk::selected_mark;
    for (std::size_t slot = seat.units_begin; slot <= seat.units_end; ++slot) {
        const auto& unit = state.slots[slot];
        if ((unit.flags & (wanted | sim::orders::k_order_held)) == wanted &&
            (state.definitions.at(unit.type_index).trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0)
            take(slot);
    }
}

Covered covered_factories(const Setup& state) {
    Covered found{};
    if (!state.factory_controls.on() || state.recorded)
        return found;
    each_factory(state, [&](std::size_t slot) {
        ++found.factories;
        found.lit[0] += state.factory_controls.repeating(slot) ? 1U : 0U;
        found.lit[1] += state.factory_controls.paused(slot) ? 1U : 0U;
    });
    return found;
}

void fill(present::surface::Frame& frame, const gui::Widget& box, uint16_t face) {
    const int32_t right = std::min<int32_t>(box.x + box.width, frame.width());
    const int32_t bottom = std::min<int32_t>(box.y + box.height, frame.height());
    for (int32_t y = std::max(box.y, 0); y < bottom; ++y)
        for (int32_t x = std::max(box.x, 0); x < right; ++x) {
            const bool rim = x == box.x || y == box.y || x == box.x + box.width - 1 ||
                             y == box.y + box.height - 1;
            frame.pixels()
                [static_cast<std::size_t>(y) * static_cast<std::size_t>(frame.stride()) +
                 static_cast<std::size_t>(x)] = rim ? edge : face;
        }
}

} // namespace

void start_rule_state(Setup& state) {
    if (!state.mod_rules.orders.factory_repeat.enabled || state.factory_controls.on())
        return;
    if (!state.factory_controls.start(state.slots.size(), state.rule_state))
        records::not_implemented("the match's rule state");
}

bool press_factory_control(Setup& state, FactoryControl control) {
    const auto found = covered_factories(state);
    if (found.factories == 0)
        return false;
    const auto which = static_cast<std::size_t>(control);
    const bool on = controls::press_turns_on(found.factories, found.lit[which]);
    each_factory(state, [&](std::size_t slot) {
        if (control == FactoryControl::repeat)
            state.factory_controls.set_repeating(slot, on);
        else
            state.factory_controls.set_paused(slot, on);
    });
    *state.report << (control == FactoryControl::repeat ? "Repeat " : "Pause ")
                  << (on ? "on" : "off") << " for " << found.factories << " at tick "
                  << state.game.sim_tick << ".\n";
    return true;
}

void draw_factory_controls(Setup& state, const gui::Widget& root, present::surface::Frame& frame) {
    state.factory_buttons = {};
    const auto found = covered_factories(state);
    if (found.factories == 0)
        return;
    const gui::Widget* first = nullptr;
    for (const auto& panel : root.children) {
        if (!panel.enabled || !same_name(panel.name.text, "BuildMenu"))
            continue;
        for (const auto& button : panel.children)
            if (button.width > 0 && (first == nullptr || button.y < first->y ||
                                     (button.y == first->y && button.x < first->x)))
                first = &button;
    }
    if (first == nullptr)
        return;
    int32_t x = first->x;
    for (std::size_t which = 0; which < words.size(); ++which) {
        auto& box = state.factory_buttons[which];
        box.x = x;
        box.y = first->y - button_height - button_gap;
        box.width = static_cast<int32_t>(words[which].size()) * letter_width + 2 * button_margin;
        box.height = button_height;
        x += box.width + button_gap;
        const auto lit = found.lit[which];
        fill(frame, box, lit == 0 ? face_off : lit < found.factories ? face_some : face_on);
        draw_small_text(frame, box.x + button_margin, box.y + 3, words[which], word_ink);
    }
}

bool factory_control_pointer(Setup& state, const MenuEvent& event) {
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::press && event.kind != Kind::release)
        return false;
    for (std::size_t which = 0; which < state.factory_buttons.size(); ++which) {
        const auto& box = state.factory_buttons[which];
        if (event.x < box.x || event.x >= box.x + box.width || event.y < box.y ||
            event.y >= box.y + box.height)
            continue;
        if (event.kind == Kind::press && !event.right)
            (void)press_factory_control(state, static_cast<FactoryControl>(which));
        return true;
    }
    return false;
}

} // namespace oa::kingdoms::app::match_calls
