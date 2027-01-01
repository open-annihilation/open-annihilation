// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer squads, opening assignments and weapon targeting.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <optional>
#include <string_view>

namespace {
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::oa_ref32;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/build_queue_test.txt"
};

namespace strike_tests {
using namespace oa::kingdoms::sim::orders;

// clang-format off
enum MakeStrikeBuffer : int8_t { make_strike_helper, make_strike_table, make_strike_state };

struct MakeStrikeCase {
    const char* name{};
    oa::test::Ref out{};
    oa::test::Ref roster{};
    oa::test::Ref data{};
    int32_t slot{};
    int32_t threshold{};
    uint8_t table_seat{};
    oa::test::Ref result{};
    /// Index into make_strike_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_strike_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeStrikeCalled : uint8_t { make_strike_calls_init };

inline const auto& make_strike_cases = reference_file.cases<MakeStrikeCase, 1>("make_strike");
inline const auto& make_strike_changes = reference_file.changes<44>("make_strike");
inline const auto& make_strike_calls = reference_file.calls<MakeStrikeCalled, 3, 1>("make_strike");

enum MakeBackupBuffer : int8_t { make_backup_helper, make_backup_table, make_backup_state };

struct MakeBackupCase {
    const char* name{};
    oa::test::Ref out{};
    oa::test::Ref roster{};
    oa::test::Ref data{};
    int32_t slot{};
    uint8_t table_seat{};
    oa::test::Ref result{};
    /// Index into make_backup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_backup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeBackupCalled : uint8_t { make_backup_calls_init };

inline const auto& make_backup_cases = reference_file.cases<MakeBackupCase, 1>("make_backup");
inline const auto& make_backup_changes = reference_file.changes<24>("make_backup");
inline const auto& make_backup_calls = reference_file.calls<MakeBackupCalled, 3, 1>("make_backup");

enum MakeVtolBuffer : int8_t { make_vtol_helper, make_vtol_table, make_vtol_state };

struct MakeVtolCase {
    const char* name{};
    oa::test::Ref out{};
    oa::test::Ref roster{};
    oa::test::Ref data{};
    uint8_t table_seat{};
    oa::test::Ref result{};
    /// Index into make_vtol_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_vtol_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MakeVtolCalled : uint8_t { make_vtol_calls_init };

inline const auto& make_vtol_cases = reference_file.cases<MakeVtolCase, 1>("make_vtol");
inline const auto& make_vtol_changes = reference_file.changes<20>("make_vtol");
inline const auto& make_vtol_calls = reference_file.calls<MakeVtolCalled, 3, 1>("make_vtol");

enum StrikeTickBuffer : int8_t { strike_tick_helper, strike_tick_ops, strike_tick_table, strike_tick_game, strike_tick_player, strike_tick_units, strike_tick_list, strike_tick_paired, strike_tick_builder, strike_tick_other_ops, strike_tick_def, strike_tick_weapon, strike_tick_motion, strike_tick_order, strike_tick_kind, strike_tick_script, strike_tick_scratch };

struct StrikeTickCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t helper_wake{};
    uint8_t table_seat{};
    uint32_t game_tick{};
    uint32_t game_phase{};
    int32_t units_number{};
    int32_t units_paired{};
    int32_t units_limit{};
    int32_t units_progress{};
    int32_t units_saved{};
    int32_t units_mode{};
    oa::test::Ref units_begin{};
    oa::test::Ref units_paired_begin{};
    oa::test::Ref units_motion{};
    oa::test::Ref units_order{};
    uint32_t units_flagged{};
    uint32_t units_peer_order{};
    uint32_t units_peer_flagged{};
    uint32_t units_cell{};
    uint32_t units_footprint{};
    int16_t units_health{};
    uint32_t units_flags{};
    uint16_t units_slot{};
    int32_t units_x{};
    int32_t units_y{};
    int32_t units_z{};
    uint32_t units_goal_cell{};
    uint32_t units_goal_flags{};
    uint32_t def_damage{};
    int16_t def_sight{};
    int32_t weapon_range{};
    uint32_t motion_gate{};
    uint32_t order_marks{};
    uint8_t order_kind{};
    int32_t order_x{};
    int32_t order_z{};
    uint8_t kind_code{};
    uint8_t script_index{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into strike_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into strike_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StrikeTickCalled : uint8_t { strike_tick_calls_walk, strike_tick_calls_anchor, strike_tick_calls_select_slot, strike_tick_calls_clear, strike_tick_calls_assign, strike_tick_calls_changed, strike_tick_calls_jitter, strike_tick_calls_probe, strike_tick_calls_phase, strike_tick_calls_script_kind, strike_tick_calls_occupied, strike_tick_calls_choose, strike_tick_calls_issue, strike_tick_calls_destination, strike_tick_calls_allocate, strike_tick_calls_release };
using StrikeTickCall = oa::test::Call<StrikeTickCalled, 11>;

inline const auto& strike_tick_cases = reference_file.cases<StrikeTickCase, 34>("strike_tick");
inline const auto& strike_tick_changes = reference_file.changes<143>("strike_tick");
inline const auto& strike_tick_calls = reference_file.calls<StrikeTickCalled, 11, 302>("strike_tick");

enum StrikePullBuffer : int8_t { strike_pull_helper, strike_pull_ops, strike_pull_table, strike_pull_game, strike_pull_player, strike_pull_units, strike_pull_list, strike_pull_paired, strike_pull_builder, strike_pull_other_ops, strike_pull_def, strike_pull_weapon, strike_pull_motion, strike_pull_order, strike_pull_kind, strike_pull_script, strike_pull_scratch };

struct StrikePullCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t helper_wake{};
    uint8_t table_seat{};
    uint32_t game_tick{};
    uint32_t game_phase{};
    int32_t units_number{};
    int32_t units_paired{};
    int32_t units_limit{};
    int32_t units_peer_number{};
    int32_t units_peer_x{};
    uint32_t units_peer_flags{};
    uint32_t units_flags{};
    uint32_t def_damage{};
    int16_t def_sight{};
    int32_t weapon_range{};
    uint32_t motion_gate{};
    uint32_t order_marks{};
    uint8_t order_kind{};
    int32_t order_x{};
    int32_t order_z{};
    uint8_t kind_code{};
    uint8_t script_index{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into strike_pull_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into strike_pull_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StrikePullCalled : uint8_t { strike_pull_calls_anchor, strike_pull_calls_select_slot, strike_pull_calls_assign, strike_pull_calls_changed, strike_pull_calls_jitter, strike_pull_calls_allocate, strike_pull_calls_release };

inline const auto& strike_pull_cases = reference_file.cases<StrikePullCase, 2>("strike_pull");
inline const auto& strike_pull_changes = reference_file.changes<7>("strike_pull");
inline const auto& strike_pull_calls = reference_file.calls<StrikePullCalled, 5, 13>("strike_pull");

// clang-format on

template <class T>
auto bytes(const T& value) {
    return std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);
}

struct Construction {
    BuildSquadTable table{};
    SquadState state{};
    BuildSquad expected{};

    template <class Case, class Change, class Call>
    void check(const Case& data, const Change* changes, const Call* calls) {
        table.seat_index = data.table_seat;
        auto helper_bytes = bytes(expected);
        auto state_bytes = bytes(state);
        helper_bytes.fill(0xa5);
        state_bytes.fill(0xa5);
        BuildSquad helper = std::bit_cast<BuildSquad>(helper_bytes);
        state = std::bit_cast<SquadState>(state_bytes);
        for (uint32_t i = 0; i < data.change_count; ++i) {
            const auto& change = changes[data.first_change + i];
            if (change.buffer == data.out.buffer)
                helper_bytes.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == data.data.buffer);
                state_bytes.at(change.offset) = change.value;
            }
        }
        expected = std::bit_cast<BuildSquad>(helper_bytes);
        OA_CHECK(data.call_count == 1);
        const auto& init = calls[data.first_call];
        OA_CHECK(init.argument_count == 3);
        OA_CHECK(init.arguments[0].buffer == data.out.buffer);
        OA_CHECK(init.arguments[1].buffer == data.roster.buffer);
        OA_CHECK(init.arguments[2].buffer == data.data.buffer);

        BuildQueueHooks hooks{};
        hooks.sites.links.context = this;
        hooks.sites.links.table_at = [](void* context, oa_ref32 ref) {
            auto& world = *static_cast<Construction*>(context);
            OA_CHECK(ref == world.expected.table);
            return &world.table;
        };
        hooks.sites.links.state_at = [](void* context, oa_ref32 ref) {
            auto& world = *static_cast<Construction*>(context);
            OA_CHECK(ref == world.expected.state);
            return &world.state;
        };
        BuildSquad* result;
        if constexpr (requires { data.threshold; }) {
            result = &sim_make_strike_squad(
                helper,
                expected.table,
                expected.state,
                expected.operations,
                data.slot,
                data.threshold,
                hooks
            );
        } else if constexpr (requires { data.slot; }) {
            result = &sim_make_backup_squad(
                helper, expected.table, expected.state, expected.operations, data.slot, hooks
            );
        } else {
            result = &sim_make_vtol_squad(
                helper, expected.table, expected.state, expected.operations, hooks
            );
        }
        OA_CHECK(data.result.buffer == data.out.buffer && result == &helper);
        OA_CHECK(bytes(helper) == helper_bytes);
        OA_CHECK(bytes(state) == state_bytes);
    }
};

/// One member and a possible partner. Unit two is the goal, unit three
/// stands at the edge of the search circle, or just beyond it.
struct Strike {
    const StrikeTickCase& data;
    BuildSquadTable table{};
    SquadState state{}, paired{};
    BuildSquad self{}, partner{}, destination{};
    BuildQueueHooks hooks{};
    BuilderSquadHooks builders{};
    SquadState destination_state{};
    SquadGroup walk{};
    Squad squad{}, empty{}, peer{};
    SquadHelper other{};
    SquadHelper viewer{}, vacant{};
    KingdomsGame game{};
    KingdomsPlayer seat{};
    KingdomsUnit units[4]{};
    KingdomsUnit* member = &units[0];
    KingdomsUnit* peer_member = &units[1];
    KingdomsUnit* neighbor = &units[3];
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    Motion motion{};
    SeatPicture* pictures[10]{};
    SeatPicture picture{};
    OrderPiece part[4]{};
    uint8_t held[4]{0, 1, 1, 1};
    OrderPieceStore pieces{part, held, 4};
    OrderQueueEnv drop_queue{};
    OrderPieceEnv drop{};
    OrderChoiceHooks choice{};
    ScriptKind script{};
    KingdomsOrder orders[4]{};
    uint8_t used[4]{};
    OrderStore store{orders, used, 4, 0};
    OrderQueueEnv queue{};
    uint32_t cursor{};
    bool dropped_marked{};
    const StrikePullCase* pull{};

