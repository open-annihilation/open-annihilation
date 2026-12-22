// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad, rolling its budgets, and ticking one builder.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <vector>
#include <string_view>

using namespace oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::features::ShoreGroups;

namespace {
constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_structure = 0x02000000u;
constexpr uint32_t k_held = 0x1000u;
constexpr uint32_t k_ready = 0x20u;
constexpr uint32_t k_armed = 0x08000000u;

struct Placed {
    SquadState state{};
    BuildSquad builder{};
    KingdomsUnit* storage[16]{};
    WorldPoint at{};
    uint8_t anchor_byte = 1;

    void resize(uint32_t count) {
        state.units_begin = builder.state * 65536;
        state.units_end = state.units_begin + count * 4;
    }
};

enum class Action { drop, assign, issue, seek, gate, mark, insert, open };

struct Call {
    Action action{};
    const KingdomsUnit* unit{};
    int32_t argument{};
    bool operator==(const Call&) const = default;
};

struct World {
    BuilderTickHooks hooks{};
    BuildSquadTable group{};
    Placed placed[99]{};
    KingdomsPlayer player{};
    KingdomsUnitDef definitions[16]{};
    KingdomsWeapon weapon{};
    KingdomsUnit carrier{};
    KingdomsOrder order{};
    ScriptKind kind{};
    OrderPieceEnv pieces{};
    BuilderGather gather{};
    KingdomsUnit* accepted[4]{};
    MotionSiteLists lists{};
    const KingdomsUnit* with_lists{};
    std::vector<Call> calls{};
    std::vector<const KingdomsUnit*> weapons{};
    int32_t opened = 21;
    int32_t high = 51;
    int32_t order_slot = 81;
    int32_t builds{};
    int32_t inserts{};
    int32_t mark_calls{};
    WorldPoint inserted{};
    int32_t insert_seat{};
    bool overflow{};
    bool shrink{};
};

World* active = nullptr;
KingdomsGame* game = nullptr;

void bind(World& world) {
    active = &world;
    world.group.seat = 1;
    world.group.seat_index = 3;
    world.player.index = 3;
    for (uint32_t i = 1; i < 99; ++i) {
        world.group.squads[i] = i;
        auto& placed = world.placed[i];
        placed.builder.table = 1;
        placed.builder.state = i;
        placed.state.seat = 2;
        placed.state.number = static_cast<int32_t>(i);
    }
    auto& hooks = world.hooks;
    auto& links = hooks.build.links;
    links.seat_at = [](void*, oa_ref32 id) {
        OA_CHECK(id == 1);
        return &active->player;
    };
    links.table_at = [](void*, oa_ref32 id) {
        OA_CHECK(id == 1);
        return &active->group;
    };
    links.squad_at = [](void*, oa_ref32 id) -> BuildSquad* {
        return id && id < 99 ? &active->placed[id].builder : nullptr;
    };
    links.state_at = [](void*, oa_ref32 id) -> SquadState* {
        return id && id < 99 ? &active->placed[id].state : nullptr;
    };
    links.list_entry = [](void*, oa_ref32 pos) {
        OA_CHECK(pos % 4 == 0);
        return pos / 4;
    };
    links.unit_at = [](void*, oa_ref32 entry) -> KingdomsUnit* {
        const auto slot = entry / 16384;
        const auto index = active->overflow ? 0 : entry % 16384;
        if (slot >= 99 || index >= 16)
            return nullptr;
        return active->placed[slot].storage[index];
    };
    hooks.squad.unit_definition = [](void*, const KingdomsUnit& u) -> const KingdomsUnitDef* {
        return &active->definitions[u.def];
    };
    hooks.squad.assign_squad = [](void*, KingdomsUnit& u, int32_t slot) {
        active->calls.push_back({Action::assign, &u, slot});
    };
    hooks.squad.unit_carrier = [](void*, const KingdomsUnit& u) {
        active->carrier.flags = u.carrier == 1 ? 0x04000000u : 0;
        return &active->carrier;
    };
    world.order.marks = 8;
    hooks.squad.order_at = [](void*, oa_ref32) -> const KingdomsOrder* { return &active->order; };
    hooks.squad.slot_weapon =
        [](void*, const KingdomsUnit& u, int32_t slot) -> const KingdomsWeapon* {
        OA_CHECK(slot == 0);
        active->weapons.push_back(&u);
        return &active->weapon;
    };
    hooks.build.squad_position = [](void*, const BuildSquad& squad, WorldPoint& pos) {
        auto& p = active->placed[squad.state];
        pos = p.at;
        return p.anchor_byte;
    };
    hooks.build.order_at = [](void*, oa_ref32 id) {
        active->order.kind = static_cast<uint8_t>(id);
        return &active->order;
    };
    hooks.build.order_kind = [](void*, uint8_t kind) -> const ScriptKind* {
        active->calls.push_back({Action::mark, nullptr, kind});
        ++active->mark_calls;
        active->kind.code = kind == 3 ? 1 : active->mark_calls == 3 ? 2 : 0;
        return &active->kind;
    };
    hooks.motion_site_lists = [](void*, const KingdomsUnit& u) -> const MotionSiteLists* {
        return active->with_lists == &u ? &active->lists : nullptr;
    };
    hooks.build.pieces = &world.pieces;
    hooks.gather = &world.gather;
    world.gather.accepted = {world.accepted, 0, 4};
}

void reset() {
    static World world;
    world = {};
    bind(world);
}

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive | k_ready;
    unit.health = 3;
    unit.motion = 1;
    return unit;
}

BuildSite site_at(uint8_t live, int16_t cell_x, int16_t cell_z) {
    BuildSite site{};
    site.live = live;
    const uint32_t packed = static_cast<uint16_t>(cell_x) |
                            (static_cast<uint32_t>(static_cast<uint16_t>(cell_z)) << 16);
    std::memcpy(static_cast<void*>(&site.tile), &packed, sizeof packed);
    return site;
}
} // namespace

// Supply the other orders units' entry points at link time. The roster
// queries use the real class, ready-count, weapon and average routines.
namespace oa::kingdoms::sim::orders {

void sim_issue_building_build(
    BuildSquad& squad,
    KingdomsUnit& unit,
    uint32_t flag,
    KingdomsGame&,
    uint32_t&,
    const BuildSiteHooks&
) {
    active->calls.push_back({Action::issue, &unit, static_cast<int32_t>(flag)});
    if (active->shrink)
        active->placed[squad.state].resize(1);
}

void sim_seek_build_site(
    BuildSquad&, KingdomsUnit& unit, uint32_t flag, KingdomsGame&, uint32_t&, const BuildSiteHooks&
) {
    active->calls.push_back({Action::seek, &unit, static_cast<int32_t>(flag)});
}

void sim_gate_building_build(
    const BuildSquad&, KingdomsUnit& unit, const KingdomsGame&, uint32_t&, const BuildSiteHooks&
) {
    active->calls.push_back({Action::gate, &unit});
}

// The roster queries share a library object with nearby reactions. A builder
// tick must never reach the reaction's piece lookup or either queue call.
uint32_t sim_current_piece_flags(const KingdomsUnit*, const OrderPieceStore&) noexcept {
    OA_CHECK(false);
    return 0;
}

int32_t sim_issue_pickup(
    uint8_t,
    int32_t,
    int32_t,
    KingdomsUnit&,
    KingdomsUnit*,
    const int32_t*,
    int32_t,
    int32_t,
    int32_t,
    int32_t,
    OrderQueueEnv&
) noexcept {
    OA_CHECK(false);
    return 0;
}

int32_t sim_queue_chosen_order(
    KingdomsUnit&, KingdomsUnit&, int32_t, const int32_t*, int32_t, int32_t, OrderQueueEnv&
) noexcept {
    OA_CHECK(false);
    return 0;
}

void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env) {
    OA_CHECK(&env == &active->pieces);
    active->calls.push_back({Action::drop, &unit, static_cast<int32_t>(flag)});
}

int32_t open_builder_slot(BuildSquadTable& table, const BuildSiteHooks&) {
    OA_CHECK(&table == &active->group);
    active->calls.push_back({Action::open, nullptr, active->opened});
    if (active->opened)
        active->placed[active->opened].state.values[5] = 0;
    return active->opened;
}

int32_t find_empty_high_squad_slot(const BuildSquadTable& table, const SquadLinks&) {
    OA_CHECK(&table == &active->group);
    return active->high;
}

int32_t sim_first_empty_high_slot(const BuildSquadTable& table, const SquadLinks& links) noexcept {
    OA_CHECK(&table == &active->group && &links == &active->hooks.build.links);
    for (int slot = 81; slot < active->order_slot; ++slot) {
        OA_CHECK(!squad_list_empty(active->placed[slot].state));
    }
    OA_CHECK(squad_list_empty(active->placed[active->order_slot].state));
    return active->order_slot;
}

int32_t read_picture_build_dword(int32_t seat, SeatPicture* const*) noexcept {
    OA_CHECK(seat == 3);
    return active->builds;
}

uint8_t
build_search_radius(const BuildSquad&, int32_t mode, int32_t& radius, const BuildSiteHooks&) {
    OA_CHECK(mode == 0 || mode == 2);
    radius = mode == 0 ? 1120 : 560;
    return 1;
}

int32_t any_unit_inside_radius(
    int32_t side, const WorldPoint& point, int32_t radius, SeatPicture* const*
) noexcept {
    OA_CHECK(radius == 1120);
    OA_CHECK(side == 3);
    OA_CHECK(point.x == 0 && point.y == 0 && point.z == 0);
    return 0;
}

int32_t build_spacing_scaled(int32_t mode) noexcept {
    OA_CHECK(mode == 1);
    return 50;
}

void sim_insert_sorted(
    int32_t seat,
    const WorldPoint& point,
    int32_t spacing,
    int32_t ignored,
    NearbyUnitList& out,
    SeatPicture* const*
) noexcept {
    OA_CHECK(ignored == 0);
    OA_CHECK(point.y == 0);
    OA_CHECK(&out == &active->gather.accepted && out.count == 0);
    active->inserted = point;
    active->insert_seat = seat;
    active->calls.push_back({Action::insert, nullptr, spacing});
    out.count = active->inserts;
}
} // namespace oa::kingdoms::sim::orders

