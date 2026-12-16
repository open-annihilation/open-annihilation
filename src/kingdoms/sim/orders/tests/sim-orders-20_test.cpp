// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order text and the checks an order makes on a unit.

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using namespace oa::kingdoms::sim::orders;

namespace {

// clang-format off
// Reference cases, generated: set nhsytrzyjt, 31 cases. Do not edit by hand.
enum BoardingBuffer : int8_t { boarding_unit, boarding_target, boarding_builder, boarding_item, boarding_seats, boarding_game, boarding_passenger };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoardingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BoardingCase {
    const char* name{};
    BoardingRef unit_arg{};
    BoardingRef target_arg{};
    BoardingRef unit_definition{};
    BoardingRef unit_seat{};
    uint32_t unit_flags{};
    BoardingRef unit_chain{};
    uint32_t unit_motion{};
    uint32_t unit_level{};
    uint8_t unit_activity{};
    uint32_t unit_progress{};
    BoardingRef target_definition{};
    BoardingRef target_seat{};
    uint32_t target_flags{};
    int16_t target_health{};
    int32_t target_height{};
    uint32_t target_motion{};
    uint8_t target_activity{};
    uint32_t target_progress{};
    uint32_t builder_cap{};
    int16_t builder_depth{};
    uint16_t builder_size{};
    uint16_t builder_capacity{};
    uint16_t builder_room{};
    uint32_t builder_traits{};
    uint32_t item_damage{};
    uint16_t item_size{};
    int16_t item_depth{};
    uint32_t item_traits{};
    uint32_t item_cap{};
    int32_t item_extent{};
    uint32_t seats_first{};
    uint32_t seats_second{};
    uint8_t seats_allied{};
    uint8_t seats_index{};
    uint8_t seats_status{};
    uint8_t seats_other{};
    uint8_t game_sea{};
    BoardingRef game_mission{};
    BoardingRef passenger_carrier{};
    BoardingRef passenger_definition{};
    BoardingRef match{};
    int32_t result{};
};
inline constexpr BoardingCase boarding_cases[] = {
    {"equal fit", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 1},
    {"above capacity", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 3u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"at sea", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589824, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"between shifts", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589724, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"other seat", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 272}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"unit busy", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 16u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"unit inactive", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 0u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"unit held", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16781313u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"unit unfinished", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 1065353216u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"target busy", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 16u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"target inactive", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 0u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"target held", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16781313u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"target unfinished", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 1065353216u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"cannot carry", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 0u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"no spaces", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 0u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"too large", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 3u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"flyer", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 2048u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"refuses", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 524288u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"grounded", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, 0, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"air lift", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 2048u, 65535u, 4u, 0, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 1},
    {"waterline", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589824, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"above", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589824, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 1, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 1},
    {"height wraps", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 2147483647, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 1, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"no motion", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 0u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"airborne", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777218u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"inactive seat", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 0u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"away", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 3u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 0},
    {"computer", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {-1, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 4u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 2u, 2u, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {boarding_game, 0}, 1},
    {"loaded 2 8", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {boarding_passenger, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 8u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {boarding_unit, 0}, {boarding_item, 0}, {boarding_game, 0}, 1},
    {"loaded 1 8", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {boarding_passenger, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 1u, 8u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {boarding_unit, 0}, {boarding_item, 0}, {boarding_game, 0}, 0},
    {"loaded 2 7", {boarding_unit, 0}, {boarding_target, 0}, {boarding_builder, 0}, {boarding_seats, 0}, 16777217u, {boarding_passenger, 0}, 0u, 0u, 0u, 0u, {boarding_item, 0}, {boarding_seats, 0}, 16777217u, -1, 589825, 1u, 0u, 0u, 512u, 3, 4u, 2u, 7u, 0u, 65535u, 4u, -1, 0u, 0u, 0, 1u, 1u, 1u, 3u, 1u, 2u, 9u, {-1, 0}, {boarding_unit, 0}, {boarding_item, 0}, {boarding_game, 0}, 0},
};
// End of reference cases nhsytrzyjt.

void check_boarding() {
    for (const auto& c : boarding_cases) {
        constexpr uint32_t base = 4096;
        KingdomsUnit pool[3]{};
        KingdomsUnitDef types[2]{};
        KingdomsPlayer seats[2]{};
        auto& carrier = pool[0];
        auto& cargo = pool[1];
        auto& hull = types[0];
        auto& item = types[1];
        seats[0].occupied = c.seats_first;
        seats[0].status = c.seats_status;
        seats[1].occupied = c.seats_second;
        seats[1].status = c.seats_other;
        carrier.flags = c.unit_flags;
        carrier.activity = c.unit_activity;
        carrier.build_remaining = std::bit_cast<float>(c.unit_progress);
        cargo.flags = c.target_flags;
        cargo.activity = c.target_activity;
        cargo.build_remaining = std::bit_cast<float>(c.target_progress);
        cargo.motion = c.target_motion;
        cargo.pos_y = c.target_height;
        hull.capability_flags = c.builder_cap;
        hull.trait_flags = c.builder_traits;
        hull.transport_size = c.builder_size;
        hull.transport_capacity = c.builder_capacity;
        hull.transport_size_capacity = c.builder_room;
        item.capability_flags = c.item_cap;
        item.trait_flags = c.item_traits;
        item.transported_size = c.item_size;
        item.extent_or_model = c.item_extent;
        item.min_water_depth = c.item_depth;
        if (c.unit_chain.buffer == boarding_passenger) {
            carrier.chain = base + 2 * sizeof(KingdomsUnit);
            pool[2].carrier = base;
            pool[2].def = 1;
        }
        const auto* seat = &seats[c.target_seat.offset == c.unit_seat.offset ? 0 : 1];
        OA_CHECK(transport_can_load(
                     carrier, hull, seats[0], &cargo, &item, seat, pool, types, c.game_sea, base
                 ) == c.result);
    }
}

// Reference cases, generated: set rjzjtnxzzh, 10 cases. Do not edit by hand.
enum StandingBuffer : int8_t { standing_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StandingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StandingCase {
    const char* name{};
    StandingRef unit_arg{};
    int32_t mode{};
    uint32_t unit_flags{};
    /// Index into standing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StandingCase standing_cases[] = {
    {"absent", {-1, 0}, 1, 4294967295u, 0, 0},
    {"dead", {standing_unit, 0}, 2, 4278190079u, 0, 0},
    {"clear", {standing_unit, 0}, 0, 4294967295u, 0, 1},
    {"outside", {standing_unit, 0}, 3, 4294967295u, 1, 1},
    {"negative", {standing_unit, 0}, -1, 4294967295u, 2, 1},
    {"wide", {standing_unit, 0}, 257, 4294967295u, 3, 1},
    {"one clear", {standing_unit, 0}, 1, 16777216u, 4, 1},
    {"one set", {standing_unit, 0}, 1, 4294967295u, 5, 1},
    {"two clear", {standing_unit, 0}, 2, 16777216u, 6, 1},
    {"two set", {standing_unit, 0}, 2, 4294967295u, 7, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StandingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StandingChange standing_changes[] = {
    {standing_unit, 306, 0xc0},
    {standing_unit, 306, 0xc0},
    {standing_unit, 306, 0xc0},
    {standing_unit, 306, 0xc0},
    {standing_unit, 306, 0x18},
    {standing_unit, 306, 0xd8},
    {standing_unit, 306, 0x29},
    {standing_unit, 306, 0xe9},
};
// End of reference cases rjzjtnxzzh.

// Reference cases, generated: set nptqzmrgrr, 9 cases. Do not edit by hand.
enum MembershipBuffer : int8_t { membership_unit, membership_definition, membership_ids };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MembershipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MembershipCase {
    const char* name{};
    MembershipRef unit_arg{};
    int32_t wanted{};
    MembershipRef unit_definition{};
    int32_t definition_length{};
    MembershipRef definition_list{};
    int16_t ids_items[3]{};
    int32_t result{};
};
inline constexpr MembershipCase membership_cases[] = {
    {"empty", {membership_unit, 0}, 19, {membership_definition, 0}, 0, {membership_ids, 0}, {19, -32749, 91}, 0},
    {"negative", {membership_unit, 0}, 19, {membership_definition, 0}, -1, {membership_ids, 0}, {19, -32749, 91}, 0},
    {"first", {membership_unit, 0}, 19, {membership_definition, 0}, 1, {membership_ids, 0}, {19, -32749, 91}, 1},
    {"bit fifteen", {membership_unit, 0}, 32787, {membership_definition, 0}, 1, {membership_ids, 0}, {19, -32749, 91}, 0},
    {"low word", {membership_unit, 0}, 65555, {membership_definition, 0}, 1, {membership_ids, 0}, {19, -32749, 91}, 1},
    {"last", {membership_unit, 0}, 91, {membership_definition, 0}, 3, {membership_ids, 0}, {19, -32749, 91}, 1},
    {"middle", {membership_unit, 0}, 32787, {membership_definition, 0}, 3, {membership_ids, 0}, {19, -32749, 91}, 1},
    {"past end", {membership_unit, 0}, 91, {membership_definition, 0}, 2, {membership_ids, 0}, {19, -32749, 91}, 0},
    {"missing", {membership_unit, 0}, 31, {membership_definition, 0}, 3, {membership_ids, 0}, {19, -32749, 91}, 0},
};
// End of reference cases nptqzmrgrr.

// Reference cases, generated: set kwsyjggmyw, 16 cases. Do not edit by hand.
enum ConstructionBuffer : int8_t { construction_unit, construction_definition, construction_ids, construction_target, construction_seats };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ConstructionCase {
    const char* name{};
    ConstructionRef unit_arg{};
    ConstructionRef target_arg{};
    ConstructionRef unit_definition{};
    ConstructionRef unit_seat{};
    uint32_t unit_motion{};
    int32_t definition_length{};
    ConstructionRef definition_list{};
    uint32_t definition_traits{};
    uint32_t definition_capabilities{};
    int16_t ids_items[3]{};
    ConstructionRef target_seat{};
    uint32_t target_flags{};
    uint32_t target_remaining{};
    uint16_t target_kind{};
    int32_t result{};
};
inline constexpr ConstructionCase construction_cases[] = {
    {"listed", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 91u, 1},
    {"absent", {construction_unit, 0}, {-1, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 91u, 0},
    {"self", {construction_unit, 0}, {construction_unit, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 91u, 0},
    {"dead", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 0u, 1056964608u, 91u, 0},
    {"held", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16781312u, 1056964608u, 91u, 0},
    {"other seat", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 272}, 16777216u, 1056964608u, 91u, 0},
    {"no trait", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 0u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 91u, 0},
    {"stationary", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 0u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 91u, 0},
    {"excluded", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 23u, 0},
    {"unlimited", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 0u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1056964608u, 23u, 1},
    {"finished", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 0u, 91u, 0},
    {"minus zero", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 2147483648u, 91u, 0},
    {"unordered", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 2143289344u, 91u, 0},
    {"negative", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 3212836864u, 91u, 1},
    {"smallest", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777216u, 1u, 91u, 1},
    {"occupied and free", {construction_unit, 0}, {construction_target, 0}, {construction_definition, 0}, {construction_seats, 0}, 1u, 3, {construction_ids, 0}, 256u, 33554432u, {19, -32749, 91}, {construction_seats, 0}, 16777217u, 1056964608u, 91u, 1},
};
// End of reference cases kwsyjggmyw.

// Reference cases, generated: set jwhpwgnrtj, 5 cases. Do not edit by hand.
enum ActivityBuffer : int8_t { activity_unit, activity_nodes, activity_objects, activity_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActivityRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ActivityCase {
    const char* name{};
    ActivityRef unit_arg{};
    int32_t code{};
    ActivityRef unit_head{};
    ActivityRef nodes_first{};
    ActivityRef nodes_first_object{};
    ActivityRef nodes_second{};
    ActivityRef nodes_third_object{};
    ActivityRef objects_tables[2]{};
    /// Index into activity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ActivityCase activity_cases[] = {
    {"empty", {activity_unit, 0}, 32, {-1, 0}, {activity_nodes, 16}, {activity_objects, 4}, {activity_nodes, 32}, {activity_objects, 0}, {{activity_table, 0}, {activity_table, 0}}, 0, 0},
    {"skip middle", {activity_unit, 0}, 32, {activity_nodes, 0}, {activity_nodes, 16}, {activity_objects, 4}, {activity_nodes, 32}, {activity_objects, 0}, {{activity_table, 0}, {activity_table, 0}}, 0, 2},
    {"single", {activity_unit, 0}, -7, {activity_nodes, 32}, {activity_nodes, 16}, {activity_objects, 4}, {-1, 0}, {activity_objects, 0}, {{activity_table, 0}, {activity_table, 0}}, 2, 1},
    {"short chain", {activity_unit, 0}, 0, {activity_nodes, 0}, {-1, 0}, {activity_objects, 4}, {activity_nodes, 32}, {activity_objects, 0}, {{activity_table, 0}, {activity_table, 0}}, 3, 1},
    {"empty object", {activity_unit, 0}, 4, {activity_nodes, 16}, {activity_nodes, 16}, {activity_objects, 4}, {-1, 0}, {activity_objects, 0}, {{activity_table, 0}, {activity_table, 0}}, 4, 0},
};
enum ActivityCalled : uint8_t { activity_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ActivityCall {
    ActivityCalled called{};
    uint8_t argument_count{};
    ActivityRef arguments[2]{};
    ActivityRef result{};
};
inline constexpr ActivityCall activity_calls[] = {
    {activity_calls_notify, 2, {{activity_objects, 4}, {-1, 32}}, {-1, 0}},
    {activity_calls_notify, 2, {{activity_objects, 0}, {-1, 32}}, {-1, 0}},
    {activity_calls_notify, 2, {{activity_objects, 0}, {-1, 4294967289}}, {-1, 0}},
    {activity_calls_notify, 2, {{activity_objects, 4}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jwhpwgnrtj.

// Reference cases, generated: set vrxwspyjgm, 8 cases. Do not edit by hand.
enum CountCargoBuffer : int8_t { count_cargo_units, count_cargo_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountCargoRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CountCargoCase {
    const char* name{};
    CountCargoRef self{};
    CountCargoRef units_head{};
    CountCargoRef units_carrier1{};
    CountCargoRef units_next1{};
    CountCargoRef units_def1{};
    CountCargoRef units_carrier2{};
    CountCargoRef units_next2{};
    CountCargoRef units_def2{};
    CountCargoRef units_carrier3{};
    CountCargoRef units_next3{};
    CountCargoRef units_def3{};
    uint16_t defs_size0{};
    uint16_t defs_size1{};
    uint16_t defs_size2{};
    int32_t result{};
};
inline constexpr CountCargoCase count_cargo_cases[] = {
    {"empty", {count_cargo_units, 0}, {-1, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, 13u, 56u, 34u, 0},
    {"one", {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 676}, {-1, 0}, {-1, 0}, {-1, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, 0u, 13u, 0u, 1},
    {"high bit", {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_units, 0}, {count_cargo_units, 624}, {count_cargo_defs, 1352}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, 65535u, 7u, 32768u, 2},
    {"unrelated middle", {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_units, 0}, {count_cargo_units, 624}, {count_cargo_defs, 0}, {count_cargo_units, 312}, {count_cargo_units, 936}, {-1, 0}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 676}, 1u, 65535u, 32767u, 2},
    {"unrelated head", {count_cargo_units, 0}, {count_cargo_units, 624}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, {-1, 0}, {count_cargo_units, 936}, {-1, 0}, {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_defs, 1352}, 65535u, 7u, 4u, 2},
    {"other carrier", {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_units, 624}, {count_cargo_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {count_cargo_units, 312}, {count_cargo_units, 624}, {-1, 0}, 20u, 40u, 80u, 0},
    {"empty places", {count_cargo_units, 0}, {count_cargo_units, 936}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 676}, {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {count_cargo_units, 624}, {count_cargo_defs, 676}, 0u, 0u, 99u, 3},
    {"shared definition", {count_cargo_units, 0}, {count_cargo_units, 936}, {count_cargo_units, 0}, {-1, 0}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {count_cargo_units, 312}, {count_cargo_defs, 0}, {count_cargo_units, 0}, {count_cargo_units, 624}, {count_cargo_defs, 0}, 65535u, 10u, 11u, 3},
};
// End of reference cases vrxwspyjgm.

// Reference cases, generated: set qznttsrgwk, 8 cases. Do not edit by hand.
enum CargoSizeBuffer : int8_t { cargo_size_units, cargo_size_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CargoSizeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CargoSizeCase {
    const char* name{};
    CargoSizeRef self{};
    CargoSizeRef units_head{};
    CargoSizeRef units_carrier1{};
    CargoSizeRef units_next1{};
    CargoSizeRef units_def1{};
    CargoSizeRef units_carrier2{};
    CargoSizeRef units_next2{};
    CargoSizeRef units_def2{};
    CargoSizeRef units_carrier3{};
    CargoSizeRef units_next3{};
    CargoSizeRef units_def3{};
    uint16_t defs_size0{};
    uint16_t defs_size1{};
    uint16_t defs_size2{};
    int32_t result{};
};
inline constexpr CargoSizeCase cargo_size_cases[] = {
    {"empty", {cargo_size_units, 0}, {-1, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, 13u, 56u, 34u, 0},
    {"one", {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 676}, {-1, 0}, {-1, 0}, {-1, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, 0u, 13u, 0u, 13},
    {"high bit", {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_units, 0}, {cargo_size_units, 624}, {cargo_size_defs, 1352}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, 65535u, 7u, 32768u, 98303},
    {"unrelated middle", {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_units, 0}, {cargo_size_units, 624}, {cargo_size_defs, 0}, {cargo_size_units, 312}, {cargo_size_units, 936}, {-1, 0}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 676}, 1u, 65535u, 32767u, 65536},
    {"unrelated head", {cargo_size_units, 0}, {cargo_size_units, 624}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, {-1, 0}, {cargo_size_units, 936}, {-1, 0}, {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_defs, 1352}, 65535u, 7u, 4u, 65539},
    {"other carrier", {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_units, 624}, {cargo_size_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {cargo_size_units, 312}, {cargo_size_units, 624}, {-1, 0}, 20u, 40u, 80u, 0},
    {"empty places", {cargo_size_units, 0}, {cargo_size_units, 936}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 676}, {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {cargo_size_units, 624}, {cargo_size_defs, 676}, 0u, 0u, 99u, 0},
    {"shared definition", {cargo_size_units, 0}, {cargo_size_units, 936}, {cargo_size_units, 0}, {-1, 0}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {cargo_size_units, 312}, {cargo_size_defs, 0}, {cargo_size_units, 0}, {cargo_size_units, 624}, {cargo_size_defs, 0}, 65535u, 10u, 11u, 196605},
};
// End of reference cases qznttsrgwk.
// clang-format on
#ifndef _WIN32
void expect_abort(const char* text, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t n = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(n > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

// Put the carrier last. Slot links start at one, while a match reference
// can name the very first record. The same cases exercise both owners.
template <class Case>
void check_cargo(const Case& c) {
    for (oa_ref32 first : {0u, 0x80000000u}) {
        KingdomsUnit units[5]{};
        KingdomsUnitDef definitions[3]{};
        definitions[0].transported_size = c.defs_size0;
        definitions[1].transported_size = c.defs_size1;
        definitions[2].transported_size = c.defs_size2;
        const auto slot = [](auto ref) {
            return ref.offset == 0 ? 4u : static_cast<uint32_t>(ref.offset / 312);
        };
        auto link = [&](auto ref) {
            if (ref.buffer < 0)
                return 0u;
            return first ? first + (slot(ref) - 1) * 312u : slot(ref);
        };
        auto& carrier = units[slot(c.self)];
        carrier.slot_index = 4;
        carrier.chain = link(c.units_head);
        auto child = [&](int index, auto owner, auto next, auto definition) {
            units[index].carrier = link(owner);
            units[index].chain_next = link(next);
            units[index].def =
                definition.buffer < 0 ? UINT32_MAX : static_cast<uint32_t>(definition.offset / 676);
        };
        child(1, c.units_carrier1, c.units_next1, c.units_def1);
        child(2, c.units_carrier2, c.units_next2, c.units_def2);
        child(3, c.units_carrier3, c.units_next3, c.units_def3);
        KingdomsUnit before[5]{};
        KingdomsUnitDef before_defs[3]{};
        std::memcpy(before, units, sizeof units);
        std::memcpy(before_defs, definitions, sizeof definitions);
        const auto pool = std::span{units}.subspan(first ? 1 : 0);
        if constexpr (std::is_same_v<Case, CountCargoCase>)
            OA_CHECK(util_count_children(carrier, pool, first) == c.result);
        else
            OA_CHECK(carried_cargo_size(carrier, pool, definitions, first) == c.result);
        OA_CHECK(std::memcmp(before, units, sizeof units) == 0);
        OA_CHECK(std::memcmp(before_defs, definitions, sizeof definitions) == 0);
    }
}

// clang-format off
// Reference cases, generated: set hwqkjzmnhr, 37 cases. Do not edit by hand.
enum RepairRuleBuffer : int8_t { repair_rule_game, repair_rule_worker, repair_rule_source, repair_rule_owner, repair_rule_target, repair_rule_other, repair_rule_kind };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RepairRuleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RepairRuleCase {
    RepairRuleRef actor{};
    RepairRuleRef subject{};
    uint8_t game_sea{};
    RepairRuleRef worker_type{};
    RepairRuleRef worker_seat{};
    int16_t source_depth{};
    uint32_t source_traits{};
    uint32_t source_cap{};
    uint8_t owner_allied{};
    int32_t target_y{};
    RepairRuleRef target_type{};
    RepairRuleRef target_seat{};
    /// Bit pattern.
    uint32_t target_build{};
    int16_t target_health{};
    uint32_t target_flags{};
    uint8_t other_index{};
    int32_t kind_height{};
    uint32_t kind_maximum{};
    RepairRuleRef match{};
    int32_t result{};
};
inline constexpr RepairRuleCase repair_rule_cases[] = {
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_worker, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {-1, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 1u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16781313u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777216u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777218u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777219u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777221u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16779265u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x80000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x3f000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0xbf000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x7fc12345u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1023u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1025u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 10, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 11, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, -1, 16777217u, 3u, 131072, 65535u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, -1, 16777217u, 3u, 131072, 4294967295u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 0u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 255u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 2u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 2, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 4, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 5u, {repair_rule_source, 0}, {repair_rule_owner, 0}, -1, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 6u, {repair_rule_source, 0}, {repair_rule_owner, 0}, -1, 0u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2048u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 6u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2048u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 5u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2048u, 1024u, 1u, 262144, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2099200u, 1024u, 1u, -2000000, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2097152u, 1024u, 1u, -2000000, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131072, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, -1, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 458751, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, -65536, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 458752, 10u, {repair_rule_game, 0}, 1},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 9u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 0u, 1024u, 1u, 327679, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 131071, 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 0u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 0, 0u, 1024u, 1u, 2147483647, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, (-2147483647 - 1), 10u, {repair_rule_game, 0}, 0},
    {{repair_rule_worker, 0}, {repair_rule_target, 0}, 255u, {repair_rule_source, 0}, {repair_rule_owner, 0}, 3, 2048u, 1024u, 1u, 65536, {repair_rule_kind, 0}, {repair_rule_other, 0}, 0x00000000u, 9, 16777217u, 3u, 16646144, 10u, {repair_rule_game, 0}, 1},
};
// End of reference cases hwqkjzmnhr.
// clang-format on

void check_repairs() {
    for (const auto& c : repair_rule_cases) {
        KingdomsUnit worker{};
        KingdomsUnit target{};
        KingdomsUnitDef builder{};
        KingdomsUnitDef kind{};
        KingdomsPlayer owner{};
        KingdomsPlayer other{};
        other.index = c.other_index;
        owner.allied[3] = c.owner_allied;
        target.flags = c.target_flags;
        target.build_remaining = std::bit_cast<float>(c.target_build);
        target.health = c.target_health;
        target.pos_y = c.target_y;
        builder.trait_flags = c.source_traits;
        builder.capability_flags = c.source_cap;
        builder.max_water_depth = c.source_depth;
        kind.extent_or_model = c.kind_height;
        kind.max_damage = c.kind_maximum;
        const auto* subject = c.subject.buffer == repair_rule_worker   ? &worker
                              : c.subject.buffer == repair_rule_target ? &target
                                                                       : nullptr;
        OA_CHECK(
            can_repair_target(worker, builder, owner, subject, &kind, &other, c.game_sea) ==
            c.result
        );
    }
}

void check_standing() {
    check_repairs();
    for (const auto& c : standing_cases) {
        KingdomsUnit unit{};
        unit.flags = c.unit_flags;
        auto expected = unit;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = standing_changes[c.first_change + i];
            OA_CHECK(change.buffer == standing_unit);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        set_standing_fire_order(c.unit_arg.buffer == standing_unit ? &unit : nullptr, c.mode);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_builds() {
    for (const auto& c : membership_cases) {
        KingdomsUnitDef definition{};
        definition.build_list_a = static_cast<uint32_t>(c.definition_length);
        OA_CHECK(build_list_has_type(definition, c.ids_items, c.wanted) == c.result);
    }
    for (const auto& c : construction_cases) {
        KingdomsPlayer seat{}, other{};
        KingdomsUnit actor{}, target{};
        KingdomsUnitDef definition{};
        actor.motion = c.unit_motion;
        definition.build_list_a = static_cast<uint32_t>(c.definition_length);
        definition.trait_flags = c.definition_traits;
        definition.capability_flags = c.definition_capabilities;
        target.type_index = c.target_kind;
        target.flags = c.target_flags;
        target.build_remaining = std::bit_cast<float>(c.target_remaining);
        const auto* selected = c.target_arg.buffer == construction_unit ? &actor : &target;
        const auto* owner = c.target_seat.offset == c.unit_seat.offset ? &seat : &other;
        OA_CHECK(
            unfinished_build_target(
                actor,
                definition,
                seat,
                c.target_arg.buffer < 0 ? nullptr : selected,
                owner,
                c.ids_items
            ) == c.result
        );
    }
}

oa_ref32 activity_slot(ActivityRef ref) {
    if (ref.buffer < 0)
        return 0;
    const int64_t stride = ref.buffer == activity_nodes ? 16 : 4;
    return static_cast<oa_ref32>(ref.offset / stride + 1);
}

struct ActivityTrace {
    const ActivityCase* active_case{};
    uint32_t observed{};
};

void notified(void* owner, oa_ref32 object, int32_t code) {
    auto& [active_case, observed] = *static_cast<ActivityTrace*>(owner);
    OA_CHECK(observed < active_case->call_count);
    if (observed >= active_case->call_count)
        return;
    const auto& call = activity_calls[active_case->first_call + observed++];
    OA_CHECK(call.called == activity_calls_notify && call.argument_count == 2);
    OA_CHECK(object == activity_slot(call.arguments[0]));
    OA_CHECK(static_cast<uint32_t>(code) == static_cast<uint32_t>(call.arguments[1].offset));
}

void check_activity() {
    for (const auto& c : activity_cases) {
        ActivityTrace trace{&c};
        KingdomsUnit unit{};
        unit.callback_list = activity_slot(c.unit_head);
        KingdomsOrder nodes[4]{};
        nodes[1].link_next = activity_slot(c.nodes_first);
        nodes[1].self = activity_slot(c.nodes_first_object);
        nodes[2].link_next = activity_slot(c.nodes_second);
        nodes[3].self = activity_slot(c.nodes_third_object);
        notify_unit_callbacks(unit, nodes, c.code, &trace, notified);
        OA_CHECK(trace.observed == c.call_count);
    }
}

struct WeaponCase {
    std::string_view token;
    int issues{};
    int32_t slot{};
    int32_t count{};
};

constexpr WeaponCase weapons[] = {
    {"b1 4", 0, 0, 0},     {"b2 4", 0, 0, 0},
    {"b3 4", 0, 0, 0},     {"b4 4", 0, 0, 0},
    {"bw 4", 1, 0, 4},     {"bw1 4", 1, 0, 4},
    {"bw2 4", 1, 1, 4},    {"bw3 4", 1, 2, 4},
    {"bw4 4", 0, 0, 0},    {"bw", 0, 0, 0},
    {"bw ", 1, 0, 1},      {"bw2", 1, 1, 1},
    {"BW3 -7", 1, 2, -7},  {"bw1 +4294967297", 1, 0, 1},
    {"bw2 -2", 1, 1, -2},  {"bw2X", 1, 1, 1},
    {"bW3 0", 1, 2, 0},    {"bw\t4", 0, 0, 0},
    {"bw0 4", 0, 0, 0},    {"bw/ 4", 0, 0, 0},
    {"bW2 +9", 1, 1, 9},   {"Bw1 90", 1, 0, 90},
    {"bw1 99", 1, 0, 99},  {"bw1 9", 1, 0, 9},
    {"bw1 10", 1, 0, 10},  {"bw1 -", 1, 0, 1},
    {"bw1 0x10", 1, 0, 0}, {"bw2\t+3", 1, 1, 3},
    {"B", 0, 0, 0},        {"xw1 4", 0, 0, 0},
    {"bw3", 1, 2, 1},      {"bw1 1.5", 1, 0, 1},
    {"bw1\r9", 1, 0, 9},   {"bw3 09", 1, 2, 9},
};

const WeaponCase* current{};
int issued{};
int named{};
KingdomsUnit actor{};

void issue(
    void*,
    uint8_t script,
    int32_t mode,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    int32_t slot,
    int32_t count,
    int32_t extra,
    int32_t area,
    const OrderPoint* first,
    const OrderPoint* last
) {
    ++issued;
    OA_CHECK(named == 1 && issued == 1);
    OA_CHECK(script == 4 && mode == 1 && &unit == &actor);
    OA_CHECK(target == nullptr && point == nullptr);
    OA_CHECK(slot == current->slot && count == current->count);
    OA_CHECK(extra == 0 && area == 0 && first == nullptr && last == nullptr);
}

void check_weapons() {
    static KingdomsGame game{};
    OrderChoiceView view{};
    OrderChoiceHooks choice{};
    choice.script_index = [](void*, const char* name) -> uint8_t {
        ++named;
        OA_CHECK(std::string_view(name) == "BUILDWEAPON");
        return 4;
    };
    OrderTextHooks hooks{choice, game, view};
    hooks.issue_order = issue;
    for (const auto& c : weapons) {
        current = &c;
        issued = 0;
        named = 0;
        actor = {};
        actor.motion = 1;
        actor.flags = 0x1000020u;
        issue_weapon_order(hooks, actor, c.token);
        OA_CHECK(issued == c.issues && named == c.issues);
        OA_CHECK(actor.flags == 0x1000020u);
    }
}

void check_choice() {
    static KingdomsGame game{};
    OrderChoiceView view{};
    OrderChoiceHooks choice{};
    KingdomsUnitDef definition{};
    definition.capability_flags = 0x9c0u;
    choice.context = &definition;
    choice.definition_of = [](void* context, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return static_cast<KingdomsUnitDef*>(context);
    };
    choice.script_index = [](void*, const char* name) -> uint8_t {
        std::string_view script(name);
        if (script == "PATROL" || script == "MOVE_GROUND" || script == "RECLAIM" ||
            script == "RECLAIMAREA" || script == "FOLLOW_GROUND")
            return 5;
        return 0;
    };
    choice.feature_can_reclaim = [](void*, const oa::kingdoms::sim::map::MapPlot*) -> uint32_t {
        return 1;
    };
    choice.seat_of = [](void*, const KingdomsUnit&) -> KingdomsPlayer* {
        static KingdomsPlayer seat{};
        seat.units_live = 1;
        seat.allied[0] = 1;
        return &seat;
    };
    OrderTextHooks hooks{choice, game, view};
    KingdomsUnit unit{}, target{};
    unit.motion = 1;
    unit.flags = target.flags = 0x1000020u;
    const OrderPoint point{327680, 0, 524288};
    OA_CHECK(hooks.choose(12, unit, nullptr, &point) == 5);
    OA_CHECK(hooks.choose(12, unit, nullptr, nullptr) == 5);
    OA_CHECK(hooks.choose(7, unit, &target, nullptr) == 5);
    OA_CHECK(hooks.choose(9, unit, nullptr, &point) == 5);
    OA_CHECK(hooks.choose(2, unit, nullptr, &point) == 5);

    // A click outside sight cannot reclaim the feature at the same point.
    definition.capability_flags = 0x800u;
    OA_CHECK(hooks.choose(1, unit, nullptr, &point) == 0);
}

struct LevelCase {
    std::string_view text;
    uint32_t bits{};
};

constexpr LevelCase levels[] = {
    {"v 0x10", 0x0u},
    {"v 0X1p3", 0x0u},
    {"v inf", 0x0u},
    {"v nan", 0x0u},
    {"v infinity", 0x0u},
    {"v +.5E+2", 0x42480000u},
    {"v -7.", 0xc0e00000u},
    {"v 1e+", 0x3f800000u},
    {"v .", 0x0u},
    {"v 1e-50", 0x0u},
    {"v 1e40", 0x7f800000u},
    {"v 1e-40", 0x116c2u},
    {"v 1.23456789", 0x3f9e0652u},
    {"v -0", 0x80000000u},
    {"v +", 0x0u},
    {"v 42e-", 0x42280000u},
    {"v 4d2", 0x40800000u},
    {"v 1e", 0x3f800000u},
    {"v 1.17549435e-38", 8388608u},
    {"v 7.e2", 0x442f0000u},
    {"v 1e9999999999999", 0x7f800000u},
    {"v 1e-9999999999999", 0x0u},
    {"v 0e500", 0x0u},
    {"v 9.09", 0x411170a4u},
    {"v 1.2.3", 0x3f99999au},
    {"v \t+9.0", 0x41100000u},
    {"v \r9", 0x41100000u},
    {"v 9e+09", 0x50061c46u},
    {"v 9e-09", 0x321a9e6bu},
    {"v 2E01", 0x41a00000u},
    {"v 1.000000059604644775390625", 0x3f800000u},
    {"v 1.000000178813934326171875", 0x3f800001u},
    {"v 1.00000005960464477539063", 0x3f800000u},
    {"v 3.4028235e38", 0x7f7fffffu},
    {"v 3.4028236e38", 0x7f800000u},
    {"v 1.4e-45", 0x1u},
    {"v 0.0000000000000000012345", 0x21b62e17u},
    {"v 1e0", 0x3f800000u},
    {"v 1e-0", 0x3f800000u},
    {"v +1", 0x3f800000u},
    {"v -0.5", 0xbf000000u},
    {"v -01.23e+02", 0xc2f60000u},
    {"v 8.76543219", 0x410c3f36u},
    {"v 0.099", 0x3dcac083u},
    {"v 0.01", 0x3c23d70au},
    {"v 1E+02", 0x42c80000u},
    {"v 1e+09", 0x4e6e6b28u},
    {"v 16777219", 0x4b800001u},
    {"v 16777217", 0x4b800000u},
    {"v 16777219.1", 0x4b800002u},
    {"v 16777218.9", 0x4b800001u},
    {"v 1.0000000596046448", 0x3f800001u},
    {"v 1.0000000596046447", 0x3f800000u},
    {"v 1.0000001788139344", 0x3f800002u},
    {"v 16777219.000000000000001", 0x4b800001u},
    {"v 0.00000011920928955078125", 0x34000000u},
    {"v 1.00000005960464477539064", 0x3f800000u},
    {"v 1.00000005960464477539061", 0x3f800000u},
    {"v 7.00649232e-46", 0x1u},
    {"v 1.00000017881393432617188", 0x3f800001u},
    {"v 100000001490116119384765625e-26", 0x3f800000u},
    {"v 3.5e+", 0x40600000u},
    {"v 3.5E-", 0x40600000u},
    {"v 1e2.2", 0x42c80000u},
    {"v 1e-45", 0x0u},
    {"v 1.0e-45", 0x0u},
    {"v 10e-46", 0x0u},
    {"v 1.1e-45", 0x1u},
    {"v 1.2e-45", 0x1u},
    {"v 1.25e-45", 0x1u},
    {"v 1.3e-45", 0x1u},
    {"v 1.5e-45", 0x1u},
    {"v 1.6e-45", 0x1u},
    {"v 1.7e-45", 0x1u},
    {"v 1.8e-45", 0x1u},
    {"v 1.9e-45", 0x1u},
    {"v 2e-45", 0x1u},
    {"v 2.1e-45", 0x1u},
    {"v 2.2e-45", 0x1u},
    {"v 3e-45", 0x2u},
    {"v 3.5e-45", 0x2u},
    {"v 4e-45", 0x3u},
    {"v 5e-45", 0x3u},
    {"v 7e-46", 0x0u},
    {"v 7.1e-46", 0x0u},
    {"v 7.5e-46", 0x0u},
    {"v 8e-46", 0x0u},
    {"v 9e-46", 0x0u},
    {"v 9.9e-46", 0x0u},
    {"v 1e-44", 0x7u},
    {"v 1e-43", 0x47u},
    {"v 1e-42", 0x2c9u},
    {"v 1e-41", 0x1be0u},
    {"v 1e-39", 0xae398u},
    {"v 1e-38", 7136238u},
    {"v 1e-37", 0x2081ceau},
    {"v 1e-36", 0x3aa2425u},
    {"v 1e-35", 0x554ad2eu},
    {"v 1e-20", 0x1e3ce508u},
    {"v 1e-4", 0x38d1b717u},
    {"v 16777219.5", 0x4b800001u},
    {"v 16777219.51", 0x4b800002u},
    {"v 16777219.9", 0x4b800002u},
    {"v 16777219.01", 0x4b800002u},
    {"v 16777219.001", 0x4b800002u},
    {"v 1.000000059604644775391", 0x3f800000u},
    {"v 1.0000000596046447754", 0x3f800001u},
    {"v 1.000000059604644776", 0x3f800001u},
    {"v 1.00000005960464478", 0x3f800001u},
    {"v 1.00000017881393432618187", 0x3f800001u},
    {"v 1.00000029802322387697312", 0x3f800002u},
    {"v 1.00000017881393432625187", 0x3f800002u},
    {"v 1.00000029802322387703312", 0x3f800003u},
    {"v 1.00000065565109252931687", 0x3f800006u},
    {"v ", 0x0u},
    {"v 1e2940", 0x7f800000u},
    {"v 1.0000000000000000000000000000000000000000000000000", 0x3f800000u},
    {"v 18446744073709551615e-19", 0x3fec1e4au},
    {"v 1.17549432e-38", 8388608u},
    {"v 1.1754943e-38", 8388607u},
    {"v 1.1754942e-38", 8388607u},
    {"v 1.174e-38", 8377944u},
    {"v 6.3e-39", 4495830u},
    {"v 6.4e-39", 4567192u},
    {"v 6.6e-39", 4709917u},
};

void check_numbers() {
    for (const auto& c : levels) {
        float level = 0;
        OrderArguments fields{c.text.substr(1)};
        (void)fields.number(level);
        if (std::bit_cast<uint32_t>(level) != c.bits)
            std::printf(
                "level %.*s: %08x\n",
                static_cast<int>(c.text.size()),
                c.text.data(),
                std::bit_cast<uint32_t>(level)
            );
        OA_CHECK(std::bit_cast<uint32_t>(level) == c.bits);
    }

    for (std::string_view text : {"m 0x10 2", "mA 0x10 inf"}) {
        OrderArguments fields{text.substr(text.find(' '))};
        OrderPoint point{1, 2, 3};
        OA_CHECK(!fields.point(point, 2));
        OA_CHECK(point.x == 1 && point.y == 2 && point.z == 3);
    }
    for (std::string_view text : {"inf", "nan", "infinity", "+", "."}) {
        float value = 1;
        OA_CHECK(!OrderArguments{text}.number(value));
        OA_CHECK(value == 1);
    }

    struct PointCase {
        std::string_view text;
        int32_t x, z;
    };

    constexpr PointCase points[] = {
        {"a 250.75 0x10", 16433152, 0},
        {"m 1e40 1", 0, 65536},
        {"A 2 3", 131072, 196608},
        {"p 5 7", 327680, 458752},
        {"m 1e+ 3", 65536, 196608},
        {"m 1+2", 65536, 131072}
    };
    for (const auto& c : points) {
        OrderArguments fields{c.text.substr(1)};
        OrderPoint point{};
        OA_CHECK(fields.point(point, 1));
        OA_CHECK(point.x == c.x && point.y == 0 && point.z == c.z);
        if (c.text.front() == 'p') {
            int32_t height = 0;
            OA_CHECK(!fields.ticks(height));
            OA_CHECK(height == 0);
        }
    }

    OrderPoint scaled{};
    OA_CHECK(OrderArguments{" 1.00001 -1.99999"}.point(scaled, 16));
    OA_CHECK(scaled.x == 1048576 && scaled.z == -2097136);

    struct WaitCase {
        std::string_view text;
        int32_t ticks, count;
    };

    constexpr WaitCase waits[] = {
        {"w 1d2 1.5f", 30, 0},
        {"w 2 99999999999", 60, 1215752191},
        {"w 2 4294967297", 60, 1},
        {"w -1.25 -4294967297", -37, -1},
        {"w 2e-1 +7", 6, 7},
        {"w 3.5f 8", 105, 0},
        {"w 1. 017", 30, 17},
        {"w 2 -8", 60, -8}
    };
    for (const auto& c : waits) {
        OrderArguments fields{c.text.substr(1)};
        int32_t ticks = 0;
        int32_t count = 0;
        OA_CHECK(fields.ticks(ticks));
        (void)fields.integer(count);
        OA_CHECK(ticks == c.ticks);
        OA_CHECK(count == c.count);
    }
    OrderArguments blank{" "};
    OA_CHECK(blank.name(false).empty());
    OA_CHECK(blank.remaining.empty());
    OrderArguments attack{" nan 1d2"};
    float x = 0;
    OA_CHECK(!attack.number(x));
    OA_CHECK(attack.name(true) == "nan");
    OA_CHECK(OrderArguments{" AZaz09._!"}.name(true) == "AZaz09._");
    OA_CHECK(OrderArguments{" A_.9-X"}.name(true) == "A_.9");
    OA_CHECK(OrderArguments{" Zinc_0"}.name(false) == "Zinc");
    OA_CHECK(OrderArguments{" Zinc.1"}.name(false) == "Zinc.1");
    OA_CHECK(OrderArguments{" [ABC"}.name(true).empty());
    OA_CHECK(OrderArguments{" a{"}.name(true) == "a");
    OA_CHECK(OrderArguments{" A@"}.name(true) == "A");
    OA_CHECK(OrderArguments{" az:"}.name(true) == "az");
    OA_CHECK(OrderArguments{" 99/"}.name(true) == "99");
}

// clang-format off
// Reference cases, generated: set kxvrzvtrzg, 17 cases. Do not edit by hand.
enum LookupPlacedBuffer : int8_t { lookup_placed_game, lookup_placed_mission, lookup_placed_lookup, lookup_placed_placed, lookup_placed_rows, lookup_placed_label, lookup_placed_units, lookup_placed_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LookupPlacedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LookupPlacedCase {
    const char* name{};
    LookupPlacedRef text_arg{};
    LookupPlacedRef lookup_arg{};
    LookupPlacedRef after{};
    uint8_t game_sea{};
    LookupPlacedRef game_mission{};
    uint32_t mission_scale{};
    LookupPlacedRef mission_rows{};
    uint32_t mission_length{};
    LookupPlacedRef lookup_units{};
    LookupPlacedRef placed_refs[3]{};
    LookupPlacedRef rows_type0{};
    LookupPlacedRef rows_id0{};
    LookupPlacedRef rows_type1{};
    LookupPlacedRef rows_id1{};
    LookupPlacedRef rows_type2{};
    LookupPlacedRef rows_id2{};
    uint8_t label_names[12]{};
    uint8_t text_word[8]{};
    LookupPlacedRef match{};
    LookupPlacedRef result{};
};
inline constexpr LookupPlacedCase lookup_placed_cases[] = {
    {"id", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {116u, 73u, 78u, 0u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 0}},
    {"type with id", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 73u, 78u, 67u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 0}},
    {"next", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 312}},
    {"last id", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 312}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 624}},
    {"end", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 624}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"different", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {84u, 105u, 110u, 0u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"missing", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {73u, 114u, 111u, 110u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"short", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {84u, 105u, 110u, 110u, 121u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"type", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {102u, 101u, 0u, 0u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 624}},
    {"missing slot", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{-1, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 312}},
    {"middle gap", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {-1, 0}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {lookup_placed_units, 624}},
    {"after gap", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 312}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 3u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {-1, 0}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"two", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 2u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {70u, 101u, 0u, 0u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"zero", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 0u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"zero after", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 0u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"negative", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {-1, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 4294967295u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
    {"negative after", {lookup_placed_text, 0}, {lookup_placed_lookup, 0}, {lookup_placed_units, 0}, 0u, {lookup_placed_mission, 0}, 1u, {lookup_placed_rows, 0}, 4294967295u, {lookup_placed_placed, 0}, {{lookup_placed_units, 0}, {lookup_placed_units, 312}, {lookup_placed_units, 624}}, {lookup_placed_label, 0}, {lookup_placed_label, 5}, {lookup_placed_label, 0}, {-1, 0}, {lookup_placed_label, 9}, {lookup_placed_label, 0}, {90u, 105u, 110u, 99u, 0u, 84u, 105u, 110u, 0u, 70u, 101u, 0u}, {90u, 105u, 110u, 99u, 0u, 0u, 0u, 0u}, {lookup_placed_game, 0}, {-1, 0}},
};
// End of reference cases kxvrzvtrzg.
// clang-format on

/// Resolve the recorded names through the same reference table as a loaded mission.
void check_placement_names() {
    for (const auto& row : lookup_placed_cases) {
        KingdomsUnit units[3]{};
        const auto unit = [&](LookupPlacedRef ref) -> KingdomsUnit* {
            if (ref.buffer == -1)
                return nullptr;
            OA_CHECK(ref.buffer == lookup_placed_units);
            return &units[static_cast<size_t>(ref.offset) / sizeof(KingdomsUnit)];
        };
        const char* names[13]{};
        const auto label = [&](LookupPlacedRef ref) -> oa_ref32 {
            if (ref.buffer == -1)
                return 0;
            OA_CHECK(ref.buffer == lookup_placed_label);
            const auto index = static_cast<oa_ref32>(ref.offset) + 1;
            names[index] = reinterpret_cast<const char*>(row.label_names) + ref.offset;
            return index;
        };
        const MissionPlacement schema[] = {
            {label(row.rows_type0), label(row.rows_id0)},
            {label(row.rows_type1), label(row.rows_id1)},
            {label(row.rows_type2), label(row.rows_id2)}
        };
        KingdomsUnit* const slots[] = {
            unit(row.placed_refs[0]), unit(row.placed_refs[1]), unit(row.placed_refs[2])
        };
        const PlacedUnits placed{schema, slots, names, std::bit_cast<int32_t>(row.mission_length)};
        const auto* text = reinterpret_cast<const char*>(row.text_word);
        OA_CHECK(find_placed_unit(text, placed, unit(row.after)) == unit(row.result));
    }
}

namespace lines {

// clang-format off
// Reference cases, generated: set jpvynzhrkx, 39 cases. Do not edit by hand.
enum MissionOrdersBuffer : int8_t { mission_orders_game, mission_orders_mission, mission_orders_lookup, mission_orders_placed, mission_orders_rows, mission_orders_label, mission_orders_units, mission_orders_text, mission_orders_unit, mission_orders_builder, mission_orders_scripts, mission_orders_names, mission_orders_ids };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionOrdersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MissionOrdersCase {
    const char* name{};
    MissionOrdersRef unit_arg{};
    MissionOrdersRef text_arg{};
    MissionOrdersRef lookup_arg{};
    uint32_t mission_scale{};
    uint32_t unit_flags{};
    uint32_t unit_motion{};
    uint32_t unit_level{};
    uint32_t builder_traits{};
    /// Bit pattern.
    uint32_t builder_cloak{};
    int16_t ids_items[2]{};
    MissionOrdersRef match{};
    MissionOrdersRef first_script{};
    MissionOrdersRef end_script{};
    /// Index into mission_orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_orders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MissionOrdersCase mission_orders_cases[] = {
    {"  ,,,, ", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 0, 0, 0, 0},
    {"?", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 0, 0, 0, 0},
    {"wa Zinc_ignored,wa,Wa missing", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 0, 1, 0, 3},
    {"WA,,Wa Zinc.", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 1, 1, 3, 2},
    {"i Zinc,I zInc,i missing", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 2, 0, 5, 2},
    {"d", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 2, 1, 7, 1},
    {"S", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 3, 1, 8, 1},
    {"s,D,wa", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 4, 1, 9, 3},
    {"bw 4,BW1 7,bw2 8,bw3 -9,bw4 3", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 5, 0, 12, 4},
    {"bW2,bw,bw ", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 5, 0, 16, 2},
    {"o 2 2", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 5, 1, 18, 0},
    {"O 0 0", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 6, 1, 18, 0},
    {"o 2 -1", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 7, 1, 18, 0},
    {"o 3 0", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 8, 0, 18, 0},
    {"o -1 2", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 8, 0, 18, 0},
    {"o 0 3", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 8, 1, 18, 0},
    {"o 1 2", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 9, 1, 18, 0},
    {"o 1", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 10, 1, 18, 0},
    {"o", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 11, 0, 18, 0},
    {"c", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 11, 0, 18, 0},
    {"Sxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx,wa", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 11, 1, 18, 2},
    {"Dxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx,wa", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 12, 1, 20, 2},
    {"B Zinc 5", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 13, 1, 22, 3},
    {"b tree", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 14, 1, 25, 3},
    {"C", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 1u, 1065353216u, 268435456u, 0xbf800000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 15, 0, 28, 0},
    {"C", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 1u, 1065353216u, 268435456u, 0x3fa00000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 15, 1, 28, 0},
    {"C", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 1u, 1065353216u, 268435456u, 0x7fc00000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 16, 0, 28, 0},
    {"wa", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777216u, 1u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 16, 0, 28, 2},
    {"b Missing 0", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 16, 0, 30, 1},
    {"O 1", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 4128800u, 1u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 16, 0, 31, 0},
    {"S", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777249u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 16, 1, 31, 1},
    {"C", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 0u, 1065353216u, 268435456u, 0x3f800000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 17, 1, 32, 0},
    {"o 0 2", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 18, 1, 32, 0},
    {"o 2 0", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 19, 1, 32, 0},
    {"o 1 3", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 20, 1, 32, 0},
    {"o 2 3", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 20906016u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 21, 1, 32, 0},
    {"I", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 22, 0, 32, 0},
    {"G", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 22, 0, 32, 0},
    {"B", {mission_orders_unit, 0}, {mission_orders_text, 0}, {mission_orders_lookup, 0}, 16u, 16777248u, 0u, 1065353216u, 268435456u, 0x00000000u, {1, 9}, {mission_orders_game, 0}, {mission_orders_scripts, 0}, {mission_orders_scripts, 250}, 22, 0, 32, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionOrdersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MissionOrdersChange mission_orders_changes[] = {
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 306, 0x3a},
    {mission_orders_unit, 306, 0x30},
    {mission_orders_unit, 306, 0x29},
    {mission_orders_unit, 306, 0x00},
    {mission_orders_unit, 306, 0x39},
    {mission_orders_unit, 306, 0x18},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 304, 0x00},
    {mission_orders_unit, 305, 0x02},
    {mission_orders_unit, 304, 0x01},
    {mission_orders_unit, 305, 0x02},
    {mission_orders_unit, 306, 0x38},
    {mission_orders_unit, 306, 0x32},
    {mission_orders_unit, 306, 0x18},
    {mission_orders_unit, 306, 0x29},
};
enum MissionOrdersCalled : uint8_t { mission_orders_calls_choice, mission_orders_calls_issue, mission_orders_calls_kind, mission_orders_calls_carry };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionOrdersCall {
    MissionOrdersCalled called{};
    uint8_t argument_count{};
    MissionOrdersRef arguments[11]{};
    MissionOrdersRef result{};
};
inline constexpr MissionOrdersCall mission_orders_calls[] = {
    {mission_orders_calls_issue, 11, {{mission_orders_placed, 9}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 20905988}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 20905988}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_carry, 5, {{mission_orders_unit, 0}, {mission_orders_units, 624}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {mission_orders_calls_carry, 5, {{mission_orders_unit, 0}, {mission_orders_units, 624}, {-1, 4294967295}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 6}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 4}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 4}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 6}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 3}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 3}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 3}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 8}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 4294967043}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 4294967287}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 3}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 3}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 260}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 20905988}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_kind, 1, {{-2, 0}}, {-1, 9}},
    {mission_orders_calls_issue, 11, {{-1, 2}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 9}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 20905988}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_kind, 1, {{-2, 0}}, {-1, 9}},
    {mission_orders_calls_issue, 11, {{-1, 2}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 9}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 20905988}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-2, 0}, {-1, 1}, {mission_orders_unit, 0}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{-1, 16777220}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {mission_orders_calls_kind, 1, {{-2, 0}}, {-1, 0}},
    {mission_orders_calls_issue, 11, {{mission_orders_text, 4}, {-1, 1}, {mission_orders_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jpvynzhrkx.
// clang-format on

enum Action { end, issue_script, choose, lookup, link_cargo };

enum Target { none, self, zinc };

struct Event {
    Action action{};
    uint8_t code{};
    const char* name{};
    Target target{};
    int32_t value{};
    int32_t count{};
    int32_t points_or_mark{};
    OrderPoint point{};
    OrderPoint last{};
};

struct NumericLine {
    const char* text{};
    int32_t scale{};
    uint32_t traits{};
    int16_t second_id{};
    uint8_t choice{};
    uint32_t flags{};
    uint32_t level{};
    Event events[7]{};
};

// Script arguments occupy just one byte. The point rows keep all three coordinates.
// clang-format off
constexpr uint8_t mission_script_bytes[] = {9, 9, 4, 9, 4, 6, 4, 4, 6, 9, 3, 3, 3, 3, 3, 3, 4, 9, 9, 4, 2, 4, 2, 4, 9, 4, 4};
constexpr const char* mission_types[] = {"Zinc", "tree", "Missing"};
constexpr NumericLine numeric_lines[] = {
    {"p 156 76, p 165 100 p 175 83,", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 9},
        {issue_script, 17, nullptr, none, 0, 0, 1, {163577856, 0, 79691776}},
        {choose, 9},
        {issue_script, 17, nullptr, none, 0, 0, 1, {173015040, 0, 104857600}},
    }},
    {"w 1800 30, a NPCPEAS, a NPCBEG", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 8, nullptr, none, 54000, 480, 0},
        {lookup, 9, "NPCPEAS"},
        {issue_script, 1, nullptr, none, 9, 0, 0},
        {lookup, 9, "NPCBEG"},
        {issue_script, 1, nullptr, none, 9, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"wa Zinc, w 0.5 -7", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 9, nullptr, zinc, 0, 0, 0},
        {issue_script, 8, nullptr, none, 15, -112, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"S, G Zinc", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 4, nullptr, none, 0, 0, 0},
        {choose, 7},
        {issue_script, 17, nullptr, zinc, 0, 0, 0},
    }},
    {"m 1.00001 -1.99999, w 10, MA 30.5 45", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, 0, 1, {1048576, 0, -2097136}},
        {issue_script, 8, nullptr, none, 300, 0, 0},
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, -1, 1, {31981568, 0, 47185920}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"a 2 3", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 3},
        {issue_script, 17, nullptr, none, 0, 0, 1, {2097152, 0, 3145728}},
    }},
    {"a Z_.9-C", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {lookup, 9, "Z_.9"},
        {issue_script, 1, nullptr, none, 9, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"A, a !", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
    }},
    {"m, MA 5, u 2, p 3", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
    }},
    {"m 1 2,P 8 7 2.75,w 1", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, 0, 1, {1048576, 0, 2097152}},
        {choose, 9},
        {issue_script, 17, nullptr, none, 82, 0, 1, {8388608, 0, 7340032}},
        {issue_script, 8, nullptr, none, 30, 0, 0},
    }},
    {"p 2 9 -1.25", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 9},
        {issue_script, 17, nullptr, none, -37, 0, 1, {2097152, 0, 9437184}},
    }},
    {"U 7.125 -4", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 5},
        {issue_script, 17, nullptr, none, 0, 0, 1, {7471104, 0, -4194304}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"r 5 8", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 12},
        {issue_script, 17, nullptr, none, 0, 0, 1, {5242880, 0, 8388608}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"R -1.5 2 7.5 8", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 12},
        {issue_script, 17, nullptr, none, 0, 0, 2, {-1572864, 0, 2097152}, {7864320, 0, 8388608}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"R 5 6 7", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
    }},
    {"w 1e+, w, w 12.5", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 8, nullptr, none, 30, 0, 0},
        {issue_script, 8, nullptr, none, 375, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"w -1.25 2147483647", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 8, nullptr, none, -37, -16, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"b Zinc 8 7.5 9", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {lookup, 9, "Zinc"},
        {issue_script, 5, nullptr, none, 9, 1, 1, {7864320, 0, 9437184}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"v -3.5", 16, 268435456u, 9, 17, 16777248u, 3227516928u, {
    }},
    {"v bad", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
    }},
    {"V -0", 16, 268435456u, 9, 17, 16777248u, 2147483648u, {
    }},
    {"v 1e-40", 16, 268435456u, 9, 17, 16777248u, 71362u, {
    }},
    {"O 1 1, m 1 3, d, P 42 5", 16, 268435456u, 9, 17, 17104896u, 1065353216u, {
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, 0, 1, {1048576, 0, 3145728}},
        {issue_script, 6, nullptr, none, 1, 0, 0},
        {choose, 9},
        {issue_script, 17, nullptr, none, 0, 0, 1, {44040192, 0, 5242880}},
    }},
    {"g Zinc, g Missing", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 7},
        {issue_script, 17, nullptr, zinc, 0, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"bw1 4, mA 9 10, i Zinc, wa Zinc", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 3, nullptr, none, 0, 4, 0},
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, -1, 1, {9437184, 0, 10485760}},
        {link_cargo, 0, nullptr, zinc, -1, 0, 1},
        {issue_script, 9, nullptr, zinc, 0, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"A Zinc, A Missing", 16, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {lookup, 0, "Zinc"},
        {choose, 3},
        {issue_script, 17, nullptr, zinc, 0, 0, 0},
        {lookup, 0, "Missing"},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"B Zinc 5 1 2", 16, 2048u, 9, 17, 16777216u, 1065353216u, {
        {lookup, 9, "Zinc"},
        {issue_script, 7, nullptr, none, 9, 1, 1, {1048576, 0, 2097152}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"B Zinc 5 1 2", 16, 268435456u, 3, 17, 16777248u, 1065353216u, {
        {lookup, 9, "Zinc"},
    }},
    {"B Zinc 5 1 2", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
        {lookup, 0, "Zinc"},
    }},
    {"B Zinc 5 1,B Zinc 4,B Zinc", 16, 268435456u, 9, 17, 16777248u, 1065353216u, {
    }},
    {"m 1 2,p 5 6,a 4 4,r 3 2,u 4 5,g Zinc", 16, 268435456u, 9, 0, 16777248u, 1065353216u, {
        {choose, 2},
        {choose, 9},
        {choose, 3},
        {choose, 12},
        {choose, 5},
        {choose, 7},
    }},
    {"m 1.00001 1.99999", 3, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {choose, 2},
        {issue_script, 17, nullptr, none, 0, 0, 1, {196608, 0, 393213}},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
    {"W 2.25 -8", 0, 268435456u, 9, 17, 16777216u, 1065353216u, {
        {issue_script, 8, nullptr, none, 67, 0, 0},
        {issue_script, 4, nullptr, none, 0, 0, 0},
    }},
};
// clang-format on

struct Fixture {
    KingdomsUnit recipient{};
    KingdomsUnit units[3]{};
    KingdomsUnitDef definition{};
    KingdomsPlayer seat{};
    const Event* next{};
    uint8_t choice_result{};

    const Event& take(Action action) {
        OA_CHECK(next->action == action);
        if (next->action == end)
            return *next;
        return *next++;
    }

    KingdomsUnit* resolve(Target target) {
        if (target == none)
            return nullptr;
        return target == zinc ? &units[2] : &recipient;
    }

    static uint8_t script_index(void* context, const char* name) {
        constexpr std::string_view scripts[] = {
            "",
            "ATTACKUTYPE",
            "BUILDINGBUILD",
            "BUILDWEAPON",
            "MAKESELECTABLE",
            "MOBILEBUILD",
            "SELFDESTRUCTFG",
            "VTOL_MobileBuild",
            "WAIT",
            "WAITFORATTACK"
        };
        for (uint8_t i = 1; i < std::size(scripts); ++i)
            if (scripts[i] == name)
                return i;
        auto& fixture = *static_cast<Fixture*>(context);
        const auto& event = fixture.take(choose);
        const std::string_view script(name);
        switch (event.code) {
        case 2:
            OA_CHECK(script == "MOVE_GROUND");
            break;
        case 3:
            OA_CHECK(script == "ATTACK_KAMIKAZE");
            break;
        case 5:
            OA_CHECK(script == "GROUND_UNLOAD");
            break;
        case 7:
            OA_CHECK(script == "FOLLOW_GROUND");
            break;
        case 9:
            OA_CHECK(script == "PATROL");
            break;
        case 12:
            OA_CHECK(script == "RECLAIM" || script == "RECLAIMAREA");
            break;
        default:
            OA_CHECK(false);
            break;
        }
        return fixture.choice_result;
    }

    static void issue_order(
        void* context,
        uint8_t script,
        int32_t mode,
        KingdomsUnit& unit,
        KingdomsUnit* target,
        const OrderPoint* point,
        int32_t value,
        int32_t count,
        int32_t extra,
        int32_t area,
        const OrderPoint* first,
        const OrderPoint* last
    ) {
        auto& fixture = *static_cast<Fixture*>(context);
        const auto& event = fixture.take(issue_script);
        OA_CHECK(script == event.code && mode == 1 && &unit == &fixture.recipient);
        OA_CHECK(target == fixture.resolve(event.target));
        OA_CHECK(value == event.value && count == event.count && extra == 0);
        OA_CHECK(area == (event.points_or_mark == 2 ? 1 : 0));
        OA_CHECK((point != nullptr) == (event.points_or_mark == 1));
        OA_CHECK((first != nullptr) == (event.points_or_mark == 2));
        OA_CHECK((last != nullptr) == (event.points_or_mark == 2));
        if (point)
            OA_CHECK(std::memcmp(point, &event.point, sizeof(OrderPoint)) == 0);
        if (first)
            OA_CHECK(std::memcmp(first, &event.point, sizeof(OrderPoint)) == 0);
        if (last)
            OA_CHECK(std::memcmp(last, &event.last, sizeof(OrderPoint)) == 0);
    }

    void run(const char* text, int32_t scale, std::span<const int16_t> ids) {
        static KingdomsGame game{};
        OrderChoiceView view{};
        definition.capability_flags = 0xbe0;
        definition.build_list_a = 2;
        seat.units_live = 1;
        seat.allied[0] = 1;
        units[2].flags = 0x1000000;
        OrderChoiceHooks choice{};
        choice.context = this;
        choice.script_index = script_index;
        choice.definition_of = [](void* context, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &static_cast<Fixture*>(context)->definition;
        };
        choice.seat_of = [](void* context, const KingdomsUnit&) {
            return &static_cast<Fixture*>(context)->seat;
        };
        choice.feature_can_reclaim = [](void*, const oa::kingdoms::sim::map::MapPlot*) -> uint32_t {
            return 1;
        };
        OrderTextHooks hooks{choice, game, view};
        hooks.issue_order = issue_order;
        hooks.find_unit_type_id = [](void* context, const char* name) -> uint16_t {
            const auto& event = static_cast<Fixture*>(context)->take(lookup);
            OA_CHECK(event.name && std::string_view(name) == event.name);
            return event.code;
        };
        hooks.send_carry_link = [](void* context,
                                   KingdomsUnit& cargo,
                                   KingdomsUnit& carrier,
                                   int32_t piece,
                                   int32_t extra,
                                   int32_t mark) {
            auto& fixture = *static_cast<Fixture*>(context);
            const auto& event = fixture.take(link_cargo);
            OA_CHECK(&cargo == &fixture.recipient && &carrier == fixture.resolve(event.target));
            OA_CHECK(piece == event.value && extra == event.count && mark == event.points_or_mark);
        };
        const MissionPlacement rows[] = {{0, 1}, {}, {1}};
        KingdomsUnit* const slots[] = {nullptr, &units[1], &units[2]};
        const char* const labels[] = {nullptr, "Zinc"};
        sim_parse_order_text(
            hooks, recipient, definition, ids, text, {rows, slots, labels, 3}, scale
        );
        OA_CHECK(next->action == end);
    }
};

Target target_of(MissionOrdersRef ref) {
    if (ref.buffer == mission_orders_unit)
        return self;
    if (ref.buffer == mission_orders_units) {
        OA_CHECK(ref.offset == 624);
        return zinc;
    }
    OA_CHECK(ref.buffer == -1 && ref.offset == 0);
    return none;
}

void check_lines() {
    size_t script{}, type{};
    for (const auto& row : mission_orders_cases) {
        Fixture fixture{};
        auto& unit = fixture.recipient;
        unit.flags = row.unit_flags;
        unit.motion = row.unit_motion;
        unit.level_override = std::bit_cast<float>(row.unit_level);
        fixture.definition.trait_flags = row.builder_traits;
        fixture.definition.cloak_cost = std::bit_cast<float>(row.builder_cloak);
        auto expected = unit;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = mission_orders_changes[row.first_change + i];
            OA_CHECK(change.buffer == mission_orders_unit);
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
        Event events[std::size(mission_orders_calls) + 1]{};
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = mission_orders_calls[row.first_call + i];
            const auto* args = call.arguments;
            if (call.called == mission_orders_calls_kind) {
                events[i] = {
                    lookup, static_cast<uint8_t>(call.result.offset), mission_types[type++]
                };
            } else if (call.called == mission_orders_calls_carry) {
                OA_CHECK(args[0].buffer == mission_orders_unit);
                events[i] = {
                    link_cargo,
                    0,
                    nullptr,
                    target_of(args[1]),
                    static_cast<int32_t>(args[2].offset),
                    static_cast<int32_t>(args[3].offset),
                    static_cast<int32_t>(args[4].offset)
                };
            } else {
                OA_CHECK(call.called == mission_orders_calls_issue);
                OA_CHECK(args[1].offset == 1 && args[2].buffer == mission_orders_unit);
                OA_CHECK(!args[4].offset && !args[7].offset && !args[8].offset);
                OA_CHECK(!args[9].offset && !args[10].offset);
                events[i] = {
                    issue_script,
                    mission_script_bytes[script++],
                    nullptr,
                    target_of(args[3]),
                    static_cast<int32_t>(args[5].offset),
                    static_cast<int32_t>(args[6].offset)
                };
            }
        }
        fixture.next = events;
        fixture.run(row.name, static_cast<int32_t>(row.mission_scale), row.ids_items);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof(unit)) == 0);
    }
    OA_CHECK(script == std::size(mission_script_bytes));
    OA_CHECK(type == std::size(mission_types));
    for (const auto& row : numeric_lines) {
        Fixture fixture{};
        auto& unit = fixture.recipient;
        unit.flags = 0x1000020;
        unit.motion = 1;
        unit.level_override = 1.0f;
        fixture.definition.trait_flags = row.traits;
        fixture.choice_result = row.choice;
        fixture.next = row.events;
        auto expected = unit;
        expected.flags = row.flags;
        expected.level_override = std::bit_cast<float>(row.level);
        const int16_t ids[] = {1, row.second_id};
        fixture.run(row.text, row.scale, ids);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof(unit)) == 0);
    }
}

} // namespace lines

} // namespace

