// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Victory conditions, their save accounts and the end of a match.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/data/mission_bind.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/sim/victory/apply.hpp"
#include "oa/sim/victory/bind.hpp"

#include <cmath>
#include <iterator>

namespace oa::kingdoms::sim::scenario::victory {
namespace {

namespace shared = oa::sim::victory;

constexpr int32_t campaign = 1;
constexpr int32_t skirmish = 2;
constexpr int32_t multiplayer = 3;
constexpr int32_t victory_sound_kind = 7;
constexpr int32_t victory_volume = 127;
constexpr uint32_t settled = 0x20;

template <typename T>
T require(T value, const char* name) {
    if (value == nullptr)
        not_implemented(name);
    return value;
}

bool eligible(const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
           (unit.flags & map_script::mission_skip) == 0;
}

struct Cue {
    const Hooks* context{};
    void (*victory_cue)(const Hooks*){};
};

Cue cue(const Hooks& hooks) {
    return {&hooks, [](const Hooks* host) {
                require(host->play_named_sound, "play_named_sound")(
                    host->context, "Victory Condition", victory_sound_kind, 0, victory_volume
                );
            }};
}

struct Rules {
    static constexpr uint8_t local_player = 0;
    static constexpr uint8_t enemy_player = 1;
    static constexpr int32_t counted_limit = 0;
    static constexpr int32_t pass_reach = 2;

    static uint8_t owner(const KingdomsUnit& unit) { return unit.seat_byte; }

    static uint16_t type_index(const KingdomsUnit& unit) { return unit.type_index; }

    static float build_remaining(const KingdomsUnit& unit) { return unit.build_remaining; }

    static int16_t cell_x(const KingdomsUnit& unit) { return unit.cell[0]; }

    static int16_t cell_z(const KingdomsUnit& unit) { return unit.cell[1]; }

    static bool mobile(const Cue&, const KingdomsUnit& unit) { return unit.motion != 0; }

    static bool named(const Hooks& hooks, const KingdomsUnit& unit, const char* name) {
        const auto* def = require(hooks.unit_def, "unit_def")(hooks.context, unit);
        return oa::formats::tdf::compare_nocase(name, require(def, "unit definition")->unitname) ==
               0;
    }

    static uint16_t lookup_type(const Hooks& hooks, const char* name) {
        return require(hooks.type_id, "type_id")(hooks.context, name);
    }

    static void resolve_type(Condition& condition, const Hooks& hooks) {
        condition.type_index = lookup_type(hooks, condition.type_name);
        condition.units_counted = 0;
    }

    static bool selectable(const Hooks& hooks, const KingdomsUnit& unit) {
        if ((unit.flags & settled) == 0)
            return false;
        const float remaining = unit.build_remaining;
        if (remaining != 0.0F && !std::isnan(remaining))
            return false;
        if (unit.occupy_follow != 0)
            return false;
        if (unit.carrier == 0)
            return true;
        const auto* carrier = require(hooks.carrier, "carrier")(hooks.context, unit);
        return (require(carrier, "carrier unit")->flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
    }

    template <typename Visit>
    static void scan(const Hooks& hooks, uint8_t seat, Visit visit) {
        for (const auto& unit : seat == local_player ? hooks.local : hooks.enemy) {
            if (eligible(unit) && !visit(unit))
                break;
        }
    }
};

struct BindingRules {
    using Condition = victory::Condition;
    using enum Kind;
    static constexpr bool victory = true;
    static constexpr bool defeat = false;
    static constexpr auto empty_victory = destroy_all_units;
    static constexpr auto empty_defeat = all_units_killed;
    static constexpr uint32_t ticks_per_second = 30;
    static constexpr unsigned position_shift = 20;
    static constexpr unsigned radius_shift = 20;
    static constexpr unsigned line_shift = 0;
    static constexpr int32_t unplaced_height = 0;
    static constexpr bool letters_only = false;
    static constexpr bool stop_on_bad_text = false;
    static constexpr std::size_t name_capacity = sizeof(Condition::type_name);
};

struct BindingKey {
    Kind kind{};
    bool group{};
    const char* key{};
};

constexpr BindingKey binding_keys[] = {
    {Kind::kill_enemy_commander, true, "KillEnemyCommander"},
    {Kind::destroy_all_units, true, "DestroyAllUnits"},
    {Kind::kill_all_mobile_units, true, "KillAllMobileUnits"},
    {Kind::build_unit_type, true, "BuildUnitType"},
    {Kind::capture_unit_type, true, "CaptureUnitType"},
    {Kind::kill_all_of_type, true, "KillAllOfType"},
    {Kind::kill_unit_type, true, "KillUnitType"},
    {Kind::move_unit_to_radius, true, "MoveUnitToRadius"},
    {Kind::unit_type_passes_x, true, "UnitTypePassesX"},
    {Kind::unit_type_passes_z, true, "UnitTypePassesZ"},
    {Kind::victory_timer, true, "VictoryTimerRunsOut"},
    {Kind::commander_killed, false, "CommanderKilled"},
    {Kind::all_units_killed, false, "AllUnitsKilled"},
    {Kind::all_units_killed_of_type, false, "AllUnitsKilledOfType"},
    {Kind::unit_type_killed, false, "UnitTypeKilled"},
    {Kind::death_timer, false, "DeathTimerRunsOut"},
    {Kind::any_unit_passes_x, false, "AnyUnitPassesX"},
    {Kind::any_unit_passes_z, false, "AnyUnitPassesZ"}
};

struct Header {
    ConditionSource source;