    static Strike& world(void* context) { return *static_cast<Strike*>(context); }

    /// Check events visible at the seat, placement, script and queue interfaces.
    /// List storage is local and the squad calculations run directly.
    const StrikeTickCall& next(StrikeTickCalled event) {
        while (cursor < data.call_count) {
            const auto& call = strike_tick_calls[data.first_call + cursor++];
            switch (call.called) {
            case strike_tick_calls_walk:
            case strike_tick_calls_select_slot:
            case strike_tick_calls_anchor:
            case strike_tick_calls_destination:
            case strike_tick_calls_clear:
            case strike_tick_calls_assign:
            case strike_tick_calls_changed:
            case strike_tick_calls_probe:
            case strike_tick_calls_phase:
            case strike_tick_calls_script_kind:
            case strike_tick_calls_choose:
            case strike_tick_calls_issue:
                OA_CHECK(call.called == event);
                return call;
            default:
                break;
            }
        }
        OA_CHECK(false);
        return strike_tick_calls[data.first_call];
    }

    void bind_squads() {
        hooks.context = this;
        hooks.pool = {units, units + 3};
        hooks.sites.context = this;
        auto& links = hooks.sites.links;
        links.context = this;
        links.seat_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            return &world(c).seat;
        };
        links.table_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 2);
            return &world(c).table;
        };
        links.state_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 1 || ref == 2 || ref == 3);
            return ref == 1   ? &world(c).state
                   : ref == 2 ? &world(c).paired
                              : &world(c).destination_state;
        };
        links.squad_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 2 || ref == 3);
            return ref == 2 ? &world(c).destination : &world(c).partner;
        };
        links.list_entry = [](void* c, oa_ref32 position) -> oa_ref32 {
            auto& w = world(c);
            const auto contains = [position](const SquadState& list) {
                return list.units_begin && position >= list.units_begin &&
                       position < list.units_end;
            };
            OA_CHECK(contains(w.state) || contains(w.paired));
            OA_CHECK(position == 256 || position == 260);
            return position == 256 ? 1 : 2;
        };
        links.unit_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 1 || ref == 2);
            return &world(c).units[ref == 1 ? 0 : 1];
        };
        hooks.builder_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 1 || ref == 3);
            auto& w = world(c);
            if (!w.pull) {
                if (ref == 3) {
                    const auto& call = w.next(strike_tick_calls_destination);
                    OA_CHECK(call.arguments[0].buffer == strike_tick_builder);
                } else {
                    OA_CHECK(w.cursor < w.data.call_count);
                    if (w.cursor < w.data.call_count) {
                        const auto& call = strike_tick_calls[w.data.first_call + w.cursor++];
                        OA_CHECK(
                            call.called == strike_tick_calls_walk ||
                            call.called == strike_tick_calls_anchor ||
                            call.called == strike_tick_calls_select_slot
                        );
                        OA_CHECK(call.arguments[0].buffer == strike_tick_helper);
                    }
                }
            }
            return ref == 1 ? &w.viewer : &w.vacant;
        };
        hooks.squads = &builders;
        // The walk and the drain see the same paired slot, including high slots.
        viewer.group = &walk;
        walk.slots[data.units_paired] = &other;
        other.squad = &peer;
        peer.index = paired.number;
        peer.units = {&peer_member, paired.units_begin != 0 ? 1 : 0, 1};
        squad.index = state.number;
        hooks.sites.squad_position =
            [](void* c, const BuildSquad& asked, oa::kingdoms::sim::map::CellPoint& place) {
                auto& w = world(c);
                if (&asked == &w.partner)
                    return uint8_t{0};
                int32_t point[3]{};
                const auto& helper = *w.hooks.builder_at(c, asked.state);
                const bool found = sim_average_squad_position(helper, point, 0, w.builders);
                place = {point[0], point[1], point[2]};
                return static_cast<uint8_t>(found);
            };
        viewer.squad = &squad;
        vacant.squad = &empty;

        squad.units = {&member, state.units_begin != 0 ? 1 : 0, 1};
        hooks.assign_squad = [](void* c, KingdomsUnit& unit, int32_t slot) {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_assign);
            OA_CHECK(call.arguments[0].buffer == strike_tick_units);
            OA_CHECK(call.arguments[0].offset == (&unit - w.units) * 312);
            OA_CHECK(call.arguments[1].offset == slot);
            unit.squad_index = static_cast<uint32_t>(slot);
            if (&unit == w.member) {
                w.state.units_begin = 0;
                w.squad.units.count = 0;
            } else {
                OA_CHECK(&unit == w.units + 1);
                w.paired.units_begin = 0;
            }
        };
        hooks.set_slot_changed =
            [](void* c, KingdomsPlayer* issuer, int32_t number, int32_t changed) {
                auto& w = world(c);
                const auto& call = w.next(strike_tick_calls_changed);
                OA_CHECK(call.arguments[0].buffer == strike_tick_player && issuer == &w.seat);
                OA_CHECK(call.arguments[1].offset == number);
                OA_CHECK(call.arguments[2].offset == changed);
            };
    }

    void bind_placement() {
        hooks.unit_definition = [](void* c, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &world(c).definition;
        };
        hooks.slot_weapon =
            [](void* c, const KingdomsUnit& unit, int32_t index) -> const KingdomsWeapon* {
            OA_CHECK(index == 0 && &unit == world(c).member);
            return &world(c).weapon;
        };
        hooks.motion_gate = [](void* c, const KingdomsUnit& unit) {
            OA_CHECK(&unit == world(c).member);
            return static_cast<int32_t>(world(c).data.motion_gate);
        };
        hooks.phase_sample = [](void* c, KingdomsGame& match, int32_t mark) {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_phase);
            OA_CHECK(&match == &w.game && call.arguments[0].buffer == strike_tick_game);
            OA_CHECK(call.arguments[1].offset == mark);
        };
        hooks.probe_placement = [](void* c,
                                   const KingdomsUnit& unit,
                                   int32_t cell,
                                   int32_t foot,
                                   int32_t goal,
                                   int32_t pair,
                                   int32_t one,
                                   int32_t zero) {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_probe);
            OA_CHECK(&unit == w.member);
            const int32_t args[] = {
                static_cast<int32_t>(w.data.motion_gate), cell, foot, goal, pair, one, zero
            };
            for (unsigned i = 0; i < 7; ++i)
                OA_CHECK(call.arguments[i].offset == args[i]);
            return static_cast<uint8_t>(call.result.offset);
        };
        builders.context = this;
        builders.slot_weapon = hooks.slot_weapon;
        builders.unit_definition = hooks.unit_definition;
        builders.unit_motion = [](void* c, const KingdomsUnit&) -> const Motion* {
            return &world(c).motion;
        };
        builders.unit_owner = [](void* c, const KingdomsUnit&) { return &world(c).seat; };
        builders.weapon_damage =
            [](void* c, const KingdomsWeapon& weapon, const KingdomsUnit& target) {
                OA_CHECK(&weapon == &world(c).weapon);
                OA_CHECK(&target == &world(c).units[2]);
                return 1;
            };
        builders.hud_interest = [](void*, const KingdomsPlayer*, const KingdomsUnit&) { return 1; };
        builders.seat_units = [](void* c, const KingdomsPlayer&) {
            KingdomsUnit* candidate = world(c).units + 2;
            return UnitRange{candidate, candidate};
        };
    }

    void bind_orders() {
        hooks.sites.seat_pictures = pictures;
        hooks.sites.order_at = [](void* c, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            return &world(c).orders[1];
        };
        hooks.sites.order_kind = [](void* c, uint8_t kind) -> const ScriptKind* {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_script_kind);
            OA_CHECK(call.arguments[0].buffer == strike_tick_order && kind == w.data.order_kind);
            return &w.script;
        };
        hooks.sites.pieces = &drop;
        drop_queue.game = &game;
        drop_queue.orders = &pieces;
        drop_queue.hooks.context = this;
        for (uint32_t slot = 1; slot < 4; ++slot) {
            part[slot].kind = 1;
            part[slot].link_pad = slot;
        }
        drop_queue.hooks.release_piece = [](void* c, uint32_t slot) {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_clear);
            OA_CHECK(call.arguments[0].buffer == strike_tick_units);
            OA_CHECK(call.arguments[0].offset == (slot - 1) * 312);
            OA_CHECK(call.arguments[1].offset == 0);
        };
        drop.queue = &drop_queue;
        hooks.sites.choice = &choice;
        choice.context = this;
        choice.definition_of = hooks.unit_definition;
        choice.script_index = [](void* c, const char* name) {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_choose);
            OA_CHECK(call.arguments[1].offset == 2 && std::string_view(name) == "MOVE_GROUND");
            OA_CHECK(
                call.arguments[2].buffer == strike_tick_units && call.arguments[2].offset == 0
            );
            return w.data.script_index;
        };
        hooks.queue = &queue;
        queue.game = &game;
        queue.orders = &store;
        queue.units = units;
        queue.unit_count = 4;
        queue.hooks.context = this;
        queue.hooks.player_from_ref = [](void* c, oa_ref32) { return &world(c).seat; };
        queue.hooks.script_at = [](void* c, uint8_t kind) -> const ScriptKind* {
            auto& w = world(c);
            const auto& call = w.next(strike_tick_calls_issue);
            OA_CHECK(kind == static_cast<uint8_t>(call.arguments[0].offset));
            const auto& order = w.orders[w.store.cursor];
            OA_CHECK(order.target == call.arguments[3].offset);
            OA_CHECK(
                order.pos_x == w.data.units_x && order.pos_y == w.data.units_y &&
                order.pos_z == w.data.units_z
            );
            OA_CHECK(order.count == call.arguments[5].offset);
            OA_CHECK(static_cast<uint32_t>(order.extra) == call.arguments[6].offset);
            OA_CHECK(order.span_a == 0 && order.span_b == 0 && order.span_c == 0);
            OA_CHECK(order.span_d == 0 && order.span_e == 0 && order.span_f == 0);
            return &w.script;
        };
        queue.hooks.drop_marked_orders = [](void* c, KingdomsUnit& unit, int32_t flag) {
            OA_CHECK(&unit == world(c).member && flag == 0);
            world(c).dropped_marked = true;
        };
    }

    explicit Strike(const StrikeTickCase& row) : data(row) {
        game.sim_tick = data.game_tick;
        game.phase_timer.phase_marks = data.game_phase;
        game.unit_array_begin = 128;
        seat.occupied = 1;
        seat.status = 2;
        table.seat = 1;
        table.seat_index = data.table_seat;
        for (int slot = 1; slot <= 20; ++slot)
            table.squads[slot] = 2;
        table.squads[data.units_paired] = 3;
        table.squads[2] = 2;
        self.table = 2;
        self.state = 1;
        self.wake_tick = data.helper_wake;
        partner.state = 2;
        destination.state = 3;
        state.number = data.units_number;
        state.values[0] = data.units_paired;
        state.values[1] = data.units_limit;
        state.values[2] = data.units_progress;
        state.values[4] = data.units_saved;
        state.values[5] = data.units_mode;
        if (data.units_begin.buffer == strike_tick_list) {
            state.units_begin = 256;
            state.units_end = 260;
        }
        if (data.units_paired_begin.buffer == strike_tick_list) {
            paired.units_begin = 260;
            paired.units_end = 264;
        }
        member->flags = data.units_flags;
        member->health = data.units_health;
        member->motion = data.units_motion.buffer == strike_tick_motion ? 1 : 0;
        member->cell[0] = static_cast<int16_t>(data.units_cell);
        member->cell[1] = static_cast<int16_t>(data.units_cell >> 16);
        member->footprint_x = static_cast<int16_t>(data.units_footprint);
        member->footprint_z = static_cast<int16_t>(data.units_footprint >> 16);
        member->node_list = data.units_order.buffer == strike_tick_order
                                ? 1
                                : static_cast<oa_ref32>(data.units_order.offset);
        member->flagged_node_list = data.units_flagged;
        units[1].node_list = data.units_peer_order;
        units[1].flagged_node_list = data.units_peer_flagged;
        used[1] = 1;
        orders[1].marks = data.order_marks;
        orders[1].kind = data.order_kind;
        orders[1].pos_x = data.order_x;
        orders[1].pos_z = data.order_z;
        script.code = data.kind_code;
        script.marks = 0;
        auto& goal = units[2];
        goal.slot_index = data.units_slot;
        goal.flags = data.units_goal_flags;
        goal.pos_x = data.units_x;
        goal.pos_y = data.units_y;
        goal.pos_z = data.units_z;
        goal.cell[0] = static_cast<int16_t>(data.units_goal_cell);
        goal.cell[1] = static_cast<int16_t>(data.units_goal_cell >> 16);
        definition.capability_flags = 0x80000100u;
        definition.max_damage = data.def_damage;
        definition.sight_distance = data.def_sight;
        weapon.range = data.weapon_range;

        for (uint32_t i = 0; i < data.call_count; ++i) {
            const auto& call = strike_tick_calls[data.first_call + i];
            if (call.called == strike_tick_calls_jitter &&
                call.result.buffer == strike_tick_units) {
                game.players[0].occupied = 1;
                game.players[0].status = 2;
            }
            if (call.called == strike_tick_calls_occupied) {
                const auto radius = static_cast<int32_t>(call.arguments[2].offset);
                neighbor->flags = 0x01000000u;
                neighbor->pos_x = (radius + (call.result.offset == 0 ? 1 : 0)) << 16;
                pictures[call.arguments[0].offset] = &picture;
                picture.primary = {&neighbor, 1, 1};
            }
        }
        bind_squads();
        bind_placement();
        bind_orders();
    }

    template <class Case, class Change>
    void check(const Case& row, const Change* changes) {
        auto expected = bytes(self);
        auto own = bytes(state);
        auto paired_expected = bytes(paired);
        auto first = bytes(units[0]);
        auto second = bytes(units[1]);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            if (change.buffer == strike_tick_helper) {
                expected.at(change.offset) = change.value;
            } else {
                OA_CHECK(change.buffer == strike_tick_units);
                // Each list's state follows the four units at unit-sized intervals.
                if (change.offset >= 5 * 312)
                    paired_expected.at(change.offset - 5 * 312) = change.value;
                else if (change.offset >= 4 * 312)
                    own.at(change.offset - 4 * 312) = change.value;
                else if (change.offset >= 312)
                    second.at(change.offset - 312) = change.value;
                else
                    first.at(change.offset) = change.value;
            }
        }
        uint32_t seed = data.seed;
        sim_tick_build_queue(self, game, seed, hooks);
        OA_CHECK(row.seed_written && seed == row.seed_after);
        if (store.cursor) {
            OA_CHECK(dropped_marked);
            OA_CHECK((orders[store.cursor].marks & 0x1000u) != 0);
        }
        OA_CHECK(bytes(self) == expected);
        OA_CHECK(bytes(state) == own);
        OA_CHECK(bytes(paired) == paired_expected);
        // A move can enqueue a new order. On a drain or drop the whole unit
        // must instead match the removal and transfer, including both heads.
        if (data.units_flagged)
            OA_CHECK(bytes(units[0]) == first);
        OA_CHECK(bytes(units[1]) == second);
        if (pull) {
            OA_CHECK(cursor == pull->call_count);
            return;
        }
        for (; cursor < data.call_count; ++cursor)
            OA_CHECK(
                strike_tick_calls[data.first_call + cursor].called == strike_tick_calls_release
            );
    }
};

