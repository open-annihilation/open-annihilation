// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission outcomes, condition events and defeat accounts.
#include "oa/kingdoms/sim/scenario/mission_end.hpp"

#include "oa/base/rand15.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/sim/victory/apply.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace oa::kingdoms::sim::scenario::mission_end {
namespace {
namespace shared = oa::sim::victory;
namespace bank_io = oa::data::save_bank;

constexpr int32_t campaign = 1;
constexpr int32_t skirmish = 2;
constexpr int32_t multiplayer = 3;
constexpr uint32_t deadline_span = 9000;
constexpr uint32_t draw_range = 32768;
constexpr int32_t pass_reach = 2;
constexpr oa_ref32 default_check = UINT32_MAX;
constexpr int32_t cue_kind = 7;
constexpr int32_t cue_volume = 127;

constexpr shared::AccountRow<Condition, Kind> accounts[] = {
    {Kind::commander, "DefeatCondition_CommanderKilled"},
    {Kind::all_killed, "DefeatCondition_AllUnitsKilled"},
    {Kind::wiped, "DefeatCondition_AllUnitsKilledOfType"},
    {Kind::pass_x, "DefeatCondition_AnyUnitPassesX"},
    {Kind::pass_z, "DefeatCondition_AnyUnitPassesZ"},
    {Kind::timer, "DefeatCondition_DeathTimerRunsOut"},
};

constexpr shared::AccountRow<Quota, Kind> casualty_accounts[] = {
    {Kind::quota, "DefeatCondition_UnitTypeKilled", "NumLeftToKill", &Quota::kills_left}
};

/// Names the missing binding or invalid record at the point of use.
[[noreturn]] void invalid(const char* name) {
    std::fprintf(stderr, "mission end: invalid or missing %s\n", name);
    std::abort();
}

/// Stops at an unbound operation or unresolved record.
template <typename T>
T require(T value, const char* name) {
    if (!value)
        invalid(name);
    return value;
}

/// Visits both lists in registration order, reading counts again after each event.
template <typename Visit>
void each_condition(const EndLists& lists, Visit visit) {
    for (int32_t i = 0; i < lists.victory_count; ++i)
        visit(lists.victory[i]);
    for (int32_t i = 0; i < lists.defeat_count; ++i)
        visit(lists.defeat[i]);
}

/// Delivers a unit to registered handlers. The default has no unit events.
void notify(
    const EndLists& lists,
    const KingdomsUnit& unit,
    const EndHooks& hooks,
    decltype(EndHooks::destroyed) operation,
    const char* name
) {
    each_condition(lists, [&](oa_ref32 id) {
        if (id != default_check)
            require(operation, name)(hooks.context, id, unit);
    });
}

/// Walks an inclusive seat window until its unit check returns zero.
template <typename Visit>
void walk(const UnitEnv& env, uint8_t seat, Visit visit) {
    const auto& player = require(env.game, "match")->players[seat];
    for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot) {
        if (env.units == nullptr || env.unit_count <= 0 ||
            slot >= static_cast<uint32_t>(env.unit_count))
            invalid("condition unit slot");
        const auto& unit = env.units[slot];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && !visit(unit))
            break;
    }
}

/// Applies the two gates shared by mission unit searches.
bool eligible(const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
           (unit.flags & map_script::mission_skip) == 0;
}

/// Supplies the two campaign seats and their definition lookups.
struct Rules {
    static constexpr uint8_t local_player = 0;
    static constexpr uint8_t enemy_player = 1;

    /// Reads the owner byte independently of the seat link.
    static uint8_t owner(const KingdomsUnit& unit) { return unit.seat_byte; }

    /// Compares the unit's internal name with the mission text.
    static bool named(const MapScriptHooks& hooks, const KingdomsUnit& unit, const char* name) {
        const auto* def = require(hooks.unit_def, "unit_def")(hooks.context, unit);
        return oa::formats::tdf::compare_nocase(require(def, "unit definition")->unitname, name) ==
               0;
    }

    /// Resolves the commander from the side of the linked seat.
    static bool side_commander(const MapScriptHooks& hooks, const KingdomsUnit& unit) {
        const auto* seat = require(hooks.unit_seat, "unit_seat")(hooks.context, unit);
        const auto* info =
            require(hooks.player_info, "player_info")(hooks.context, *require(seat, "unit seat"));
        const auto side = require(info, "player info")->side;
        if (side >= OA_KINGDOMS_SIDE_SLOT_COUNT)
            invalid("commander side");
        const auto* game = require(require(hooks.units, "units")->game, "match");
        return named(hooks, unit, game->sides[side].commander);
    }
};