    std::optional<std::string_view> text(const char* key) const {
        if (const char* value = source.read(source.context, key))
            return value;
        return std::nullopt;
    }

    int32_t integer(const char* key, int32_t fallback) const {
        const char* value = source.read(source.context, key);
        return value ? oa::formats::tdf::parse_int(value) : fallback;
    }
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

bool sim_bind_mission_conditions(
    Controller& controller, const core::units::MissionHeader& mission, ConditionSource source
) {
    require(source.read, "mission condition key");
    Header header{source};
    return shared::register_conditions<BindingRules>(
               controller,
               header,
               binding_keys,
               std::size(binding_keys),
               oa::data::mission_bind::campaign_kind(&mission) != campaign,
               true,
               true
           ) == shared::BindError::none;
}

uint32_t Condition::result() const noexcept {
    return static_cast<uint32_t>(satisfied);
}

void Condition::placed(const KingdomsUnit&) noexcept {
}

void RadiusVisitor::operator()(const KingdomsUnit& unit) const {
    sim_test_move_unit_settled(condition, unit, hooks);
}

uint32_t
sim_test_destroy_all_units(Condition& condition, const KingdomsGame& game, const Hooks& hooks) {
    struct Counts {
        uint16_t live_units[2];
    };

    const Counts view{
        {game.players[Rules::local_player].unit_limit, game.players[Rules::enemy_player].unit_limit}
    };
    return shared::no_enemy_units(condition, view, cue(hooks), Rules::enemy_player);
}

uint32_t sim_test_mission_timer(const Condition& condition, const KingdomsGame& game) noexcept {
    return shared::timer_elapsed(condition.deadline, game.sim_tick);
}

int32_t sim_scan_move_to_radius(Condition& condition, const Hooks& hooks) {
    const map::CellPoint point = condition.point;
    require(hooks.visit_area, "sim_visit_area")(
        hooks.context, point, condition.radius, {condition, hooks}
    );
    return condition.satisfied;
}

bool sim_note_live_mobile_unit(Condition& condition, const KingdomsUnit& unit) {
    // The mark records a single visit. A miss leaves even an earlier mark alone.
    Condition visit{};
    const bool more =
        shared::count_toward_limit(visit, eligible(unit) && unit.motion != 0, Rules::counted_limit);
    if (!more)
        condition.units_counted = visit.units_counted;
    return more;
}

void sim_test_kill_all_mobile_units(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
) {
    shared::kill_all_mobile<Rules>(condition, hooks, unit, cue(hooks));
}

bool sim_test_build_unit_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks) {
    return shared::finished_unit<Rules>(condition, unit, cue(hooks), eligible);
}

int32_t sim_walk_build_unit_type(Condition& condition, const Hooks& hooks) {
    return shared::build_unit_type<Rules>(condition, hooks, cue(hooks), eligible);
}

void sim_test_capture_unit_type(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
) {
    shared::capture_unit<Rules>(condition, hooks, unit, cue(hooks));
}

void sim_test_kill_all_of_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks) {
    shared::kill_all_of_type<Rules>(condition, hooks, unit, cue(hooks), eligible);
}

void sim_count_kill_unit_type(Condition& condition, const KingdomsUnit& unit, const Hooks& hooks) {
    shared::kill_unit_type<Rules>(condition, hooks, unit, cue(hooks));
}

void sim_test_move_unit_settled(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
) {
    if (eligible(unit))
        shared::move_unit_inside<Rules>(condition, hooks, unit, cue(hooks));
}

bool sim_test_unit_type_passes_x(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
) {
    return shared::unit_on_line<Rules>(
        condition, hooks, Rules::cell_x(unit), unit, cue(hooks), eligible
    );
}

bool sim_test_unit_type_passes_z(
    Condition& condition, const KingdomsUnit& unit, const Hooks& hooks
) {
    return shared::unit_on_line<Rules>(
        condition, hooks, Rules::cell_z(unit), unit, cue(hooks), eligible
    );
}

int32_t sim_walk_unit_type_pass(Condition& condition, const Hooks& hooks) {
    const bool along_x = condition.kind == Kind::unit_type_passes_x;
    (void)shared::passes_line<Rules>(condition, hooks, cue(hooks), along_x, eligible);
    return condition.satisfied;
}

bool sim_handle_game_end_check(
    Controller& controller,
    const core::units::MissionHeader& mission,
    const KingdomsGame& game,
    const core::session::SeatInfoHooks& info,
    const Hooks& hooks
) {
    const bool forced = controller.scripted != 0 && controller.won != 0;
    return shared::end_check(
        controller,
        oa::data::mission_bind::campaign_kind(&mission),
        forced,
        campaign,
        skirmish,
        multiplayer,
        [&](Controller& list) {
            return require(hooks.campaign_victory, "sim_end_list_all_pass")(hooks.context, list);
        },
        [&](Controller&) { return core::session::sim_local_has_no_enemy(game); },
        [&](Controller&) { return core::session::sim_no_active_enemy_after_warmup(game, info); }
    );
}

namespace {

constexpr oa::sim::victory::AccountRow<Condition, Kind> victory_accounts[] = {
    {Kind::kill_enemy_commander, "VictoryCondition_KillEnemyCommander"},
    {Kind::destroy_all_units, "VictoryCondition_DestroyAllUnits"},
    {Kind::kill_all_mobile_units, "VictoryCondition_KillAllMobileUnits"},
    {Kind::build_unit_type, "VictoryCondition_BuildUnitType"},
    {Kind::capture_unit_type, "VictoryCondition_CaptureUnitType"},
    {Kind::kill_all_of_type, "VictoryCondition_KillAllOfType"},
    {Kind::kill_unit_type,
     "VictoryCondition_KillUnitType",
     "NumLeftToKill",
     &Condition::kills_left},
    {Kind::move_unit_to_radius, "VictoryCondition_MoveUnitToRadius"},
    {Kind::unit_type_passes_x, "VictoryCondition_UnitTypePassesX"},
    {Kind::unit_type_passes_z, "VictoryCondition_UnitTypePassesZ"},
    {Kind::victory_timer, "VictoryCondition_VictoryTimerRunsOut"},
    {Kind::commander_killed, "DefeatCondition_CommanderKilled"},
    {Kind::all_units_killed, "DefeatCondition_AllUnitsKilled"},
    {Kind::all_units_killed_of_type, "DefeatCondition_AllUnitsKilledOfType"},
    {Kind::unit_type_killed,
     "DefeatCondition_UnitTypeKilled",
     "NumLeftToKill",
     &Condition::kills_left},
    {Kind::death_timer, "DefeatCondition_DeathTimerRunsOut"},
    {Kind::any_unit_passes_x, "DefeatCondition_AnyUnitPassesX"},
    {Kind::any_unit_passes_z, "DefeatCondition_AnyUnitPassesZ"},
};

} // namespace

void save_victory_condition(const Condition& condition, oa::data::save_bank::Bank* bank) {
    oa::sim::victory::save_condition(
        condition,
        victory_accounts,
        std::size(victory_accounts),
        bank,
        oa::data::save_bank::bank_open_account,
        oa::data::save_bank::bank_set_int
    );
}

void load_victory_condition(Condition& condition, oa::data::save_bank::Bank* bank) {
    oa::sim::victory::load_condition(
        condition,
        victory_accounts,
        std::size(victory_accounts),
        bank,
        oa::data::save_bank::bank_open_account,
        oa::data::save_bank::bank_get_int
    );
}

} // namespace oa::kingdoms::sim::scenario::victory