/// A member four cells away crosses the walk threshold between 16 and 17.
/// After joining, it takes part in the random choice of builder.
void check_pull(const StrikePullCase& row) {
    StrikeTickCase data{};
    data.helper_wake = row.helper_wake;
    data.table_seat = row.table_seat;
    data.game_tick = row.game_tick;
    data.units_number = row.units_number;
    data.units_paired = row.units_paired;
    data.units_limit = row.units_limit;
    data.units_begin.buffer = strike_tick_list;
    data.units_paired_begin.buffer = strike_tick_list;
    data.units_flags = row.units_flags;
    data.seed = row.seed;
    Strike w(data);
    w.pull = &row;
    w.units[1].flags = row.units_peer_flags;
    w.units[1].pos_x = row.units_peer_x;
    w.paired.number = row.units_peer_number;
    w.peer.index = row.units_peer_number;
    KingdomsUnit* members[] = {w.units, w.units + 1};
    w.squad.units = {members, 1, 2};
    w.builders.assign_squad = [](void* c, KingdomsUnit& unit, int32_t slot) {
        auto& a = Strike::world(c);
        while (a.cursor < a.pull->call_count &&
               strike_pull_calls[a.pull->first_call + a.cursor].called != strike_pull_calls_assign)
            ++a.cursor;
        OA_CHECK(a.cursor < a.pull->call_count);
        if (a.cursor == a.pull->call_count)
            return;
        const auto& call = strike_pull_calls[a.pull->first_call + a.cursor++];
        OA_CHECK(call.arguments[0].offset == (&unit - a.units) * 312);
        OA_CHECK(call.arguments[1].offset == slot);
        unit.squad_index = static_cast<uint32_t>(slot);
        a.state.units_end += 4;
        a.paired.units_end -= 4;
        a.squad.units.count = 2;
        a.peer.units.count = 0;
    };
    w.hooks.set_slot_changed = [](void* c, KingdomsPlayer* player, int32_t number, int32_t value) {
        auto& a = Strike::world(c);
        while (a.cursor < a.pull->call_count) {
            const auto& call = strike_pull_calls[a.pull->first_call + a.cursor++];
            OA_CHECK(call.called != strike_pull_calls_assign);
            if (call.called == strike_pull_calls_changed) {
                OA_CHECK(player == &a.seat);
                OA_CHECK(number == call.arguments[1].offset && value == call.arguments[2].offset);
                return;
            }
        }
        OA_CHECK(false);
    };
    w.check(row, strike_pull_changes);
}

void run() {
    Construction{}.check(make_strike_cases[0], make_strike_changes, make_strike_calls);
    Construction{}.check(make_backup_cases[0], make_backup_changes, make_backup_calls);
    Construction{}.check(make_vtol_cases[0], make_vtol_changes, make_vtol_calls);
    for (const auto& data : strike_tick_cases)
        Strike(data).check(data, strike_tick_changes);
    for (const auto& data : strike_pull_cases)
        check_pull(data);
}
} // namespace strike_tests

namespace opening_tests {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

enum StrikeSlotBuffer : int8_t { strike_slot_helper, strike_slot_table, strike_slot_point };

struct StrikeSlotCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref where{};
    int32_t point_xyz[3]{};
    int32_t result{};
    /// Index into strike_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StrikeSlotCalled : uint8_t { strike_slot_calls_sum, strike_slot_calls_nearest };

inline const auto& strike_slot_cases = reference_file.cases<StrikeSlotCase, 3>("strike_slot");
inline const auto& strike_slot_calls = reference_file.calls<StrikeSlotCalled, 3, 10>("strike_slot");

enum AirSlotBuffer : int8_t { air_slot_helper, air_slot_table, air_slot_point };

struct AirSlotCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref where{};
    int32_t point_xyz[3]{};
    int32_t result{};
    /// Index into air_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirSlotCalled : uint8_t { air_slot_calls_sum, air_slot_calls_nearest };

inline const auto& air_slot_cases = reference_file.cases<AirSlotCase, 3>("air_slot");
inline const auto& air_slot_calls = reference_file.calls<AirSlotCalled, 3, 10>("air_slot");

enum VacantSlotBuffer : int8_t {
    vacant_slot_table,
    vacant_slot_empty,
    vacant_slot_full,
    vacant_slot_occupied,
    vacant_slot_unused
};

struct VacantSlotCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref table_slots[15]{};
    uint32_t unused_begin{};
    uint32_t unused_end{};
    int32_t result{};
};

inline const auto& vacant_slot_cases = reference_file.cases<VacantSlotCase, 4>("vacant_slot");

enum OpeningBuffer : int8_t {
    opening_table,
    opening_game,
    opening_mission,
    opening_seat,
    opening_unit,
    opening_definition,
    opening_carrier,
    opening_squad,
    opening_methods,
    opening_idle,
    opening_spare,
    opening_active,
    opening_sample
};