int main() {
    check_boarding();
    lines::check_lines();
    check_placement_names();
    for (const auto name : order_text_not_implemented)
        std::printf("not implemented %.*s\n", static_cast<int>(name.size()), name.data());
    for (const auto& c : count_cargo_cases)
        check_cargo(c);
    for (const auto& c : cargo_size_cases)
        check_cargo(c);
    check_standing();
    check_builds();
    check_activity();
    check_weapons();
    check_numbers();
    check_choice();
#ifndef _WIN32
    expect_abort("bad index: mission placements\n", [] {
        const MissionPlacement rows[1]{};
        (void)find_placed_unit("Zinc", {rows, {}, {}, 1}, nullptr);
    });
    expect_abort("bad index: mission placements\n", [] {
        KingdomsUnit* slots[1]{};
        (void)find_placed_unit("Zinc", {{}, slots, {}, 1}, nullptr);
    });
    expect_abort("bad index: placement names\n", [] {
        KingdomsUnit unit{};
        KingdomsUnit* slots[] = {&unit};
        const MissionPlacement rows[] = {{1}};
        const char* const names[] = {nullptr};
        (void)find_placed_unit("Zinc", {rows, slots, names, 1}, nullptr);
    });
    expect_abort("bad index: carried units\n", [] {
        KingdomsUnit carrier{};
        carrier.chain = 1;
        (void)util_count_children(carrier, {&carrier, 1});
    });
    expect_abort("bad index: carried units\n", [] {
        KingdomsUnit carrier{};
        carrier.chain = 4097;
        (void)util_count_children(carrier, {&carrier, 1}, 4096);
    });
    expect_abort("bad index: unit definitions\n", [] {
        KingdomsUnit units[2]{};
        units[0].chain = 1;
        units[0].slot_index = 2;
        units[1].carrier = 2;
        (void)carried_cargo_size(units[0], units, {});
    });
    expect_abort("bad index: build list\n", [] {
        KingdomsUnitDef def{};
        def.build_list_a = 1;
        (void)build_list_has_type(def, {}, 1);
    });
    expect_abort("bad index: unit callbacks\n", [] {
        KingdomsUnit unit{};
        unit.callback_list = 1;
        KingdomsOrder nodes[1]{};
        notify_unit_callbacks(unit, nodes, 0, nullptr, nullptr);
    });
    expect_abort("missing call: unit callback\n", [] {
        KingdomsUnit unit{};
        unit.callback_list = 1;
        KingdomsOrder nodes[2]{};
        nodes[1].self = 1;
        notify_unit_callbacks(unit, nodes, 0, nullptr, nullptr);
    });
#endif
    return oa::test::check_exit_status();
}