namespace {
// Reference cases, generated: set xzmxxgghgy, 6 cases. Do not edit by hand.
enum ClaimPrimaryBuffer : int8_t {
    claim_primary_builder,
    claim_primary_squad,
    claim_primary_primary,
    claim_primary_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimPrimaryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimPrimaryCase {
    ClaimPrimaryRef self{};
    int32_t index{};
    int32_t squad_site{};
    ClaimPrimaryRef primary_start{};
    ClaimPrimaryRef primary_end{};
    ClaimPrimaryRef alternate_start{};
    ClaimPrimaryRef alternate_end{};
    uint8_t result{};
    /// Index into claim_primary_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClaimPrimaryCase claim_primary_cases[] = {
    {{claim_primary_builder, 0},
     -1,
     7,
     {claim_primary_primary, 0},
     {claim_primary_primary, 202},
     {claim_primary_alternate, 0},
     {claim_primary_alternate, 202},
     0u,
     0,
     0},
    {{claim_primary_builder, 0},
     0,
     7,
     {claim_primary_primary, 0},
     {claim_primary_primary, 202},
     {claim_primary_alternate, 0},
     {claim_primary_alternate, 202},
     1u,
     0,
     1},
    {{claim_primary_builder, 0},
     1,
     7,
     {claim_primary_primary, 0},
     {claim_primary_primary, 202},
     {claim_primary_alternate, 0},
     {claim_primary_alternate, 202},
     0u,
     1,
     0},
    {{claim_primary_builder, 0},
     2,
     7,
     {claim_primary_primary, 0},
     {claim_primary_primary, 202},
     {claim_primary_alternate, 0},
     {claim_primary_alternate, 202},
     0u,
     1,
     0},
    {{claim_primary_builder, 0},
     2,
     7,
     {claim_primary_primary, 0},
     {claim_primary_primary, 303},
     {claim_primary_alternate, 0},
     {claim_primary_alternate, 303},
     1u,
     1,
     1},
    {{claim_primary_builder, 0}, 0, 7, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimPrimaryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimPrimaryChange claim_primary_changes[] = {
    {claim_primary_squad, 12, 0x01},
    {claim_primary_squad, 12, 0x03},
};

// End of reference cases xzmxxgghgy.
// Reference cases, generated: set nkwqhgkxhz, 6 cases. Do not edit by hand.
enum ClaimAlternateBuffer : int8_t {
    claim_alternate_builder,
    claim_alternate_squad,
    claim_alternate_primary,
    claim_alternate_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimAlternateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimAlternateCase {
    ClaimAlternateRef self{};
    int32_t index{};
    int32_t squad_site{};
    ClaimAlternateRef primary_start{};
    ClaimAlternateRef primary_end{};
    ClaimAlternateRef alternate_start{};
    ClaimAlternateRef alternate_end{};
    uint8_t result{};
    /// Index into claim_alternate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClaimAlternateCase claim_alternate_cases[] = {
    {{claim_alternate_builder, 0},
     -1,
     7,
     {claim_alternate_primary, 0},
     {claim_alternate_primary, 202},
     {claim_alternate_alternate, 0},
     {claim_alternate_alternate, 202},
     0u,
     0,
     0},
    {{claim_alternate_builder, 0},
     0,
     7,
     {claim_alternate_primary, 0},
     {claim_alternate_primary, 202},
     {claim_alternate_alternate, 0},
     {claim_alternate_alternate, 202},
     1u,
     0,
     4},
    {{claim_alternate_builder, 0},
     1,
     7,
     {claim_alternate_primary, 0},
     {claim_alternate_primary, 202},
     {claim_alternate_alternate, 0},
     {claim_alternate_alternate, 202},
     0u,
     4,
     0},
    {{claim_alternate_builder, 0},
     2,
     7,
     {claim_alternate_primary, 0},
     {claim_alternate_primary, 202},
     {claim_alternate_alternate, 0},
     {claim_alternate_alternate, 202},
     0u,
     4,
     0},
    {{claim_alternate_builder, 0},
     2,
     7,
     {claim_alternate_primary, 0},
     {claim_alternate_primary, 303},
     {claim_alternate_alternate, 0},
     {claim_alternate_alternate, 303},
     1u,
     4,
     4},
    {{claim_alternate_builder, 0}, 0, 7, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 8, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimAlternateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimAlternateChange claim_alternate_changes[] = {
    {claim_alternate_squad, 12, 0xff},
    {claim_alternate_squad, 13, 0xff},
    {claim_alternate_squad, 14, 0xff},
    {claim_alternate_squad, 15, 0xff},
    {claim_alternate_squad, 12, 0xfd},
    {claim_alternate_squad, 13, 0xff},
    {claim_alternate_squad, 14, 0xff},
    {claim_alternate_squad, 15, 0xff},
};

// End of reference cases nkwqhgkxhz.
// Reference cases, generated: set wwwvnggmhq, 8 cases. Do not edit by hand.
enum LoadSiteBuffer : int8_t {
    load_site_builder,
    load_site_squad,
    load_site_primary,
    load_site_alternate,
    load_site_cell
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadSiteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadSiteCase {
    LoadSiteRef self{};
    LoadSiteRef destination{};
    int32_t squad_site{};
    int32_t cell_value{};
    LoadSiteRef primary_start{};
    LoadSiteRef primary_end{};
    LoadSiteRef alternate_start{};
    LoadSiteRef alternate_end{};
    uint8_t result{};
    /// Index into load_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LoadSiteCase load_site_cases[] = {
    {{load_site_builder, 0},
     {load_site_cell, 0},
     0,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     0,
     0},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     1,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     1u,
     0,
     2},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     -1,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     1u,
     2,
     2},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     2,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     4,
     0},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     -2,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     4,
     0},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     3,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     4,
     0},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     -3,
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     4,
     0},
    {{load_site_builder, 0},
     {load_site_cell, 0},
     (-2147483647 - 1),
     99,
     {load_site_primary, 0},
     {load_site_primary, 202},
     {load_site_alternate, 0},
     {load_site_alternate, 202},
     0u,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadSiteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadSiteChange load_site_changes[] = {
    {load_site_cell, 0, 0x01},
    {load_site_cell, 2, 0x02},
    {load_site_cell, 0, 0xff},
    {load_site_cell, 1, 0xff},
};

// End of reference cases wwwvnggmhq.
// Reference cases, generated: set zrmmkhkgss, 4 cases. Do not edit by hand.
enum SquadPositionBuffer : int8_t {
    squad_position_builder,
    squad_position_squad,
    squad_position_primary,
    squad_position_alternate,
    squad_position_point
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadPositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadPositionCase {
    SquadPositionRef self{};
    SquadPositionRef destination{};
    int32_t squad_site{};
    int32_t point_at[3]{};
    SquadPositionRef primary_start{};
    SquadPositionRef primary_end{};
    SquadPositionRef alternate_start{};
    SquadPositionRef alternate_end{};
    uint8_t result{};
    /// Index into squad_position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SquadPositionCase squad_position_cases[] = {
    {{squad_position_builder, 0},
     {squad_position_point, 0},
     1,
     {7, 8, 9},
     {squad_position_primary, 0},
     {squad_position_primary, 202},
     {squad_position_alternate, 0},
     {squad_position_alternate, 202},
     1u,
     0,
     4,
     0,
     0},
    {{squad_position_builder, 0},
     {squad_position_point, 0},
     -1,
     {7, 8, 9},
     {squad_position_primary, 0},
     {squad_position_primary, 202},
     {squad_position_alternate, 0},
     {squad_position_alternate, 202},
     1u,
     4,
     5,
     0,
     0},
    {{squad_position_builder, 0},
     {squad_position_point, 0},
     0,
     {7, 8, 9},
     {squad_position_primary, 0},
     {squad_position_primary, 202},
     {squad_position_alternate, 0},
     {squad_position_alternate, 202},
     0u,
     9,
     0,
     0,
     1},
    {{squad_position_builder, 0},
     {squad_position_point, 0},
     0,
     {7, 8, 9},
     {squad_position_primary, 0},
     {squad_position_primary, 202},
     {squad_position_alternate, 0},
     {squad_position_alternate, 202},
     1u,
     9,
     5,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SquadPositionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SquadPositionChange squad_position_changes[] = {
    {squad_position_point, 0, 0x00},
    {squad_position_point, 2, 0x18},
    {squad_position_point, 8, 0x00},
    {squad_position_point, 10, 0x28},
    {squad_position_point, 0, 0x00},
    {squad_position_point, 2, 0xf8},
    {squad_position_point, 3, 0xff},
    {squad_position_point, 8, 0x00},
    {squad_position_point, 10, 0x08},
    {squad_position_point, 0, 0x00},
    {squad_position_point, 2, 0x05},
    {squad_position_point, 4, 0x00},
    {squad_position_point, 8, 0x00},
    {squad_position_point, 10, 0x03},
};

enum SquadPositionCalled : uint8_t { squad_position_calls_average };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SquadPositionCall {
    SquadPositionCalled called{};
    uint8_t argument_count{};
    SquadPositionRef arguments[3]{};
    SquadPositionRef result{};
};

inline constexpr SquadPositionCall squad_position_calls[] = {
    {squad_position_calls_average,
     3,
     {{squad_position_builder, 0}, {squad_position_point, 0}, {-1, 0}},
     {-1, 0}},
    {squad_position_calls_average,
     3,
     {{squad_position_builder, 0}, {squad_position_point, 0}, {-1, 0}},
     {-1, 1}},
};

// End of reference cases zrmmkhkgss.
// Reference cases, generated: set tvpmhsntvw, 13 cases. Do not edit by hand.
enum RivalRollBuffer : int8_t {
    rival_roll_builder,
    rival_roll_squad,
    rival_roll_table,
    rival_roll_viewer,
    rival_roll_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RivalRollRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RivalRollCase {
    RivalRollRef self{};
    int32_t squad_number{};
    int32_t squad_quotas[4]{};
    uint16_t match_limit{};
    uint8_t match_status{};
    RivalRollRef world{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into rival_roll_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RivalRollCase rival_roll_cases[] = {
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     0u,
     1u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     0,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 5, 7, 9},
     0u,
     1u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     4,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     50u,
     3u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     8,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     70u,
     2u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     12,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     100u,
     1u,
     {rival_roll_match, 0},
     1u,
     true,
     1458777923u,
     16,
     1},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     200u,
     1u,
     {rival_roll_match, 0},
     37u,
     true,
     1253351235u,
     17,
     1},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     100u,
     1u,
     {rival_roll_match, 0},
     19u,
     true,
     1929362918u,
     18,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     400u,
     4u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     22,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     0u,
     1u,
     {rival_roll_match, 0},
     19u,
     true,
     1919523336u,
     26,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     0u,
     1u,
     {rival_roll_match, 0},
     4u,
     true,
     404110176u,
     30,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     11u,
     1u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     34,
     4},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     65535u,
     1u,
     {rival_roll_match, 0},
     1u,
     true,
     1458777923u,
     38,
     1},
    {{rival_roll_builder, 0},
     1,
     {3, 2, 7, 9},
     30u,
     0u,
     {rival_roll_match, 0},
     1u,
     true,
     1457850878u,
     39,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RivalRollChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RivalRollChange rival_roll_changes[] = {
    {rival_roll_squad, 32, 0xf1}, {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff},
    {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0xec}, {rival_roll_squad, 33, 0xff},
    {rival_roll_squad, 34, 0xff}, {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0xe7},
    {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff}, {rival_roll_squad, 35, 0xff},
    {rival_roll_squad, 32, 0xce}, {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff},
    {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0x31}, {rival_roll_squad, 32, 0x2f},
    {rival_roll_squad, 32, 0xd1}, {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff},
    {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0xf1}, {rival_roll_squad, 33, 0xff},
    {rival_roll_squad, 34, 0xff}, {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0xf1},
    {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff}, {rival_roll_squad, 35, 0xff},
    {rival_roll_squad, 32, 0xfe}, {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff},
    {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0xf1}, {rival_roll_squad, 33, 0xff},
    {rival_roll_squad, 34, 0xff}, {rival_roll_squad, 35, 0xff}, {rival_roll_squad, 32, 0x31},
    {rival_roll_squad, 32, 0xf1}, {rival_roll_squad, 33, 0xff}, {rival_roll_squad, 34, 0xff},
    {rival_roll_squad, 35, 0xff},
};

// End of reference cases tvpmhsntvw.
// Reference cases, generated: set httvswmgkq, 4 cases. Do not edit by hand.
enum RollFiveBuffer : int8_t { roll_five_builder, roll_five_squad };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollFiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollFiveCase {
    RollFiveRef self{};
    int32_t squad_number{};
    int32_t squad_quotas[4]{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into roll_five_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RollFiveCase roll_five_cases[] = {
    {{roll_five_builder, 0}, 1, {3, 9, 2, 8}, 1u, true, 470211272u, 0, 4},
    {{roll_five_builder, 0}, 1, {3, 9, 5, 8}, 1u, true, 470211272u, 4, 4},
    {{roll_five_builder, 0}, 1, {3, 9, 2, 8}, 2u, true, 768218109u, 8, 1},
    {{roll_five_builder, 0}, 1, {3, 9, 2, 8}, 97u, true, 1209737180u, 9, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollFiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollFiveChange roll_five_changes[] = {
    {roll_five_squad, 36, 0xf1},
    {roll_five_squad, 37, 0xff},
    {roll_five_squad, 38, 0xff},
    {roll_five_squad, 39, 0xff},
    {roll_five_squad, 36, 0xe2},
    {roll_five_squad, 37, 0xff},
    {roll_five_squad, 38, 0xff},
    {roll_five_squad, 39, 0xff},
    {roll_five_squad, 36, 0x04},
    {roll_five_squad, 36, 0xfe},
    {roll_five_squad, 37, 0xff},
    {roll_five_squad, 38, 0xff},
    {roll_five_squad, 39, 0xff},
};

// End of reference cases httvswmgkq.
// Reference cases, generated: set ypyxjzhpqq, 3 cases. Do not edit by hand.
enum RollSixBuffer : int8_t { roll_six_builder, roll_six_squad };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollSixRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollSixCase {
    RollSixRef self{};
    int32_t squad_number{};
    int32_t squad_quotas[4]{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into roll_six_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RollSixCase roll_six_cases[] = {
    {{roll_six_builder, 0}, 1, {3, 9, 7, 2}, 1u, true, 101027544u, 0, 4},
    {{roll_six_builder, 0}, 1, {3, 9, 7, 5}, 1u, true, 101027544u, 4, 4},
    {{roll_six_builder, 0}, 1, {3, 9, 7, 2}, 5u, true, 846803449u, 8, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollSixChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollSixChange roll_six_changes[] = {
    {roll_six_squad, 40, 0xfd},
    {roll_six_squad, 41, 0xff},
    {roll_six_squad, 42, 0xff},
    {roll_six_squad, 43, 0xff},
    {roll_six_squad, 40, 0xfa},
    {roll_six_squad, 41, 0xff},
    {roll_six_squad, 42, 0xff},
    {roll_six_squad, 43, 0xff},
    {roll_six_squad, 40, 0x04},
};

// End of reference cases ypyxjzhpqq.
// Reference cases, generated: set svtsvnzyht, 2 cases. Do not edit by hand.
enum AllRollsBuffer : int8_t {
    all_rolls_builder,
    all_rolls_squad,
    all_rolls_table,
    all_rolls_viewer,
    all_rolls_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllRollsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllRollsCase {
    AllRollsRef self{};
    int32_t squad_number{};
    int32_t squad_quotas[4]{};
    uint16_t match_limit{};
    uint8_t match_status{};
    AllRollsRef world{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into all_rolls_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AllRollsCase all_rolls_cases[] = {
    {{all_rolls_builder, 0},
     1,
     {3, 4, 7, 9},
     50u,
     3u,
     {all_rolls_match, 0},
     1u,
     true,
     1264817709u,
     0,
     6},
    {{all_rolls_builder, 0},
     1,
     {3, 2, 7, 9},
     0u,
     1u,
     {all_rolls_match, 0},
     27u,
     true,
     1165789917u,
     6,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllRollsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AllRollsChange all_rolls_changes[] = {
    {all_rolls_squad, 32, 0xdd},
    {all_rolls_squad, 33, 0xff},
    {all_rolls_squad, 34, 0xff},
    {all_rolls_squad, 35, 0xff},
    {all_rolls_squad, 36, 0x18},
    {all_rolls_squad, 40, 0x0f},
    {all_rolls_squad, 32, 0xfd},
    {all_rolls_squad, 33, 0xff},
    {all_rolls_squad, 34, 0xff},
    {all_rolls_squad, 35, 0xff},
    {all_rolls_squad, 36, 0xfa},
    {all_rolls_squad, 37, 0xff},
    {all_rolls_squad, 38, 0xff},
    {all_rolls_squad, 39, 0xff},
    {all_rolls_squad, 40, 0x05},
};

// End of reference cases svtsvnzyht.
// Reference cases, generated: set pzrpmhhwrm, 3 cases. Do not edit by hand.
enum BuilderInitBuffer : int8_t {
    builder_init_builder,
    builder_init_squad,
    builder_init_table,
    builder_init_viewer,
    builder_init_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuilderInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuilderInitCase {
    BuilderInitRef self{};
    BuilderInitRef group{};
    BuilderInitRef state{};
    int32_t squad_number{};
    int32_t squad_quotas[4]{};
    uint16_t match_limit{};
    uint8_t match_status{};
    BuilderInitRef world{};
    uint32_t seed{};
    BuilderInitRef result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into builder_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BuilderInitCase builder_init_cases[] = {
    {{builder_init_builder, 0},
     {builder_init_table, 0},
     {builder_init_squad, 0},
     1,
     {0, 0, 0, 0},
     0u,
     1u,
     {builder_init_match, 0},
     1u,
     {builder_init_builder, 0},
     true,
     1264817709u,
     0,
     7},
    {{builder_init_builder, 0},
     {builder_init_table, 0},
     {builder_init_squad, 0},
     0,
     {0, 0, 0, 0},
     0u,
     1u,
     {builder_init_match, 0},
     1u,
     {builder_init_builder, 0},
     true,
     1264817709u,
     7,
     6},
    {{builder_init_builder, 0},
     {builder_init_table, 0},
     {builder_init_squad, 0},
     2,
     {0, 0, 0, 0},
     0u,
     1u,
     {builder_init_match, 0},
     1u,
     {builder_init_builder, 0},
     true,
     1264817709u,
     13,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuilderInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuilderInitChange builder_init_changes[] = {
    {builder_init_squad, 16, 0x02}, {builder_init_squad, 20, 0x03}, {builder_init_squad, 24, 0x01},
    {builder_init_squad, 28, 0x02}, {builder_init_squad, 32, 0x02}, {builder_init_squad, 36, 0x01},
    {builder_init_squad, 40, 0x02}, {builder_init_squad, 16, 0x02}, {builder_init_squad, 20, 0x02},
    {builder_init_squad, 24, 0x01}, {builder_init_squad, 32, 0x01}, {builder_init_squad, 36, 0x01},
    {builder_init_squad, 40, 0x02}, {builder_init_squad, 16, 0x02}, {builder_init_squad, 20, 0x02},
    {builder_init_squad, 24, 0x01}, {builder_init_squad, 32, 0x01}, {builder_init_squad, 36, 0x01},
    {builder_init_squad, 40, 0x02},
};

// End of reference cases pzrpmhhwrm.
template <class Record, class Case, class Change>
void check_changes(
    const Record& before,
    const Record& after,
    const Case& sample,
    const Change* changes,
    int8_t buffer
) {
    unsigned char expected[sizeof(Record)];
    std::memcpy(expected, &before, sizeof expected);
    for (uint32_t n = 0; n < sample.change_count; ++n) {
        const Change& change = changes[sample.first_change + n];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof expected);
        if (change.offset < sizeof expected) {
            expected[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(&after, expected, sizeof expected) == 0);
}

void check_sites() {
    // The extra live record must stay invisible until the table grows.
    const BuildSite primary[3] = {site_at(1, 1, 2), {}, site_at(1, 0, 0)};
    const BuildSite alternate[3] = {site_at(1, -1, 0), {}, site_at(1, 0, 0)};
    const BuildSiteTables tables{{primary, primary + 2}, {alternate, alternate + 2}};
    auto span = [](const BuildSite* first, int64_t bytes) {
        return bytes == 0 ? BuildSiteSpan{} : BuildSiteSpan{first, first + bytes / 101};
    };
    Placed& self = active->placed[1];
    self.resize(0);
    for (const auto& sample : claim_primary_cases) {
        self.state.values[0] = sample.squad_site;
        const auto before = self.state;
        const auto sites = span(primary, sample.primary_end.offset);
        OA_CHECK(sim_claim_build_site(self.state, sites, sample.index) == sample.result);
        check_changes(before, self.state, sample, claim_primary_changes, claim_primary_squad);
    }
    for (const auto& sample : claim_alternate_cases) {
        self.state.values[0] = sample.squad_site;
        const auto before = self.state;
        const auto sites = span(alternate, sample.alternate_end.offset);
        OA_CHECK(sim_claim_alt_build_site(self.state, sites, sample.index) == sample.result);
        check_changes(before, self.state, sample, claim_alternate_changes, claim_alternate_squad);
    }
    for (const auto& sample : load_site_cases) {
        self.state.values[0] = sample.squad_site;
        int32_t cell = sample.cell_value;
        OA_CHECK(sim_load_build_site(self.state, tables, &cell) == sample.result);
        check_changes(sample.cell_value, cell, sample, load_site_changes, load_site_cell);
    }
    KingdomsUnit unit = living();
    unit.pos_x = 327680;
    unit.pos_z = 196608;
    self.storage[0] = &unit;
    for (const auto& sample : squad_position_cases) {
        self.state.values[0] = sample.squad_site;
        if (sample.call_count != 0) {
            const auto& call = squad_position_calls[sample.first_call];
            OA_CHECK(call.called == squad_position_calls_average);
            OA_CHECK(call.arguments[0].buffer == squad_position_builder);
            OA_CHECK(call.arguments[1].buffer == squad_position_point);
            OA_CHECK(call.arguments[2].offset == 0);
            self.resize(call.result.offset == 0 ? 0 : 1);
        }
        int32_t point[3];
        std::memcpy(point, sample.point_at, sizeof point);
        OA_CHECK(
            sim_squad_anchor_position(self.builder, point, tables, active->hooks) == sample.result
        );
        check_changes(sample.point_at, point, sample, squad_position_changes, squad_position_point);
    }
    self.resize(0);
    self.storage[0] = nullptr;
}

template <class Case>
void prepare_roll(const Case& sample) {
    auto& state = active->placed[1].state;
    state.number = sample.squad_number;
    for (int i = 0; i < 8; ++i) {
        state.values[i] = i >= 1 && i <= 4 ? sample.squad_quotas[i - 1] : 0;
    }
}

void set_rivals(uint16_t limit, uint8_t status) {
    for (int seat = 0; seat < 11; ++seat) {
        game->players[seat] = {};
    }
    auto set = [](int seat, uint16_t units, uint8_t kind, uint8_t index) {
        auto& player = game->players[seat];
        player.occupied = 1;
        player.unit_limit = units;
        player.status = kind;
        player.index = index;
    };
    set(0, 500, 4, 0);
    set(1, 200, 1, 1);
    game->players[1].occupied = 0;
    set(2, 160, 1, 10);
    set(3, 120, 1, 7);
    active->player.allied[7] = 1;
    set(9, limit, status, 9);
    set(10, 499, 2, 6);
}

void check_budgets() {
    Placed& self = active->placed[1];
    const auto original = self;
    constexpr int32_t limits[] = {10, 10, 50, 70, 100, 200, 100, 10, 10, 10, 11, 65535, 10};
    int index = 0;
    for (const auto& sample : rival_roll_cases) {
        prepare_roll(sample);
        set_rivals(sample.match_limit, sample.match_status);
        OA_CHECK(builder_rival_limit(active->player, *game) == limits[index]);
        ++index;
        const auto before = self.state;
        uint32_t seed = sample.seed;
        sim_roll_cat4_budget(self.builder, *game, seed, active->hooks);
        OA_CHECK(seed == sample.seed_after);
        check_changes(before, self.state, sample, rival_roll_changes, rival_roll_squad);
    }
    for (const auto& sample : roll_five_cases) {
        prepare_roll(sample);
        const auto before = self.state;
        uint32_t seed = sample.seed;
        sim_roll_cat5_budget(self.state, seed);
        OA_CHECK(seed == sample.seed_after);
        check_changes(before, self.state, sample, roll_five_changes, roll_five_squad);
    }
    for (const auto& sample : roll_six_cases) {
        prepare_roll(sample);
        const auto before = self.state;
        uint32_t seed = sample.seed;
        sim_roll_cat6_budget(self.state, seed);
        OA_CHECK(seed == sample.seed_after);
        check_changes(before, self.state, sample, roll_six_changes, roll_six_squad);
    }
    for (const auto& sample : all_rolls_cases) {
        prepare_roll(sample);
        set_rivals(sample.match_limit, sample.match_status);
        const auto before = self.state;
        uint32_t seed = sample.seed;
        sim_roll_squad_budgets(self.builder, *game, seed, active->hooks);
        OA_CHECK(seed == sample.seed_after);
        check_changes(before, self.state, sample, all_rolls_changes, all_rolls_squad);
    }
    const uint8_t saved_seat = active->group.seat_index;
    active->group.seat_index = 6;
    for (const auto& sample : builder_init_cases) {
        prepare_roll(sample);
        set_rivals(sample.match_limit, sample.match_status);
        const auto before = self.state;
        self.builder = {};
        self.builder.wake_tick = 12345;
        uint32_t seed = sample.seed;
        auto& built = sim_init_builder_squad(self.builder, 1, 1, *game, seed, active->hooks);
        OA_CHECK(&built == &self.builder);
        OA_CHECK(built.table == 1);
        OA_CHECK(built.state == 1);
        OA_CHECK(built.wake_tick == 0);
        OA_CHECK(built.seat_index == 6);
        OA_CHECK(seed == sample.seed_after);
        check_changes(before, self.state, sample, builder_init_changes, builder_init_squad);
    }
    active->group.seat_index = saved_seat;
    active->player.allied[7] = 0;
    self = original;
    for (int seat = 0; seat < 11; ++seat) {
        game->players[seat] = {};
    }
}

// Reference cases, generated: set hxkysgxxxg, 4 cases. Do not edit by hand.
enum NearestBuffer : int8_t {
    nearest_group,
    nearest_operations,
    nearest_point,
    nearest_weapon,
    nearest_empty,
    nearest_empty_state,
    nearest_own,
    nearest_own_state,
    nearest_near,
    nearest_near_state,
    nearest_near_list,
    nearest_near_unit,
    nearest_far,
    nearest_far_state,
    nearest_far_list,
    nearest_far_unit,
    nearest_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NearestRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NearestCase {
    NearestRef table{};
    NearestRef target{};
    int32_t minimum{};
    int32_t point_pos[3]{};
    uint16_t weapon_damage{};
    int32_t near_unit_pos[3]{};
    int32_t far_unit_pos[3]{};
    uint32_t definition_builds{};
    uint32_t definition_traits{};
    int32_t result{};
    /// Index into nearest_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NearestCase nearest_cases[] = {
    {{nearest_group, 0},
     {nearest_point, 0},
     0,
     {0, 0, 720896},
     5u,
     {0, 0, 720896},
     {0, 720896, 589824},
     0u,
     0u,
     1,
     0,
     0},
    {{nearest_group, 0},
     {nearest_point, 0},
     5,
     {0, 0, 720896},
     5u,
     {0, 0, 720896},
     {0, 720896, 589824},
     0u,
     0u,
     1,
     0,
     2},
    {{nearest_group, 0},
     {nearest_point, 0},
     6,
     {0, 0, 720896},
     5u,
     {0, 0, 720896},
     {0, 720896, 589824},
     0u,
     0u,
     0,
     2,
     2},
    {{nearest_group, 0},
     {nearest_point, 0},
     0,
     {0, 0, 720896},
     5u,
     {0, 720896, 589824},
     {0, 720896, 589824},
     0u,
     0u,
     1,
     4,
     0},
};

enum NearestCalled : uint8_t { nearest_calls_weapon_sum };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NearestCall {
    NearestCalled called{};
    uint8_t argument_count{};
    NearestRef arguments[2]{};
    NearestRef result{};
};

inline constexpr NearestCall nearest_calls[] = {
    {nearest_calls_weapon_sum, 2, {{nearest_near, 0}, {-1, 0}}, {-1, 5}},
    {nearest_calls_weapon_sum, 2, {{nearest_far, 0}, {-1, 0}}, {-1, 5}},
    {nearest_calls_weapon_sum, 2, {{nearest_near, 0}, {-1, 0}}, {-1, 5}},
    {nearest_calls_weapon_sum, 2, {{nearest_far, 0}, {-1, 0}}, {-1, 5}},
};

// End of reference cases hxkysgxxxg.
// Reference cases, generated: set ggqhqrppst, 2 cases. Do not edit by hand.
enum Under2Buffer : int8_t {
    under2_group,
    under2_operations,
    under2_nodes,
    under2_empty,
    under2_empty_state,
    under2_own,
    under2_own_state,
    under2_own_list,
    under2_own_unit,
    under2_near,
    under2_near_state,
    under2_near_list,
    under2_near_unit,
    under2_far,
    under2_far_state,
    under2_far_list,
    under2_far_unit,
    under2_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct Under2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct Under2Case {
    Under2Ref self{};
    uint8_t nodes_mark{};
    int32_t own_unit_pos[3]{};
    int32_t near_state_quota{};
    int32_t near_unit_pos[3]{};
    int32_t far_state_quota{};
    int32_t far_unit_pos[3]{};
    uint32_t definition_builds{};
    uint32_t definition_traits{};
    int32_t result{};
};

inline constexpr Under2Case under2_cases[] = {
    {{under2_own, 0}, 8u, {0, 0, 655360}, 2, {0, 0, 720896}, 2, {0, 720896, 589824}, 1u, 0u, 1},
    {{under2_own, 0}, 8u, {0, 0, 655360}, 1, {0, 0, 720896}, 2, {0, 720896, 589824}, 1u, 0u, 20},
};

// End of reference cases ggqhqrppst.
// Reference cases, generated: set ryvsyrnngr, 2 cases. Do not edit by hand.
enum Under4Buffer : int8_t {
    under4_group,
    under4_operations,
    under4_empty,
    under4_empty_state,
    under4_own,
    under4_own_state,
    under4_own_list,
    under4_own_unit,
    under4_near,
    under4_near_state,
    under4_near_list,
    under4_near_unit,
    under4_far,
    under4_far_state,
    under4_far_list,
    under4_far_unit,
    under4_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct Under4Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct Under4Case {
    Under4Ref self{};
    int32_t own_unit_pos[3]{};
    int32_t near_state_quota{};
    int32_t near_unit_pos[3]{};
    int32_t far_state_quota{};
    int32_t far_unit_pos[3]{};
    uint32_t definition_builds{};
    uint32_t definition_traits{};
    int32_t result{};
};

inline constexpr Under4Case under4_cases[] = {
    {{under4_own, 0}, {0, 0, 655360}, 2, {0, 0, 720896}, 2, {0, 720896, 589824}, 0u, 0u, 1},
    {{under4_own, 0}, {0, 0, 655360}, 1, {0, 0, 720896}, 2, {0, 720896, 589824}, 0u, 0u, 20},
};

// End of reference cases ryvsyrnngr.
// Reference cases, generated: set mjhkspqhnk, 2 cases. Do not edit by hand.
enum Under5Buffer : int8_t {
    under5_group,
    under5_operations,
    under5_empty,
    under5_empty_state,
    under5_own,
    under5_own_state,
    under5_own_list,
    under5_own_unit,
    under5_near,
    under5_near_state,
    under5_near_list,
    under5_near_unit,
    under5_far,
    under5_far_state,
    under5_far_list,
    under5_far_unit,
    under5_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct Under5Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct Under5Case {
    Under5Ref self{};
    int32_t own_unit_pos[3]{};
    int32_t near_state_quota{};
    int32_t near_unit_pos[3]{};
    int32_t far_state_quota{};
    int32_t far_unit_pos[3]{};
    uint32_t definition_builds{};
    uint32_t definition_traits{};
    int32_t result{};
};

inline constexpr Under5Case under5_cases[] = {
    {{under5_own, 0}, {0, 0, 655360}, 2, {0, 0, 720896}, 2, {0, 720896, 589824}, 0u, 2048u, 1},
    {{under5_own, 0}, {0, 0, 655360}, 1, {0, 0, 720896}, 2, {0, 720896, 589824}, 0u, 2048u, 20},
};

// End of reference cases mjhkspqhnk.
// Reference cases, generated: set swqryzsrzk, 2 cases. Do not edit by hand.
enum TakeBuffer : int8_t {
    take_builder,
    take_state,
    take_roster,
    take_definition,
    take_store,
    take_unit0,
    take_unit1,
    take_unit2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TakeCase {
    TakeRef self{};
    int32_t slot{};
    int32_t count{};
    int32_t category{};
    uint8_t flag{};
    uint32_t definition_damage{};
    int16_t unit0_health{};
    int16_t unit1_health{};
    int16_t unit2_health{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into take_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TakeCase take_cases[] = {
    {{take_builder, 0}, 4, 2, 0, 1u, 100000u, -1, -1, -1, 6u, true, 1694851494u, 0, 11},
    {{take_builder, 0}, 4, 2, 0, 0u, 4u, 2, 3, -1, 6u, true, 100842u, 11, 7},
};

enum TakeCalled : uint8_t {
    take_calls_reserve,
    take_calls_release,
    take_calls_assign,
    take_calls_drop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TakeCall {
    TakeCalled called{};
    uint8_t argument_count{};
    TakeRef arguments[2]{};
    TakeRef result{};
};

inline constexpr TakeCall take_calls[] = {
    {take_calls_reserve, 1, {{-1, 4}}, {take_store, 0}},
    {take_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {take_calls_reserve, 1, {{-1, 8}}, {take_store, 8}},
    {take_calls_release, 1, {{take_store, 0}}, {-1, 0}},
    {take_calls_reserve, 1, {{-1, 16}}, {take_store, 24}},
    {take_calls_release, 1, {{take_store, 8}}, {-1, 0}},
    {take_calls_drop, 2, {{take_unit0, 0}, {-1, 0}}, {-1, 0}},
    {take_calls_assign, 2, {{take_unit0, 0}, {-1, 4}}, {-1, 0}},
    {take_calls_drop, 2, {{take_unit1, 0}, {-1, 0}}, {-1, 0}},
    {take_calls_assign, 2, {{take_unit1, 0}, {-1, 4}}, {-1, 0}},
    {take_calls_release, 1, {{take_store, 24}}, {-1, 0}},
    {take_calls_reserve, 1, {{-1, 4}}, {take_store, 0}},
    {take_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {take_calls_reserve, 1, {{-1, 8}}, {take_store, 8}},
    {take_calls_release, 1, {{take_store, 0}}, {-1, 0}},
    {take_calls_assign, 2, {{take_unit1, 0}, {-1, 4}}, {-1, 0}},
    {take_calls_assign, 2, {{take_unit2, 0}, {-1, 4}}, {-1, 0}},
    {take_calls_release, 1, {{take_store, 8}}, {-1, 0}},
};
// End of reference cases swqryzsrzk.

// Reference cases, generated: set kqyhvwshhv, 8 cases. Do not edit by hand.
enum StageBuffer : int8_t {
    stage_builder,
    stage_state,
    stage_roster,
    stage_definition,
    stage_store,
    stage_unit0,
    stage_unit1,
    stage_group,
    stage_dest,
    stage_destination,
    stage_bare,
    stage_motion,
    stage_sites,
    stage_keys,
    stage_primary,
    stage_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StageCase {
    StageRef self{};
    int32_t slot{};
    int32_t count{};
    int32_t category{};
    uint8_t flag{};
    int32_t state_site{};
    uint32_t definition_damage{};
    int16_t unit0_health{};
    int16_t unit1_health{};
    int32_t destination_site{};
    StageRef motion_sites{};
    StageRef sites_primary_end{};
    StageRef sites_alternate_end{};
    uint32_t keys_primary[2]{};
    uint32_t keys_alternate[2]{};
    uint32_t seed{};
    StageRef primary_begin{};
    StageRef primary_end{};
    StageRef alternate_begin{};
    StageRef alternate_end{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into stage_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StageCase stage_cases[] = {
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     -1,
     {stage_sites, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     0,
     7},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     1,
     {stage_sites, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {40u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     7,
     7},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     -1,
     {stage_sites, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {40u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     14,
     5},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     -1,
     {stage_sites, 0},
     {stage_keys, 8},
     {stage_keys, 28},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     19,
     5},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     -1,
     {stage_sites, 0},
     {stage_keys, 12},
     {stage_keys, 24},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     24,
     5},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     0,
     4u,
     3,
     3,
     -1,
     {-1, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     false,
     0,
     29,
     0},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     0,
     {-1, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     false,
     0,
     29,
     0},
    {{stage_builder, 0},
     4,
     1,
     0,
     1u,
     1,
     4u,
     3,
     3,
     -1,
     {-1, 0},
     {stage_keys, 12},
     {stage_keys, 28},
     {41u, 42u},
     {41u, 43u},
     1u,
     {stage_primary, 0},
     {stage_primary, 202},
     {stage_alternate, 0},
     {stage_alternate, 202},
     true,
     16807u,
     29,
     7},
};

enum StageCalled : uint8_t {
    stage_calls_reserve,
    stage_calls_release,
    stage_calls_assign,
    stage_calls_drop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageCall {
    StageCalled called{};
    uint8_t argument_count{};
    StageRef arguments[2]{};
    StageRef result{};
};

inline constexpr StageCall stage_calls[] = {
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_drop, 2, {{stage_unit1, 0}, {-1, 0}}, {-1, 0}},
    {stage_calls_assign, 2, {{stage_unit1, 0}, {-1, 4}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_drop, 2, {{stage_unit1, 0}, {-1, 0}}, {-1, 0}},
    {stage_calls_assign, 2, {{stage_unit1, 0}, {-1, 4}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 4}}, {stage_store, 0}},
    {stage_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {stage_calls_reserve, 1, {{-1, 8}}, {stage_store, 8}},
    {stage_calls_release, 1, {{stage_store, 0}}, {-1, 0}},
    {stage_calls_drop, 2, {{stage_unit1, 0}, {-1, 0}}, {-1, 0}},
    {stage_calls_assign, 2, {{stage_unit1, 0}, {-1, 4}}, {-1, 0}},
    {stage_calls_release, 1, {{stage_store, 8}}, {-1, 0}},
};

// End of reference cases kqyhvwshhv.
// Reference cases, generated: set jsjkwkvmmp, 9 cases. Do not edit by hand.
enum GatherBuffer : int8_t {
    gather_builder,
    gather_state,
    gather_roster,
    gather_definition,
    gather_store,
    gather_unit0,
    gather_unit1,
    gather_nodes,
    gather_operations,
    gather_group,
    gather_dest,
    gather_destination,
    gather_motion,
    gather_sites,
    gather_keys,
    gather_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GatherRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GatherCase {
    GatherRef self{};
    int32_t slot{};
    int32_t threshold{};
    int32_t state_site{};
    GatherRef unit0_node{};
    int32_t unit0_pos[3]{};
    uint8_t nodes_mark{};
    GatherRef motion_sites{};
    GatherRef sites_primary_end{};
    GatherRef sites_alternate_end{};
    int16_t alternate_first_z{};
    int16_t alternate_second_z{};
    uint32_t seed{};
    GatherRef alternate_begin{};
    GatherRef alternate_end{};
    uint8_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into gather_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gather_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GatherCase gather_cases[] = {
    {{gather_builder, 0},
     6,
     6,
     0,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {-1, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     1u,
     false,
     0,
     0,
     4,
     0,
     6},
    {{gather_builder, 0},
     6,
     5,
     0,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {-1, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     0u,
     false,
     0,
     4,
     0,
     6,
     5},
    {{gather_builder, 0},
     6,
     (-2147483647 - 1),
     0,
     {gather_nodes, 0},
     {524288, 0, 38273024},
     8u,
     {-1, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     1u,
     true,
     16807u,
     4,
     4,
     11,
     8},
    {{gather_builder, 0},
     6,
     6,
     0,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {-1, 0},
     {-1, 0},
     {gather_keys, 28},
     1,
     71,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     0u,
     false,
     0,
     8,
     0,
     19,
     3},
    {{gather_builder, 0},
     6,
     6,
     0,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {gather_sites, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     0u,
     false,
     0,
     8,
     0,
     22,
     3},
    {{gather_builder, 0},
     6,
     6,
     0,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {-1, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     36,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     1u,
     false,
     0,
     8,
     4,
     25,
     6},
    {{gather_builder, 0},
     6,
     6,
     -1,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {gather_sites, 0},
     {-1, 0},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     1u,
     false,
     0,
     12,
     4,
     31,
     6},
    {{gather_builder, 0},
     6,
     6,
     -1,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {gather_sites, 0},
     {gather_keys, 8},
     {gather_keys, 28},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     0u,
     false,
     0,
     16,
     0,
     37,
     3},
    {{gather_builder, 0},
     6,
     6,
     -1,
     {-1, 0},
     {524288, 0, 38273024},
     8u,
     {gather_sites, 0},
     {-1, 0},
     {gather_keys, 24},
     0,
     72,
     1u,
     {gather_alternate, 0},
     {gather_alternate, 202},
     0u,
     false,
     0,
     16,
     0,
     40,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GatherChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GatherChange gather_changes[] = {
    {gather_destination, 12, 0xfe},
    {gather_destination, 13, 0xff},
    {gather_destination, 14, 0xff},
    {gather_destination, 15, 0xff},
    {gather_destination, 12, 0xfe},
    {gather_destination, 13, 0xff},
    {gather_destination, 14, 0xff},
    {gather_destination, 15, 0xff},
    {gather_destination, 12, 0xff},
    {gather_destination, 13, 0xff},
    {gather_destination, 14, 0xff},
    {gather_destination, 15, 0xff},
    {gather_destination, 12, 0xfe},
    {gather_destination, 13, 0xff},
    {gather_destination, 14, 0xff},
    {gather_destination, 15, 0xff},
};

enum GatherCalled : uint8_t {
    gather_calls_reserve,
    gather_calls_release,
    gather_calls_assign,
    gather_calls_insert
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GatherCall {
    GatherCalled called{};
    uint8_t argument_count{};
    GatherRef arguments[5]{};
    GatherRef result{};
};

inline constexpr GatherCall gather_calls[] = {
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_insert, 5, {{-1, 4}, {-2, 0}, {-1, 50}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {gather_calls_assign, 2, {{gather_unit0, 0}, {-1, 6}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 24}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_insert, 5, {{-1, 4}, {-2, 0}, {-1, 50}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 24}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 8}}, {gather_store, 8}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_insert, 5, {{-1, 4}, {-2, 0}, {-1, 50}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {gather_calls_assign, 2, {{gather_unit1, 0}, {-1, 6}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 24}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 8}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_insert, 5, {{-1, 4}, {-2, 0}, {-1, 50}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {gather_calls_assign, 2, {{gather_unit0, 0}, {-1, 6}}, {-1, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_insert, 5, {{-1, 4}, {-2, 0}, {-1, 50}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {gather_calls_assign, 2, {{gather_unit0, 0}, {-1, 6}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 24}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
    {gather_calls_reserve, 1, {{-1, 4}}, {gather_store, 0}},
    {gather_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {gather_calls_release, 1, {{gather_store, 0}}, {-1, 0}},
};
// End of reference cases jsjkwkvmmp.

// Reference cases, generated: set znntswytrp, 2 cases. Do not edit by hand.
enum EmptyBuilderTickBuffer : int8_t {
    empty_builder_tick_helper,
    empty_builder_tick_squad,
    empty_builder_tick_match
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptyBuilderTickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptyBuilderTickCase {
    const char* name{};
    EmptyBuilderTickRef builder{};
    EmptyBuilderTickRef helper_state{};
    uint32_t helper_wake_tick{};
    int32_t squad_site{};
    uint32_t match_tick{};
    EmptyBuilderTickRef game{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into empty_builder_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr EmptyBuilderTickCase empty_builder_tick_cases[] = {
    {"empty squad",
     {empty_builder_tick_helper, 0},
     {empty_builder_tick_squad, 0},
     0u,
     1,
     100u,
     {empty_builder_tick_match, 0},
     1u,
     true,
     16807u,
     0,
     2},
    {"wrapped wake",
     {empty_builder_tick_helper, 0},
     {empty_builder_tick_squad, 0},
     80u,
     -1,
     4294967287u,
     {empty_builder_tick_match, 0},
     17u,
     true,
     285719u,
     2,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EmptyBuilderTickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EmptyBuilderTickChange empty_builder_tick_changes[] = {
    {empty_builder_tick_helper, 12, 0x7a},
    {empty_builder_tick_squad, 12, 0x00},
    {empty_builder_tick_helper, 12, 0x23},
    {empty_builder_tick_squad, 12, 0x00},
    {empty_builder_tick_squad, 13, 0x00},
    {empty_builder_tick_squad, 14, 0x00},
    {empty_builder_tick_squad, 15, 0x00},
};

// End of reference cases znntswytrp.
void put(int slot, KingdomsUnit& unit, const int32_t position[3]) {
    auto& placed = active->placed[slot];
    placed.storage[0] = &unit;
    placed.resize(1);
    placed.at = {position[0], position[1], position[2]};
}

template <typename Sample, typename Query>
void check_under(const Sample& sample, int quota, Query query) {
    reset();
    auto unit = living();
    if constexpr (requires { sample.nodes_mark; }) {
        unit.node_list = 1;
        active->order.marks = sample.nodes_mark;
    } else {
        unit.flags |= k_armed;
    }
    auto& def = active->definitions[0];
    def.max_damage = 4;
    def.build_list_a = sample.definition_builds;
    def.trait_flags = sample.definition_traits;
    put(2, unit, sample.own_unit_pos);
    put(1, unit, sample.near_unit_pos);
    put(20, unit, sample.far_unit_pos);
    active->placed[1].state.values[quota] = sample.near_state_quota;
    active->placed[20].state.values[quota] = sample.far_state_quota;
    auto& self = active->placed[2];
    OA_CHECK(query(self.builder, active->hooks) == sample.result);
    self.anchor_byte = 0;
    OA_CHECK(query(self.builder, active->hooks) == 0);
}

void check_searches() {
    for (const auto& sample : nearest_cases) {
        reset();
        KingdomsUnit a = living();
        a.flags |= k_armed;
        auto b = a;
        put(1, a, sample.near_unit_pos);
        put(20, b, sample.far_unit_pos);
        active->weapon.damage_default = sample.weapon_damage;
        OA_CHECK(
            sim_nearest_squad_slot(
                active->group, sample.point_pos, sample.minimum, active->hooks
            ) == sample.result
        );
        std::vector<const KingdomsUnit*> expected;
        for (uint32_t i = 0; i < sample.call_count; ++i) {
            const auto& call = nearest_calls[sample.first_call + i];
            expected.push_back(call.arguments[0].buffer == nearest_near ? &a : &b);
            OA_CHECK(call.arguments[1].offset == 0 && call.result.offset == sample.weapon_damage);
        }
        OA_CHECK(active->weapons == expected);
        active->placed[1].at = active->placed[20].at;
        OA_CHECK(sim_nearest_squad_slot(active->group, sample.point_pos, 0, active->hooks) == 1);
        active->placed[1].anchor_byte = 0;
        OA_CHECK(sim_nearest_squad_slot(active->group, sample.point_pos, 0, active->hooks) == 20);
    }
    for (const auto& c : under2_cases)
        check_under(c, 1, sim_nearest_under_quota_cat2);
    for (const auto& c : under4_cases)
        check_under(c, 2, sim_nearest_under_quota_cat4);
    for (const auto& c : under5_cases)
        check_under(c, 3, sim_nearest_under_quota_cat5);
}

// Only the drop and assignment calls cross the boundary of the bounded store.
template <class Sample, class Calls, class Called>
void check_moves(
    const Sample& sample,
    const Calls& calls,
    Called drop,
    Called assign,
    int first,
    KingdomsUnit* units
) {
    std::vector<Call> expected;
    for (uint32_t i = 0; i < sample.call_count; ++i) {
        const auto& call = calls[sample.first_call + i];
        if (call.called != drop && call.called != assign)
            continue;
        expected.push_back(
            {call.called == drop ? Action::drop : Action::assign,
             &units[call.arguments[0].buffer - first],
             static_cast<int32_t>(call.arguments[1].offset)}
        );
    }
    OA_CHECK(active->calls == expected);
}

void check_moves() {
    for (const auto& c : take_cases) {
        reset();
        auto& self = active->placed[1];
        KingdomsUnit units[]{living(), living(), living()};
        units[0].health = c.unit0_health;
        units[1].health = c.unit1_health;
        units[2].health = c.unit2_health;
        for (int i = 0; i < 3; ++i)
            self.storage[i] = &units[i];
        self.resize(3);
        active->definitions[0].max_damage = c.definition_damage;
        auto seed = c.seed;
        sim_take_squad_units(
            self.builder, c.slot, c.count, c.category, c.flag, seed, active->hooks
        );
        OA_CHECK(seed == c.seed_after);
        check_moves(c, take_calls, take_calls_drop, take_calls_assign, take_unit0, units);
    }
    for (const auto& c : stage_cases) {
        reset();
        auto& self = active->placed[1];
        KingdomsUnit units[]{living(), living()};
        units[0].health = c.unit0_health;
        units[1].health = c.unit1_health;
        self.storage[0] = &units[0];
        self.storage[1] = &units[1];
        self.resize(2);
        active->definitions[0].max_damage = c.definition_damage;
        self.state.values[0] = c.state_site;
        active->placed[c.slot].state.values[0] = c.destination_site;
        if (c.motion_sites.buffer == stage_sites)
            active->with_lists = &units[1];
        ShoreGroups primary[2]{}, alternate[2]{};
        for (size_t i = 0; i < 2; ++i) {
            primary[i].centre = static_cast<int32_t>(c.keys_primary[i]);
            alternate[i].centre = static_cast<int32_t>(c.keys_alternate[i]);
        }
        active->lists.primary = std::span(primary).first((c.sites_primary_end.offset - 4) / 4);
        active->lists.alternate =
            std::span(alternate).first((c.sites_alternate_end.offset - 20) / 4);
        BuildSite sites[2]{};
        BuildSiteTables tables{{sites, sites + 2}, {sites, sites + 2}};
        auto seed = c.seed;
        sim_stage_squad_units(
            self.builder, c.slot, c.count, c.category, c.flag, seed, tables, active->hooks
        );
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        check_moves(c, stage_calls, stage_calls_drop, stage_calls_assign, stage_unit0, units);
    }
}

void check_gather() {
    for (const auto& c : gather_cases) {
        reset();
        auto& self = active->placed[1];
        auto& dest = active->placed[c.slot].state;
        const auto before = dest;
        KingdomsUnit units[]{living(), living()};
        units[0].node_list = c.unit0_node.buffer == gather_nodes;
        units[1].node_list = 1;
        units[0].seat_byte = units[1].seat_byte = 4;
        put(1, units[0], c.unit0_pos);
        self.storage[1] = &units[1];
        self.resize(2);
        active->definitions[0].build_list_a = 1;
        active->definitions[0].max_damage = 4;
        active->order.marks = c.nodes_mark;
        self.state.values[0] = c.state_site;
        const ShoreGroups keys[]{{.centre = 41}, {.centre = 41}};
        if (c.motion_sites.buffer == gather_sites) {
            active->with_lists = &units[0];
            active->lists.alternate =
                std::span(keys).first(c.sites_alternate_end.offset == 28 ? 2 : 1);
            if (c.sites_primary_end.buffer == gather_keys)
                active->lists.primary = std::span(keys).first(1);
        }
        BuildSite sites[]{site_at(1, 0, c.alternate_first_z), site_at(1, 0, c.alternate_second_z)};
        BuildSiteTables tables{{}, {sites, sites + 2}};
        active->inserts = c.alternate_second_z == 36 ? 0 : 2;
        uint32_t seed = c.seed;
        OA_CHECK(
            sim_gather_build_candidates(
                self.builder, c.slot, c.threshold, seed, tables, active->hooks
            ) == c.result
        );
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        check_changes(before, dest, c, gather_changes, gather_destination);
        std::vector<Call> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = gather_calls[c.first_call + i];
            if (call.called == gather_calls_assign) {
                expected.push_back(
                    {Action::assign,
                     &units[call.arguments[0].buffer - gather_unit0],
                     static_cast<int32_t>(call.arguments[1].offset)}
                );
            }
            if (call.called == gather_calls_insert) {
                OA_CHECK(active->insert_seat == call.arguments[0].offset);
                OA_CHECK(active->inserted.x == 524288);
                OA_CHECK(active->inserted.z == (c.alternate_second_z == 36 ? 524288 : 76021760));
                OA_CHECK(active->gather.mark == (c.threshold < 0 ? 128 : 0));
                expected.push_back(
                    {Action::insert, nullptr, static_cast<int32_t>(call.arguments[2].offset)}
                );
            }
        }
        OA_CHECK(active->calls == expected);
    }
}

void check_empty() {
    for (const auto& c : empty_builder_tick_cases) {
        reset();
        auto& self = active->placed[1];
        self.builder.wake_tick = c.helper_wake_tick;
        self.state.values[0] = c.squad_site;
        auto expected = self;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = empty_builder_tick_changes[c.first_change + i];
            auto* bytes = change.buffer == empty_builder_tick_helper
                              ? reinterpret_cast<unsigned char*>(&expected.builder)
                              : reinterpret_cast<unsigned char*>(&expected.state);
            bytes[change.offset] = change.value;
        }
        game->sim_tick = c.match_tick;
        auto seed = c.seed;
        sim_tick_builder(self.builder, *game, seed, {}, active->hooks);
        OA_CHECK(seed == c.seed_after);
        OA_CHECK(std::memcmp(&self.builder, &expected.builder, sizeof(BuildSquad)) == 0);
        OA_CHECK(std::memcmp(&self.state, &expected.state, sizeof(SquadState)) == 0);
        OA_CHECK(active->calls.empty());
    }
}

struct Tick {
    std::string_view units{};
    uint32_t seed{};
    int32_t number{};
    int32_t builds{};
    bool stage{};
    bool last{};
    int32_t values[7]{};
    uint32_t wake{};
    uint32_t next_seed{};
    int32_t after[7]{};
    int32_t site{};
    int32_t opened[2]{};
    int32_t high[2]{};
};

// Digits select build classes. The other cases exercise each gate in the
// unit walk, including an ordinary carrier and a carrier with an airbase.
void check_tick(const Tick& c, std::initializer_list<Call> calls, KingdomsUnit* units) {
    reset();
    auto& self = active->placed[c.number];
    auto& dest = active->placed[3];
    self.resize(static_cast<uint32_t>(c.units.size()));
    std::copy_n(c.values, 7, self.state.values + 1);
    KingdomsUnit dead{};
    if (c.stage) {
        self.state.values[0] = 1;
        dest.state.values[0] = 1;
        std::fill_n(dest.state.values + 1, 4, 2);
        dest.storage[0] = &dead;
        dest.resize(1);
    }
    if (c.last) {
        active->opened = 49;
        active->high = 79;
        active->order_slot = 95;
        for (int i = 21; i < 95; ++i) {
            if (i == 49 || i == 79)
                continue;
            auto& slot = active->placed[i];
            slot.storage[0] = &dead;
            slot.resize(1);
        }
    }
    for (int i : {active->opened, active->high}) {
        auto& state = active->placed[i].state;
        state.values[2] = 9;
        state.values[3] = 11;
        state.values[5] = 12;
    }
    for (uint32_t i = 0; i < c.units.size(); ++i) {
        auto& u = units[i];
        self.storage[i] = &u;
        u = living();
        u.def = i;
        u.seat_byte = 3;
        auto& def = active->definitions[i];
        def.max_damage = 4;
        switch (c.units[i]) {
        case 'D':
            u.flags = 0;
            break;
        case 'S':
            u.flags |= k_structure;
            def.build_list_a = 1;
            break;
        case 'C':
            def.capability_flags = 0x40000u;
            [[fallthrough]];
        case 'N':
        case 'M':
            u.node_list = i + 1;
            [[fallthrough]];
        case '2':
            def.build_list_a = 1;
            break;
        case 'H':
            u.flags |= k_held;
            break;
        case 'U':
            u.flags = k_alive;
            break;
        case 'A':
            u.carrier = 1;
            break;
        case 'Y':
            u.carrier = 2;
            break;
        case 'W':
            u.build_remaining = std::nanf("");
            break;
        case '5':
            def.trait_flags = 0x800u;
            [[fallthrough]];
        case '4':
            u.flags |= k_armed;
            u.motion = c.stage;
            break;
        case '6':
            u.flags |= k_armed;
            def.trait_flags = 0x80000u;
            def.min_water_depth = 1;
            break;
        default:
            OA_CHECK(false);
        }
    }
    game->sim_tick = 100;
    active->builds = c.builds;
    BuildSite primary = site_at(1, 0, 0);
    BuildSite alternate = site_at(1, 100, 100);
    BuildSiteTables tables{{&primary, &primary + 1}, {&alternate, &alternate + 1}};
    auto seed = c.seed;
    sim_tick_builder(self.builder, *game, seed, tables, active->hooks);
    OA_CHECK(seed == c.next_seed);
    OA_CHECK(self.builder.wake_tick == c.wake);
    OA_CHECK(std::equal(c.after, c.after + 7, self.state.values + 1));
    OA_CHECK(dest.state.values[0] == c.site);
    OA_CHECK(std::equal(c.opened, c.opened + 2, active->placed[active->opened].state.values + 2));
    OA_CHECK(std::equal(c.high, c.high + 2, active->placed[active->high].state.values + 2));
    OA_CHECK(std::equal(calls.begin(), calls.end(), active->calls.begin(), active->calls.end()));
}

void check_roster_change() {
    reset();
    active->shrink = true;
    auto& self = active->placed[2];
    auto& words = self.state.values;
    words[1] = 1;
    words[2] = words[3] = words[4] = 2;
    words[5] = words[6] = words[7] = 100;
    KingdomsUnit units[]{living(), living()};
    self.storage[0] = &units[0];
    self.storage[1] = &units[1];
    self.resize(2);
    active->definitions[0].build_list_a = 1;
    active->definitions[0].max_damage = 4;
    active->builds = 30;
    game->sim_tick = 100;
    uint32_t seed = 1;
    sim_tick_builder(self.builder, *game, seed, {}, active->hooks);
    const std::vector<Call> expected{{Action::issue, &units[0], 0}};
    OA_CHECK(active->calls == expected);
    OA_CHECK(self.builder.wake_tick == 122);
    OA_CHECK(seed == 16807);
}

void check_paths() {
    KingdomsUnit units[16]{};
    // walk
    check_tick(
        {"SCNMHUAYW",
         1,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 100, 100, 100},
         122,
         16807,
         {2, 2, 2, 2, 100, 100, 100},
         0,
         {9, 11},
         {9, 11}},
        {{Action::gate, &units[0], 0},
         {Action::issue, &units[1], 0},
         {Action::mark, nullptr, 3},
         {Action::mark, nullptr, 4},
         {Action::mark, nullptr, 4},
         {Action::seek, &units[6], 0},
         {Action::seek, &units[8], 0}},
        units
    );
    // wide quota raise
    check_tick(
        {"D",
         1,
         1,
         100,
         false,
         false,
         {4, 4, 4, 4, 100, 100, 100},
         122,
         1144108930,
         {6, 6, 5, 5, 100, 100, 100},
         0,
         {9, 11},
         {9, 11}},
        {},
        units
    );
    // quota raise
    check_tick(
        {"D",
         1,
         2,
         150,
         false,
         false,
         {4, 4, 4, 4, 100, 100, 100},
         122,
         1144108930,
         {6, 6, 5, 5, 100, 100, 100},
         0,
         {9, 11},
         {9, 11}},
        {},
        units
    );
    // quota equality
    check_tick(
        {"2",
         1,
         2,
         30,
         false,
         false,
         {1, 2, 2, 2, 100, 100, 100},
         122,
         16807,
         {1, 2, 2, 2, 100, 100, 100},
         0,
         {9, 11},
         {9, 11}},
        {{Action::issue, &units[0], 0}},
        units
    );
    // surplus
    check_tick(
        {"22",
         2,
         2,
         0,
         true,
         false,
         {1, 2, 2, 2, 100, 100, 100},
         129,
         1097816499,
         {1, 2, 2, 2, 100, 100, 100},
         1,
         {9, 11},
         {9, 11}},
        {{Action::issue, &units[0], 0},
         {Action::issue, &units[1], 0},
         {Action::assign, &units[1], 3}},
        units
    );
    // gather
    check_tick(
        {"2245",
         1,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 1, 1, 100},
         122,
         823378840,
         {2, 2, 2, 2, -2, 2, 100},
         -1,
         {9, 11},
         {9, 11}},
        {{Action::issue, &units[0], 0},
         {Action::issue, &units[1], 0},
         {Action::insert, nullptr, 50},
         {Action::assign, &units[1], 3},
         {Action::drop, &units[2], 0},
         {Action::assign, &units[2], 3},
         {Action::drop, &units[3], 0},
         {Action::assign, &units[3], 3}},
        units
    );
    // both stages
    check_tick(
        {"4455",
         29,
         2,
         0,
         true,
         false,
         {2, 2, 2, 2, 100, 100, 100},
         138,
         229981023,
         {2, 2, 2, 2, -3, 1, 100},
         1,
         {9, 11},
         {9, 11}},
        {{Action::seek, &units[0], 0},
         {Action::seek, &units[1], 0},
         {Action::seek, &units[2], 0},
         {Action::seek, &units[3], 0},
         {Action::assign, &units[0], 3},
         {Action::assign, &units[3], 3}},
        units
    );
    // open
    check_tick(
        {"44455",
         6,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 3, 2, 100},
         127,
         1146455313,
         {2, 2, 2, 2, -3, 4, 100},
         0,
         {1, 5},
         {9, 11}},
        {{Action::open, nullptr, 21},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 22},
         {Action::drop, &units[2], 0},
         {Action::assign, &units[2], 22},
         {Action::drop, &units[0], 0},
         {Action::assign, &units[0], 22},
         {Action::drop, &units[3], 0},
         {Action::assign, &units[3], 22},
         {Action::drop, &units[4], 0},
         {Action::assign, &units[4], 22}},
        units
    );
    // open without four
    check_tick(
        {"55",
         2,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 100, 2, 100},
         129,
         1866991771,
         {2, 2, 2, 2, 100, 2, 100},
         0,
         {0, 2},
         {9, 11}},
        {{Action::open, nullptr, 21},
         {Action::drop, &units[0], 0},
         {Action::assign, &units[0], 22},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 22}},
        units
    );
    // replace
    check_tick(
        {"44455",
         2,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 3, 2, 100},
         129,
         1848710667,
         {2, 2, 2, 2, 4, 1, 100},
         0,
         {0, 2},
         {9, 11}},
        {{Action::open, nullptr, 21},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 22},
         {Action::drop, &units[2], 0},
         {Action::assign, &units[2], 22},
         {Action::drop, &units[0], 0},
         {Action::assign, &units[0], 22},
         {Action::drop, &units[3], 0},
         {Action::assign, &units[3], 81},
         {Action::drop, &units[4], 0},
         {Action::assign, &units[4], 81}},
        units
    );
    // high
    check_tick(
        {"666",
         2,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 100, 100, 3},
         129,
         1647128880,
         {2, 2, 2, 2, 100, 100, -1},
         0,
         {9, 11},
         {1, 3}},
        {{Action::seek, &units[0], 0},
         {Action::seek, &units[1], 0},
         {Action::seek, &units[2], 0},
         {Action::drop, &units[0], 0},
         {Action::assign, &units[0], 52},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 52},
         {Action::drop, &units[2], 0},
         {Action::assign, &units[2], 52}},
        units
    );
    // last slots
    check_tick(
        {"66655",
         2,
         2,
         0,
         false,
         true,
         {2, 2, 2, 2, 3, 2, 3},
         129,
         203858534,
         {2, 2, 2, 2, 4, 1, -4},
         0,
         {0, 2},
         {0, 3}},
        {{Action::seek, &units[0], 0}, {Action::seek, &units[1], 0},
         {Action::seek, &units[2], 0}, {Action::open, nullptr, 49},
         {Action::drop, &units[1], 0}, {Action::assign, &units[1], 50},
         {Action::drop, &units[2], 0}, {Action::assign, &units[2], 50},
         {Action::drop, &units[0], 0}, {Action::assign, &units[0], 50},
         {Action::drop, &units[3], 0}, {Action::assign, &units[3], 95},
         {Action::drop, &units[4], 0}, {Action::assign, &units[4], 95},
         {Action::drop, &units[1], 0}, {Action::assign, &units[1], 80},
         {Action::drop, &units[2], 0}, {Action::assign, &units[2], 80},
         {Action::drop, &units[0], 0}, {Action::assign, &units[0], 80}},
        units
    );
    // zero budgets
    check_tick(
        {"66655",
         6,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, 0, 0, 0},
         127,
         1234197425,
         {2, 2, 2, 2, -3, 4, 1},
         0,
         {1, 5},
         {1, 3}},
        {{Action::seek, &units[0], 0}, {Action::seek, &units[1], 0},
         {Action::seek, &units[2], 0}, {Action::open, nullptr, 21},
         {Action::drop, &units[1], 0}, {Action::assign, &units[1], 22},
         {Action::drop, &units[2], 0}, {Action::assign, &units[2], 22},
         {Action::drop, &units[0], 0}, {Action::assign, &units[0], 22},
         {Action::drop, &units[3], 0}, {Action::assign, &units[3], 22},
         {Action::drop, &units[4], 0}, {Action::assign, &units[4], 22},
         {Action::drop, &units[1], 0}, {Action::assign, &units[1], 52},
         {Action::drop, &units[2], 0}, {Action::assign, &units[2], 52},
         {Action::drop, &units[0], 0}, {Action::assign, &units[0], 52}},
        units
    );
    // negative budgets
    check_tick(
        {"666555",
         6,
         2,
         0,
         false,
         false,
         {2, 2, 2, 2, -1, -1, -1},
         127,
         991976347,
         {2, 2, 2, 2, -2, 4, 2},
         0,
         {0, 2},
         {0, 1}},
        {{Action::seek, &units[0], 0},
         {Action::seek, &units[1], 0},
         {Action::seek, &units[2], 0},
         {Action::open, nullptr, 21},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 22},
         {Action::drop, &units[3], 0},
         {Action::assign, &units[3], 22},
         {Action::drop, &units[1], 0},
         {Action::assign, &units[1], 52}},
        units
    );
}

#ifndef _WIN32
void expect_abort(void (*call)(), const char* expected) {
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
    char text[128] = {};
    const ssize_t got = read(pipe_fds[0], text, sizeof text - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void overflow_take() {
    reset();
    active->overflow = true;
    KingdomsUnit unit = living();
    auto& self = active->placed[1];
    self.storage[0] = &unit;
    self.resize(15001);
    uint32_t seed = 1;
    sim_take_squad_units(self.builder, 1, 1, 0, 0, seed, active->hooks);
}
#endif
} // namespace

int main() {
    static KingdomsGame match{};
    game = &match;
    reset();
    OA_CHECK(builder_tick_not_implemented.empty());
    check_sites();
    check_budgets();
    check_searches();
    check_moves();
    check_gather();
    check_empty();
    check_paths();
    check_roster_change();
#ifndef _WIN32
    expect_abort(overflow_take, "list full: builder_units\n");
    expect_abort(
        [] {
            reset();
            uint32_t seed = 1;
            auto& p = active->placed[1];
            p.state.values[0] = 1;
            sim_stage_squad_units(p.builder, 99, 1, 2, 0, seed, {}, active->hooks);
        },
        "invalid builder slot index\n"
    );
    expect_abort(
        [] {
            reset();
            auto& p = active->placed[1];
            p.resize(1);
            uint32_t seed = 1;
            sim_take_squad_units(p.builder, 2, 1, 2, 0, seed, active->hooks);
        },
        "invalid builder roster unit\n"
    );
    expect_abort(
        [] {
            reset();
            auto& p = active->placed[1];
            p.resize(1);
            auto u = living();
            u.motion = 0;
            p.storage[0] = &u;
            p.state.values[0] = 1;
            active->placed[2].state.values[0] = 1;
            uint32_t seed = 1;
            sim_stage_squad_units(p.builder, 2, 1, 0, 0, seed, {}, active->hooks);
        },
        "invalid builder unit motion\n"
    );
    expect_abort(
        [] {
            reset();
            set_rivals(50, 2);
            game->players[9].index = 11;
            (void)builder_rival_limit(active->player, *game);
        },
        "invalid builder alliance seat index\n"
    );
#endif
    return oa::test::check_exit_status();
}
