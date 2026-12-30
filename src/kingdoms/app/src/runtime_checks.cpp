// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bounded runs' scripted orders and reports: moving, building and attacking
// by slot, the network starts, the castle picture and stepping the match.

#include "match_setup.hpp"

#include "input_script.hpp"
#include "runtime_calls.hpp"

#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <ostream>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Digests of the software frame after the pumps that first pass two ticks.
void note_castle_picture(Setup& state) {
    if (!state.castle_check || !state.software)
        return;
    constexpr uint32_t marks[] = {80, 360};
    const auto& frame = state.software->frame;
    if (frame.pixel_count() <= 0 || frame.pixels() == nullptr)
        return;
    const auto bytes = std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(frame.pixels()),
        static_cast<std::size_t>(frame.pixel_count()) * sizeof(uint16_t)
    );
    for (std::size_t i = 0; i < 2; ++i) {
        if (state.castle_picture_tick[i] != 0 || state.sampled < marks[i])
            continue;
        sha::Hasher hash;
        sha::update(hash, bytes);
        state.castle_picture_hex[i] = sha::to_hex(sha::finish(hash));
        state.castle_picture_tick[i] = static_cast<uint32_t>(state.sampled);
    }
}

/// Finds the seat's first living unit that `wanted` accepts, or zero.
template <class Wanted>
uint32_t find_live_slot(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, Wanted wanted
) noexcept {
    if (!seat.occupied || !seat.units_begin || seat.units_begin > seat.units_end ||
        seat.units_end >= slots.size())
        return 0;
    for (size_t i = seat.units_begin; i <= seat.units_end; ++i) {
        const auto& unit = slots[i];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.slot_index == i &&
            unit.seat_byte == seat.index && unit.health > 0 && wanted(unit))
            return unit.slot_index;
    }
    return 0;
}

} // namespace