struct OpeningCase {
    const char* name{};
    oa::test::Ref self{};
    uint8_t table_done{};
    uint32_t game_tick{};
    int32_t mission_kind{};
    uint32_t mission_deadline{};
    uint32_t unit_flags{};
    uint32_t unit_order{};
    uint32_t unit_flagged{};
    int32_t unit_squad{};
    uint32_t unit_motion{};
    int32_t unit_x{};
    int32_t unit_z{};
    /// Bit pattern.
    uint32_t unit_work{};
    uint32_t unit_occupy{};
    oa::test::Ref unit_carrier{};
    uint32_t definition_cap{};
    uint32_t definition_traits{};
    uint32_t definition_build{};
    uint32_t carrier_flags{};
    int32_t sample_slot{};
    int32_t sample_x{};
    int32_t sample_z{};
    int32_t sample_measure{};
    oa::test::Ref game_ref{};
    /// Index into opening_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into opening_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpeningCalled : uint8_t {
    opening_calls_assign,
    opening_calls_claim,
    opening_calls_nearest,
    opening_calls_radius,
    opening_calls_center,
    opening_calls_vacant,
    opening_calls_clear
};

inline const auto& opening_cases = reference_file.cases<OpeningCase, 28>("opening");
inline const auto& opening_changes = reference_file.changes<32>("opening");
inline const auto& opening_calls = reference_file.calls<OpeningCalled, 3, 40>("opening");

enum AirTickBuffer : int8_t {
    air_tick_helper,
    air_tick_game,
    air_tick_table,
    air_tick_state,
    air_tick_list,
    air_tick_unit,
    air_tick_order,
    air_tick_definition,
    air_tick_seat,
    air_tick_owner,
    air_tick_squad,
    air_tick_methods,
    air_tick_other,
    air_tick_heap
};

struct AirTickCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t game_tick{};
    uint32_t game_width{};
    uint32_t game_height{};
    oa::test::Ref state_owner{};
    int32_t state_number{};
    oa::test::Ref state_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_order{};
    uint32_t unit_flagged{};
    int16_t unit_health{};
    uint32_t order_marks{};
    uint32_t definition_damage{};
    oa::test::Ref game_ref{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirTickCalled : uint8_t {
    air_tick_calls_center,
    air_tick_calls_search,
    air_tick_calls_assign,
    air_tick_calls_clear,
    air_tick_calls_builder,
    air_tick_calls_radius,
    air_tick_calls_choose,
    air_tick_calls_queue,
    air_tick_calls_changed,
    air_tick_calls_issue,
    air_tick_calls_allocate,
    air_tick_calls_release
};

inline const auto& air_tick_cases = reference_file.cases<AirTickCase, 14>("air_tick");
inline const auto& air_tick_changes = reference_file.changes<56>("air_tick");
inline const auto& air_tick_calls = reference_file.calls<AirTickCalled, 11, 76>("air_tick");

/// The point argument of each command, in call order.
inline constexpr int32_t destinations[][3] = {
    {8519680, 0, 31391744},
    {8716288, 0, 31391744},
    {0, 0, 14155776},
    {41877504, 0, 8388608},
    {39059456, 0, 25952256},
    {8519680, 0, 31391744},
    {0, 0, 14155776},
    {0, 0, 14155776},
    {39059456, 0, 25952256},
    {8716288, 0, 31391744},
};

/// One live unit per occupied slot. The builder and table views name the
/// same units. The assignment observer leaves the lists in place.
struct Fixture {
    // The live unit window can start at an odd address. Exercise the packed reads.
    alignas(uint32_t) uint8_t prefix{};
    KingdomsUnit unit{}, builder{}, carrier{}, weak{};
    KingdomsUnit* member = &unit;
    KingdomsUnit* candidate = &builder;
    KingdomsUnit* smaller = &weak;
    KingdomsUnitDef definition{};
    KingdomsPlayer player{}, owner{};
    KingdomsWeapon weapon{}, current{}, other{};
    BuildSquadTable table{};
    BuildSquad slots[99]{};
    SquadState states[99]{};
    SquadGroup group{};
    SquadHelper helpers[99]{};
    Squad squads[99]{};
    BuilderSquadHooks builders{};
    BuildQueueHooks hooks{};
    BuildSite sites[3]{};
    OrderPieceEnv pieces{};
    OrderPiece initial_orders[3]{};
    uint8_t occupied[3]{0, 1, 1};
    OrderPieceStore piece_store{initial_orders, occupied, 3};
    OrderQueueEnv initial_queue{};
    OrderQueueEnv queue{};
    OrderChoiceHooks choice{};
    ScriptKind script{};
    KingdomsOrder orders[2]{}, node{};
    uint8_t used[2]{};
    OrderStore store{orders, used, 2, 0};
    int32_t measure = 1;
    bool visible = true;
    /// Where a builder squad has claimed ground, away from its members.
    std::optional<oa::kingdoms::sim::map::CellPoint> site{};
    int own_reads = 0;
    int other_reads = 0;
    int positions = 0;
    int ranges = 0;
    int claims = 0;
    int assignments = 0;
    int32_t assigned = 0;
    int changes = 0;
    int32_t changed = -1;
    int32_t changed_number = -1;
    int issues = 0;
    int32_t args[8]{};
    int32_t point[3]{};
    int choices = 0;
    int queued = 0;

    static Fixture& from(void* c) { return *static_cast<Fixture*>(c); }

    Fixture() {
        for (int i = 1; i < 99; ++i) {
            table.squads[i] = i;
            slots[i].state = i;
            slots[i].table = 1;
            states[i].number = i;
            helpers[i].group = &group;
            helpers[i].squad = &squads[i];
            squads[i].index = i;
            if (i <= 20)
                group.slots[i] = &helpers[i];
        }
        builder.flags = weak.flags = 0x09000000;
        table.seat = 1;
        player.roster_flag = 2;
        sites[2].live = 1;
        hooks.primary = {sites, sites + 3};
        hooks.context = this;
        hooks.group = &group;
        hooks.squads = &builders;
        hooks.sites.context = this;
        hooks.sites.links.context = this;
        hooks.sites.links.table_at = [](void* c, oa_ref32 r) {
            OA_CHECK(r == 1);
            return &from(c).table;
        };
        hooks.sites.links.squad_at = [](void* c, oa_ref32 r) {
            OA_CHECK(r > 0 && r < 99);
            return r < 99 ? &from(c).slots[r] : nullptr;
        };
        hooks.sites.links.state_at = [](void* c, oa_ref32 r) {
            return r < 99 ? &from(c).states[r] : nullptr;
        };
        hooks.sites.links.seat_at = [](void* c, oa_ref32 r) {
            OA_CHECK(r == 1 || r == 2);
            return r == 1 ? &from(c).player : &from(c).owner;
        };
        hooks.sites.links.list_entry = [](void*, oa_ref32 p) -> oa_ref32 {
            OA_CHECK(p == 4 || p == 8 || p == 12);
            return p / 4;
        };
        hooks.sites.links.unit_at = [](void* c, oa_ref32 r) {
            OA_CHECK(r >= 1 && r <= 3);
            auto& x = from(c);
            return r == 1 ? x.member : r == 2 ? x.candidate : x.smaller;
        };
        hooks.builder_at = [](void* c, oa_ref32 r) {
            return r < 99 ? &from(c).helpers[r] : nullptr;
        };
        hooks.unit_definition = [](void* c, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &from(c).definition;
        };
        hooks.unit_carrier = [](void* c, const KingdomsUnit&) { return &from(c).carrier; };
        hooks.unit_owner = [](void* c, const KingdomsUnit&) {
            auto& x = from(c);
            ++x.claims;
            OA_CHECK(x.assignments == 1);
            return &x.player;
        };
        hooks.assign_squad = [](void* c, KingdomsUnit& u, int32_t slot) {
            auto& x = from(c);
            OA_CHECK(&u == &x.unit);
            OA_CHECK(x.changes == 0 && x.choices == 0);
            ++x.assignments;
            x.assigned = slot;
        };
        builders.context = this;
        builders.slot_weapon =
            [](void* c, const KingdomsUnit& u, int32_t slot) -> const KingdomsWeapon* {
            auto& x = from(c);
            OA_CHECK(slot == 0);
            if (&u == &x.unit)
                return x.own_reads++ == 0 ? &x.current : &x.other;
            ++x.other_reads;
            return &u == &x.weak ? &x.other : &x.weapon;
        };
        hooks.sites.squad_position =
            [](void* c, const BuildSquad& squad, oa::kingdoms::sim::map::CellPoint& p) -> uint8_t {
            auto& x = from(c);
            ++x.positions;
            OA_CHECK(&squad == &x.slots[squad.state]);
            // The squad being stepped is a flying one, which has no site.
            const bool flying = squad.state == 22;
            if (!flying && x.site) {
                p = *x.site;
                return x.visible;
            }
            int32_t point[3]{};
            const bool found =
                sim_average_squad_position(x.helpers[squad.state], point, 0, x.builders);
            p = {point[0], point[1], point[2]};
            return static_cast<uint8_t>(found && (flying || x.visible));
        };
        hooks.sites.site_measure = [](void* c, const BuildSquad&, int32_t which) {
            auto& x = from(c);
            OA_CHECK(which == 1);
            ++x.ranges;
            return x.measure;
        };
        hooks.sites.order_at = [](void* c, oa_ref32 r) {
            OA_CHECK(r == 1);
            return &from(c).node;
        };
        initial_orders[1].kind = 1;
        initial_orders[1].link_pad = 1;
        initial_orders[2].marks = 0x20000;
        initial_queue.orders = &piece_store;
        initial_queue.hooks.context = this;
        initial_queue.hooks.release_piece = [](void* c, uint32_t slot) {
            OA_CHECK(slot == 1 && from(c).assignments == 0);
        };
        pieces.queue = &initial_queue;
        hooks.sites.pieces = &pieces;
    }

    void occupy(int slot, KingdomsUnit** who) {
        states[slot].units_begin = who == &member ? 4 : who == &candidate ? 8 : 12;
        states[slot].units_end = states[slot].units_begin + 4;
        squads[slot].units = {who, 1, 1};
    }

    void air_orders(KingdomsGame& game) {
        hooks.set_slot_changed = [](void* c, KingdomsPlayer* seat, int32_t number, int32_t flag) {
            auto& x = from(c);
            OA_CHECK(seat == &x.player && x.issues == 0 && x.assignments == x.queued);
            ++x.changes;
            x.changed = flag;
            x.changed_number = number;
        };
        hooks.issue_matching = [](void* c,
                                  KingdomsPlayer* seat,
                                  int32_t number,
                                  int32_t command,
                                  int32_t a,
                                  int32_t b,
                                  const int32_t* p,
                                  int32_t d,
                                  int32_t last) {
            auto& x = from(c);
            OA_CHECK(x.changes == 1);
            ++x.issues;
            x.args[0] = seat == &x.owner  ? static_cast<int32_t>(air_tick_owner)
                        : seat == nullptr ? -1
                                          : -2;
            x.args[1] = number;
            x.args[2] = command;
            x.args[3] = a;
            x.args[4] = b;
            x.args[6] = d;
            x.args[7] = last;
            std::memcpy(x.point, p, sizeof x.point);
        };
        definition.capability_flags = 0x100;
        choice.context = this;
        choice.definition_of = hooks.unit_definition;
        choice.script_index = [](void* c, const char* name) -> uint8_t {
            auto& x = from(c);
            OA_CHECK(std::strcmp(name, "QMOVE") == 0);
            OA_CHECK(x.assignments == 1 && x.ranges == 1);
            ++x.choices;
            return 5;
        };
        hooks.sites.choice = &choice;
        hooks.queue = &queue;
        queue.game = &game;
        queue.units = &unit;
        queue.unit_count = 1;
        queue.orders = &store;
        queue.hooks.context = this;
        queue.hooks.script_at = [](void* c, uint8_t kind) -> const ScriptKind* {
            OA_CHECK(kind == 5);
            return &from(c).script;
        };
        queue.hooks.player_from_ref = [](void* c, oa_ref32) { return &from(c).player; };
        queue.hooks.drop_marked_orders = [](void* c, KingdomsUnit& u, int32_t flag) {
            auto& x = from(c);
            OA_CHECK(x.choices == 1 && &u == &x.unit && flag == 0);
            ++x.queued;
        };
        player.occupied = 1;
        player.status = 2;
    }
};

void high_slots() {
    for (const auto& row : vacant_slot_cases) {
        Fixture x;
        for (int i = 0; i < 15; ++i) {
            const auto ref = row.table_slots[i];
            if (ref.buffer == vacant_slot_full)
                x.occupy(81 + i, &x.candidate);
            else {
                x.states[81 + i].units_begin = row.unused_begin;
                x.states[81 + i].units_end = row.unused_end;
            }
        }
        OA_CHECK(sim_first_empty_high_slot(x.table, x.hooks.sites.links) == row.result);
    }
}

template <class Row, class Call, class Search>
void builder_slots(const Row& row, const Call* calls, Search search) {
    Fixture x;
    x.unit.flags = 0x09000000;
    x.occupy(22, &x.member);
    const auto* trace = calls + row.first_call;
    x.current.damage_default = static_cast<uint16_t>(trace[0].result.offset);
    int sums = 0;
    for (uint32_t i = 0; i < row.call_count; ++i) {
        if (trace[i].argument_count == 2) {
            OA_CHECK(trace[i].arguments[1].offset == 0);
            ++sums;
        }
    }
    if (sums == 2)
        x.other.damage_default = static_cast<uint16_t>(trace[1].result.offset);
    if (row.result == 5) {
        // Only the second candidate reaches the minimum.
        x.occupy(4, &x.smaller);
        x.other.damage_default = 99;
        x.occupy(5, &x.candidate);
        x.weapon.damage_default = 100;
    } else if (row.result == 7) {
        // Only the retry with no minimum admits this unit.
        x.occupy(7, &x.candidate);
    }
    OA_CHECK(search(x.slots[22], row.point_xyz, x.hooks) == row.result);
    OA_CHECK(x.own_reads == sums);
    OA_CHECK(x.other_reads == (row.result == 5 ? 2 : row.result == 7 ? 1 : 0));
}

template <class T, class Change>
void patch_byte(T& record, const Change& change) {
    OA_CHECK(change.offset < sizeof(T));
    if (change.offset < sizeof(T))
        reinterpret_cast<uint8_t*>(&record)[change.offset] = change.value;
}

void opening_assignment(KingdomsGame& game) {
    for (const auto& row : opening_cases) {
        Fixture x;
        game.sim_tick = row.game_tick;
        x.table.opening_done = row.table_done;
        x.unit.flags = row.unit_flags;
        x.unit.node_list = row.unit_order;
        x.unit.flagged_node_list = row.unit_flagged;
        x.unit.squad_index = static_cast<uint32_t>(row.unit_squad);
        x.unit.motion = row.unit_motion;
        x.unit.pos_x = row.unit_x;
        x.unit.pos_z = row.unit_z;
        std::memcpy(&x.unit.build_remaining, &row.unit_work, 4);
        x.unit.occupy_follow = row.unit_occupy;
        x.unit.carrier = row.unit_carrier.buffer == opening_carrier ? 1 : 0;
        x.carrier.flags = row.carrier_flags;
        x.definition.capability_flags = row.definition_cap;
        x.definition.trait_flags = row.definition_traits;
        x.definition.build_list_a = row.definition_build;
        x.builder.flags = 0x01000000;
        x.builder.pos_x = row.sample_x;
        x.builder.pos_z = row.sample_z;
        x.measure = row.sample_measure;
        for (int slot = 1; slot <= 21; ++slot) {
            if (slot == row.sample_slot || row.sample_slot < 0)
                x.occupy(slot, &x.candidate);
        }
        auto expected_table = x.table;
        auto expected_unit = x.unit;
        auto expected_active = x.states[1];
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = opening_changes[row.first_change + i];
            if (change.buffer == opening_table)
                patch_byte(expected_table, change);
            else if (change.buffer == opening_unit)
                patch_byte(expected_unit, change);
            else if (change.buffer == opening_active)
                patch_byte(expected_active, change);
            else
                OA_CHECK(false);
        }
        int assigns = 0, ranges = 0, claims = 0, assigned = 0, searches = 0, places = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = opening_calls[row.first_call + i];
            switch (call.called) {
            case opening_calls_assign:
                ++assigns;
                OA_CHECK(call.arguments[0].buffer == opening_unit);
                assigned = static_cast<int32_t>(call.arguments[1].offset);
                break;
            case opening_calls_claim:
                ++claims;
                x.player.roster_flag = static_cast<uint8_t>(call.arguments[1].offset);
                break;
            case opening_calls_nearest:
                ++searches;
                x.visible = call.result.offset != 0;
                break;
            case opening_calls_radius:
                ++ranges;
                break;
            case opening_calls_center:
                ++places;
                break;
            default:
                break;
            }
        }
        sim_assign_opening_squads(
            x.table, game, {&x.unit, &x.unit}, row.mission_kind, row.mission_deadline, x.hooks
        );
        OA_CHECK(std::memcmp(&x.table, &expected_table, sizeof x.table) == 0);
        OA_CHECK(std::memcmp(&x.unit, &expected_unit, sizeof x.unit) == 0);
        OA_CHECK(std::memcmp(&x.states[1], &expected_active, sizeof expected_active) == 0);
        OA_CHECK(x.claims == claims && x.ranges == ranges);
        OA_CHECK(x.assignments == assigns && x.assigned == assigned);
        OA_CHECK(x.positions == ranges + places + (row.sample_slot < 0 ? 20 : searches));
    }
}

