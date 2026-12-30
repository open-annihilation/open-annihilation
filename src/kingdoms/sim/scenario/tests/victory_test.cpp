// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission key registration, unit events, victory accounts and match outcomes.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace {

namespace v = oa::kingdoms::sim::scenario::victory;
namespace ks = oa::kingdoms::sim;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/victory_test.txt"
};

enum EndCheckBuffer : int8_t { end_check_control, end_check_game, end_check_mission };

struct EndCheckCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t control_enabled{};
    int32_t control_scripted{};
    int32_t control_won{};
    oa::test::Ref game_mission{};
    int32_t game_position{};
    uint32_t game_tick{};
    int32_t mission_kind{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into end_check_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EndCheckCalled : uint8_t {
    end_check_calls_campaign,
    end_check_calls_skirmish,
    end_check_calls_multiplayer
};

using EndCheckCall = oa::test::Call<EndCheckCalled, 1>;

inline const auto& end_check_cases = reference_file.cases<EndCheckCase, 10>("end_check");
inline const auto& end_check_calls = reference_file.calls<EndCheckCalled, 1, 6>("end_check");

enum RadiusScanBuffer : int8_t { radius_scan_condition };

struct RadiusScanCase {
    const char* name{};
    oa::test::Ref target{};
    int32_t condition_satisfied{};
    int32_t condition_x{};
    int32_t condition_y{};
    int32_t condition_z{};
    int32_t condition_radius{};
    int32_t result{};
    /// Index into radius_scan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radius_scan_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadiusScanCalled : uint8_t { radius_scan_calls_visit };

inline const auto& radius_scan_cases = reference_file.cases<RadiusScanCase, 4>("radius_scan");
inline const auto& radius_scan_changes = reference_file.changes<4>("radius_scan");
inline const auto& radius_scan_calls = reference_file.calls<RadiusScanCalled, 3, 4>("radius_scan");

struct EndMatch {
    v::Controller& list;
    const KingdomsGame& game;
    const ks::core::session::SeatInfoHooks& seats;
    std::span<const EndCheckCall> calls;

    uint32_t reply(EndCheckCalled arm) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return 0;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == arm && call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == end_check_control && call.arguments[0].offset == 0);
        return static_cast<uint32_t>(call.result.offset);
    }
};

EndMatch* current_match{};

} // namespace

namespace oa::kingdoms::sim::core::session {

uint32_t sim_local_has_no_enemy(const KingdomsGame& game) noexcept {
    OA_CHECK(&game == &current_match->game);
    return current_match->reply(end_check_calls_skirmish);
}

uint32_t
sim_no_active_enemy_after_warmup(const KingdomsGame& game, const SeatInfoHooks& info) noexcept {
    OA_CHECK(&game == &current_match->game && &info == &current_match->seats);
    return current_match->reply(end_check_calls_multiplayer);
}

} // namespace oa::kingdoms::sim::core::session

namespace {

void check_end() {
    for (const auto& sample : end_check_cases) {
        KingdomsGame game{};
        game.players[0].units_built = sample.game_position;
        game.sim_tick = sample.game_tick;
        ks::core::units::MissionHeader mission{sample.mission_kind};
        v::Controller controller{};
        controller.enabled = sample.control_enabled;
        controller.scripted = sample.control_scripted;
        controller.won = sample.control_won;
        const ks::core::session::SeatInfoHooks seats{};
        EndMatch context{
            controller,
            game,
            seats,
            std::span(end_check_calls).subspan(sample.first_call, sample.call_count)
        };
        v::Hooks hooks{};
        hooks.context = &context;
        hooks.campaign_victory = [](void* data, v::Controller& list) {
            auto& match = *static_cast<EndMatch*>(data);
            OA_CHECK(&list == &match.list);
            return match.reply(end_check_calls_campaign) != 0;
        };
        current_match = &context;
        const bool ended = v::sim_handle_game_end_check(controller, mission, game, seats, hooks);
        OA_CHECK(static_cast<int32_t>(ended) == sample.result);
        current_match = nullptr;
        OA_CHECK(context.calls.empty());
        OA_CHECK(controller.enabled == sample.control_enabled);
        OA_CHECK(controller.scripted == sample.control_scripted);
        OA_CHECK(controller.won == sample.control_won);
    }
}

void check_circle() {
    for (const auto& sample : radius_scan_cases) {
        v::Condition condition{};
        condition.kind = v::Kind::move_unit_to_radius;
        condition.satisfied = sample.condition_satisfied;
        condition.point = {sample.condition_x, sample.condition_y, sample.condition_z};
        condition.radius = sample.condition_radius;
        auto expected = condition;
        for (const auto& change :
             std::span(radius_scan_changes).subspan(sample.first_change, sample.change_count)) {
            OA_CHECK(change.buffer == radius_scan_condition);
            if (change.offset == offsetof(v::Condition, satisfied))
                expected.satisfied = change.value;
            else {
                OA_CHECK(change.offset == offsetof(v::Condition, celebrated));
                expected.celebrated = change.value;
            }
        }

        struct Circle {
            const RadiusScanCase& input;
            v::Condition& target;
            uint32_t visits{};
            int cues{};
            KingdomsUnit airbase{};
            int lookups{};
        } circle{sample, condition};

        circle.airbase.flags = 0x04000000;

        v::Hooks hooks{};
        hooks.context = &circle;
        hooks.play_named_sound = [](void* data, const char*, int32_t, int32_t, int32_t) {
            ++static_cast<Circle*>(data)->cues;
        };
        hooks.carrier = [](void* data, const KingdomsUnit& unit) -> const KingdomsUnit* {
            auto& state = *static_cast<Circle*>(data);
            ++state.lookups;
            OA_CHECK(unit.carrier == 1);
            return &state.airbase;
        };
        hooks.visit_area = [](void* data,
                              const ks::map::CellPoint& point,
                              int32_t radius,
                              v::RadiusVisitor visit) {
            auto& state = *static_cast<Circle*>(data);
            const auto& input = state.input;
            ++state.visits;
            const auto& call = radius_scan_calls[input.first_call];
            OA_CHECK(call.called == radius_scan_calls_visit && call.argument_count == 3);
            OA_CHECK(call.arguments[0].buffer == input.target.buffer);
            OA_CHECK(call.arguments[0].offset == offsetof(v::Condition, point));
            OA_CHECK(
                point.x == input.condition_x && point.y == input.condition_y &&
                point.z == input.condition_z
            );
            OA_CHECK(
                call.arguments[1].buffer == -1 &&
                call.arguments[1].offset == static_cast<uint32_t>(radius)
            );
            OA_CHECK(call.arguments[2].buffer == input.target.buffer);
            OA_CHECK(call.arguments[2].offset == offsetof(v::Condition, visitor));
            OA_CHECK(&visit.condition == &state.target);
            if (std::string_view(input.name) == "inside" ||
                std::string_view(input.name) == "refresh") {
                KingdomsUnit unit{};
                unit.flags = 0x01000020;
                if (std::string_view(input.name) == "refresh")
                    unit.carrier = 1;
                visit(unit);
            }
        };
        OA_CHECK(v::sim_scan_move_to_radius(condition, hooks) == sample.result);
        OA_CHECK(circle.visits == sample.call_count);
        OA_CHECK(circle.lookups == (std::string_view(sample.name) == "refresh" ? 1 : 0));
        OA_CHECK(circle.cues == expected.celebrated);
        // Check the complete circle record, excluding other kinds' working storage.
        OA_CHECK(std::memcmp(&condition, &expected, 64) == 0);
    }
}

enum BindRulesBuffer : int8_t {
    bind_rules_owner,
    bind_rules_document,
    bind_rules_cursor,
    bind_rules_game,
    bind_rules_mission,
    bind_rules_values,
    bind_rules_commander,
    bind_rules_destroy,
    bind_rules_mobile,
    bind_rules_build,
    bind_rules_capture,
    bind_rules_kill_all,
    bind_rules_kill,
    bind_rules_move,
    bind_rules_pass_x,
    bind_rules_pass_z,
    bind_rules_timer,
    bind_rules_commander_down,
    bind_rules_all_down,
    bind_rules_type_down,
    bind_rules_counted,
    bind_rules_death,
    bind_rules_cross_x,
    bind_rules_cross_z
};

struct BindRulesCase {
    const char* name{};
    oa::test::Ref controller{};
    oa::test::Ref header{};
    int32_t owner_victories{};
    int32_t owner_defeats{};
    int32_t mission_kind{};
    oa::test::Ref match{};
    /// Index into bind_rules_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_rules_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindRulesCalled : uint8_t { bind_rules_calls_read, bind_rules_calls_allocate };

using BindRulesCall = oa::test::Call<BindRulesCalled, 2>;

inline const auto& bind_rules_cases = reference_file.cases<BindRulesCase, 7>("bind_rules");
inline const auto& bind_rules_changes = reference_file.changes<98>("bind_rules");
inline const auto& bind_rules_calls = reference_file.calls<BindRulesCalled, 2, 157>("bind_rules");

struct BindingHeader {
    const oa::formats::tdf::Block* block{};
    std::span<const BindRulesCall> calls{};
    int64_t next{};