namespace match_calls {

uint32_t live_type_slot(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept {
    if (!type)
        return 0;
    return find_live_slot(seat, slots, [type](const KingdomsUnit& unit) {
        return unit.type_index == type;
    });
}

uint32_t first_live_slot(const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots) noexcept {
    return find_live_slot(seat, slots, [](const KingdomsUnit&) { return true; });
}

bool issue_ground_order(
    Setup& state,
    uint32_t slot,
    sim::orders::OrderPoint destination,
    std::ostream& out,
    const std::string& build,
    const char* unit_order,
    uint8_t command,
    KingdomsUnit* target
) {
    namespace orders = sim::orders;
    constexpr int32_t world_pixel = 1 << 16;
    if (destination.x < 0 || destination.z < 0 ||
        destination.x / world_pixel >= state.game.map_pixels_x ||
        destination.z / world_pixel >= state.game.map_pixels_y)
        return false;
    if (slot == 0 || slot >= state.slots.size())
        return false;
    auto& unit = state.slots[slot];
    constexpr uint32_t selectable = 0x20u;
    if (unit.seat_byte != state.game.local_seat || unit.slot_index != slot || unit.health <= 0 ||
        !(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & orders::k_order_held) ||
        (state.chapter && !(unit.flags & selectable)))
        return false;
    if (unit_order) {
        const auto kind = state.labels.find(unit_order);
        if (!kind || unit.build_remaining != 0)
            return false;
        orders::order_issue_built(
            kind, 0, unit, nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, state.order_queue
        );
        out << unit_order << " slot " << unit.slot_index << '\n';
        if (state.ordered_unit == &unit)
            state.ordered_unit = nullptr;
        return true;
    }
    const auto height = sim::map::map_ground_height(state.game, state.env.plots, destination);
    if (height < 0)
        return false;
    destination.y = height * world_pixel;
    uint16_t product = 0;
    if (!build.empty()) {
        product = mission_type(&state, build.c_str());
        const auto* def = unit_definition(&state, unit);
        if (!product || !def ||
            !orders::build_list_has_type(*def, build_ids(&state, *def), product))
            return false;
        if (!unit.motion) {
            const auto factory = state.labels.find("BuildingBuild");
            if (!factory || unit.build_remaining != 0)
                return false;
            orders::sim_adjust_piece_count(unit, factory, product, 1, state.pieces);
            out << "BUILD " << build << " slot " << unit.slot_index << " BuildingBuild\n";
            return true;
        }
    }
    constexpr int32_t mobile_build = 14;
    const uint8_t kind = choose_match_script(
        &state, product ? mobile_build : command, unit, target, target ? nullptr : &destination, 0
    );
    if (!kind)
        return false;
    const int32_t position[] = {destination.x, destination.y, destination.z};
    orders::order_issue_built(
        kind,
        0,
        unit,
        target,
        target ? nullptr : position,
        product,
        product ? 1 : 0,
        0,
        0,
        nullptr,
        nullptr,
        state.order_queue
    );
    state.ordered_unit = !product && command == orders::k_move_command ? &unit : nullptr;
    state.arrived.reset();
    if (product)
        out << "BUILD " << build;
    else if (command == attack_mode)
        out << "ATTACK";
    else if (command == unload_mode)
        out << "UNLOAD";
    else if (command == reclaim_mode)
        out << "CLEAR";
    else if (command == guard_mode)
        out << "GUARD";
    else
        out << "MOVE";
    out << " slot " << unit.slot_index << " " << state.labels.labels.at(kind).name;
    if (target)
        out << " target slot " << target->slot_index << '\n';
    else
        out << " target XYZ " << position[0] << ',' << position[1] << ',' << position[2] << '\n';
    return true;
}

namespace {

/// Gives a local unit the order to clear every feature between two cells.
bool issue_area_order(
    Setup& state, uint32_t slot, sim::map::CellPoint from, sim::map::CellPoint to, std::ostream& out
) {
    constexpr int32_t world_pixel = 1 << 16;
    auto& unit = state.slots[slot];
    const auto from_height = sim::map::map_ground_height(state.game, state.env.plots, from);
    const auto to_height = sim::map::map_ground_height(state.game, state.env.plots, to);
    if (unit.seat_byte != state.game.local_seat || from_height < 0 || to_height < 0)
        return false;
    from.y = from_height * world_pixel;
    to.y = to_height * world_pixel;
    const auto kind = choose_match_script(&state, reclaim_mode, unit, nullptr, nullptr, 0);
    if (!kind)
        return false;
    constexpr int32_t with_area = 1;
    issue_match_order(&state, kind, 0, unit, nullptr, nullptr, 0, 0, 0, with_area, &from, &to);
    out << "CLEAR slot " << unit.slot_index << " " << state.labels.labels.at(kind).name << " from "
        << from.x << ',' << from.z << " to " << to.x << ',' << to.z << '\n';
    return true;
}

} // namespace

bool issue_replay_move(Setup& state, uint32_t slot, std::ostream& out) {
    namespace orders = sim::orders;
    constexpr int32_t world_pixel = 1 << 16;
    orders::OrderPoint destination{};
    if (state.chapter) {
        const auto& seat = state.game.players[state.game.local_seat];
        const auto& goals_list = state.objectives;
        for (int32_t i = 0; i < goals_list.victory_count; ++i) {
            const auto& goal = goals_list.victory[static_cast<size_t>(i)];
            if (goal.kind != goals::Kind::move_unit_to_radius)
                continue;
            slot = live_type_slot(seat, state.slots, mission_type(&state, goal.type_name));
            if (slot) {
                destination = goal.point;
                break;
            }
        }
    } else {
        if (!slot)
            return false;
        const auto& commander = state.slots.at(slot);
        const int32_t offset =
            (commander.pos_x / world_pixel < state.game.map_pixels_x / 2 ? 64 : -64) * world_pixel;
        const int64_t x = static_cast<int64_t>(commander.pos_x) + offset;
        if (x < 0 || x > std::numeric_limits<int32_t>::max())
            return false;
        destination = {static_cast<int32_t>(x), commander.pos_y, commander.pos_z};
    }
    return issue_ground_order(state, slot, destination, out);
}

std::string give_scripted_order(Setup& state, const MatchMove& move, std::ostream& out) {
    out << "Order after tick " << move.tick << ": ";
    if (move.light) {
        if (light_feature(state, move.x, move.z, out))
            return {};
        return "Could not light a feature at cell " + std::to_string(move.x) + "," +
               std::to_string(move.z) + " after tick " + std::to_string(move.tick) + ".";
    }
    // A player cannot order a unit that has died, nor attack one.
    const auto gone = [&state](uint32_t slot) {
        return slot >= state.slots.size() || !(state.slots[slot].flags & OA_KINGDOMS_UNIT_ALIVE) ||
               state.slots[slot].health <= 0;
    };
    if (gone(move.slot) || (move.target && gone(move.target))) {
        out << "slot " << (gone(move.slot) ? move.slot : move.target) << " is gone\n";
        return {};
    }
    bool issued = false;
    if (move.target) {
        auto& target = state.slots[move.target];
        issued = target.slot_index == move.target && issue_ground_order(
                                                         state,
                                                         move.slot,
                                                         {target.pos_x, target.pos_y, target.pos_z},
                                                         out,
                                                         {},
                                                         nullptr,
                                                         move.guard ? guard_mode : attack_mode,
                                                         &target
                                                     );
    } else if (move.area) {
        constexpr int32_t cell = scale * (1 << 16);
        issued = issue_area_order(
            state,
            move.slot,
            {move.x * cell, 0, move.z * cell},
            {move.to_x * cell, 0, move.to_z * cell},
            out
        );
    } else {
        constexpr int32_t cell = scale * (1 << 16);
        const char* unit_order = move.self_destruct ? "SelfDestruct"
                                 : move.activate    ? "Activate"
                                 : move.cloak       ? "Cloak_On"
                                                    : nullptr;
        issued = issue_ground_order(
            state,
            move.slot,
            {move.x * cell, 0, move.z * cell},
            out,
            move.build,
            unit_order,
            move.unload   ? unload_mode
            : move.clear  ? reclaim_mode
            : move.strike ? attack_mode
                          : sim::orders::k_move_command
        );
    }
    if (issued)
        return {};
    return std::string(
               move.self_destruct   ? "Could not self-destruct local slot "
               : move.activate      ? "Could not activate local slot "
               : move.cloak         ? "Could not cloak local slot "
               : move.guard         ? "Could not guard with local slot "
               : move.target        ? "Could not attack with local slot "
               : move.clear         ? "Could not clear with local slot "
               : move.strike        ? "Could not attack the ground with local slot "
               : move.unload        ? "Could not unload local slot "
               : move.build.empty() ? "Could not move local slot "
                                    : "Could not build with local slot "
           ) +
           std::to_string(move.slot) + " after tick " + std::to_string(move.tick) + ".";
}

bool issue_network_attack(Setup& state, uint32_t slot, std::ostream& out) {
    const auto& game = state.game;
    const auto& own = game.players[game.local_seat];
    const KingdomsPlayer* next = nullptr;
    const KingdomsPlayer* lowest = nullptr;
    for (const auto& seat : game.players) {
        if (!seat.occupied || &seat == &own || seat.index >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        if (!lowest || seat.directplay_id < lowest->directplay_id)
            lowest = &seat;
        if (seat.directplay_id > own.directplay_id &&
            (!next || seat.directplay_id < next->directplay_id))
            next = &seat;
    }
    if (!next)
        next = lowest;
    if (!next || !next->units_begin || next->units_begin > next->units_end ||
        next->units_end >= state.slots.size())
        return false;
    const auto& script = state.load.script_hooks.owner;
    const auto* info = script.player_info(script.context, *next);
    if (!info || info->side >= game.side_count)
        return false;
    const auto type = script.type_id(script.context, game.sides[info->side].commander);
    // A remote unit's health comes from its owner's state stream, so only
    // the unit's presence is checked here.
    for (uint32_t i = next->units_begin; i <= next->units_end; ++i) {
        auto& target = state.slots[i];
        if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) && !(target.flags & OA_KINGDOMS_UNIT_DYING) &&
            target.slot_index == i && target.seat_byte == next->index && target.type_index == type)
            return issue_ground_order(
                state,
                slot,
                {target.pos_x, target.pos_y, target.pos_z},
                out,
                {},
                nullptr,
                attack_mode,
                &target
            );
    }
    return false;
}

std::string
report_network_starts(Setup& setup, std::span<const NetworkSeat> seats, std::ostream& out) {
    constexpr int32_t fixed_scale = 65536;
    for (const auto& row : seats) {
        const auto& player = setup.game.players[row.index];
        // One who left while the match loaded has no start.
        if (!player.occupied)
            continue;
        const int32_t number = player.roster_flag;
        sim::map::CellPoint point{};
        if (!scenario::sim_marker_point(setup.markers, point, number))
            return "Missing or invalid StartPos" + std::to_string(number + 1) + ".";
        out << "Seat " << +player.index << " ("
            << (player.status == tick::seat_mode_local      ? "local"
                : player.status == tick::behind_seat_status ? "remote"
                                                            : "computer")
            << ", " << row.side << "), slots " << player.units_begin << '-' << player.units_end
            << ": StartPos" << number + 1 << " " << point.x / fixed_scale / scale << ','
            << point.z / fixed_scale / scale << " cells, raw XZ " << point.x << ',' << point.z
            << ", definition " << row.definition << " #" << row.type << ", max health "
            << row.max_health << '\n';
    }
    for (const auto& row : seats) {
        const auto& player = setup.game.players[row.index];
        for (const auto& other : seats)
            if (other.index != row.index && player.allied[other.index] != 0)
                out << player.name << " is allied with " << setup.game.players[other.index].name
                    << '\n';
    }
    return {};
}

bool plays_on(const Setup& state) noexcept {
    return state.play_past_end || !result_opens(state.game) || result_asked(state.game);
}

bool takes_orders(const Setup& state) noexcept {
    return state.play_past_end || state.game.finish_clock < 0;
}

std::size_t advance_match(Setup& state, std::size_t count, tick::ReplayOutput output) {
    const tick::TickRecords records{&state.env, &state.walk, &state.queue, &state.sight};
    auto& game = state.game;
    std::size_t done = 0;
    // A counted tick is one tick at any game speed.
    auto pace = state.speed;
    pace.target = pace.live = platform::default_game_speed;
    // The opening view is listed before the first tick.
    if (count && state.sampled == 0 && state.load_failure.empty())
        state.hooks.list_units(state.hooks.context);
    while (done < count && state.load_failure.empty() && state.order_problem.empty() &&
           plays_on(state)) {
        // A scripted match does not return to the menu, so a live session is
        // serviced here. The call does nothing unless that session was armed.
        pump_live_war_room_during_match();
        // One startup frame is two steps. The sight pass runs after the frame.
        const auto room = count - done;
        const auto batch = room < 2 ? room : static_cast<std::size_t>(2);
        const auto uploads = state.ground_cache.loads();
        const bool time_frame = state.castle_check && output == tick::ReplayOutput::desktop;
        const auto began_cpu = time_frame ? oa::platform::process_cpu_microseconds() : std::nullopt;
        const auto began_wall = std::chrono::steady_clock::now();
        const auto before = game.sim_tick;
        const auto ran = tick::pump_match_ticks(
            game,
            state.clock,
            pace,
            records,
            state.hooks,
            batch,
            output,
            state.room || state.recorded ? tick::ReplaySession::network
                                         : tick::ReplaySession::local,
            {.quiet = static_cast<uint8_t>(!state.presenting)}
        );
        if (state.recorded && state.recording_keyframes)
            note_recording_keyframes(state, before, game.sim_tick);
        if (ran == 0)
            break;
        if (time_frame) {
            // This pump simulated its ticks and drew the software battle view.
            // The sample is this process's own processor time, so another job on
            // the machine does not add to it. frame_microseconds is a frame whose
            // terrain is already cached, so a pump that uploaded sections is the
            // cold view, not that sample. When the processor time cannot be read,
            // the wall time is kept: a missing counter must not record zero and
            // pass the ceiling.
            const auto ended_cpu = oa::platform::process_cpu_microseconds();
            uint64_t us = 0;
            if (began_cpu && ended_cpu && *ended_cpu >= *began_cpu) {
                us = *ended_cpu - *began_cpu;
            } else {
                const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - began_wall
                );
                us = static_cast<uint64_t>(elapsed.count());
            }
            if (state.ground_cache.loads() == uploads) {
                ++state.cached_pumps;
                if (us > state.slowest_tick_us)
                    state.slowest_tick_us = us;
            } else if (us > state.slowest_cold_us) {
                state.slowest_cold_us = us;
            }
            note_castle_picture(state);
        }
        done += ran;
        if (state.brain_match) {
            brain_match_note(state.brain_match.get(), game.sim_tick);
            if (brain_match_ended(state.brain_match.get()))
                break;
        }
    }
    return done;
}