void air_orders(KingdomsGame& game) {
    std::size_t destination = 0;
    // The last pass asks for wings of two, so the squad of one stays home.
    for (const int32_t wing : {0, 2})
        for (const auto& row : air_tick_cases) {
            Fixture x;
            x.air_orders(game);
            x.hooks.patrol_size = wing;
            game.sim_tick = row.game_tick;
            game.map_pixels_x = row.game_width;
            game.map_pixels_y = row.game_height;
            x.unit.flags = row.unit_flags;
            x.unit.health = row.unit_health;
            x.unit.node_list = row.unit_order.buffer == air_tick_order ? 1 : 0;
            x.unit.flagged_node_list = row.unit_flagged;
            x.node.marks = row.order_marks;
            x.definition.max_damage = row.definition_damage;
            x.states[22].seat = row.state_owner.buffer == air_tick_owner ? 2 : 0;
            x.states[22].number = row.state_number;
            if (row.state_last.offset != 0)
                x.occupy(22, &x.member);
            x.occupy(5, &x.candidate);
            // A dropped unit goes to the squad's site, not to where its builder stands.
            x.site = {65536, 131072, 196608};
            x.builder.pos_x = 52428800;
            x.builder.pos_z = 26214400;
            x.weapon.damage_default = 100;
            x.slots[22].wake_tick = 0x77777777;
            auto expected = x.slots[22];
            for (uint32_t i = 0; i < row.change_count; ++i) {
                const auto& change = air_tick_changes[row.first_change + i];
                OA_CHECK(change.buffer == air_tick_helper);
                patch_byte(expected, change);
            }
            uint32_t state = row.seed;
            sim_tick_vtol_squad(x.slots[22], game, state, x.hooks);
            OA_CHECK(std::memcmp(&x.slots[22], &expected, sizeof expected) == 0);
            if (wing != 0) {
                OA_CHECK(x.issues == 0);
                continue;
            }
            OA_CHECK(x.unit.flagged_node_list == row.unit_flagged);
            OA_CHECK(row.seed_written && state == row.seed_after);
            int assignments = 0, changes = 0, issues = 0, searches = 0, ranges = 0, queued = 0,
                choices = 0, places = 0;
            for (uint32_t i = 0; i < row.call_count; ++i) {
                const auto& call = air_tick_calls[row.first_call + i];
                const auto* args = call.arguments;
                switch (call.called) {
                case air_tick_calls_search:
                    ++searches;
                    break;
                case air_tick_calls_builder:
                case air_tick_calls_center:
                    ++places;
                    break;
                case air_tick_calls_assign:
                    ++assignments;
                    OA_CHECK(args[0].buffer == air_tick_unit && x.assigned == args[1].offset);
                    break;
                case air_tick_calls_radius:
                    ++ranges;
                    break;
                case air_tick_calls_choose:
                    ++choices;
                    break;
                case air_tick_calls_queue: {
                    ++queued;
                    const auto& order = x.orders[1];
                    OA_CHECK(x.used[1] == 1 && x.unit.node_list == 1);
                    OA_CHECK(order.kind == static_cast<uint8_t>(args[0].offset));
                    OA_CHECK((order.marks & 0x1000u) != 0);
                    OA_CHECK(order.count == args[5].offset && order.extra == args[6].offset);
                    OA_CHECK(
                        order.pos_x == 65536 && order.pos_y == 131072 && order.pos_z == 196608
                    );
                    break;
                }
                case air_tick_calls_changed:
                    ++changes;
                    OA_CHECK(args[0].buffer == air_tick_seat);
                    OA_CHECK(x.changed_number == args[1].offset && x.changed == args[2].offset);
                    break;
                case air_tick_calls_issue:
                    ++issues;
                    OA_CHECK(x.args[0] == args[0].buffer);
                    for (int k = 1; k < 8; ++k)
                        if (k != 5)
                            OA_CHECK(x.args[k] == args[k].offset);
                    OA_CHECK(std::memcmp(x.point, destinations[destination], sizeof x.point) == 0);
                    ++destination;
                    break;
                default:
                    break;
                }
            }
            OA_CHECK(x.assignments == assignments && x.changes == changes && x.issues == issues);
            OA_CHECK(
                x.positions == searches + ranges + places && x.ranges == ranges &&
                x.queued == queued && x.choices == choices
            );
        }
    OA_CHECK(destination == std::size(destinations));
}