/// Supplies the campaign sound settings to the shared commander check.
struct Cue {
    const MapScriptHooks* context{};
    void (*victory_cue)(const MapScriptHooks*){};
};

/// Plays the first celebration at full volume.
void celebrate(const MapScriptHooks* hooks) {
    require(hooks->play_named_sound, "play_named_sound")(
        hooks->context, "Victory Condition", cue_kind, 0, cue_volume
    );
}

/// Tests one coordinate while keeping a previous crossing latched.
uint32_t crossing(Line& condition, const KingdomsUnit& unit, int16_t cell) {
    if (eligible(unit) && shared::cell_on_line(cell, condition.line, pass_reach))
        condition.check.state.satisfied = 1;
    return condition.check.state.satisfied == 0;
}
} // namespace

void save_defeat(const Condition& condition, Bank& bank) {
    shared::save_condition(
        condition,
        accounts,
        std::size(accounts),
        &bank,
        bank_io::bank_open_account,
        bank_io::bank_set_int
    );
}

void load_defeat(Condition& condition, Bank& bank) {
    shared::load_condition(
        condition,
        accounts,
        std::size(accounts),
        &bank,
        bank_io::bank_open_account,
        bank_io::bank_get_int
    );
}

void save_defeat(const Quota& condition, Bank& bank) {
    shared::save_condition(
        condition,
        casualty_accounts,
        std::size(casualty_accounts),
        &bank,
        bank_io::bank_open_account,
        bank_io::bank_set_int
    );
}

void load_defeat(Quota& condition, Bank& bank) {
    shared::load_condition(
        condition,
        casualty_accounts,
        std::size(casualty_accounts),
        &bank,
        bank_io::bank_open_account,
        bank_io::bank_get_int
    );
}

void sim_save_end_lists(
    const EndState& state, const MissionHeader& mission, Bank& bank, const EndHooks& hooks
) {
    if (oa::data::mission_bind::campaign_kind(&mission) != campaign)
        return;
    each_condition(state.lists, [&](oa_ref32 id) {
        if (id == default_check)
            save_defeat(state.fallback.state, bank);
        else
            require(hooks.save, "save")(hooks.context, id, bank);
    });
}

void sim_load_end_lists(
    EndState& state, const MissionHeader& mission, Bank& bank, const EndHooks& hooks
) {
    if (oa::data::mission_bind::campaign_kind(&mission) != campaign)
        return;
    each_condition(state.lists, [&](oa_ref32 id) {
        if (id == default_check)
            load_defeat(state.fallback.state, bank);
        else
            require(hooks.load, "load")(hooks.context, id, bank);
    });
}

uint32_t
sim_end_list_all_pass(const EndLists& lists, const KingdomsGame& game, const EndHooks& hooks) {
    if (lists.victory_count == 0 || game.players[game.local_seat].pos_d == 0)
        return 0;
    for (int32_t i = 0; i < lists.victory_count; ++i)
        if (require(hooks.query, "query")(hooks.context, lists.victory[i]) == 0)
            return 0;
    return 1;
}

uint32_t sim_ensure_all_killed(EndState& state, const UnitEnv& env, const EndHooks& hooks) {
    auto& lists = state.lists;
    if (lists.defeat_count == 0) {
        state.fallback = {{Kind::all_killed}, default_check};
        lists.defeat[0] = default_check;
        lists.defeat_count = 1;
    }
    const auto& game = *require(env.game, "match");
    if (game.players[game.local_seat].pos_d != 0) {
        for (int32_t i = 0; i < lists.defeat_count; ++i) {
            const auto id = lists.defeat[i];
            const uint32_t result = id == default_check
                                        ? sim_test_seat_cleared(state.fallback, env, hooks)
                                        : require(hooks.query, "query")(hooks.context, id);
            if (result != 0)
                return 1;
        }
    }
    return 0;
}

uint32_t sim_poll_mission_end(EndState& state, const UnitEnv& env, const EndHooks& hooks) {
    const auto& lists = state.lists;
    if (lists.enabled == 0)
        return 0;
    if (lists.scripted != 0 && lists.win == 0)
        return 1;
    if (require(hooks.timed, "timed")(hooks.context) != 0) {
        if (state.deadline == 0) {
            const auto draw = oa::base::rand15::rand15_step(require(env.slot_seed, "runtime seed"));
            state.deadline =
                deadline_span +
                static_cast<uint32_t>(static_cast<int64_t>(draw) * deadline_span / draw_range);
        }
        if (state.deadline <= require(env.game, "match")->sim_tick) {
            state.deadline = 0;
            return 1;
        }
    }
    switch (oa::data::mission_bind::campaign_kind(require(env.mission, "mission header"))) {
    case campaign:
        return sim_ensure_all_killed(state, env, hooks);
    case skirmish:
        return core::session::sim_local_unit_limit_zero(*require(env.game, "match"));
    case multiplayer:
        return core::session::sim_local_unit_limit_zero_after_warmup(*require(env.game, "match"));
    default:
        return 0;
    }
}

