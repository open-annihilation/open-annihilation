// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How Brain Lab's inspector reads a Kingdoms unit: its record's fields, its
// caster's mana and veteran level, its order queue, its route, its weapons,
// and its script's threads and pieces. Nothing here writes the match.

#include "runtime.hpp"
#include "runtime_brain_lab_host.hpp"

#include "oa/base/text.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/cob.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/combat/trails.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/sim/script_vm.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

namespace {

using oa::app::BrainLabMarked;
using oa::app::BrainLabOrder;
using oa::app::BrainLabPiece;
using oa::app::BrainLabThread;
using oa::app::BrainLabThreadState;
using oa::app::BrainLabUnit;
using oa::app::BrainLabWeapon;
using oa::data::languages::interface_text;

/// The most orders of a queue the inspector shows.
constexpr std::size_t most_orders = 32;
/// The most points of a route a navigator holds.
constexpr int32_t most_points = 64;
/// 16.16 fraction bits.
constexpr int32_t fraction_bits = 16;
/// Unit::activity while a unit is paralysed.
constexpr uint8_t activity_paralysed = 0x10;
/// The lowest bit of a piece's flags: the script shows it.
constexpr uint16_t piece_shown = 1;
/// The orders whose count names the type to build.
constexpr std::array<std::string_view, 3> build_orders{
    "MobileBuild", "VTOL_MobileBuild", "BuildingBuild"
};

/// A state flag the inspector names, with its bit.
struct NamedFlag {
    uint32_t bit{};          ///< its bit in KingdomsUnit::flags
    std::string_view word{}; ///< its word, in English
};

/// The bits of a unit's flags the inspector names, in the order it shows them.
constexpr std::array<NamedFlag, 6> unit_flags{{
    {OA_KINGDOMS_UNIT_ALIVE, "live"},
    {OA_KINGDOMS_UNIT_DYING, "dying"},
    {OA_KINGDOMS_UNIT_STRUCTURE, "structure"},
    {OA_KINGDOMS_UNIT_ARMED, "armed"},
    {OA_KINGDOMS_UNIT_AIRBASE, "air base"},
    {OA_KINGDOMS_UNIT_CLOAKED, "cloaked"},
}};

/// Copies a fixed character field, stopping at the first NUL.
///
/// @param bytes the field
template <std::size_t size>
std::string field_text(const char (&bytes)[size]) {
    return {bytes, strnlen(bytes, size)};
}

/// Returns the match on screen, or null without one.
///
/// @param context the host
Setup* shown_match(void* context) {
    auto& host = *static_cast<BrainLabHost*>(context);
    return lab_battle_loaded(host.runtime) ? host.runtime.battle->state.get() : nullptr;
}

/// Returns the live unit in a slot, or null.
///
/// @param state the match
/// @param slot the slot
const KingdomsUnit* unit_in(const Setup& state, uint16_t slot) {
    if (slot == 0 || slot >= state.slots.size())
        return nullptr;
    const auto& unit = state.slots[slot];
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 ? &unit : nullptr;
}

/// Returns a type's unit name by its index; empty for no such type.
///
/// @param state the match
/// @param type the index
std::string type_name(const Setup& state, std::size_t type) {
    return type < state.definitions.size() ? field_text(state.definitions[type].unitname)
                                           : std::string{};
}

/// Writes an amount without a fraction, as the panels write mana.
///
/// @param amount the amount
std::string whole(float amount) {
    return std::isfinite(amount) ? std::to_string(std::lround(amount)) : std::string("0");
}

/// Writes a strength as a multiple of the type's own, such as `1.25`.
///
/// @param strength the multiple
std::string multiple(float strength) {
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), "%.2f", static_cast<double>(strength));
    return text.data();
}

/// Tells whether a unit's type is the one a side names, by either of its names.
///
/// @param type the type
/// @param named the side's word
bool type_is(const KingdomsUnitDef& type, const std::string& named) {
    return !named.empty() && (oa::base::text::iequals(field_text(type.unitname), named) ||
                              oa::base::text::iequals(field_text(type.name), named));
}

/// Tells whether a type's own words call it a dragon: no record of the type does.
///
/// @param words its name or its description
bool names_dragon(std::string words) {
    std::ranges::transform(words, words.begin(), [](unsigned char letter) {
        return static_cast<char>(std::tolower(letter));
    });
    return words.find("dragon") != std::string::npos;
}