void run() {
    static KingdomsGame game{};
    high_slots();
    for (const auto& row : strike_slot_cases)
        builder_slots(row, strike_slot_calls, sim_strike_builder_slot);
    for (const auto& row : air_slot_cases)
        builder_slots(row, air_slot_calls, sim_vtol_builder_slot);
    opening_assignment(game);
    air_orders(game);
}

// clang-format off
enum BackupTickBuffer : int8_t { backup_tick_helper, backup_tick_game, backup_tick_table, backup_tick_squad, backup_tick_methods, backup_tick_state, backup_tick_other, backup_tick_player };

struct BackupTickCase {
    const char* name{};
    oa::test::Ref self{};
    uint32_t game_tick{};
    oa::test::Ref state_seat{};
    uint32_t state_number{};
    uint32_t state_paired{};
    uint32_t state_begin{};
    uint32_t state_end{};
    uint32_t other_begin{};
    uint32_t other_end{};
    oa::test::Ref game_ref{};
    /// Index into backup_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into backup_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BackupTickCalled : uint8_t { backup_tick_calls_center, backup_tick_calls_issue };
using BackupTickCall = oa::test::Call<BackupTickCalled, 8>;

inline const auto& backup_tick_cases = reference_file.cases<BackupTickCase, 5>("backup_tick");
inline const auto& backup_tick_changes = reference_file.changes<20>("backup_tick");
inline const auto& backup_tick_calls = reference_file.calls<BackupTickCalled, 8, 5>("backup_tick");

enum IdleSquadBuffer : int8_t { idle_squad_squad, idle_squad_game };

struct IdleSquadCase {
    oa::test::Ref self{};
    uint32_t squad_wake{};
    uint32_t game_tick{};
    oa::test::Ref current{};
    /// Index into idle_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& idle_squad_cases = reference_file.cases<IdleSquadCase, 3>("idle_squad");
inline const auto& idle_squad_changes = reference_file.changes<12>("idle_squad");

// clang-format on

template <class Row, class Changes>
void check_wake(
    const Row& c, const Changes& changes, const BuildSquad& before, const BuildSquad& after
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(BuildSquad)>>(before);
    for (uint32_t n = 0; n < c.change_count; ++n) {
        const auto& change = changes[c.first_change + n];
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, sizeof after) == 0);
}

void check_rally() {
    static KingdomsGame game{};
    for (const auto& c : idle_squad_cases) {
        BuildSquad helper{};
        game.sim_tick = c.game_tick;
        helper.wake_tick = c.squad_wake;
        auto before = helper;
        sim_tick_squad_helper(helper, game);
        check_wake(c, idle_squad_changes, before, helper);
    }
    for (const auto& c : backup_tick_cases) {
        Fixture x;
        game.sim_tick = c.game_tick;
        auto& helper = x.slots[96];
        helper.wake_tick = 0x77777777;
        const auto before = helper;
        auto& state = x.states[96];
        state.seat = c.state_seat.buffer == backup_tick_player ? 1 : 0;
        state.number = static_cast<int32_t>(c.state_number);
        state.values[squad_value_paired_slot] = static_cast<int32_t>(c.state_paired);
        state.units_begin = c.state_begin;
        state.units_end = c.state_end;
        auto& other = x.states[c.state_paired];
        other.units_begin = c.other_begin;
        other.units_end = c.other_end;

        struct Calls {
            Fixture& fixture;
            const BackupTickCase& row;
            uint32_t count{};

            const BackupTickCall& next(BackupTickCalled kind) {
                OA_CHECK(count < row.call_count);
                const auto& call = backup_tick_calls[row.first_call + count++];
                OA_CHECK(call.called == kind);
                return call;
            }
        } log{x, c};

        x.hooks.sites.context = x.hooks.context = &log;
        x.hooks.sites.squad_position = [](void* context,
                                          const BuildSquad& group,
                                          oa::kingdoms::sim::map::CellPoint& point) -> uint8_t {
            auto& calls = *static_cast<Calls*>(context);
            const auto& call = calls.next(backup_tick_calls_center);
            OA_CHECK(&group == &calls.fixture.slots[calls.row.state_paired]);
            point = {11, 12, 13};
            return static_cast<uint8_t>(call.result.offset);
        };
        x.hooks.issue_matching = [](void* context,
                                    KingdomsPlayer* seat,
                                    int32_t slot,
                                    int32_t command,
                                    int32_t a,
                                    int32_t b,
                                    const int32_t* point,
                                    int32_t last,
                                    int32_t extra) {
            auto& calls = *static_cast<Calls*>(context);
            const auto& call = calls.next(backup_tick_calls_issue);
            OA_CHECK(
                seat ==
                (call.arguments[0].buffer == backup_tick_player ? &calls.fixture.player : nullptr)
            );
            OA_CHECK(slot == call.arguments[1].offset && command == call.arguments[2].offset);
            OA_CHECK(a == call.arguments[3].offset && b == call.arguments[4].offset);
            OA_CHECK(point[0] == 11 && point[1] == 12 && point[2] == 13);
            OA_CHECK(
                last == call.arguments[6].offset &&
                static_cast<uint32_t>(extra) == call.arguments[7].offset
            );
        };
        sim_tick_backup_squad(helper, game, x.hooks);
        check_wake(c, backup_tick_changes, before, helper);
        OA_CHECK(log.count == c.call_count);
    }
}

} // namespace opening_tests