void report_loading_players(const formats::gui::Widget& panel, std::ostream& out) {
    const auto captions = [&](std::string_view column) {
        std::vector<std::string> rows;
        for (const auto& child : panel.children)
            if (child.enabled && child.name.text.starts_with(column) && !child.texts.empty())
                rows.push_back(child.texts.front().text.text);
        return rows;
    };
    const auto names = captions("PlayerName");
    const auto loaded = captions("PlayerPercent");
    out << "Loading screen players:";
    for (std::size_t row = 0; row != std::min(names.size(), loaded.size()); ++row)
        if (!names[row].empty())
            out << ' ' << names[row] << ' ' << loaded[row];
    out << '\n';
    for (const auto& line : captions("Multiplayer"))
        if (!line.empty())
            out << "Loading screen line: " << line << '\n';
}

uint32_t recorded_names_checksum(Setup& setup) {
    const auto& types = setup.types.units;
    std::vector<records::UnitName> names(types.size() - 1);
    std::ranges::transform(types | std::views::drop(1), names.begin(), [](const auto& type) {
        records::UnitName name{};
        base::text::copy_terminated(name.text, type.stem);
        return name;
    });
    std::array<KingdomsNetPlayerSetup, OA_KINGDOMS_PLAYER_COUNT> seats{};
    records::UnitNameExchange exchange{setup.delivery, setup.selected.header, seats};
    exchange.storage[0] = names;
    exchange.list.names[0].names_begin = 1;
    exchange.list.names[0].names_end = static_cast<uint32_t>(names.size()) + 1;
    return records::net_checksum_unit_names(exchange, 0);
}

} // namespace match_calls

bool has_live_commander(
    const KingdomsPlayer& seat, std::span<const KingdomsUnit> slots, uint32_t type
) noexcept {
    return live_type_slot(seat, slots, type) != 0;
}

} // namespace oa::kingdoms::app
