// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit handles and the fields a seat may read. A seen field of another
// player's unit reads when the seat can see that unit, or when the seat
// has full awareness. health and health_percent stay hidden when the type
// hides damage, unless the seat owns the unit or has full awareness.

#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/sim/match_brains/detail/match_internal.hpp"

#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/mission_types.hpp"
#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/weapon_execution/retaliation.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>

namespace oa::sim::brains {

bool replay_reports_complete(const Seat& seat, const oa::Unit& unit) noexcept {
    if (!seat.replay_seat || seat.match == nullptr)
        return false;
    const float remaining = unit.build_remaining;
    // Creation stores exactly 1. A full record of no progress does too: its
    // build byte is 255, and 255 times the wire scale is 1. That record clears
    // the note, so the seat then reads the remainder the record stored.
    if (remaining < 1.0F || remaining > 1.0F)
        return false;
    return replay_slot_born_complete(*seat.match, unit.id);
}

namespace {
constexpr uint8_t order_preserve_busy = 0x08;
constexpr uint8_t order_queue_idle = 0x40;
constexpr std::size_t most_orders = 256;

void push_nil(lua_State* lua) {
    lua_pushnil(lua);
}

void push_bool(lua_State* lua, bool value) {
    lua_pushboolean(lua, value ? 1 : 0);
}

void push_kind(lua_State* lua, uint8_t kind) {
    const auto names = oa::data::mission_types::registered_names();
    if (kind >= names.size() || names[kind].empty()) {
        lua_pushliteral(lua, "");
        return;
    }
    lua_pushlstring(lua, names[kind].data(), names[kind].size());
}

int method_head_order(lua_State* lua) {
    UnitRef ref{};
    if (check_unit(lua, 1, "head_order", &ref) != 0)
        return 0;
    Seat* seat = seat_of(lua);

    struct HeadRead {
        bool present{};
        bool failed{};
        uint8_t kind{};
        bool busy{};
        bool idle{};
    } head{};

    if (seat == nullptr) {
        head.failed = true;
    } else if (
        seat->binding->calls.host.primary_order != nullptr &&
        seat->binding->calls.primary_kind != nullptr
    ) {
        try {
            uint8_t preserve = 0;
            uint8_t command = 0;
            head.present = seat->binding->calls.host.primary_order(
                seat->binding->calls.host.context, ref.slot, &preserve, &command
            );
            if (head.present) {
                head.kind = seat->binding->calls.primary_kind(
                    const_cast<sim::ai::ComputerHost*>(&seat->binding->calls.host), ref.slot
                );
                head.busy = (preserve & order_preserve_busy) != 0;
                head.idle = (command & order_queue_idle) != 0;
            }
        } catch (const std::exception&) {
            head.failed = true;
        }
    } else if (seat->match == nullptr) {
        head.failed = true;
    } else {
        try {
            const match_runtime::Match& played = *seat->match;
            const auto* order = played.orders(ref.slot).primary;
            if (order != nullptr) {
                head.present = true;
                head.kind = order->kind;
                head.busy = (order->preserve_flags & order_preserve_busy) != 0;
                const uint8_t command = played.primary_order_command_flags(ref.slot);
                head.idle = (command & order_queue_idle) != 0;
            }
        } catch (const std::exception&) {
            head.failed = true;
        }
    }
    if (head.failed || !head.present) {
        push_nil(lua);
        return 1;
    }
    script_host::charge_work(lua, script_host::element_charge);
    push_kind(lua, head.kind);
    push_bool(lua, head.busy);
    push_bool(lua, head.idle);
    return 3;
}

int method_has_background_order(lua_State* lua) {
    UnitRef ref{};
    if (check_unit(lua, 1, "has_background_order", &ref) != 0)
        return 0;
    Seat* seat = seat_of(lua);
    bool failed = false;
    bool held = false;
    if (seat == nullptr) {
        failed = true;
    } else if (seat->binding->calls.host.secondary_order != nullptr) {
        try {
            held = seat->binding->calls.host.secondary_order(
                seat->binding->calls.host.context, ref.slot
            );
        } catch (const std::exception&) {
            failed = true;
        }
    } else if (seat->match == nullptr) {
        failed = true;
    } else {
        try {
            const match_runtime::Match& played = *seat->match;
            held = played.orders(ref.slot).secondary != nullptr;
        } catch (const std::exception&) {
            failed = true;
        }
    }
    if (failed) {
        push_nil(lua);
        return 1;
    }
    script_host::charge_work(lua, script_host::element_charge);
    push_bool(lua, held);
    return 1;
}

int match_orders(lua_State* lua, uint16_t slot, bool secondary) {
    Seat* seat = seat_of(lua);
    std::array<match_runtime::Match::OrderRecordView, most_orders> records{};
    std::size_t written = 0;
    bool failed = seat == nullptr || seat->match == nullptr;
    if (!failed) {
        try {
            written = seat->match->queue_records(slot, secondary, records.data(), most_orders);
        } catch (const std::exception&) {
            failed = true;
        }
    }
    if (failed) {
        push_nil(lua);
        return 1;
    }
    script_host::charge_work(
        lua, script_host::element_charge * (static_cast<uint64_t>(written) + 1)
    );
    lua_createtable(lua, static_cast<int>(written), 0);
    for (std::size_t row = 0; row < written; ++row) {
        const match_runtime::Match::OrderRecordView& order_row = records[row];
        lua_createtable(lua, 0, 7);
        push_kind(lua, order_row.kind);
        lua_setfield(lua, -2, "kind");
        if (order_row.target == 0)
            push_nil(lua);
        else
            push_unit(lua, *seat, seat_unit_ref(*seat, order_row.target));
        lua_setfield(lua, -2, "target");
        script_host::push_fixed(lua, order_row.point[0]);
        lua_setfield(lua, -2, "x");
        script_host::push_fixed(lua, order_row.point[1]);
        lua_setfield(lua, -2, "y");
        script_host::push_fixed(lua, order_row.point[2]);
        lua_setfield(lua, -2, "z");
        lua_pushinteger(lua, static_cast<lua_Integer>(order_row.parameter_1));
        lua_setfield(lua, -2, "parameter_1");
        lua_pushinteger(lua, static_cast<lua_Integer>(order_row.parameter_2));
        lua_setfield(lua, -2, "parameter_2");
        lua_rawseti(lua, -2, static_cast<lua_Integer>(row + 1));
    }
    return 1;
}

int match_reaches(lua_State* lua, uint16_t slot, const oa::FixedVec3& point, int weapon) {
    Seat* seat = seat_of(lua);
    if (seat == nullptr) {
        push_nil(lua);
        return 1;
    }
    // Weapon 1 uses the host callback even when the seat has no match. With
    // neither a match nor a callback the answer stays unknown.
    bool failed = false;
    bool hits = false;
    if (weapon == 1 && seat->binding->calls.host.weapon_reaches != nullptr) {
        try {
            hits = seat->binding->calls.host.weapon_reaches(
                seat->binding->calls.host.context, slot, &point
            );
        } catch (const std::exception&) {
            failed = true;
        }
    } else if (seat->match == nullptr) {
        failed = true;
    } else if (weapon != 1 && seat->binding->calls.weapon_reaches_slot != nullptr) {
        try {
            hits = seat->binding->calls.weapon_reaches_slot(
                &seat->binding->calls.host, slot, &point, static_cast<uint8_t>(weapon - 1)
            );
        } catch (const std::exception&) {
            failed = true;
        }
    } else if (!failed) {
        try {
            const oa::Unit* unit = oa::world_unit_at(&seat->match->state(), slot);
            if (unit == nullptr)
                failed = true;
            else
                hits = sim::weapon_execution::slot_reaches_point(
                    seat->match->state(),
                    *unit,
                    point,
                    static_cast<uint8_t>(weapon - 1),
                    seat->match->rules_view()
                );
        } catch (const std::exception&) {
            failed = true;
        }
    }
    if (failed) {
        push_nil(lua);
        return 1;
    }
    push_bool(lua, hits);
    return 1;
}

} // namespace

void bind_match_handles(SeatHooks& hooks) noexcept {
    hooks.head_order = method_head_order;
    hooks.background_order = method_has_background_order;
    hooks.orders = match_orders;
    hooks.reaches = match_reaches;
}

uint32_t unit_generation(match_runtime::Match& match, uint16_t slot) noexcept {
    if (static_cast<uint32_t>(slot) >= match.state().unit_slot_count)
        return 0;
    try {
        return match.runtime_state(slot).instance_generation;
    } catch (const std::exception&) {
        return 0;
    }
}

UnitRef unit_ref(match_runtime::Match& match, uint16_t slot) noexcept {
    return UnitRef{slot, unit_generation(match, slot)};
}

bool unit_current(match_runtime::Match& match, UnitRef ref) noexcept {
    if (static_cast<uint32_t>(ref.slot) >= match.state().unit_slot_count)
        return false;
    const oa::Unit* unit = oa::world_unit_at(&match.state(), ref.slot);
    if (unit == nullptr || unit->type_index == 0)
        return false;
    return unit_generation(match, ref.slot) == ref.generation;
}

oa::World* seat_world(const Seat& seat) noexcept {
    if (seat.match == nullptr)
        return seat.binding->calls.host.world;
    return &seat.match->state();
}

} // namespace oa::sim::brains