namespace retarget_tests {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

// clang-format off
enum AimBuffer : int8_t { aim_unit, aim_target };

struct AimCase {
    const char* name{};
    oa::test::Ref attacker{};
    int32_t index{};
    uint32_t unit_flags{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AimCalled : uint8_t { aim_calls_pick, aim_calls_store, aim_calls_clear };
using AimCall = oa::test::Call<AimCalled, 3>;

inline const auto& aim_cases = reference_file.cases<AimCase, 4>("aim");
inline const auto& aim_calls = reference_file.calls<AimCalled, 3, 4>("aim");

enum WalkBuffer : int8_t { walk_units, walk_table, walk_player, walk_target, walk_enemy, walk_type, walk_opponent, walk_bits, walk_primary, walk_second, walk_third, walk_behavior, walk_operations, walk_config, walk_limits, walk_lists, walk_game, walk_plots, walk_motion, walk_script };

struct WalkCase {
    const char* name{};
    oa::test::Ref roster{};
    uint32_t flags{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_remaining{};
    uint8_t units_activity{};
    int16_t units_health{};
    /// Bit pattern.
    uint32_t units_mana{};
    oa::test::Ref table_cursor{};
    uint8_t table_gate{};
    uint8_t player_allied{};
    uint8_t player_status{};
    uint32_t target_flags{};
    uint8_t target_activity{};
    int16_t target_health{};
    uint32_t type_traits{};
    uint32_t type_caps{};
    uint32_t opponent_special{};
    uint32_t opponent_caps{};
    uint32_t bits_bad{};
    uint16_t primary_damage{};
    uint16_t third_area{};
    uint32_t third_flags{};
    /// Bit pattern.
    uint32_t third_cost{};
    int32_t limits_count{};
    uint8_t lists_near{};
    uint8_t lists_third{};
    uint16_t plots_ground{};
    int32_t motion_yard{};
    uint8_t script_kind{};
    uint32_t seed{};
    oa::test::Ref config_ptr{};
    oa::test::Ref global_game{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkCalled : uint8_t { walk_calls_gate, walk_calls_lookup, walk_calls_level, walk_calls_current, walk_calls_switch_slot, walk_calls_pick, walk_calls_clear, walk_calls_sorted, walk_calls_third, walk_calls_release, walk_calls_hold, walk_calls_stone, walk_calls_freeze, walk_calls_capture };
using WalkCall = oa::test::Call<WalkCalled, 5>;

inline const auto& walk_cases = reference_file.cases<WalkCase, 55>("walk");
inline const auto& walk_changes = reference_file.changes<106>("walk");
inline const auto& walk_calls = reference_file.calls<WalkCalled, 5, 271>("walk");

// clang-format on

struct AimFixture {
    KingdomsUnit attacker{};
    KingdomsUnit target{};
    KingdomsUnitDef type{};
    KingdomsPlayer owner{};
    KingdomsWeapon weapon{};
    SeatPicture picture{};
    SeatPicture* pictures[10]{};
    KingdomsUnit* listed[1]{&target};
    uint32_t next{};
    uint32_t end{};
    int32_t ranges{};

    static AimFixture& get(void* context) { return *static_cast<AimFixture*>(context); }

    const AimCall& take(AimCalled action, int32_t index) {
        OA_CHECK(next < end);
        if (next >= end)
            return aim_calls[0];
        const auto& call = aim_calls[next++];
        OA_CHECK(call.called == action);
        OA_CHECK(call.arguments[0].buffer == aim_unit);
        OA_CHECK(call.arguments[action == aim_calls_store ? 2 : 1].offset == index);
        return call;
    }

    void test(const AimCase& c) {
        next = c.first_call;
        end = next + c.call_count;
        attacker.flags = c.unit_flags;
        owner.occupied = 1;
        owner.status = 2;
        target.flags = 0x1000001;
        pictures[0] = &picture;
        if (next < end && aim_calls[next].result.buffer == aim_target)
            picture.primary = {listed, 1, 1};
        BuildQueueHooks hooks{};
        hooks.context = this;
        hooks.sites.seat_pictures = pictures;
        auto& nearby = hooks.nearby;
        nearby.context = this;
        nearby.unit_definition = [](void* ctx, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &get(ctx).type;
        };
        nearby.defined_weapon =
            [](void* ctx, const KingdomsUnitDef&, int32_t index) -> const KingdomsWeapon* {
            auto& x = get(ctx);
            const auto& call = x.take(aim_calls_pick, index);
            OA_CHECK(call.arguments[2].offset == 1);
            return &x.weapon;
        };
        nearby.slot_weapon = [](void* ctx, const KingdomsUnit&, int32_t) -> const KingdomsWeapon* {
            return &get(ctx).weapon;
        };
        nearby.unit_owner = [](void* ctx, const KingdomsUnit&) { return &get(ctx).owner; };
        nearby.weapon_range = [](void* ctx, const KingdomsUnit& unit, uint32_t index) {
            auto& x = get(ctx);
            OA_CHECK(&unit == &x.attacker);
            OA_CHECK(x.next > 0 && index == aim_calls[x.next - 1].arguments[1].offset);
            ++x.ranges;
            return 50;
        };
        nearby.behavior_extra = nearby.behavior_stone = nearby.behavior_freeze =
            nearby.behavior_hold = [](void*, const KingdomsWeapon&) -> uint8_t { return 0; };
        nearby.weapon_damage = [](void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
            return 1;
        };
        nearby.weapon_min_range = [](void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
            return 0;
        };
        nearby.damage_divisor = [](void*, const KingdomsWeapon&, const KingdomsUnit&) { return 1; };
        nearby.category_words = [](void*, const KingdomsUnitDef&, int32_t) -> const uint32_t* {
            static constexpr uint32_t words[]{0};
            return words;
        };
        hooks.store_target =
            [](void* ctx, KingdomsUnit& unit, KingdomsUnit& picked, int32_t index) {
                auto& x = get(ctx);
                const auto& call = x.take(aim_calls_store, index);
                OA_CHECK(&unit == &x.attacker && &picked == &x.target);
                OA_CHECK(call.arguments[1].buffer == aim_target);
            };
        hooks.clear_target = [](void* ctx, KingdomsUnit& unit, int32_t index) {
            auto& x = get(ctx);
            OA_CHECK(&unit == &x.attacker);
            x.take(aim_calls_clear, index);
        };
        const KingdomsUnit before = attacker;
        uint32_t state = c.seed;
        sim_aim_builder_weapon(attacker, c.index, state, hooks);
        OA_CHECK(next == end);
        OA_CHECK(ranges == (c.call_count == 0 ? 0 : 1));
        OA_CHECK(state == (c.seed_written ? c.seed_after : c.seed));
        OA_CHECK(std::memcmp(&attacker, &before, sizeof(before)) == 0);
    }
};

struct WalkFixture {
    KingdomsUnit units[3]{};
    KingdomsUnit target{};
    KingdomsUnitDef type{}, opponent{};
    KingdomsWeapon weapons[3]{};
    KingdomsPlayer player{}, enemy{};
    BuildSquadTable table{};
    SeatPicture picture{};
    SeatPicture* pictures[10]{};
    KingdomsUnit* listed[6]{};
    KingdomsUnit neighbor{};
    uint32_t bits{};
    uint32_t next{};
    uint32_t end{};
    bool checked_bad_type{};
    BuilderSquadHooks squads{};
    oa::kingdoms::sim::map::MapPlot plots[1]{};
    Motion motion{};
    OrderQueueEnv queue{};
    uint8_t script_kind{};

    static WalkFixture& get(void* context) { return *static_cast<WalkFixture*>(context); }

    const WalkCall& take(WalkCalled action) {
        // The two gathers now read the seat picture directly and own no storage.
        // Their effect is checked by the subsequent queries and weapon choice.
        while (next < end) {
            const auto& call = walk_calls[next++];
            if (call.called == walk_calls_release) {
                OA_CHECK(call.arguments[0].buffer == walk_lists);
                continue;
            }
            if (call.called == walk_calls_sorted || call.called == walk_calls_third) {
                OA_CHECK(call.arguments[0].offset == units[1].seat_byte);
                OA_CHECK(
                    call.arguments[1].buffer == walk_target && call.arguments[1].offset == 104
                );
                OA_CHECK(call.arguments[2].offset == weapons[2].area_of_effect);
                OA_CHECK(call.arguments[3].offset == 0 && call.arguments[4].buffer == -2);
                continue;
            }
            OA_CHECK(call.called == action);
            return call;
        }
        OA_CHECK(next < end);
        return walk_calls[0];
    }

    const WalkCall& unit_call(WalkCalled action, KingdomsUnit& unit, int32_t index) {
        const auto& call = take(action);
        OA_CHECK(&unit == &units[1]);
        OA_CHECK(call.arguments[0].buffer == walk_units && call.arguments[0].offset == 312);
        OA_CHECK(call.arguments[1].offset == index);
        return call;
    }

    BuildQueueHooks bindings() {
        BuildQueueHooks hooks{};
        hooks.context = hooks.sites.links.context = hooks.nearby.context = this;
        hooks.sites.seat_pictures = pictures;
        hooks.sites.links.seat_at = [](void* ctx, oa_ref32 seat) {
            OA_CHECK(seat == 1);
            auto& x = get(ctx);
            if ((x.type.capability_flags & OA_KINGDOMS_CAP_GATE) != 0) {
                const auto& call = x.take(walk_calls_gate);
                OA_CHECK(call.arguments[0].buffer == walk_table);
                OA_CHECK(call.result.offset == x.table.gate_fallback);
            }
            return &x.player;
        };
        hooks.squads = &squads;
        squads.context = this;
        squads.plots = plots;
        squads.unit_array = [](void* ctx, const KingdomsGame&) {
            auto& x = get(ctx);
            return UnitRange{x.units, x.units + 2};
        };
        squads.unit_motion = [](void* ctx, const KingdomsUnit& unit) -> const Motion* {
            auto& x = get(ctx);
            OA_CHECK(&unit == &x.units[2]);
            return &x.motion;
        };
        squads.queue = &queue;
        queue.hooks.context = this;
        queue.hooks.kind_for_name = [](void* ctx, const char* name) {
            auto& x = get(ctx);
            const auto& call = x.take(walk_calls_lookup);
            OA_CHECK(call.result.buffer == walk_script && call.result.offset == 0);
            OA_CHECK(std::strcmp(name, "Activate") == 0);
            return x.script_kind;
        };
        hooks.sites.links.unit_at = [](void* ctx, oa_ref32 ref) -> KingdomsUnit* {
            auto& x = get(ctx);
            const uint32_t delta = ref - x.player.units_begin;
            OA_CHECK(delta <= 624 && delta % 312 == 0);
            return delta <= 624 ? &x.units[delta / 312] : nullptr;
        };
        hooks.unit_owner = [](void* ctx, const KingdomsUnit& unit) {
            auto& x = get(ctx);
            return &unit == &x.target ? &x.enemy : &x.player;
        };
        hooks.unit_definition = hooks.nearby.unit_definition =
            [](void* ctx, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
            auto& x = get(ctx);
            return &unit == &x.target ? &x.opponent : &x.type;
        };
        hooks.slot_weapon =
            [](void* ctx, const KingdomsUnit&, int32_t slot) -> const KingdomsWeapon* {
            OA_CHECK(slot >= 0 && slot < 3);
            return slot >= 0 && slot < 3 ? &get(ctx).weapons[slot] : nullptr;
        };
        hooks.current_target = [](void* ctx, KingdomsUnit& unit, int32_t index) -> KingdomsUnit* {
            auto& x = get(ctx);
            const auto& call = x.unit_call(walk_calls_current, unit, index);
            return call.result.buffer == walk_target ? &x.target : nullptr;
        };
        hooks.mana_cost = [](void* ctx, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
            auto& x = get(ctx);
            OA_CHECK(&unit == &x.units[1]);
            const auto& call = x.take(walk_calls_level);
            OA_CHECK(call.arguments[0].buffer == walk_units && call.arguments[0].offset == 312);
            OA_CHECK(call.result.offset == 0);
            return weapon.mana_per_shot;
        };
        hooks.behavior_byte =
            [](void* ctx, const KingdomsWeapon& weapon, int32_t query) -> uint8_t {
            auto& x = get(ctx);
            OA_CHECK(query == 0x14 || query == 0x1c || query == 0x20 || query == 0x24);
            const auto which = query == 0x14   ? walk_calls_hold
                               : query == 0x1c ? walk_calls_stone
                               : query == 0x20 ? walk_calls_freeze
                                               : walk_calls_capture;
            const auto& call = x.take(which);
            OA_CHECK(call.arguments[0].buffer == walk_behavior);
            OA_CHECK(call.arguments[0].offset == (&weapon - &x.weapons[1]) * 4);
            return static_cast<uint8_t>(call.result.offset);
        };
        hooks.bad_target =
            [](void* ctx, const KingdomsUnitDef& definition, int32_t index, uint16_t type_index) {
                auto& x = get(ctx);
                OA_CHECK(&definition == &x.type);
                OA_CHECK(index == 2 && type_index == 37);
                x.checked_bad_type = true;
                return (x.bits & 32) != 0;
            };
        hooks.nearby.defined_weapon = [](void* ctx,
                                         const KingdomsUnitDef& definition,
                                         int32_t index) -> const KingdomsWeapon* {
            auto& x = get(ctx);
            OA_CHECK(&definition == &x.type);
            const auto& call = x.unit_call(walk_calls_pick, x.units[1], index);
            OA_CHECK(call.arguments[2].offset == 1 && call.result.offset == 0);
            return nullptr;
        };
        hooks.clear_target = [](void* ctx, KingdomsUnit& unit, int32_t index) {
            get(ctx).unit_call(walk_calls_clear, unit, index);
        };
        hooks.switch_weapon = [](void* ctx, KingdomsUnit& unit, int32_t index) {
            get(ctx).unit_call(walk_calls_switch_slot, unit, index);
        };
        return hooks;
    }

    void test(const WalkCase& c, KingdomsGame& game, uint8_t owner_index = 2) {
        next = c.first_call;
        end = next + c.call_count;
        table.seat = 1;
        table.gate_fallback = c.table_gate;
        player.units_begin = 0x1000;
        table.cursor = player.units_begin + static_cast<oa_ref32>(c.table_cursor.offset);
        player.units_end = 0x1270;
        player.occupied = 1;
        player.status = c.player_status;
        player.allied[2] = c.player_allied;
        player.block_after_allied[2] = c.player_allied;
        enemy.index = owner_index;
        game.map_tiles_x = 1;
        game.map_tiles_y = 1;
        plots[0].ground_unit = c.plots_ground;
        motion.speed = c.motion_yard;
        script_kind = c.script_kind;
        units[2].seat_byte = 3;
        units[2].motion = 1;
        units[2].flags = 0x1000000;
        auto& unit = units[1];
        unit.flags = c.units_flags;
        unit.health = c.units_health;
        unit.activity = c.units_activity;
        unit.build_remaining = std::bit_cast<float>(c.units_remaining);
        unit.mana_current = std::bit_cast<float>(c.units_mana);
        unit.mana_max = 100;
        unit.seat_byte = 3;
        unit.weapons[2].flags = 4;
        type.trait_flags = c.type_traits;
        type.capability_flags = c.type_caps;
        type.special_flags = 0;
        type.max_damage = 300;
        bits = c.bits_bad;
        target.flags = c.target_flags;
        target.activity = c.target_activity;
        target.health = c.target_health;
        target.type_index = 37;
        target.pos_x = 65536000;
        opponent.special_flags = c.opponent_special;
        opponent.capability_flags = c.opponent_caps;
        weapons[0].damage_default = c.primary_damage;
        weapons[2].area_of_effect = c.third_area;
        weapons[2].flags = c.third_flags;
        weapons[2].mana_per_shot = std::bit_cast<float>(c.third_cost);
        neighbor.flags = 0x1000001;
        neighbor.pos_x = target.pos_x + 65536 * c.third_area;
        for (auto& item : listed)
            item = &neighbor;
        picture.primary = {listed, c.lists_near, 6};
        picture.third = {listed, c.lists_third, 6};
        pictures[3] = &picture;

        BuildSquadTable expected = table;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = walk_changes[c.first_change + i];
            OA_CHECK(change.buffer == walk_table && change.offset < sizeof(expected));
            if (change.offset < sizeof(expected))
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        KingdomsUnit before[3]{};
        std::memcpy(before, units, sizeof(units));
        const auto target_before = target;
        uint32_t state = c.seed;
        sim_retarget_finished_units(
            table, game, {units, units + 2}, c.limits_count, c.flags, {}, state, bindings()
        );
        OA_CHECK(next == end);
        OA_CHECK(!c.player_allied || !checked_bad_type);
        OA_CHECK(std::memcmp(&table, &expected, sizeof(table)) == 0);
        OA_CHECK(std::memcmp(units, before, sizeof(units)) == 0);
        OA_CHECK(std::memcmp(&target, &target_before, sizeof(target)) == 0);
        OA_CHECK(state == (c.seed_written ? c.seed_after : c.seed));
    }
};

// Under weapons.retarget-out-of-range a weapon drops a target it cannot reach.
void check_out_of_range(KingdomsGame& game) {
    constexpr uint32_t fire_at_will = 0x80000;
    static bool reach;
    static int32_t cleared;
    for (const bool enabled : {false, true})
        for (const bool in_range : {false, true}) {
            reach = in_range;
            cleared = 0;
            WalkFixture w;
            w.table.seat = 1;
            w.player.units_begin = 0x1000;
            w.player.units_end = 0x1270;
            w.table.cursor = 0x1000;
            w.enemy.index = 2;
            w.target.flags = 0x1000001;
            w.units[1].flags = 0x01000000u | OA_KINGDOMS_UNIT_ARMED | fire_at_will;
            w.units[1].weapons[0].flags = OA_KINGDOMS_SLOT_ATTACHED;
            w.pictures[0] = &w.picture;
            auto hooks = w.bindings();
            hooks.retarget_out_of_range = enabled;
            hooks.current_target = [](void* ctx, KingdomsUnit&, int32_t) {
                return &WalkFixture::get(ctx).target;
            };
            hooks.behavior_byte = [](void*, const KingdomsWeapon&, int32_t) -> uint8_t {
                return 0;
            };
            hooks.bad_target = [](void*, const KingdomsUnitDef&, int32_t, uint16_t) {
                return false;
            };
            hooks.nearby.weapon_damage =
                [](void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) -> int32_t {
                return reach ? 1 : 0;
            };
            hooks.nearby.defined_weapon = [](void*,
                                             const KingdomsUnitDef&,
                                             int32_t) -> const KingdomsWeapon* { return nullptr; };
            hooks.clear_target = [](void*, KingdomsUnit&, int32_t) { ++cleared; };
            uint32_t seed = 1;
            sim_retarget_finished_units(
                w.table, game, {w.units, w.units + 2}, 0, 1, {}, seed, hooks
            );
            OA_CHECK(cleared == (enabled && !in_range ? 1 : 0));
        }
}

void run() {
    static KingdomsGame game{};
    for (const auto& c : aim_cases)
        AimFixture{}.test(c);
    for (const auto& c : walk_cases)
        WalkFixture{}.test(c, game);
    check_out_of_range(game);
}
} // namespace retarget_tests

namespace limits {
using namespace oa::kingdoms::sim::orders;

// The capacity is an engine limit. Fill every slot, then exercise the
// diagnostic using an oversized list. All entries name a hurt unit.
void fill_list(uint32_t count) {
    opening_tests::Fixture x;
    static KingdomsGame game{};
    x.occupy(22, &x.member);
    x.unit.flags = 0x01000000;
    x.definition.max_damage = 300;
    x.states[22].units_end = 4 + count * 4;
    x.hooks.sites.links.list_entry = [](void* context, oa_ref32 position) -> oa_ref32 {
        auto& fixture = opening_tests::Fixture::from(context);
        OA_CHECK(position == 4u * static_cast<uint32_t>(++fixture.own_reads));
        return 1;
    };
    x.hooks.assign_squad = [](void* context, KingdomsUnit& unit, int32_t slot) {
        auto& fixture = opening_tests::Fixture::from(context);
        OA_CHECK(slot == 2 && &unit == fixture.member);
        ++fixture.assignments;
        fixture.states[22].units_begin += 4;
    };
    x.hooks.set_slot_changed = [](void* context, KingdomsPlayer*, int32_t number, int32_t changed) {
        auto& fixture = opening_tests::Fixture::from(context);
        OA_CHECK(number == 22 && changed == 0);
        ++fixture.changes;
    };
    uint32_t seed = 1;
    sim_tick_vtol_squad(x.slots[22], game, seed, x.hooks);
    OA_CHECK(x.own_reads == 15000);
    OA_CHECK(x.assignments == 15000);
    OA_CHECK(x.changes == 1);
}

void run() {
    oa::test::expect_return("", [] { fill_list(15000); });
    // A partial unit window or pool cannot resolve the cursor or saved unit.
    oa::test::expect_not_implemented("order_units", [] {
        retarget_tests::WalkFixture w;
        static KingdomsGame game{};
        w.table.cursor = w.player.units_begin = 1;
        uint32_t seed = 1;
        sim_retarget_finished_units(
            w.table, game, {w.units, nullptr}, 0, 0, {}, seed, w.bindings()
        );
    });
    // A resolved cursor just before the seat's window is still out of bounds.
    oa::test::expect_not_implemented("order_units", [] {
        retarget_tests::WalkFixture w;
        static KingdomsGame game{};
        w.table.cursor = w.player.units_begin = 1;
        w.units[1].flags = OA_KINGDOMS_UNIT_ALIVE;
        uint32_t seed = 1;
        sim_retarget_finished_units(
            w.table, game, {w.units + 1, w.units + 2}, 0, 0, {}, seed, w.bindings()
        );
    });
    oa::test::expect_not_implemented("unit_pool", [] {
        for (const auto& row : strike_tests::strike_tick_cases) {
            if (std::string_view(row.name) != "kept")
                continue;
            strike_tests::Strike w(row);
            w.hooks.pool.end = nullptr;
            auto seed = row.seed;
            sim_tick_build_queue(w.self, w.game, seed, w.hooks);
        }
    });
    // A failed transfer must stop the drain, distinct from a missing unit.
    oa::test::expect_not_implemented("squad_drain_did_not_shrink", [] {
        for (const auto& row : strike_tests::strike_tick_cases) {
            if (std::string_view(row.name) != "drain")
                continue;
            strike_tests::Strike w(row);
            w.hooks.assign_squad = [](void*, KingdomsUnit&, int32_t) {
                static bool attempted = false;
                if (attempted)
                    std::_Exit(1);
                attempted = true;
            };
            auto seed = row.seed;
            sim_tick_build_queue(w.self, w.game, seed, w.hooks);
        }
    });
    // A transfer that leaves an invalid partner cannot index past the table.
    oa::test::expect_not_implemented("squad_slot", [] {
        for (const auto& row : strike_tests::strike_tick_cases) {
            if (std::string_view(row.name) != "drain")
                continue;
            strike_tests::Strike w(row);
            w.hooks.assign_squad = [](void* context, KingdomsUnit&, int32_t) {
                auto& state = strike_tests::Strike::world(context).state;
                state.units_begin = 0;
                state.values[0] = 99;
            };
            auto seed = row.seed;
            sim_tick_build_queue(w.self, w.game, seed, w.hooks);
        }
    });
    oa::test::expect_not_implemented("unit_owner", [] {
        static KingdomsGame game{};
        for (const auto& row : retarget_tests::walk_cases) {
            if (std::string_view(row.name) == "allied")
                retarget_tests::WalkFixture{}.test(row, game, 11);
        }
    });
    oa::test::expect_abort("list full: dropped_units\n", [] { fill_list(15001); });
}
} // namespace limits
} // namespace

int main() {
    strike_tests::run();
    opening_tests::run();
    opening_tests::check_rally();
    retarget_tests::run();
    limits::run();
    return oa::test::check_exit_status();
}