    const char* read(const char* key) {
        while (!calls.empty() && calls.front().called == bind_rules_calls_allocate)
            calls = calls.subspan(1);
        const auto* value = oa::formats::tdf::find_value(block, key);
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return value;
        const auto& call = calls.front();
        OA_CHECK(call.called == bind_rules_calls_read && call.argument_count == 2);
        OA_CHECK(call.arguments[0].buffer == bind_rules_cursor && call.arguments[1].buffer == -3);
        OA_CHECK(call.result.buffer == (value ? static_cast<int>(bind_rules_values) : -1));
        OA_CHECK(call.result.offset == (value ? next : 0));
        next += 32;
        calls = calls.subspan(1);
        return value;
    }
};

enum ConditionResultBuffer : int8_t { condition_result_condition };

struct ConditionResultCase {
    oa::test::Ref owner{};
    uint32_t condition_satisfied{};
    uint32_t result{};
};

inline const auto& condition_result_cases =
    reference_file.cases<ConditionResultCase, 3>("condition_result");

enum PlacementEventBuffer : int8_t { placement_event_condition, placement_event_slot };

struct PlacementEventCase {
    oa::test::Ref owner{};
    oa::test::Ref unit{};
    uint32_t condition_satisfied{};
};

inline const auto& placement_event_cases =
    reference_file.cases<PlacementEventCase, 3>("placement_event");

enum DestroyAllBuffer : int8_t { destroy_all_condition, destroy_all_game };

struct DestroyAllCase {
    oa::test::Ref self{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    uint16_t game_live{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into destroy_all_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DestroyAllCalled : uint8_t { destroy_all_calls_cue };

inline const auto& destroy_all_cases = reference_file.cases<DestroyAllCase, 7>("destroy_all");
inline const auto& destroy_all_changes = reference_file.changes<2>("destroy_all");
inline const auto& destroy_all_calls = reference_file.calls<DestroyAllCalled, 4, 2>("destroy_all");

enum CheckDeadlineBuffer : int8_t { check_deadline_condition, check_deadline_game };

struct CheckDeadlineCase {
    oa::test::Ref self{};
    uint32_t condition_deadline{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& check_deadline_cases =
    reference_file.cases<CheckDeadlineCase, 10>("check_deadline");

void check_clock_and_live_count() {
    KingdomsGame game{};
    for (const auto& row : check_deadline_cases) {
        v::Condition condition{};
        condition.deadline = row.condition_deadline;
        game.sim_tick = row.game_tick;
        OA_CHECK(v::sim_test_mission_timer(condition, game) == row.result);
    }
    for (const auto& row : destroy_all_cases) {
        v::Condition condition{};
        condition.satisfied = row.condition_satisfied;
        condition.celebrated = row.condition_celebrated;
        game.players[1].unit_limit = row.game_live;

        struct Played {
            std::string name;
            int32_t kind{}, position{}, volume{};
            uint32_t count{};
        } seen;

        v::Hooks hooks{};
        hooks.context = &seen;
        hooks.play_named_sound =
            [](void* context, const char* name, int32_t kind, int32_t position, int32_t volume) {
                auto& played = *static_cast<Played*>(context);
                played = {name, kind, position, volume, played.count + 1};
            };
        OA_CHECK(v::sim_test_destroy_all_units(condition, game, hooks) == row.result);
        OA_CHECK(condition.satisfied == row.condition_satisfied);
        OA_CHECK(seen.count == row.call_count);
        if (row.call_count) {
            const auto& call = destroy_all_calls[row.first_call];
            OA_CHECK(call.called == destroy_all_calls_cue && call.argument_count == 4);
            OA_CHECK(seen.name == "Victory Condition");
            OA_CHECK(seen.kind == call.arguments[1].offset);
            OA_CHECK(seen.position == call.arguments[2].offset);
            OA_CHECK(seen.volume == call.arguments[3].offset);
        }
        int32_t celebrated = row.condition_celebrated;
        if (row.change_count) {
            const auto& change = destroy_all_changes[row.first_change];
            OA_CHECK(
                row.change_count == 1 && change.buffer == destroy_all_condition &&
                change.offset == offsetof(v::Condition, celebrated)
            );
            celebrated = change.value;
        }
        OA_CHECK(condition.celebrated == celebrated);
    }
}

void check_base_events() {
    for (const auto& item : condition_result_cases) {
        v::Condition condition{};
        condition.satisfied = static_cast<int32_t>(item.condition_satisfied);
        OA_CHECK(condition.result() == item.result);
    }
    for (const auto& item : placement_event_cases) {
        v::Condition condition{};
        condition.satisfied = static_cast<int32_t>(item.condition_satisfied);
        const auto before = condition;
        KingdomsUnit unit{};
        const auto unit_before = unit;
        condition.placed(unit);
        OA_CHECK(std::memcmp(&before, &condition, sizeof before) == 0);
        OA_CHECK(std::memcmp(&unit_before, &unit, sizeof unit) == 0);
    }
}

void check_binding() {
    constexpr std::string_view fields[] = {
        "",
        "",
        "KillEnemyCommander=1; DestroyAllUnits=-1; KillAllMobileUnits=1; BuildUnitType=Build;"
        "CaptureUnitType=Foe; KillAllOfType=Sail; KillUnitType=Ship_2,3;"
        "MoveUnitToRadius=AnYtYpE,3,-5,7; UnitTypePassesX=Aid_3,0x20; UnitTypePassesZ=ANYTYPE,010;"
        "VictoryTimerRunsOut=2147483647; CommanderKilled=1; AllUnitsKilled=1;"
        "AllUnitsKilledOfType=Skiff; UnitTypeKilled=Wolf_3,5; DeathTimerRunsOut=9;"
        "AnyUnitPassesX=0; AnyUnitPassesZ=49;",
        "MoveUnitToRadius=Scout_2,5,11,17; VictoryTimerRunsOut=-1;"
        "DeathTimerRunsOut=0; AnyUnitPassesX=-1; AnyUnitPassesZ=-2;",
        "UnitTypePassesX=Ship,35; UnitTypePassesZ=Sword;",
        "KillEnemyCommander=1; CommanderKilled=1;",
        "MoveUnitToRadius=Scout,13,24,2; UnitTypePassesX=Ship,;"
    };
    static_assert(std::size(fields) == oa::test::row_count<decltype(bind_rules_cases)>);
    for (std::size_t i = 0; i < std::size(fields); ++i) {
        const auto& c = bind_rules_cases[i];
        const auto calls = std::span(bind_rules_calls).subspan(c.first_call, c.call_count);
        oa::formats::tdf::OwnedDocument document;
        OA_CHECK(document.parse("[Mission]{" + std::string(fields[i]) + "}"));
        BindingHeader host{oa::formats::tdf::find_child(document.root(), "Mission"), calls};
        v::Controller controller{};
        controller.victory_count = c.owner_victories;
        controller.defeat_count = c.owner_defeats;
        for (int32_t n = 0; n < c.owner_defeats; ++n)
            controller.defeat[static_cast<std::size_t>(n)].kind = v::Kind::commander_killed;
        const ks::core::units::MissionHeader mission{c.mission_kind};
        const bool bound = v::sim_bind_mission_conditions(
            controller, mission, {&host, [](void* context, const char* key) {
                                      return static_cast<BindingHeader*>(context)->read(key);
                                  }}
        );
        OA_CHECK(bound && controller.registration_complete);
        OA_CHECK(host.next == 576);
        auto changes = std::span(bind_rules_changes).subspan(c.first_change, c.change_count);
        // The changed fields have nonzero output bytes in record order.
        auto byte = [&](int buffer, uint32_t position, uint8_t value) {
            if (value == 0)
                return;
            OA_CHECK(!changes.empty());
            if (changes.empty())
                return;
            const auto& change = changes.front();
            OA_CHECK(change.buffer == buffer && change.offset == position && change.value == value);
            changes = changes.subspan(1);
        };
        auto word = [&](int buffer, uint32_t position, int32_t value) {
            for (unsigned b = 0; b < 4; ++b)
                byte(
                    buffer,
                    position + b,
                    static_cast<uint8_t>(static_cast<uint32_t>(value) >> (8 * b))
                );
        };
        auto name = [&](int buffer, uint32_t position, std::string_view value) {
            for (char letter : value)
                byte(buffer, position++, static_cast<uint8_t>(letter));
        };
        word(bind_rules_owner, 64, controller.victory_count);
        word(bind_rules_owner, 132, controller.defeat_count);
        if (std::string_view(c.name) == "last slots") {
            OA_CHECK(controller.victory.size() == 16);
            OA_CHECK(controller.defeat.size() == 16);
        }
        auto win = static_cast<std::size_t>(c.owner_victories);
        auto loss = static_cast<std::size_t>(c.owner_defeats);
        for (const auto& call : calls) {
            if (call.called != bind_rules_calls_allocate)
                continue;
            const int id = call.result.buffer;
            constexpr int sizes[] = {
                12, 12, 17, 50, 44, 51, 48, 64, 52, 52, 16, 12, 16, 51, 48, 16, 20, 20
            };
            const auto index = static_cast<std::size_t>(id - bind_rules_commander);
            OA_CHECK(index < std::size(sizes));
            if (index >= std::size(sizes))
                break;
            OA_CHECK(call.argument_count == 1 && call.arguments[0].offset == sizes[index]);
            const bool victory = id < bind_rules_commander_down;
            if ((victory && win >= controller.victory.size()) ||
                (!victory && loss >= controller.defeat.size())) {
                OA_CHECK(false);
                break;
            }
            const auto& rule = victory ? controller.victory[win++] : controller.defeat[loss++];
            OA_CHECK(
                static_cast<std::size_t>(rule.kind) == index && rule.satisfied == 0 &&
                rule.celebrated == 0
            );
            const bool direct =
                id == bind_rules_capture || id == bind_rules_kill || id == bind_rules_counted;
            name(id, direct ? 12 : 16, rule.type_name);
            word(id, 44, rule.kills_left);
            word(id, 48, rule.point.x);
            word(id, 52, rule.point.y);
            word(id, 56, rule.point.z);
            word(id, 60, rule.radius);
            word(id, 12, static_cast<int32_t>(rule.deadline));
            word(id, id == bind_rules_cross_x || id == bind_rules_cross_z ? 16 : 48, rule.line);
        }
        OA_CHECK(win == static_cast<std::size_t>(controller.victory_count));
        OA_CHECK(loss == static_cast<std::size_t>(controller.defeat_count));
        OA_CHECK(changes.empty());
    }
}

namespace victory_units {
enum BuildWalkBuffer : int8_t { build_walk_state, build_walk_game, build_walk_pair };

struct BuildWalkCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint16_t state_type{};
    uint8_t state_key[2]{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint16_t pair_first_type{};
    uint32_t pair_first_flags{};
    /// Bit pattern.
    uint32_t pair_first_build{};
    uint16_t pair_last_type{};
    uint32_t pair_last_flags{};
    /// Bit pattern.
    uint32_t pair_last_build{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into build_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildWalkCalled : uint8_t { build_walk_calls_sound, build_walk_calls_type };

inline const auto& build_walk_cases = reference_file.cases<BuildWalkCase, 6>("build_walk");
inline const auto& build_walk_changes = reference_file.changes<8>("build_walk");
inline const auto& build_walk_calls = reference_file.calls<BuildWalkCalled, 4, 4>("build_walk");

enum CaptureBuffer : int8_t { capture_state, capture_unit, capture_definition };

struct CaptureCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint8_t unit_owner{};
    oa::test::Ref unit_def{};
    uint8_t definition_key[2]{};
    /// Index into capture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into capture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CaptureCalled : uint8_t { capture_calls_sound };

inline const auto& capture_cases = reference_file.cases<CaptureCase, 9>("capture");
inline const auto& capture_changes = reference_file.changes<6>("capture");
inline const auto& capture_calls = reference_file.calls<CaptureCalled, 4, 3>("capture");

enum EliminateBuffer : int8_t {
    eliminate_state,
    eliminate_unit,
    eliminate_definition,
    eliminate_game,
    eliminate_pair
};

struct EliminateCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint16_t state_type{};
    uint8_t state_count{};
    uint8_t unit_owner{};
    oa::test::Ref unit_def{};
    uint8_t definition_key[2]{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t pair_first_flags{};
    uint16_t pair_first_type{};
    uint32_t pair_last_flags{};
    uint16_t pair_last_type{};
    oa::test::Ref match{};
    /// Index into eliminate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into eliminate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EliminateCalled : uint8_t { eliminate_calls_sound, eliminate_calls_type };

inline const auto& eliminate_cases = reference_file.cases<EliminateCase, 7>("eliminate");
inline const auto& eliminate_changes = reference_file.changes<15>("eliminate");
inline const auto& eliminate_calls = reference_file.calls<EliminateCalled, 4, 5>("eliminate");

enum KillCountBuffer : int8_t { kill_count_state, kill_count_unit, kill_count_definition };

struct KillCountCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_kills{};
    uint8_t unit_owner{};
    oa::test::Ref unit_def{};
    uint8_t definition_key[2]{};
    /// Index into kill_count_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into kill_count_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KillCountCalled : uint8_t { kill_count_calls_sound };

inline const auto& kill_count_cases = reference_file.cases<KillCountCase, 8>("kill_count");
inline const auto& kill_count_changes = reference_file.changes<8>("kill_count");
inline const auto& kill_count_calls = reference_file.calls<KillCountCalled, 4, 1>("kill_count");

enum MobilesBuffer : int8_t { mobiles_state, mobiles_unit, mobiles_game, mobiles_pair };

struct MobilesCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_count{};
    uint8_t unit_owner{};
    uint32_t unit_motion{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t pair_first_flags{};
    uint32_t pair_first_motion{};
    uint32_t pair_last_flags{};
    uint32_t pair_last_motion{};
    oa::test::Ref match{};
    /// Index into mobiles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mobiles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MobilesCalled : uint8_t { mobiles_calls_sound };

inline const auto& mobiles_cases = reference_file.cases<MobilesCase, 7>("mobiles");
inline const auto& mobiles_changes = reference_file.changes<10>("mobiles");
inline const auto& mobiles_calls = reference_file.calls<MobilesCalled, 4, 2>("mobiles");

enum SettledBuffer : int8_t { settled_state, settled_unit, settled_definition, settled_carrier };

struct SettledCase {
    const char* name{};
    oa::test::Ref object{};
    oa::test::Ref subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint32_t unit_flags{};
    uint8_t unit_owner{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint32_t unit_occupy{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_def{};
    uint8_t definition_key[2]{};
    uint32_t carrier_flags{};
    /// Index into settled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SettledCalled : uint8_t { settled_calls_sound };

inline const auto& settled_cases = reference_file.cases<SettledCase, 16>("settled");
inline const auto& settled_changes = reference_file.changes<11>("settled");
inline const auto& settled_calls = reference_file.calls<SettledCalled, 4, 5>("settled");

enum WalkXBuffer : int8_t { walk_x_state, walk_x_game, walk_x_pair };

struct WalkXCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    int16_t pair_first_x{};
    int16_t pair_first_z{};
    uint32_t pair_first_flags{};
    int16_t pair_last_x{};
    int16_t pair_last_z{};
    uint32_t pair_last_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into walk_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkXCalled : uint8_t { walk_x_calls_sound };

inline const auto& walk_x_cases = reference_file.cases<WalkXCase, 4>("walk_x");
inline const auto& walk_x_changes = reference_file.changes<4>("walk_x");
inline const auto& walk_x_calls = reference_file.calls<WalkXCalled, 4, 2>("walk_x");

enum WalkZBuffer : int8_t { walk_z_state, walk_z_game, walk_z_pair };

struct WalkZCase {
    const char* name{};
    oa::test::Ref object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    int16_t pair_first_x{};
    int16_t pair_first_z{};
    uint32_t pair_first_flags{};
    int16_t pair_last_x{};
    int16_t pair_last_z{};
    uint32_t pair_last_flags{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into walk_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkZCalled : uint8_t { walk_z_calls_sound };

inline const auto& walk_z_cases = reference_file.cases<WalkZCase, 4>("walk_z");
inline const auto& walk_z_changes = reference_file.changes<4>("walk_z");
inline const auto& walk_z_calls = reference_file.calls<WalkZCalled, 4, 2>("walk_z");

/// Matches the fields changed by each condition kind, including both bytes of a resolved type.
template <typename Case, typename Change>
void check_unit_changes(
    const Case& input, const Change* changes, const v::Condition& before, const v::Condition& after
) {
    constexpr uint32_t remaining = 44;
    constexpr uint32_t resolved_type = 48;
    constexpr uint32_t mobile_found = 16;
    constexpr uint32_t type_found = 50;
    auto expected = before;
    for (uint32_t i = 0; i < input.change_count; ++i) {
        const auto& change = changes[input.first_change + i];
        OA_CHECK(change.buffer == input.object.buffer);
        const auto put_byte = [&](uint32_t value, uint32_t start) {
            const auto shift = (change.offset - start) * 8u;
            return (value & ~(255u << shift)) | (static_cast<uint32_t>(change.value) << shift);
        };
        if (change.offset == offsetof(v::Condition, satisfied))
            expected.satisfied = change.value;
        else if (change.offset == offsetof(v::Condition, celebrated))
            expected.celebrated = change.value;
        else if (change.offset == mobile_found || change.offset == type_found)
            expected.units_counted = change.value;
        else if (change.offset >= remaining && change.offset < remaining + 4)
            expected.kills_left = static_cast<int32_t>(
                put_byte(static_cast<uint32_t>(expected.kills_left), remaining)
            );
        else if (change.offset >= resolved_type && change.offset < resolved_type + 2)
            expected.type_index =
                static_cast<uint16_t>(put_byte(expected.type_index, resolved_type));
        else
            OA_CHECK(false);
    }
    OA_CHECK(after.satisfied == expected.satisfied);
    OA_CHECK(after.celebrated == expected.celebrated);
    OA_CHECK(after.type_index == expected.type_index);
    OA_CHECK(after.kills_left == expected.kills_left);
    OA_CHECK(after.units_counted == expected.units_counted);
    OA_CHECK(after.kind == before.kind);
    OA_CHECK(after.visitor == before.visitor);
    OA_CHECK(after.line == before.line);
    OA_CHECK(after.deadline == before.deadline);
    OA_CHECK(after.radius == before.radius);
    OA_CHECK(
        after.point.x == before.point.x && after.point.y == before.point.y &&
        after.point.z == before.point.z
    );
    OA_CHECK(std::memcmp(after.type_name, before.type_name, sizeof before.type_name) == 0);
}

/// Supplies the definition and carrier for one unit, and consumes the expected calls in order.
template <typename Call>
struct UnitChecks {
    KingdomsUnitDef definition{};
    KingdomsUnit carrier{};
    std::span<const Call> calls{};
    const v::Condition* condition{};

    /// Checks the lookup key before returning its definition index.
    static uint16_t lookup(void* context, const char* name) {
        auto& self = *static_cast<UnitChecks*>(context);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return 0;
        const auto& call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(static_cast<unsigned>(call.called) == 1 && call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == 0);
        OA_CHECK(call.arguments[0].offset == offsetof(v::Condition, type_name));
        OA_CHECK(std::strcmp(name, self.condition->type_name) == 0);
        OA_CHECK(call.result.buffer == -1);
        return static_cast<uint16_t>(call.result.offset);
    }

    /// Checks that the cue plays after satisfaction and before celebration.
    static void
    sound(void* context, const char* name, int32_t category, int32_t position, int32_t volume) {
        auto& self = *static_cast<UnitChecks*>(context);
        OA_CHECK(!self.calls.empty());
        if (self.calls.empty())
            return;
        const auto& call = self.calls.front();
        self.calls = self.calls.subspan(1);
        OA_CHECK(static_cast<unsigned>(call.called) == 0 && call.argument_count == 4);
        OA_CHECK(call.arguments[0].buffer == -3 && std::strcmp(name, "Victory Condition") == 0);
        OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == category);
        OA_CHECK(call.arguments[2].buffer == -1 && call.arguments[2].offset == position);
        OA_CHECK(call.arguments[3].buffer == -1 && call.arguments[3].offset == volume);
        OA_CHECK(self.condition->satisfied == 1 && self.condition->celebrated == 0);
    }
};

/// Exercises each condition against a unit event or a two-unit player range.
template <typename Case, std::size_t N, typename Change, typename Call, typename Check>
void check_units(
    const Case (&cases)[N], const Change* changes, const Call* calls, v::Kind kind, Check check
) {
    for (const auto& input : cases) {
        const auto failures = oa::test::failed_checks();
        v::Condition state{};
        state.kind = kind;
        state.satisfied = input.state_satisfied;
        state.celebrated = input.state_celebrated;
        if constexpr (requires { input.state_key; })
            std::memcpy(state.type_name, input.state_key, sizeof input.state_key);
        if constexpr (requires { input.state_type; })
            state.type_index = input.state_type;
        if constexpr (requires { input.state_count; })
            state.units_counted = input.state_count;
        if constexpr (requires { input.state_line; })
            state.line = input.state_line;
        if constexpr (requires { input.state_kills; })
            state.kills_left = input.state_kills;
        const auto before = state;

        UnitChecks<Call> fixture{};
        fixture.condition = &state;
        fixture.calls = std::span<const Call>{calls + input.first_call, input.call_count};
        v::Hooks hooks{};
        hooks.context = &fixture;
        hooks.type_id = &UnitChecks<Call>::lookup;
        hooks.play_named_sound = &UnitChecks<Call>::sound;

        KingdomsUnit unit{};
        if constexpr (requires { input.unit_flags; })
            unit.flags = input.unit_flags;
        if constexpr (requires { input.unit_owner; })
            unit.seat_byte = input.unit_owner;
        if constexpr (requires { input.unit_motion; })
            unit.motion = input.unit_motion;
        if constexpr (requires { input.unit_build; })
            unit.build_remaining = std::bit_cast<float>(input.unit_build);
        if constexpr (requires { input.unit_def; }) {
            std::memcpy(
                fixture.definition.unitname, input.definition_key, sizeof input.definition_key
            );
            unit.def = static_cast<oa_ref32>(input.unit_def.buffer);
            hooks.unit_def = [](void* context,
                                const KingdomsUnit& subject) -> const KingdomsUnitDef* {
                OA_CHECK(subject.def != 0);
                return &static_cast<UnitChecks<Call>*>(context)->definition;
            };
        }
        if constexpr (requires { input.unit_carrier; }) {
            unit.occupy_follow = input.unit_occupy;
            if (input.unit_carrier.buffer >= 0)
                unit.carrier = static_cast<oa_ref32>(input.unit_carrier.buffer);
            fixture.carrier.flags = input.carrier_flags;
            hooks.carrier = [](void* context, const KingdomsUnit& subject) -> const KingdomsUnit* {
                OA_CHECK(subject.carrier != 0);
                return &static_cast<UnitChecks<Call>*>(context)->carrier;
            };
        }

        KingdomsUnit pair[2]{};
        if constexpr (requires { input.game_first; }) {
            OA_CHECK(input.game_first.buffer == input.game_last.buffer);
            OA_CHECK(input.game_first.offset == 0 && input.game_last.offset == 312);
            pair[0].flags = input.pair_first_flags;
            pair[1].flags = input.pair_last_flags;
            if constexpr (requires { input.pair_first_type; }) {
                pair[0].type_index = input.pair_first_type;
                pair[1].type_index = input.pair_last_type;
            }
            if constexpr (requires { input.pair_first_build; }) {
                pair[0].build_remaining = std::bit_cast<float>(input.pair_first_build);
                pair[1].build_remaining = std::bit_cast<float>(input.pair_last_build);
            }
            if constexpr (requires { input.pair_first_motion; }) {
                pair[0].motion = input.pair_first_motion;
                pair[1].motion = input.pair_last_motion;
            }
            if constexpr (requires { input.pair_first_x; }) {
                pair[0].cell[0] = input.pair_first_x;
                pair[0].cell[1] = input.pair_first_z;
                pair[1].cell[0] = input.pair_last_x;
                pair[1].cell[1] = input.pair_last_z;
            }
            if constexpr (requires { input.subject; })
                hooks.enemy = pair;
            else
                hooks.local = pair;
        }

        if constexpr (!requires { input.subject; }) {
            OA_CHECK(check(state, hooks) == input.result);
        } else if constexpr (requires { input.result; }) {
            OA_CHECK(static_cast<uint8_t>(check(state, unit, hooks)) == input.result);
        } else {
            check(state, unit, hooks);
        }

        OA_CHECK(fixture.calls.empty());
        check_unit_changes(input, changes, before, state);
        if (failures != oa::test::failed_checks())
            std::fprintf(
                stderr, "Unit condition %u, case %s\n", static_cast<unsigned>(kind), input.name
            );
    }
}

/// Runs the unit callbacks, death and capture events, and player walks.
void check_victory_units() {
    check_units(
        mobiles_cases,
        mobiles_changes,
        mobiles_calls,
        v::Kind::kill_all_mobile_units,
        v::sim_test_kill_all_mobile_units
    );
    check_units(
        build_walk_cases,
        build_walk_changes,
        build_walk_calls,
        v::Kind::build_unit_type,
        v::sim_walk_build_unit_type
    );
    check_units(
        capture_cases,
        capture_changes,
        capture_calls,
        v::Kind::capture_unit_type,
        v::sim_test_capture_unit_type
    );
    check_units(
        eliminate_cases,
        eliminate_changes,
        eliminate_calls,
        v::Kind::kill_all_of_type,
        v::sim_test_kill_all_of_type
    );
    check_units(
        kill_count_cases,
        kill_count_changes,
        kill_count_calls,
        v::Kind::kill_unit_type,
        v::sim_count_kill_unit_type
    );
    check_units(
        settled_cases,
        settled_changes,
        settled_calls,
        v::Kind::move_unit_to_radius,
        v::sim_test_move_unit_settled
    );
    check_units(
        walk_x_cases,
        walk_x_changes,
        walk_x_calls,
        v::Kind::unit_type_passes_x,
        v::sim_walk_unit_type_pass
    );
    check_units(
        walk_z_cases,
        walk_z_changes,
        walk_z_calls,
        v::Kind::unit_type_passes_z,
        v::sim_walk_unit_type_pass
    );
}

} // namespace victory_units

namespace account_tests {

namespace bank = oa::data::save_bank;
using oa::kingdoms::sim::scenario::victory::Condition;
using oa::kingdoms::sim::scenario::victory::Kind;

enum SaveKillAllMobileUnitsBuffer : int8_t {
    save_kill_all_mobile_units_condition,
    save_kill_all_mobile_units_bank
};

struct SaveKillAllMobileUnitsCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_all_mobile_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveKillAllMobileUnitsCalled : uint8_t {
    save_kill_all_mobile_units_calls_open,
    save_kill_all_mobile_units_calls_store
};

inline const auto& save_kill_all_mobile_units_cases =
    reference_file.cases<SaveKillAllMobileUnitsCase, 1>("save_kill_all_mobile_units");
inline const auto& save_kill_all_mobile_units_calls =
    reference_file.calls<SaveKillAllMobileUnitsCalled, 3, 3>("save_kill_all_mobile_units");

enum LoadKillAllMobileUnitsBuffer : int8_t {
    load_kill_all_mobile_units_condition,
    load_kill_all_mobile_units_bank
};

struct LoadKillAllMobileUnitsCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_all_mobile_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_all_mobile_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadKillAllMobileUnitsCalled : uint8_t {
    load_kill_all_mobile_units_calls_open,
    load_kill_all_mobile_units_calls_fetch
};

inline const auto& load_kill_all_mobile_units_cases =
    reference_file.cases<LoadKillAllMobileUnitsCase, 2>("load_kill_all_mobile_units");
inline const auto& load_kill_all_mobile_units_changes =
    reference_file.changes<12>("load_kill_all_mobile_units");
inline const auto& load_kill_all_mobile_units_calls =
    reference_file.calls<LoadKillAllMobileUnitsCalled, 3, 6>("load_kill_all_mobile_units");

enum SaveKillUnitTypeBuffer : int8_t { save_kill_unit_type_condition, save_kill_unit_type_bank };

struct SaveKillUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    int32_t condition_kills_left{};
    /// Index into save_kill_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveKillUnitTypeCalled : uint8_t {
    save_kill_unit_type_calls_open,
    save_kill_unit_type_calls_store
};

inline const auto& save_kill_unit_type_cases =
    reference_file.cases<SaveKillUnitTypeCase, 1>("save_kill_unit_type");
inline const auto& save_kill_unit_type_calls =
    reference_file.calls<SaveKillUnitTypeCalled, 3, 4>("save_kill_unit_type");

enum LoadKillUnitTypeBuffer : int8_t { load_kill_unit_type_condition, load_kill_unit_type_bank };

struct LoadKillUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    int32_t condition_kills_left{};
    /// Index into load_kill_unit_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadKillUnitTypeCalled : uint8_t {
    load_kill_unit_type_calls_open,
    load_kill_unit_type_calls_fetch
};

inline const auto& load_kill_unit_type_cases =
    reference_file.cases<LoadKillUnitTypeCase, 2>("load_kill_unit_type");
inline const auto& load_kill_unit_type_changes = reference_file.changes<14>("load_kill_unit_type");
inline const auto& load_kill_unit_type_calls =
    reference_file.calls<LoadKillUnitTypeCalled, 3, 8>("load_kill_unit_type");

enum SaveCaptureUnitTypeBuffer : int8_t {
    save_capture_unit_type_condition,
    save_capture_unit_type_bank
};

struct SaveCaptureUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_capture_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveCaptureUnitTypeCalled : uint8_t {
    save_capture_unit_type_calls_open,
    save_capture_unit_type_calls_store
};

inline const auto& save_capture_unit_type_cases =
    reference_file.cases<SaveCaptureUnitTypeCase, 1>("save_capture_unit_type");
inline const auto& save_capture_unit_type_calls =
    reference_file.calls<SaveCaptureUnitTypeCalled, 3, 3>("save_capture_unit_type");

enum LoadCaptureUnitTypeBuffer : int8_t {
    load_capture_unit_type_condition,
    load_capture_unit_type_bank
};

struct LoadCaptureUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_capture_unit_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_capture_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadCaptureUnitTypeCalled : uint8_t {
    load_capture_unit_type_calls_open,
    load_capture_unit_type_calls_fetch
};

inline const auto& load_capture_unit_type_cases =
    reference_file.cases<LoadCaptureUnitTypeCase, 2>("load_capture_unit_type");
inline const auto& load_capture_unit_type_changes =
    reference_file.changes<12>("load_capture_unit_type");
inline const auto& load_capture_unit_type_calls =
    reference_file.calls<LoadCaptureUnitTypeCalled, 3, 6>("load_capture_unit_type");

enum SaveUnitTypePassesZBuffer : int8_t {
    save_unit_type_passes_z_condition,
    save_unit_type_passes_z_bank
};

struct SaveUnitTypePassesZCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_unit_type_passes_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveUnitTypePassesZCalled : uint8_t {
    save_unit_type_passes_z_calls_open,
    save_unit_type_passes_z_calls_store
};

inline const auto& save_unit_type_passes_z_cases =
    reference_file.cases<SaveUnitTypePassesZCase, 1>("save_unit_type_passes_z");
inline const auto& save_unit_type_passes_z_calls =
    reference_file.calls<SaveUnitTypePassesZCalled, 3, 3>("save_unit_type_passes_z");

enum LoadUnitTypePassesZBuffer : int8_t {
    load_unit_type_passes_z_condition,
    load_unit_type_passes_z_bank
};

struct LoadUnitTypePassesZCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_unit_type_passes_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_unit_type_passes_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadUnitTypePassesZCalled : uint8_t {
    load_unit_type_passes_z_calls_open,
    load_unit_type_passes_z_calls_fetch
};

inline const auto& load_unit_type_passes_z_cases =
    reference_file.cases<LoadUnitTypePassesZCase, 2>("load_unit_type_passes_z");
inline const auto& load_unit_type_passes_z_changes =
    reference_file.changes<12>("load_unit_type_passes_z");
inline const auto& load_unit_type_passes_z_calls =
    reference_file.calls<LoadUnitTypePassesZCalled, 3, 6>("load_unit_type_passes_z");

enum SaveMoveUnitToRadiusBuffer : int8_t {
    save_move_unit_to_radius_condition,
    save_move_unit_to_radius_bank
};

struct SaveMoveUnitToRadiusCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_move_unit_to_radius_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveMoveUnitToRadiusCalled : uint8_t {
    save_move_unit_to_radius_calls_open,
    save_move_unit_to_radius_calls_store
};

inline const auto& save_move_unit_to_radius_cases =
    reference_file.cases<SaveMoveUnitToRadiusCase, 1>("save_move_unit_to_radius");
inline const auto& save_move_unit_to_radius_calls =
    reference_file.calls<SaveMoveUnitToRadiusCalled, 3, 3>("save_move_unit_to_radius");

enum LoadMoveUnitToRadiusBuffer : int8_t {
    load_move_unit_to_radius_condition,
    load_move_unit_to_radius_bank
};

struct LoadMoveUnitToRadiusCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_move_unit_to_radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_move_unit_to_radius_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadMoveUnitToRadiusCalled : uint8_t {
    load_move_unit_to_radius_calls_open,
    load_move_unit_to_radius_calls_fetch
};

inline const auto& load_move_unit_to_radius_cases =
    reference_file.cases<LoadMoveUnitToRadiusCase, 2>("load_move_unit_to_radius");
inline const auto& load_move_unit_to_radius_changes =
    reference_file.changes<12>("load_move_unit_to_radius");
inline const auto& load_move_unit_to_radius_calls =
    reference_file.calls<LoadMoveUnitToRadiusCalled, 3, 6>("load_move_unit_to_radius");

enum SaveKillEnemyCommanderBuffer : int8_t {
    save_kill_enemy_commander_condition,
    save_kill_enemy_commander_bank
};

struct SaveKillEnemyCommanderCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_enemy_commander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveKillEnemyCommanderCalled : uint8_t {
    save_kill_enemy_commander_calls_open,
    save_kill_enemy_commander_calls_store
};

inline const auto& save_kill_enemy_commander_cases =
    reference_file.cases<SaveKillEnemyCommanderCase, 1>("save_kill_enemy_commander");
inline const auto& save_kill_enemy_commander_calls =
    reference_file.calls<SaveKillEnemyCommanderCalled, 3, 3>("save_kill_enemy_commander");

enum LoadKillEnemyCommanderBuffer : int8_t {
    load_kill_enemy_commander_condition,
    load_kill_enemy_commander_bank
};

struct LoadKillEnemyCommanderCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_enemy_commander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_enemy_commander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadKillEnemyCommanderCalled : uint8_t {
    load_kill_enemy_commander_calls_open,
    load_kill_enemy_commander_calls_fetch
};

inline const auto& load_kill_enemy_commander_cases =
    reference_file.cases<LoadKillEnemyCommanderCase, 2>("load_kill_enemy_commander");
inline const auto& load_kill_enemy_commander_changes =
    reference_file.changes<12>("load_kill_enemy_commander");
inline const auto& load_kill_enemy_commander_calls =
    reference_file.calls<LoadKillEnemyCommanderCalled, 3, 6>("load_kill_enemy_commander");

enum SaveDestroyAllUnitsBuffer : int8_t {
    save_destroy_all_units_condition,
    save_destroy_all_units_bank
};

struct SaveDestroyAllUnitsCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_destroy_all_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveDestroyAllUnitsCalled : uint8_t {
    save_destroy_all_units_calls_open,
    save_destroy_all_units_calls_store
};

inline const auto& save_destroy_all_units_cases =
    reference_file.cases<SaveDestroyAllUnitsCase, 1>("save_destroy_all_units");
inline const auto& save_destroy_all_units_calls =
    reference_file.calls<SaveDestroyAllUnitsCalled, 3, 3>("save_destroy_all_units");

enum LoadDestroyAllUnitsBuffer : int8_t {
    load_destroy_all_units_condition,
    load_destroy_all_units_bank
};

struct LoadDestroyAllUnitsCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_destroy_all_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_destroy_all_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadDestroyAllUnitsCalled : uint8_t {
    load_destroy_all_units_calls_open,
    load_destroy_all_units_calls_fetch
};

inline const auto& load_destroy_all_units_cases =
    reference_file.cases<LoadDestroyAllUnitsCase, 2>("load_destroy_all_units");
inline const auto& load_destroy_all_units_changes =
    reference_file.changes<12>("load_destroy_all_units");
inline const auto& load_destroy_all_units_calls =
    reference_file.calls<LoadDestroyAllUnitsCalled, 3, 6>("load_destroy_all_units");

enum SaveBuildUnitTypeBuffer : int8_t { save_build_unit_type_condition, save_build_unit_type_bank };

struct SaveBuildUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_build_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveBuildUnitTypeCalled : uint8_t {
    save_build_unit_type_calls_open,
    save_build_unit_type_calls_store
};

inline const auto& save_build_unit_type_cases =
    reference_file.cases<SaveBuildUnitTypeCase, 1>("save_build_unit_type");
inline const auto& save_build_unit_type_calls =
    reference_file.calls<SaveBuildUnitTypeCalled, 3, 3>("save_build_unit_type");

enum LoadBuildUnitTypeBuffer : int8_t { load_build_unit_type_condition, load_build_unit_type_bank };

struct LoadBuildUnitTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_build_unit_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_build_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadBuildUnitTypeCalled : uint8_t {
    load_build_unit_type_calls_open,
    load_build_unit_type_calls_fetch
};

inline const auto& load_build_unit_type_cases =
    reference_file.cases<LoadBuildUnitTypeCase, 2>("load_build_unit_type");
inline const auto& load_build_unit_type_changes =
    reference_file.changes<12>("load_build_unit_type");
inline const auto& load_build_unit_type_calls =
    reference_file.calls<LoadBuildUnitTypeCalled, 3, 6>("load_build_unit_type");

enum SaveVictoryTimerBuffer : int8_t { save_victory_timer_condition, save_victory_timer_bank };

struct SaveVictoryTimerCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_victory_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveVictoryTimerCalled : uint8_t {
    save_victory_timer_calls_open,
    save_victory_timer_calls_store
};

inline const auto& save_victory_timer_cases =
    reference_file.cases<SaveVictoryTimerCase, 1>("save_victory_timer");
inline const auto& save_victory_timer_calls =
    reference_file.calls<SaveVictoryTimerCalled, 3, 3>("save_victory_timer");

enum LoadVictoryTimerBuffer : int8_t { load_victory_timer_condition, load_victory_timer_bank };

struct LoadVictoryTimerCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_victory_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_victory_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadVictoryTimerCalled : uint8_t {
    load_victory_timer_calls_open,
    load_victory_timer_calls_fetch
};

inline const auto& load_victory_timer_cases =
    reference_file.cases<LoadVictoryTimerCase, 2>("load_victory_timer");
inline const auto& load_victory_timer_changes = reference_file.changes<12>("load_victory_timer");
inline const auto& load_victory_timer_calls =
    reference_file.calls<LoadVictoryTimerCalled, 3, 6>("load_victory_timer");

enum SaveUnitTypePassesXBuffer : int8_t {
    save_unit_type_passes_x_condition,
    save_unit_type_passes_x_bank
};

struct SaveUnitTypePassesXCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_unit_type_passes_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveUnitTypePassesXCalled : uint8_t {
    save_unit_type_passes_x_calls_open,
    save_unit_type_passes_x_calls_store
};

inline const auto& save_unit_type_passes_x_cases =
    reference_file.cases<SaveUnitTypePassesXCase, 1>("save_unit_type_passes_x");
inline const auto& save_unit_type_passes_x_calls =
    reference_file.calls<SaveUnitTypePassesXCalled, 3, 3>("save_unit_type_passes_x");

enum LoadUnitTypePassesXBuffer : int8_t {
    load_unit_type_passes_x_condition,
    load_unit_type_passes_x_bank
};

struct LoadUnitTypePassesXCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_unit_type_passes_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_unit_type_passes_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadUnitTypePassesXCalled : uint8_t {
    load_unit_type_passes_x_calls_open,
    load_unit_type_passes_x_calls_fetch
};

inline const auto& load_unit_type_passes_x_cases =
    reference_file.cases<LoadUnitTypePassesXCase, 2>("load_unit_type_passes_x");
inline const auto& load_unit_type_passes_x_changes =
    reference_file.changes<12>("load_unit_type_passes_x");
inline const auto& load_unit_type_passes_x_calls =
    reference_file.calls<LoadUnitTypePassesXCalled, 3, 6>("load_unit_type_passes_x");

enum SaveKillAllOfTypeBuffer : int8_t {
    save_kill_all_of_type_condition,
    save_kill_all_of_type_bank
};

struct SaveKillAllOfTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_all_of_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SaveKillAllOfTypeCalled : uint8_t {
    save_kill_all_of_type_calls_open,
    save_kill_all_of_type_calls_store
};

inline const auto& save_kill_all_of_type_cases =
    reference_file.cases<SaveKillAllOfTypeCase, 1>("save_kill_all_of_type");
inline const auto& save_kill_all_of_type_calls =
    reference_file.calls<SaveKillAllOfTypeCalled, 3, 3>("save_kill_all_of_type");

enum LoadKillAllOfTypeBuffer : int8_t {
    load_kill_all_of_type_condition,
    load_kill_all_of_type_bank
};

struct LoadKillAllOfTypeCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_all_of_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_all_of_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadKillAllOfTypeCalled : uint8_t {
    load_kill_all_of_type_calls_open,
    load_kill_all_of_type_calls_fetch
};

inline const auto& load_kill_all_of_type_cases =
    reference_file.cases<LoadKillAllOfTypeCase, 2>("load_kill_all_of_type");
inline const auto& load_kill_all_of_type_changes =
    reference_file.changes<12>("load_kill_all_of_type");
inline const auto& load_kill_all_of_type_calls =
    reference_file.calls<LoadKillAllOfTypeCalled, 3, 6>("load_kill_all_of_type");

/// Copies the saved flags and, for KillUnitType, the kill count.
template <typename Case>
Condition initial_condition(Kind kind, const Case& sample) {
    Condition value{};
    value.kind = kind;
    value.satisfied = sample.condition_satisfied;
    value.celebrated = sample.condition_celebrated;
    if constexpr (requires { sample.condition_kills_left; })
        value.kills_left = sample.condition_kills_left;
    return value;
}

/// Checks every changed byte in the condition's saved words.
template <typename Case, typename Changes>
void check_loaded(const Case& sample, const Changes& changes, const Condition& loaded) {
    uint32_t index = 0;
    const auto word = [&](uint32_t start, int32_t before, int32_t after) {
        for (uint32_t i = 0; i < 4; ++i) {
            const auto old_byte = static_cast<uint8_t>(static_cast<uint32_t>(before) >> (8 * i));
            const auto byte = static_cast<uint8_t>(static_cast<uint32_t>(after) >> (8 * i));
            if (old_byte == byte)
                continue;
            OA_CHECK(index < sample.change_count);
            if (index < sample.change_count) {
                const auto& change = changes[sample.first_change + index];
                OA_CHECK(change.buffer == sample.target.buffer);
                OA_CHECK(change.offset == start + i);
                OA_CHECK(change.value == byte);
            }
            ++index;
        }
    };
    word(4, sample.condition_satisfied, loaded.satisfied);
    word(8, sample.condition_celebrated, loaded.celebrated);
    if constexpr (requires { sample.condition_kills_left; })
        word(44, sample.condition_kills_left, loaded.kills_left);
    else
        OA_CHECK(loaded.kills_left == 0);
    OA_CHECK(index == sample.change_count);
}

/// Checks the open account, the field order, and the values recorded for each read and write.
template <typename Saves, typename Writes, typename Loads, typename Reads, typename Changes>
void check_account(
    Kind kind,
    const char* name,
    const Saves& saves,
    const Writes& writes,
    const Loads& loads,
    const Reads& reads,
    const Changes& changes
) {
    constexpr const char* fields[] = {"NumLeftToKill", "Satisfied", "Celebrated"};
    const auto* names = fields + (kind == Kind::kill_unit_type ? 0 : 1);
    bank::Bank game{};
    for (const auto& sample : saves) {
        OA_CHECK(bank_reset(&game));
        save_victory_condition(initial_condition(kind, sample), &game);
        OA_CHECK(game.accounts->count == 1);
        OA_CHECK(game.accounts->open == 0);
        if (game.accounts->count != 1)
            continue;
        const auto& account = game.accounts->items[0];
        OA_CHECK(std::strcmp(account.name, name) == 0);
        const auto* calls = writes + sample.first_call;
        OA_CHECK(calls[0].arguments[0].buffer == sample.account.buffer);
        OA_CHECK(calls[0].result.offset == 0);
        const auto count = static_cast<int32_t>(sample.call_count) - 1;
        OA_CHECK(account.field_count == count);
        for (int32_t i = 0; i < count && i < account.field_count; ++i) {
            const auto& field = account.fields[i];
            const auto& call = calls[i + 1];
            OA_CHECK(call.arguments[0].buffer == sample.account.buffer);
            OA_CHECK(std::strcmp(field.name, names[i]) == 0);
            OA_CHECK(field.type == bank::BankFieldType::integer);
            OA_CHECK(static_cast<uint32_t>(field.integer) == call.arguments[2].offset);
        }
    }
    for (const auto& sample : loads) {
        OA_CHECK(bank_reset(&game));
        const auto* calls = reads + sample.first_call;
        const bool present = calls[0].result.offset != 0;
        OA_CHECK(calls[0].arguments[0].buffer == sample.account.buffer);
        if (present) {
            bank_open_account(&game, name);
            for (uint32_t i = 1; i < sample.call_count; ++i) {
                const auto value = static_cast<int32_t>(calls[i].result.offset);
                OA_CHECK(bank_set_int(&game, names[i - 1], value));
            }
        }
        bank_open_account(&game, "MapScript");
        auto loaded = initial_condition(kind, sample);
        load_victory_condition(loaded, &game);
        OA_CHECK(game.accounts->count == 2);
        OA_CHECK(game.accounts->open == (present ? 0 : 1));
        if (game.accounts->open >= 0)
            OA_CHECK(std::strcmp(game.accounts->items[game.accounts->open].name, name) == 0);
        for (uint32_t i = 1; i < sample.call_count; ++i) {
            const auto& call = calls[i];
            OA_CHECK(call.arguments[0].buffer == sample.account.buffer);
            const auto fallback = static_cast<int32_t>(call.arguments[2].offset);
            const auto value = bank_get_int(&game, names[i - 1], fallback);
            OA_CHECK(static_cast<uint32_t>(value) == call.result.offset);
        }
        OA_CHECK(loaded.kind == kind);
        check_loaded(sample, changes, loaded);
    }
    bank_destroy(&game);
}

void check_victory_accounts() {
    check_account(
        Kind::build_unit_type,
        "VictoryCondition_BuildUnitType",
        save_build_unit_type_cases,
        save_build_unit_type_calls,
        load_build_unit_type_cases,
        load_build_unit_type_calls,
        load_build_unit_type_changes
    );
    check_account(
        Kind::capture_unit_type,
        "VictoryCondition_CaptureUnitType",
        save_capture_unit_type_cases,
        save_capture_unit_type_calls,
        load_capture_unit_type_cases,
        load_capture_unit_type_calls,
        load_capture_unit_type_changes
    );
    check_account(
        Kind::destroy_all_units,
        "VictoryCondition_DestroyAllUnits",
        save_destroy_all_units_cases,
        save_destroy_all_units_calls,
        load_destroy_all_units_cases,
        load_destroy_all_units_calls,
        load_destroy_all_units_changes
    );
    check_account(
        Kind::kill_all_mobile_units,
        "VictoryCondition_KillAllMobileUnits",
        save_kill_all_mobile_units_cases,
        save_kill_all_mobile_units_calls,
        load_kill_all_mobile_units_cases,
        load_kill_all_mobile_units_calls,
        load_kill_all_mobile_units_changes
    );
    check_account(
        Kind::kill_all_of_type,
        "VictoryCondition_KillAllOfType",
        save_kill_all_of_type_cases,
        save_kill_all_of_type_calls,
        load_kill_all_of_type_cases,
        load_kill_all_of_type_calls,
        load_kill_all_of_type_changes
    );
    check_account(
        Kind::kill_enemy_commander,
        "VictoryCondition_KillEnemyCommander",
        save_kill_enemy_commander_cases,
        save_kill_enemy_commander_calls,
        load_kill_enemy_commander_cases,
        load_kill_enemy_commander_calls,
        load_kill_enemy_commander_changes
    );
    check_account(
        Kind::kill_unit_type,
        "VictoryCondition_KillUnitType",
        save_kill_unit_type_cases,
        save_kill_unit_type_calls,
        load_kill_unit_type_cases,
        load_kill_unit_type_calls,
        load_kill_unit_type_changes
    );
    check_account(
        Kind::move_unit_to_radius,
        "VictoryCondition_MoveUnitToRadius",
        save_move_unit_to_radius_cases,
        save_move_unit_to_radius_calls,
        load_move_unit_to_radius_cases,
        load_move_unit_to_radius_calls,
        load_move_unit_to_radius_changes
    );
    check_account(
        Kind::unit_type_passes_x,
        "VictoryCondition_UnitTypePassesX",
        save_unit_type_passes_x_cases,
        save_unit_type_passes_x_calls,
        load_unit_type_passes_x_cases,
        load_unit_type_passes_x_calls,
        load_unit_type_passes_x_changes
    );
    check_account(
        Kind::unit_type_passes_z,
        "VictoryCondition_UnitTypePassesZ",
        save_unit_type_passes_z_cases,
        save_unit_type_passes_z_calls,
        load_unit_type_passes_z_cases,
        load_unit_type_passes_z_calls,
        load_unit_type_passes_z_changes
    );
    check_account(
        Kind::victory_timer,
        "VictoryCondition_VictoryTimerRunsOut",
        save_victory_timer_cases,
        save_victory_timer_calls,
        load_victory_timer_cases,
        load_victory_timer_calls,
        load_victory_timer_changes
    );
}

} // namespace account_tests

} // namespace

void check_victory() {
    check_circle();
    check_end();
    check_clock_and_live_count();
    check_base_events();
    check_binding();
    victory_units::check_victory_units();
    account_tests::check_victory_accounts();
}