void sim_latch_scripted_end(EndLists& lists, uint32_t win) {
    lists.scripted = 1;
    lists.win = win;
}

void sim_disable_mission_end(EndLists& lists) {
    lists.enabled = 0;
}

void sim_fanout_end_slot1(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks) {
    notify(lists, unit, hooks, hooks.destroyed, "destroyed");
}

void sim_fanout_end_slot2(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks) {
    notify(lists, unit, hooks, hooks.second, "second");
}

void sim_fanout_end_slot3(const EndLists& lists, const KingdomsUnit& unit, const EndHooks& hooks) {
    notify(lists, unit, hooks, hooks.third, "third");
}

void sim_note_enemy_commander(
    Condition& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
) {
    shared::kill_enemy_commander<Rules>(condition, hooks, unit, Cue{&hooks, celebrate});
}

void sim_note_commander_dead(
    Condition& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
) {
    shared::commander_killed<Rules>(condition, hooks, unit);
}

uint32_t
sim_clear_if_unit_lives(UnitCheck& condition, const KingdomsUnit& unit, const EndHooks& hooks) {
    if (eligible(unit) && (unit.flags & orders::unit_pool_gate) != 0 &&
        (unit.build_remaining == 0.0F || std::isnan(unit.build_remaining)) &&
        unit.occupy_follow == 0) {
        if (unit.carrier == 0 ||
            (require(require(hooks.carrier, "carrier")(hooks.context, unit.carrier), "carrier unit")
                 ->flags &
             OA_KINGDOMS_UNIT_AIRBASE) != 0)
            condition.state.satisfied = 0;
    }
    return static_cast<uint32_t>(condition.state.satisfied);
}

uint32_t sim_test_seat_cleared(UnitCheck& condition, const UnitEnv& env, const EndHooks& hooks) {
    condition.state.satisfied = 1;
    walk(env, Rules::local_player, [&](const KingdomsUnit& unit) {
        return sim_clear_if_unit_lives(condition, unit, hooks);
    });
    return static_cast<uint32_t>(condition.state.satisfied);
}

void sim_note_type_killed(Quota& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks) {
    shared::unit_type_killed<Rules>(condition, hooks, unit);
}

uint32_t sim_mark_live_type(TypeSearch& condition, const KingdomsUnit& unit) {
    if (unit.type_index == condition.type_index && eligible(unit)) {
        condition.found = 1;
        return 0;
    }
    return 1;
}

void sim_note_type_wiped(
    TypeSearch& condition, const KingdomsUnit& unit, const MapScriptHooks& hooks
) {
    if (!Rules::named(hooks, unit, condition.type_name))
        return;
    condition.type_index = static_cast<uint16_t>(
        require(hooks.type_id, "type_id")(hooks.context, condition.type_name)
    );
    condition.found = 0;
    const auto& env = *require(hooks.units, "units");
    const auto visit = [&](const KingdomsUnit& candidate) {
        return sim_mark_live_type(condition, candidate);
    };
    walk(env, Rules::local_player, visit);
    walk(env, Rules::enemy_player, visit);
    if (condition.found == 0)
        condition.check.state.satisfied = 1;
}

uint32_t sim_note_unit_crosses_x(Line& condition, const KingdomsUnit& unit) {
    return crossing(condition, unit, unit.cell[0]);
}

uint32_t sim_note_unit_crosses_z(Line& condition, const KingdomsUnit& unit) {
    return crossing(condition, unit, unit.cell[1]);
}

uint32_t sim_scan_second_seat(Line& condition, const UnitEnv& env) {
    if (condition.check.state.satisfied == 0) {
        walk(env, Rules::enemy_player, [&](const KingdomsUnit& unit) {
            return condition.check.state.kind == Kind::pass_x
                       ? sim_note_unit_crosses_x(condition, unit)
                       : sim_note_unit_crosses_z(condition, unit);
        });
    }
    return static_cast<uint32_t>(condition.check.state.satisfied);
}

} // namespace oa::kingdoms::sim::scenario::mission_end