/// Adds what only this game tells of a unit: what it is among its side's
/// units, its own mana, its experience, its chosen weapon and what holds it.
///
/// @param state the match
/// @param unit the unit
/// @param type its type
/// @param[in,out] read the reading
void add_facts(
    Setup& state, const KingdomsUnit& unit, const KingdomsUnitDef& type, BrainLabUnit& read
) {
    const auto fact = [&](std::string_view label, std::string value) {
        read.facts.push_back({std::string(interface_text(label)), std::move(value)});
    };
    const auto mark = [&](std::string_view word) { read.flags.emplace_back(interface_text(word)); };

    const auto sides = std::span(state.game.sides);
    const bool commander = (type.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0 ||
                           std::ranges::any_of(sides, [&](const KingdomsSide& side) {
                               return type_is(type, field_text(side.commander));
                           });
    const bool god = std::ranges::any_of(sides, [&](const KingdomsSide& side) {
        return type_is(type, field_text(side.god));
    });
    if (commander)
        mark("monarch");
    if (god)
        mark("god");
    else if (names_dragon(field_text(type.name)) || names_dragon(field_text(type.description)))
        mark("dragon");

    if (unit.mana_max > 0)
        fact("Mana", whole(unit.mana_current) + " / " + whole(unit.mana_max));
    if ((type.special_flags & OA_KINGDOMS_SPECIAL_NO_VETERAN) == 0 && type.experience != 0) {
        const int32_t level =
            sim::health::veteran_level(unit, type, state.walk_state.veteran_limit);
        fact("Veteran level", std::to_string(std::max(level, 0)));
        fact("Experience", std::to_string(unit.experience));
    }
    if (unit.kill_count != 0)
        fact("Kills", std::to_string(unit.kill_count));
    if (unit.attack_scale != 1.0F)
        fact("Attack", multiple(unit.attack_scale));
    if (unit.armor_scale != 1.0F)
        fact("Armour", multiple(unit.armor_scale));
    if ((type.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0) {
        const uint32_t chosen = sim::combat::sim_selected_spell(unit, type);
        if (chosen < std::size(unit.weapons)) {
            const oa_ref32 weapon = unit.weapons[chosen].weapon;
            if (weapon != 0 && weapon < state.weapons.size())
                fact("Weapon chosen", field_text(state.weapons[weapon].name));
        }
    }
    if ((unit.activity & activity_paralysed) != 0)
        mark("paralysed");
    if (unit.script_machine != 0) {
        const auto& model = sim::script::model_object(state.scripts, unit.script_machine);
        if (model.is_stone != 0)
            mark("turned to stone");
        if (model.is_frozen != 0)
            mark("frozen");
    }
    if ((type.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0)
        mark("cannot be turned to stone");
    if ((type.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0)
        mark("cannot be frozen");
    if (const auto taken = state.taken_units.find(unit.slot_index);
        taken != state.taken_units.end())
        fact(
            "Mind-controlled",
            oa::app::brain_lab_word(
                "taken from seat {number}", {{"number", std::to_string(taken->second + 1)}}
            )
        );
    if (unit.carrier != 0)
        mark("carried");
}

/// Reads one of a unit's two queues, head first.
///
/// @param state the match
/// @param head the queue's first slot
/// @param[out] truncated the queue is longer than the reading
/// @return its orders
std::vector<BrainLabOrder> read_queue(Setup& state, oa_ref32 head, bool& truncated) {
    std::vector<BrainLabOrder> orders;
    truncated = false;
    for (oa_ref32 slot = head; slot != 0;) {
        const auto* order = sim::orders::order_from_slot(state.order_queue, slot);
        if (order == nullptr)
            break;
        if (orders.size() == most_orders) {
            truncated = true;
            break;
        }
        BrainLabOrder shown;
        if (order->kind < state.labels.labels.size())
            shown.kind = state.labels.labels[order->kind].name;
        if (std::ranges::any_of(build_orders, [&](std::string_view name) {
                return oa::base::text::iequals(name, shown.kind);
            })) {
            shown.build = type_name(state, static_cast<std::size_t>(std::max(order->count, 0)));
            shown.remaining = order->extra;
        }
        if (order->target != 0)
            if (const auto* target = state.pieces.hooks.unit_for_ref(&state, order->target))
                shown.target = target->slot_index;
        shown.x = order->pos_x >> fraction_bits;
        shown.z = order->pos_z >> fraction_bits;
        orders.push_back(std::move(shown));
        slot = order->next;
    }
    return orders;
}

/// Reads the route a unit's navigator holds.
///
/// @param state the match
/// @param unit the unit
/// @param[in,out] read the reading
void read_route(const Setup& state, const KingdomsUnit& unit, BrainLabUnit& read) {
    if (unit.motion == 0 || unit.motion > state.motions.size())
        return;
    read.moves = true;
    const auto link = state.motions[unit.motion - 1].navigator;
    if (link == 0 || link > state.paths.size())
        return;
    const auto& path = state.paths[link - 1];
    if (path.kind != sim::movement::navigator_kind_waypoint_path)
        return;
    const int32_t count = std::clamp(path.point_count, 0, most_points);
    if (count == 0) {
        read.searching = path.goal != 0;
        return;
    }
    std::vector<int32_t> points(static_cast<std::size_t>(count) * 3);
    sim::movement::path_expand_waypoints(path, points.data(), count);
    for (std::size_t at = 0; at < points.size(); at += 3)
        read.path.push_back({points[at] >> fraction_bits, points[at + 2] >> fraction_bits});
}

/// Reads a unit's weapon slots.
///
/// @param state the match
/// @param unit the unit
/// @param[in,out] read the reading
void read_weapons(const Setup& state, const KingdomsUnit& unit, BrainLabUnit& read) {
    for (std::size_t slot = 0; slot < read.weapons.size(); ++slot) {
        const auto& held = unit.weapons[slot];
        if (held.weapon == 0 || held.weapon >= state.weapons.size())
            continue;
        const auto& weapon = state.weapons[held.weapon];
        BrainLabWeapon& shown = read.weapons[slot];
        shown.name = field_text(weapon.name);
        shown.reload = held.switch_reload;
        shown.reload_time = weapon.reload_time;
        const auto target = sim::combat::read_target(held);
        if (target.marker_or_z == sim::combat::unit_target) {
            shown.target_unit = static_cast<uint16_t>(target.unit_or_x);
        } else {
            shown.ground = true;
            shown.ground_x = target.unit_or_x;
            shown.ground_z = target.marker_or_z;
        }
    }
}

/// Returns the script whose code holds a place: the one whose first word is
/// the last at or before it.
///
/// @param program the unit's program
/// @param place the word a thread is at
/// @return the script's name; `?` when no script starts at or before it
std::string script_at(const oa::formats::cob::CobProgram& program, uint32_t place) {
    const oa::formats::cob::Script* holder = nullptr;
    for (const auto& script : program.scripts)
        if (script.entry_word <= place &&
            (holder == nullptr || script.entry_word > holder->entry_word))
            holder = &script;
    return holder != nullptr ? holder->name : std::string("?");
}

/// Reads the threads and the pieces of a unit's script.
///
/// @param state the match
/// @param unit the unit
/// @param type its type
/// @param[in,out] read the reading
void read_script(
    Setup& state, const KingdomsUnit& unit, const KingdomsUnitDef& type, BrainLabUnit& read
) {
    using oa::sim::script_vm::ContextState;
    const auto& scripts = state.scripts;
    if (type.script == 0 || type.script > scripts.images.size() ||
        unit.slot_index >= scripts.slots.size() || !scripts.slots[unit.slot_index].owner)
        return;
    const auto& program = scripts.images[type.script - 1];
    const auto& machine = scripts.slots[unit.slot_index].owner->machine;
    read.scripted = true;
    const auto piece_name = [&](uint32_t piece) {
        return piece < program.piece_names.size() ? program.piece_names[piece]
                                                  : std::to_string(piece);
    };
    for (std::size_t index = 0; index < oa::sim::script_vm::context_count; ++index) {
        const auto held = machine.context(index);
        BrainLabThread thread;
        switch (held.state) {
        case ContextState::stopped:
            continue;
        case ContextState::active:
            thread.state = BrainLabThreadState::running;
            break;
        case ContextState::sleeping:
            thread.state = BrainLabThreadState::sleeping;
            thread.sleep = held.sleep_remaining;
            break;
        case ContextState::waiting_for_turn:
            thread.state = BrainLabThreadState::turning;
            break;
        case ContextState::waiting_for_move:
            thread.state = BrainLabThreadState::moving;
            break;
        case ContextState::waiting_for_child:
            thread.state = BrainLabThreadState::calling;
            break;
        }
        thread.script = script_at(program, held.pc);
        if (thread.state == BrainLabThreadState::turning ||
            thread.state == BrainLabThreadState::moving) {
            thread.piece = piece_name(held.wait_piece);
            thread.axis = static_cast<uint8_t>(held.wait_axis);
        }
        read.threads.push_back(std::move(thread));
    }
    if (unit.script_machine == 0)
        return;
    const auto pieces = match_calls::match_model(&state, unit.script_machine).table().pieces;
    for (std::size_t index = 0; index < std::min(pieces.size(), program.piece_names.size());
         ++index) {
        const auto& held = pieces[index];
        BrainLabPiece shown;
        shown.name = piece_name(static_cast<uint32_t>(index));
        shown.offset = {held.offset.x, held.offset.y, held.offset.z};
        shown.turn = {
            static_cast<uint16_t>(held.pitch),
            static_cast<uint16_t>(held.heading),
            static_cast<uint16_t>(held.bank)
        };
        shown.hidden = (held.flags & piece_shown) == 0;
        read.pieces.push_back(std::move(shown));
    }
}

/// Reads a unit for the inspector (BrainLabHooks::read_unit).
///
/// @param context the host
/// @param slot the unit's slot
/// @param type_index the type it must have; 0 for any
/// @param[out] read the reading
/// @return false when its slot holds no such unit
bool read_unit(void* context, uint16_t slot, uint16_t type_index, BrainLabUnit& read) {
    auto* state = shown_match(context);
    const auto* unit = state != nullptr ? unit_in(*state, slot) : nullptr;
    if (unit == nullptr || (type_index != 0 && unit->def != type_index) ||
        unit->def >= state->definitions.size())
        return false;
    const auto& type = state->definitions[unit->def];
    read.id = slot;
    read.tick = state->game.sim_tick;
    read.type_index = static_cast<uint16_t>(unit->def);
    read.type = field_text(type.unitname);
    read.name = field_text(type.name);
    if (read.name.empty())
        read.name = field_text(type.description);
    read.owner = unit->seat_byte;
    read.health = unit->health;
    read.max_health = static_cast<int32_t>(type.max_damage);
    if (std::isfinite(unit->build_remaining))
        read.built = static_cast<int32_t>(
            std::clamp(std::lround((1.0F - unit->build_remaining) * 100.0F), 0L, 100L)
        );
    read.position = {
        unit->pos_x >> fraction_bits, unit->pos_y >> fraction_bits, unit->pos_z >> fraction_bits
    };
    read.heading = unit->heading;
    for (const auto& flag : unit_flags)
        if ((unit->flags & flag.bit) != 0)
            read.flags.emplace_back(interface_text(flag.word));
    constexpr uint32_t move_shift = 16;
    constexpr uint32_t fire_shift = 18;
    read.move_stance =
        static_cast<uint8_t>((unit->flags & OA_KINGDOMS_UNIT_MOVE_ORDER) >> move_shift);
    read.fire_stance =
        static_cast<uint8_t>((unit->flags & OA_KINGDOMS_UNIT_FIRE_ORDER) >> fire_shift);
    add_facts(*state, *unit, type, read);
    read.orders.primary = read_queue(*state, unit->node_list, read.orders.primary_truncated);
    read.orders.secondary =
        read_queue(*state, unit->flagged_node_list, read.orders.secondary_truncated);
    read_route(*state, *unit, read);
    read_weapons(*state, *unit, read);
    read_script(*state, *unit, type, read);
    return true;
}

/// What a frame's drawing collects: the desk asks where points of the ground
/// show, draws between them in pixels, and each line and text is put back on
/// the points it came from, so that a turned view places them itself.
struct Painter {
    /// A point of the ground and the pixel it was given.
    struct Placed {
        oa::app::BrainLabScreenPoint shown{}; ///< the pixel
        sim::map::CellPoint at{};             ///< the point
    };

    Setup& state;                                   ///< the match
    present::view::OrderFrame frame;                ///< the view's corner
    std::vector<Placed> placed{};                   ///< every point placed, in order
    std::vector<match_calls::OverlayLine> lines{};  ///< the lines so far
    std::vector<match_calls::OverlayLabel> texts{}; ///< the texts so far

    /// Places a point of the ground.
    ///
    /// @param x 16.16 world units from the west
    /// @param z 16.16 world units from the north
    /// @return its pixel
    oa::app::BrainLabScreenPoint place(int32_t x, int32_t z) {
        const int32_t ground =
            std::max(sim::map::map_ground_height(state.game, state.battle.plots, {x, 0, z}), 0);
        const sim::map::CellPoint at{x, ground << fraction_bits, z};
        const auto shown = present::view::project_order_point(at, frame);
        placed.push_back({{shown.x, shown.y}, at});
        return placed.back().shown;
    }

    /// Finds the last point placed at a pixel.
    ///
    /// @param shown the pixel
    /// @return the point, or null
    [[nodiscard]] const Placed* at(oa::app::BrainLabScreenPoint shown) const {
        for (const auto& point : std::ranges::reverse_view(placed))
            if (point.shown.x == shown.x && point.shown.y == shown.y)
                return &point;
        return nullptr;
    }
};

} // namespace

void draw_brain_lab(void* context, Setup& state) {
    const auto& host = *static_cast<BrainLabHost*>(context);
    const auto& desk = host.desk;
    Painter painter{state, {{}, state.game.view_x, state.game.view_y}};
    if (const auto* unit = unit_in(state, desk.inspected()); unit != nullptr) {
        constexpr int32_t sides = 24;
        constexpr int32_t half_cell = 8;
        constexpr int32_t margin = 4;
        constexpr uint32_t ring_colour = 0xff40ff40;
        const double radius =
            (std::max(unit->footprint_x, unit->footprint_z) * half_cell + margin) * 65536.0;
        sim::map::CellPoint before{};
        for (int32_t side = 0; side <= sides; ++side) {
            const double turn = 2.0 * std::numbers::pi * side / sides;
            const sim::map::CellPoint next{
                unit->pos_x + static_cast<int32_t>(std::lround(std::sin(turn) * radius)),
                unit->pos_y,
                unit->pos_z + static_cast<int32_t>(std::lround(std::cos(turn) * radius))
            };
            if (side > 0)
                painter.lines.push_back({before, next, ring_colour});
            before = next;
        }
    }
    oa::app::BrainLabCanvas canvas;
    canvas.context = &painter;
    canvas.place = [](void* owner, int32_t x, int32_t z) {
        return static_cast<Painter*>(owner)->place(x, z);
    };
    canvas.line = [](void* owner,
                     oa::app::BrainLabScreenPoint from,
                     oa::app::BrainLabScreenPoint to,
                     const std::array<uint8_t, 3>& colour) {
        auto& paint = *static_cast<Painter*>(owner);
        const auto* first = paint.at(from);
        const auto* last = paint.at(to);
        if (first == nullptr || last == nullptr)
            return;
        constexpr uint32_t opaque = 0xff000000;
        paint.lines.push_back(
            {first->at,
             last->at,
             opaque | (uint32_t{colour[0]} << 16) | (uint32_t{colour[1]} << 8) | colour[2]}
        );
    };
    canvas.measure = [](void* owner, std::string_view text) {
        return match_calls::overlay_text_size(
            static_cast<Painter*>(owner)->state, std::string(text)
        );
    };
    // The battle's font has its own colours, so a text does not take the shape's.
    canvas.text = [](void* owner,
                     int32_t left,
                     int32_t top,
                     std::string_view text,
                     const std::array<uint8_t, 3>& /*colour*/) {
        auto& paint = *static_cast<Painter*>(owner);
        const auto size = match_calls::overlay_text_size(paint.state, std::string(text));
        const int32_t middle = left + size[0] / 2;
        constexpr int32_t gap = 2;
        const auto* point = paint.at({middle, top + size[1] / 2});
        if (point == nullptr)
            point = paint.at({middle, top + size[1] + gap});
        if (point != nullptr)
            paint.texts.push_back(
                {point->at, left - point->shown.x, top - point->shown.y, std::string(text)}
            );
    };
    desk.draw(canvas);
    if (!painter.lines.empty() || !painter.texts.empty())
        match_calls::draw_overlay(state, painter.lines, painter.texts);
}

void bind_brain_lab_units(oa::app::BrainLabHooks& hooks) {
    hooks.unit_there = [](void* context, uint16_t slot) {
        const auto* state = shown_match(context);
        return state != nullptr && unit_in(*state, slot) != nullptr;
    };
    hooks.read_unit = read_unit;
    hooks.unit_type = [](void* context, uint16_t slot) {
        const auto* state = shown_match(context);
        const auto* unit = state != nullptr ? unit_in(*state, slot) : nullptr;
        return unit != nullptr ? type_name(*state, unit->def) : std::string{};
    };
    hooks.type_name = [](void* context, uint16_t type) {
        const auto* state = shown_match(context);
        return state != nullptr ? type_name(*state, type) : std::string{};
    };
    // This game's unit handles have no generations: a slot names its unit.
    hooks.marked = [](void* context, uint16_t slot, uint32_t generation, BrainLabMarked& marked) {
        const auto* state = shown_match(context);
        const auto* unit = state != nullptr && generation == 0 ? unit_in(*state, slot) : nullptr;
        if (unit == nullptr)
            return false;
        constexpr int32_t half_cell = 8;
        marked = {
            unit->pos_x >> fraction_bits,
            unit->pos_z >> fraction_bits,
            std::max(unit->footprint_x, unit->footprint_z) * half_cell
        };
        return true;
    };
}

} // namespace oa::kingdoms::app
