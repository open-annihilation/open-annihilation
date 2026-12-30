// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules of a map's scenario against recorded cases: conditions, actions and
// the pass each second.

#include "oa/kingdoms/sim/scenario/scenario_rules.hpp"

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

namespace core = oa::kingdoms::sim::core;
namespace map = oa::kingdoms::sim::map;
using namespace oa::kingdoms::sim::scenario;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::KingdomsUnit;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/scenario_rules_test.txt"
};

enum RuleTestBuffer : int8_t {
    rule_test_game,
    rule_test_info,
    rule_test_pool,
    rule_test_counters,
    rule_test_variables,
    rule_test_record,
    rule_test_condition
};

struct RuleTestCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref condition_ref{};
    uint32_t game_tick{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_pool0{};
    oa::test::Ref game_info1{};
    uint8_t info_side0{};
    uint8_t info_side1{};
    /// Bit pattern.
    uint32_t pool_level{};
    int32_t counters_number0{};
    int32_t counters_value0{};
    int32_t counters_number1{};
    int32_t counters_value1{};
    uint8_t variables_code0{};
    int32_t variables_value0{};
    uint8_t variables_code1{};
    int32_t variables_value1{};
    int32_t record_seat{};
    uint8_t record_starting{};
    oa::test::Ref record_counters[2]{};
    oa::test::Ref record_variables[2]{};
    int32_t condition_opcode{};
    int32_t condition_first{};
    int32_t condition_second{};
    uint8_t condition_mark{};
    oa::test::Ref match{};
    uint8_t result{};
    /// Index into rule_test_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RuleTestCalled : uint8_t { rule_test_calls_draw };

inline const auto& rule_test_cases = reference_file.cases<RuleTestCase, 52>("rule_test");
inline const auto& rule_test_calls = reference_file.calls<RuleTestCalled, 1, 5>("rule_test");

enum RuleKillsBuffer : int8_t {
    rule_kills_game,
    rule_kills_info,
    rule_kills_counts,
    rule_kills_record,
    rule_kills_condition
};

struct RuleKillsCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref condition_ref{};
    uint8_t game_allied0[3]{};
    uint32_t game_occupied1{};
    oa::test::Ref game_info1{};
    uint32_t game_built1{};
    uint16_t game_limit1{};
    uint8_t game_status1[3]{};
    uint32_t game_occupied2{};
    oa::test::Ref game_info2{};
    uint32_t game_built2{};
    uint16_t game_limit2{};
    uint8_t game_status2[3]{};
    uint8_t info_flags1{};
    uint8_t info_flags2{};
    uint16_t counts_type0{};
    uint32_t counts_count0{};
    uint16_t counts_type1{};
    uint32_t counts_count1{};
    uint16_t counts_type2{};
    uint32_t counts_count2{};
    uint16_t counts_type3{};
    uint32_t counts_count3{};
    oa::test::Ref record_own[2]{};
    oa::test::Ref record_other1[2]{};
    oa::test::Ref record_other2[2]{};
    int32_t condition_opcode{};
    int32_t condition_first{};
    uint16_t condition_type{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& rule_kills_cases = reference_file.cases<RuleKillsCase, 35>("rule_kills");

enum RuleLossesBuffer : int8_t {
    rule_losses_game,
    rule_losses_info,
    rule_losses_counts,
    rule_losses_record,
    rule_losses_condition
};

struct RuleLossesCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref condition_ref{};
    uint8_t game_allied0[3]{};
    uint32_t game_occupied1{};
    oa::test::Ref game_info1{};
    uint32_t game_built1{};
    uint16_t game_limit1{};
    uint8_t game_status1[3]{};
    uint32_t game_occupied2{};
    oa::test::Ref game_info2{};
    uint32_t game_built2{};
    uint16_t game_limit2{};
    uint8_t game_status2[3]{};
    uint8_t info_flags1{};
    uint8_t info_flags2{};
    uint16_t counts_type0{};
    uint32_t counts_count0{};
    uint16_t counts_type1{};
    uint32_t counts_count1{};
    uint16_t counts_type2{};
    uint32_t counts_count2{};
    uint16_t counts_type3{};
    uint32_t counts_count3{};
    oa::test::Ref record_own[2]{};
    oa::test::Ref record_other1[2]{};
    oa::test::Ref record_other2[2]{};
    int32_t condition_opcode{};
    int32_t condition_first{};
    uint16_t condition_type{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& rule_losses_cases = reference_file.cases<RuleLossesCase, 18>("rule_losses");

enum RuleAreaBuffer : int8_t {
    rule_area_game,
    rule_area_info,
    rule_area_units,
    rule_area_areas,
    rule_area_record,
    rule_area_condition
};

struct RuleAreaCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref condition_ref{};
    oa::test::Ref game_units0[2]{};
    uint32_t game_occupied1{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_units1[2]{};
    uint16_t game_limit1{};
    uint8_t game_status1[3]{};
    uint8_t info_flags1{};
    uint16_t units_type1{};
    int16_t units_cell1[2]{};
    /// Bit pattern.
    uint32_t units_left1{};
    uint32_t units_marks1{};
    uint16_t units_type2{};
    int16_t units_cell2[2]{};
    /// Bit pattern.
    uint32_t units_left2{};
    uint32_t units_marks2{};
    uint16_t units_type3{};
    int16_t units_cell3[2]{};
    /// Bit pattern.
    uint32_t units_left3{};
    uint32_t units_marks3{};
    int32_t areas_first[4]{};
    int32_t areas_second[4]{};
    oa::test::Ref record_areas{};
    int32_t condition_opcode{};
    int32_t condition_first{};
    uint16_t condition_type{};
    int32_t condition_region{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& rule_area_cases = reference_file.cases<RuleAreaCase, 27>("rule_area");

enum RuleStateBuffer : int8_t {
    rule_state_game,
    rule_state_pool,
    rule_state_counters,
    rule_state_variables,
    rule_state_record,
    rule_state_action,
    rule_state_rule
};

struct RuleStateCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref action_ref{};
    oa::test::Ref rule_ref{};
    oa::test::Ref game_pool0{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    int32_t counters_number0{};
    uint8_t counters_up0{};
    int32_t counters_value0{};
    int32_t counters_number1{};
    uint8_t counters_up1{};
    int32_t counters_value1{};
    uint8_t variables_code0{};
    int32_t variables_value0{};
    uint8_t variables_code1{};
    int32_t variables_value1{};
    oa::test::Ref record_counters[3]{};
    oa::test::Ref record_variables[3]{};
    int32_t action_type{};
    int32_t action_first{};
    int32_t action_second{};
    uint8_t action_mark{};
    uint8_t rule_mark{};
    oa::test::Ref match{};
    /// Index into rule_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& rule_state_cases = reference_file.cases<RuleStateCase, 29>("rule_state");
inline const auto& rule_state_changes = reference_file.changes<62>("rule_state");

enum RuleUnitsBuffer : int8_t {
    rule_units_game,
    rule_units_info,
    rule_units_units,
    rule_units_areas,
    rule_units_record,
    rule_units_action,
    rule_units_rule
};

struct RuleUnitsCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref action_ref{};
    oa::test::Ref rule_ref{};
    uint32_t game_occupied0{};
    oa::test::Ref game_info0{};
    uint16_t game_limit0{};
    uint8_t game_status0[3]{};
    oa::test::Ref game_units0[2]{};
    uint32_t game_occupied1{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_units1[2]{};
    uint16_t game_limit1{};
    uint8_t game_status1[3]{};
    uint8_t info_flags1{};
    uint8_t info_flags0{};
    uint16_t units_type1{};
    int16_t units_cell1[2]{};
    /// Bit pattern.
    uint32_t units_left1{};
    uint32_t units_marks1{};
    uint16_t units_type2{};
    int16_t units_cell2[2]{};
    /// Bit pattern.
    uint32_t units_left2{};
    uint32_t units_marks2{};
    uint16_t units_type3{};
    int16_t units_cell3[2]{};
    /// Bit pattern.
    uint32_t units_left3{};
    uint32_t units_marks3{};
    int32_t areas_first[4]{};
    int32_t areas_second[4]{};
    int32_t record_seat{};
    oa::test::Ref record_areas{};
    int32_t action_type{};
    int32_t action_first{};
    uint16_t action_unit_type{};
    int32_t action_area{};
    uint8_t rule_mark{};
    oa::test::Ref match{};
    /// Index into rule_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RuleUnitsCalled : uint8_t {
    rule_units_calls_take,
    rule_units_calls_destroy,
    rule_units_calls_hit
};

inline const auto& rule_units_cases = reference_file.cases<RuleUnitsCase, 23>("rule_units");
inline const auto& rule_units_calls = reference_file.calls<RuleUnitsCalled, 5, 19>("rule_units");

enum RuleOutcomeBuffer : int8_t {
    rule_outcome_game,
    rule_outcome_info,
    rule_outcome_variables,
    rule_outcome_record,
    rule_outcome_action,
    rule_outcome_rule,
    rule_outcome_line
};

struct RuleOutcomeCase {
    const char* name{};
    oa::test::Ref record_ref{};
    oa::test::Ref action_ref{};
    oa::test::Ref rule_ref{};
    uint32_t game_occupied0{};
    uint32_t game_id0{};
    oa::test::Ref game_info0{};
    uint8_t game_allied0[3]{};
    uint8_t game_second0[3]{};
    uint32_t game_built0{};
    uint16_t game_limit0{};
    uint8_t game_status0[3]{};
    uint32_t game_occupied1{};
    uint32_t game_id1{};
    oa::test::Ref game_info1{};
    uint8_t game_allied1[3]{};
    uint8_t game_second1[3]{};
    uint32_t game_built1{};
    uint16_t game_limit1{};
    uint8_t game_status1[3]{};
    uint32_t game_occupied2{};
    uint32_t game_id2{};
    oa::test::Ref game_info2{};
    uint8_t game_allied2[3]{};
    uint8_t game_second2[3]{};
    uint32_t game_built2{};
    uint16_t game_limit2{};
    uint8_t game_status2[3]{};
    oa::test::Ref game_message{};
    uint8_t info_flags1{};
    uint8_t variables_code0{};
    int32_t variables_value0{};
    uint8_t variables_code1{};
    int32_t variables_value1{};
    int32_t record_seat{};
    oa::test::Ref record_variables[2]{};
    int32_t action_type{};
    int32_t action_first{};
    uint8_t action_mark{};
    uint8_t rule_mark{};
    oa::test::Ref match{};
    /// Index into rule_outcome_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RuleOutcomeCalled : uint8_t {
    rule_outcome_calls_win,
    rule_outcome_calls_lose,
    rule_outcome_calls_local_id,
    rule_outcome_calls_send_result,
    rule_outcome_calls_send_line,
    rule_outcome_calls_show_line,
    rule_outcome_calls_format
};

inline const auto& rule_outcome_cases = reference_file.cases<RuleOutcomeCase, 36>("rule_outcome");
inline const auto& rule_outcome_calls =
    reference_file.calls<RuleOutcomeCalled, 4, 88>("rule_outcome");

enum RulePassBuffer : int8_t {
    rule_pass_game,
    rule_pass_counters,
    rule_pass_cart,
    rule_pass_records,
    rule_pass_rules,
    rule_pass_tests,
    rule_pass_acts
};

struct RulePassCase {
    const char* name{};
    oa::test::Ref cart_ref{};
    uint32_t game_tick{};
    uint8_t game_defeated0{};
    uint8_t game_defeated2{};
    int32_t counters_number0{};
    uint8_t counters_up0{};
    int32_t counters_value0{};
    int32_t counters_number1{};
    uint8_t counters_up1{};
    int32_t counters_value1{};
    uint8_t cart_starting{};
    uint32_t cart_last_second{};
    oa::test::Ref cart_records[2]{};
    int32_t records_a_seat{};
    oa::test::Ref records_a_rules[2]{};
    oa::test::Ref records_a_counters[2]{};
    int32_t records_b_seat{};
    oa::test::Ref records_b_rules[2]{};
    oa::test::Ref records_b_counters[2]{};
    uint8_t rules_mark0{};
    oa::test::Ref rules_tests0[2]{};
    oa::test::Ref rules_acts0[2]{};
    uint8_t rules_mark1{};
    oa::test::Ref rules_tests1[2]{};
    oa::test::Ref rules_acts1[2]{};
    uint8_t rules_mark2{};
    oa::test::Ref rules_tests2[2]{};
    oa::test::Ref rules_acts2[2]{};
    int32_t tests_opcode0{};
    int32_t tests_first0{};
    int32_t tests_second0{};
    int32_t tests_opcode1{};
    int32_t tests_opcode2{};
    int32_t tests_first2{};
    int32_t tests_second2{};
    int32_t acts_type0{};
    int32_t acts_type1{};
    int32_t acts_first1{};
    int32_t acts_second1{};
    int32_t acts_type2{};
    int32_t acts_type3{};
    oa::test::Ref match{};
    /// Index into rule_pass_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rule_pass_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RulePassCalled : uint8_t { rule_pass_calls_win, rule_pass_calls_lose };

inline const auto& rule_pass_cases = reference_file.cases<RulePassCase, 14>("rule_pass");
inline const auto& rule_pass_changes = reference_file.changes<54>("rule_pass");
inline const auto& rule_pass_calls = reference_file.calls<RulePassCalled, 1, 23>("rule_pass");

/// One thing a rule asked of the match, in the order it asked.
struct Asked {
    enum Kind : uint8_t { win, lose, send_result, line, take } kind{};

    int32_t seat{};
    int32_t value{};

    bool operator==(const Asked&) const = default;
};

/// A small match: three seats, their units, and the lists of one seat's rules.
struct World {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsPlayerInfo, 11> info{};
    std::array<KingdomsUnit, 5> units{};
    std::array<KingdomsPlayerPool, 1> pools{};
    std::array<ScenarioCount, 5> counts{};
    std::unique_ptr<map::AreaLoadRecord[]> areas = std::make_unique<map::AreaLoadRecord[]>(2);
    core::units::UnitEnv env{};
    map_script::MapScriptHooks script{};
    ScenarioScript cart{};
    ScenarioRuleHooks hooks{};
    std::vector<Asked> asked;
    std::vector<std::string> lines;

    World() {
        env.game = game.get();
        env.units = units.data();
        env.unit_count = static_cast<int32_t>(units.size());
        env.pools = pools.data();
        env.pool_count = static_cast<int32_t>(pools.size());
        script.context = hooks.context = this;
        script.units = &env;
        script.player_info = [](void* owner, const KingdomsPlayer& player) {
            const auto& world = *static_cast<World*>(owner);
            return &world.info[static_cast<std::size_t>(&player - world.game->players)];
        };
        script.convert_unit =
            [](void* owner, KingdomsUnit& unit, KingdomsPlayer& seat, int32_t zero) -> uint32_t {
            auto& world = *static_cast<World*>(owner);
            OA_CHECK(zero == 0);
            world.asked.push_back(
                {Asked::take, world.seat_of(seat), static_cast<int32_t>(&unit - world.units.data())}
            );
            return 0;
        };
        hooks.script = &script;
        hooks.finish = [](void* owner, uint8_t seat, bool won) {
            static_cast<World*>(owner)->asked.push_back({won ? Asked::win : Asked::lose, seat, 0});
        };
        hooks.send_finish = [](void* owner, const KingdomsPlayer& player, bool won) {
            auto& world = *static_cast<World*>(owner);
            world.asked.push_back({Asked::send_result, world.seat_of(player), won});
        };
        hooks.say = [](void* owner, const KingdomsPlayer& player, const char* line) {
            auto& world = *static_cast<World*>(owner);
            world.asked.push_back({Asked::line, world.seat_of(player), 0});
            world.lines.emplace_back(line);
        };
        cart.areas = areas.get();
        cart.area_count = 1;
        cart.counts = counts;
    }

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    [[nodiscard]] int32_t seat_of(const KingdomsPlayer& player) const {
        return static_cast<int32_t>(&player - game->players);
    }

    map::AreaLoadRecord& seat() { return areas[0]; }

    void set_unit(
        std::size_t slot, uint16_t type, const int16_t (&cell)[2], uint32_t left, uint32_t flags
    ) {
        auto& unit = units[slot];
        unit.type_index = type;
        unit.cell[0] = cell[0];
        unit.cell[1] = cell[1];
        unit.build_remaining = std::bit_cast<float>(left);
        unit.flags = flags;
    }

    void set_area(int32_t index, const int32_t (&edges)[4]) {
        auto& area = seat().areas[index];
        area.x0 = edges[0];
        area.z0 = edges[1];
        area.x1 = edges[2];
        area.z1 = edges[3];
        seat().area_count = std::max(seat().area_count, index + 1);
    }
};

/// How many elements lie between two references into one buffer.
template <class Ref>
int32_t length_of(const Ref (&ends)[2], int64_t bytes) {
    return static_cast<int32_t>((ends[1].offset - ends[0].offset) / bytes);
}

/// The list words for two references into the totals.
template <class Ref>
map::ListWords words_of(const Ref (&ends)[2]) {
    if (ends[0].buffer < 0)
        return {};
    const auto end = static_cast<int32_t>(ends[1].offset);
    return {static_cast<int32_t>(ends[0].offset), end, end};
}

template <class Ref>
void set_units(KingdomsPlayer& player, const Ref (&ends)[2]) {
    player.units_begin = static_cast<uint32_t>(ends[0].offset / 312);
    player.units_end = static_cast<uint32_t>(ends[1].offset / 312);
}

void set_place(KingdomsPlayer& player, uint32_t occupied, uint16_t limit, const uint8_t* status) {
    player.occupied = occupied;
    player.unit_limit = limit;
    player.status = status[0];
    player.index = status[1];
    player.roster_flag = status[2];
}

PackedCondition condition_of(const auto& row) {
    PackedCondition condition{};
    condition.opcode = row.condition_opcode;
    condition.first = row.condition_first;
    return condition;
}

void judge(const char* set, const char* name, bool held, uint8_t expected) {
    if (held != (expected != 0))
        std::cerr << set << ", " << name << ": " << held << '\n';
    OA_CHECK(held == (expected != 0));
}

/// Time, lists, chance, mana and side.
void check_tests() {
    for (const auto& row : rule_test_cases) {
        World world;
        world.game->sim_tick = row.game_tick;
        world.info[0].side = row.info_side0;
        world.info[1].side = row.info_side1;
        world.game->players[0].float_object = row.game_pool0.buffer < 0 ? 0 : 1;
        world.pools[0].level = std::bit_cast<float>(row.pool_level);
        auto& seat = world.seat();
        seat.head.seat = row.record_seat;
        seat.head.starting = row.record_starting;
        seat.counters[0] = {row.counters_number0, 0, row.counters_value0};
        seat.counters[1] = {row.counters_number1, 0, row.counters_value1};
        seat.counter_count = length_of(row.record_counters, 9);
        seat.notes[0] = {row.variables_code0, row.variables_value0};
        seat.notes[1] = {row.variables_code1, row.variables_value1};
        seat.note_count = length_of(row.record_variables, 5);
        auto condition = condition_of(row);
        condition.second = row.condition_second;
        condition.mark = row.condition_mark;
        // The stream's next draw is the recorded one: a state just before it.
        uint32_t stream = 0;
        if (row.call_count) {
            constexpr uint32_t factor_inverse = 0xb9b33155U, step = 0x269ec3U;
            const auto draw = static_cast<uint32_t>(rule_test_calls[row.first_call].result.offset);
            stream = ((draw << 16) - step) * factor_inverse;
            world.hooks.chance_state = &stream;
        }
        const uint32_t before = stream;
        judge(
            "test",
            row.name,
            sim_test_scenario_condition(world.cart, seat, condition, world.hooks),
            row.result
        );
        OA_CHECK((stream != before) == (row.call_count != 0));
    }
}

/// Kills or losses by type, and how many enemies are left.
template <class Row>
void check_totals(std::span<const Row> rows, const char* set, bool kills) {
    for (const auto& row : rows) {
        World world;
        auto& players = world.game->players;
        std::ranges::copy(row.game_allied0, players[0].allied);
        set_place(players[1], row.game_occupied1, row.game_limit1, row.game_status1);
        set_place(players[2], row.game_occupied2, row.game_limit2, row.game_status2);
        players[1].units_built = row.game_built1;
        players[2].units_built = row.game_built2;
        world.info[1].flags_hi = row.info_flags1;
        world.info[2].flags_hi = row.info_flags2;
        world.counts[0] = {row.counts_type0, row.counts_count0};
        world.counts[1] = {row.counts_type1, row.counts_count1};
        world.counts[2] = {row.counts_type2, row.counts_count2};
        world.counts[3] = {row.counts_type3, row.counts_count3};
        auto& slots = world.seat().head.slots;
        const map::ListWords lists[]{
            words_of(row.record_own), words_of(row.record_other1), words_of(row.record_other2)
        };
        for (std::size_t i = 0; i < std::size(lists); ++i)
            (kills ? slots[i].first : slots[i].second) = lists[i];
        auto condition = condition_of(row);
        condition.unit_type = row.condition_type;
        judge(
            set,
            row.name,
            sim_test_scenario_condition(world.cart, world.seat(), condition, world.hooks),
            row.result
        );
    }
}

/// Finished units inside an area.
void check_areas() {
    for (const auto& row : rule_area_cases) {
        World world;
        auto& players = world.game->players;
        set_units(players[0], row.game_units0);
        set_units(players[1], row.game_units1);
        set_place(players[1], row.game_occupied1, row.game_limit1, row.game_status1);
        world.info[1].flags_hi = row.info_flags1;
        world.set_unit(1, row.units_type1, row.units_cell1, row.units_left1, row.units_marks1);
        world.set_unit(2, row.units_type2, row.units_cell2, row.units_left2, row.units_marks2);
        world.set_unit(3, row.units_type3, row.units_cell3, row.units_left3, row.units_marks3);
        world.set_area(0, row.areas_first);
        world.set_area(1, row.areas_second);
        auto condition = condition_of(row);
        condition.unit_type = row.condition_type;
        condition.region = row.condition_region;
        judge(
            "area",
            row.name,
            sim_test_scenario_condition(world.cart, world.seat(), condition, world.hooks),
            row.result
        );
    }
}

/// Lays the recorded bytes of a case over a copy of the case's own buffer.
template <class Case, class Change, std::size_t Count>
void change(
    std::vector<uint8_t>& bytes, const Case& row, const Change (&changes)[Count], int8_t buffer
) {
    for (const auto& item : std::span(changes).subspan(row.first_change, row.change_count))
        if (item.buffer == buffer)
            bytes.at(item.offset) = item.value;
}

template <class T>
std::vector<uint8_t> bytes_of(const T* items, std::size_t count, std::size_t room) {
    std::vector<uint8_t> bytes(room);
    std::memcpy(bytes.data(), items, count * sizeof(T));
    return bytes;
}

/// Counters, variables, the rule itself and the mana.
void check_state() {
    for (const auto& row : rule_state_cases) {
        World world;
        world.game->players[0].float_object = row.game_pool0.buffer < 0 ? 0 : 1;
        auto& pool = world.pools[0];
        pool.level = std::bit_cast<float>(row.pool_level);
        pool.gate = std::bit_cast<float>(row.pool_gate);
        pool.total = std::bit_cast<double>(row.pool_total);
        auto& seat = world.seat();
        const map::SeatCounter counters[]{
            {row.counters_number0, row.counters_up0, row.counters_value0},
            {row.counters_number1, row.counters_up1, row.counters_value1},
        };
        const map::SeatNote variables[]{
            {row.variables_code0, row.variables_value0},
            {row.variables_code1, row.variables_value1},
        };
        std::ranges::copy(counters, seat.counters);
        std::ranges::copy(variables, seat.notes);
        const auto held = [](const auto& ends, int64_t bytes) {
            return static_cast<int32_t>((ends[1].offset - ends[0].offset) / bytes);
        };
        seat.counter_count = held(row.record_counters, 9);
        seat.note_count = held(row.record_variables, 5);
        auto wanted_counters = bytes_of(counters, 2, 40);
        auto wanted_variables = bytes_of(variables, 2, 24);
        auto wanted_pool = bytes_of(&pool, 1, sizeof pool);
        change(wanted_counters, row, rule_state_changes, rule_state_counters);
        change(wanted_variables, row, rule_state_changes, rule_state_variables);
        change(wanted_pool, row, rule_state_changes, rule_state_pool);
        std::vector<uint8_t> rule_byte{row.rule_mark};
        rule_byte.resize(33);
        change(rule_byte, row, rule_state_changes, rule_state_rule);
        // The ends of both lists stand in the record: 0x30 and 0x40, one byte each here.
        constexpr uint32_t counters_end = 0x30, variables_end = 0x40;
        int32_t counter_count = seat.counter_count, note_count = seat.note_count;
        for (const auto& item :
             std::span(rule_state_changes).subspan(row.first_change, row.change_count)) {
            if (item.buffer != rule_state_record)
                continue;
            OA_CHECK(item.offset == counters_end || item.offset == variables_end);
            ++(item.offset == counters_end ? counter_count : note_count);
        }

        map::TypedField action{};
        action.type = row.action_type;
        action.first = row.action_first;
        action.second = row.action_second;
        action.mark = row.action_mark;
        map::PackedPair rule{};
        rule.mark = row.rule_mark;
        sim_run_scenario_action(seat, rule, action, world.hooks);
        const bool same = bytes_of(seat.counters, 4, 40) == wanted_counters &&
                          bytes_of(seat.notes, 4, 24) == wanted_variables &&
                          bytes_of(&pool, 1, sizeof pool) == wanted_pool &&
                          rule.mark == rule_byte[0] && seat.counter_count == counter_count &&
                          seat.note_count == note_count;
        if (!same)
            std::cerr << "state, " << row.name << ": the lists differ\n";
        OA_CHECK(same && world.asked.empty());
    }
}

/// The units a change of owner reaches. The other three actions reach a seat's own
/// units through the same search, and call routines with cases of their own.
void check_units() {
    constexpr int32_t take_units = 9;
    std::size_t tried = 0;
    for (const auto& row : rule_units_cases) {
        if (row.action_type != take_units)
            continue;
        ++tried;
        World world;
        auto& players = world.game->players;
        set_units(players[0], row.game_units0);
        set_units(players[1], row.game_units1);
        set_place(players[0], row.game_occupied0, row.game_limit0, row.game_status0);
        set_place(players[1], row.game_occupied1, row.game_limit1, row.game_status1);
        world.info[0].flags_hi = row.info_flags0;
        world.info[1].flags_hi = row.info_flags1;
        world.set_unit(1, row.units_type1, row.units_cell1, row.units_left1, row.units_marks1);
        world.set_unit(2, row.units_type2, row.units_cell2, row.units_left2, row.units_marks2);
        world.set_unit(3, row.units_type3, row.units_cell3, row.units_left3, row.units_marks3);
        world.set_area(0, row.areas_first);
        world.set_area(1, row.areas_second);
        world.seat().head.seat = row.record_seat;
        map::TypedField action{};
        action.type = row.action_type;
        action.first = row.action_first;
        action.type_word = row.action_unit_type;
        action.name_index = row.action_area;
        map::PackedPair rule{};
        rule.mark = row.rule_mark;
        sim_run_scenario_action(world.seat(), rule, action, world.hooks);
        std::vector<Asked> wanted;
        for (const auto& call :
             std::span(rule_units_calls).subspan(row.first_call, row.call_count)) {
            OA_CHECK(call.called == rule_units_calls_take);
            constexpr int64_t first_player = 0x2404, player_bytes = 0x110;
            wanted.push_back(
                {Asked::take,
                 static_cast<int32_t>((call.arguments[1].offset - first_player) / player_bytes),
                 static_cast<int32_t>(call.arguments[0].offset / 312)}
            );
        }
        if (world.asked != wanted)
            std::cerr << "units, " << row.name << ": other units changed hands\n";
        OA_CHECK(world.asked == wanted);
    }
    OA_CHECK(tried == 8);
}

/// Who wins, who loses, who is told, and who reads a line.
void check_outcomes() {
    constexpr int32_t message = 13, message_with_variable = 25;
    for (const auto& row : rule_outcome_cases) {
        World world;
        auto& players = world.game->players;
        set_place(players[0], row.game_occupied0, row.game_limit0, row.game_status0);
        set_place(players[1], row.game_occupied1, row.game_limit1, row.game_status1);
        set_place(players[2], row.game_occupied2, row.game_limit2, row.game_status2);
        players[0].directplay_id = row.game_id0;
        players[1].directplay_id = row.game_id1;
        players[2].directplay_id = row.game_id2;
        players[0].units_built = row.game_built0;
        players[1].units_built = row.game_built1;
        players[2].units_built = row.game_built2;
        std::ranges::copy(row.game_allied0, players[0].allied);
        std::ranges::copy(row.game_allied1, players[1].allied);
        std::ranges::copy(row.game_allied2, players[2].allied);
        std::ranges::copy(row.game_second0, core::phases::second_alliance_row(players[0]).allied);
        std::ranges::copy(row.game_second1, core::phases::second_alliance_row(players[1]).allied);
        std::ranges::copy(row.game_second2, core::phases::second_alliance_row(players[2]).allied);
        world.info[1].flags_hi = row.info_flags1;
        for (std::size_t i = 0; i < 3; ++i) {
            const char* const name = i == 0 ? "Elsin" : i == 1 ? "Kirenna" : "Lokken";
            std::memcpy(players[i].name, name, std::strlen(name) + 1);
        }
        auto& seat = world.seat();
        seat.head.seat = row.record_seat;
        seat.notes[0] = {row.variables_code0, row.variables_value0};
        seat.notes[1] = {row.variables_code1, row.variables_value1};
        seat.note_count = length_of(row.record_variables, 5);
        map::TypedField action{};
        action.type = row.action_type;
        action.first = row.action_first;
        action.mark = row.action_mark;
        const char* const words = action.type == message ? "100% ready" : "Towers: %d of 100%%";
        std::memcpy(action.text, words, std::strlen(words) + 1);
        map::PackedPair rule{};
        rule.mark = row.rule_mark;
        sim_run_scenario_action(seat, rule, action, world.hooks);

        std::vector<Asked> wanted;
        const auto player_with = [&](int64_t id) {
            for (int32_t i = 0; i < 3; ++i)
                if (players[i].directplay_id == id)
                    return i;
            return -1;
        };
        for (const auto& call :
             std::span(rule_outcome_calls).subspan(row.first_call, row.call_count)) {
            const auto& given = call.arguments;
            switch (call.called) {
            case rule_outcome_calls_win:
            case rule_outcome_calls_lose:
                // Only the low byte of the seat was set.
                wanted.push_back(
                    {call.called == rule_outcome_calls_win ? Asked::win : Asked::lose,
                     static_cast<uint8_t>(given[0].offset),
                     0}
                );
                break;
            case rule_outcome_calls_send_result:
                // Actions 21 and 23 tell of a victory, 22 and 24 of a defeat.
                wanted.push_back(
                    {Asked::send_result, player_with(given[1].offset), row.action_type % 2}
                );
                break;
            case rule_outcome_calls_send_line:
                wanted.push_back({Asked::line, player_with(given[1].offset), 0});
                break;
            case rule_outcome_calls_show_line:
                wanted.push_back({Asked::line, static_cast<int32_t>(given[3].offset), 0});
                break;
            default:
                break;
            }
        }
        if (world.asked != wanted)
            std::cerr << "outcome, " << row.name << ": " << world.asked.size() << " for "
                      << wanted.size() << '\n';
        OA_CHECK(world.asked == wanted);
        for (const auto& line : world.lines) {
            if (row.action_type == message)
                OA_CHECK(line == "Elsin> 100% ready");
            else if (row.action_type == message_with_variable)
                OA_CHECK(
                    line == (row.action_mark == row.variables_code0 ? "Elsin> Towers: 3 of 100%"
                                                                    : "Elsin> Towers: -40 of 100%")
                );
        }
    }
}

/// When the pass runs, how it moves the counters and which rules act.
void check_passes() {
    for (const auto& row : rule_pass_cases) {
        World world;
        world.game->sim_tick = row.game_tick;
        world.game->players[0].defeated = row.game_defeated0;
        world.game->players[2].defeated = row.game_defeated2;
        std::array<map::PackedRule, 3> conditions{};
        const auto condition = [&](std::size_t at, int32_t opcode, int32_t first, int32_t second) {
            PackedCondition packed{};
            packed.opcode = opcode;
            packed.first = first;
            packed.second = second;
            conditions[at] = std::bit_cast<map::PackedRule>(packed);
        };
        condition(0, row.tests_opcode0, row.tests_first0, row.tests_second0);
        condition(1, row.tests_opcode1, 0, 0);
        condition(2, row.tests_opcode2, row.tests_first2, row.tests_second2);
        std::array<map::TypedField, 4> actions{};
        actions[0].type = row.acts_type0;
        actions[1].type = row.acts_type1;
        actions[1].first = row.acts_first1;
        actions[1].second = row.acts_second1;
        actions[2].type = row.acts_type2;
        actions[3].type = row.acts_type3;
        world.hooks.conditions = conditions;
        world.hooks.actions = actions;
        const auto rule = [](uint8_t mark, const auto& tests, const auto& acts) {
            map::PackedPair pair{};
            pair.mark = mark;
            const auto words = words_of(tests);
            pair.rule_begin = words.begin;
            pair.rule_end = words.end;
            pair.field_begin = static_cast<int32_t>(acts[0].offset);
            pair.field_end = static_cast<int32_t>(acts[1].offset);
            return pair;
        };
        auto& first = world.areas[0];
        auto& second = world.areas[1];
        first.head.seat = row.records_a_seat;
        first.packed[0] = rule(row.rules_mark0, row.rules_tests0, row.rules_acts0);
        first.packed[1] = rule(row.rules_mark1, row.rules_tests1, row.rules_acts1);
        first.packed_count = length_of(row.records_a_rules, 33);
        first.counters[0] = {row.counters_number0, row.counters_up0, row.counters_value0};
        first.counter_count = length_of(row.records_a_counters, 9);
        second.head.seat = row.records_b_seat;
        second.packed[0] = rule(row.rules_mark2, row.rules_tests2, row.rules_acts2);
        second.packed_count = length_of(row.records_b_rules, 33);
        second.counters[0] = {row.counters_number1, row.counters_up1, row.counters_value1};
        second.counter_count = length_of(row.records_b_counters, 9);
        world.cart.area_count = 2;
        world.cart.starting = row.cart_starting != 0;
        world.cart.last_second = row.cart_last_second;

        const map::SeatCounter before[]{first.counters[0], second.counters[0]};
        auto counters = bytes_of(before, 2, 24);
        change(counters, row, rule_pass_changes, rule_pass_counters);
        std::vector<uint8_t> marks(0x70);
        marks[0] = row.rules_mark0;
        marks[33] = row.rules_mark1;
        marks[66] = row.rules_mark2;
        change(marks, row, rule_pass_changes, rule_pass_rules);
        std::vector<uint8_t> cart(0x130);
        constexpr std::size_t last_second = 0x108;
        std::memcpy(cart.data() + last_second, &row.cart_last_second, sizeof(uint32_t));
        change(cart, row, rule_pass_changes, rule_pass_cart);
        uint32_t second_after{};
        std::memcpy(&second_after, cart.data() + last_second, sizeof second_after);

        sim_run_scenario(world.cart, world.hooks);
        const map::SeatCounter after[]{first.counters[0], second.counters[0]};
        std::vector<Asked> wanted;
        for (const auto& call : std::span(rule_pass_calls).subspan(row.first_call, row.call_count))
            wanted.push_back(
                {call.called == rule_pass_calls_win ? Asked::win : Asked::lose,
                 static_cast<uint8_t>(call.arguments[0].offset),
                 0}
            );
        const bool same = bytes_of(after, 2, 24) == counters && world.asked == wanted &&
                          world.cart.last_second == second_after &&
                          first.packed[0].mark == marks[0] && first.packed[1].mark == marks[33] &&
                          second.packed[0].mark == marks[66] && first.head.starting == 0 &&
                          second.head.starting == 0;
        if (!same)
            std::cerr << "pass, " << row.name << ": the pass went another way\n";
        OA_CHECK(same);
    }
}

} // namespace

int main() {
    check_tests();
    check_totals(std::span<const RuleKillsCase>(rule_kills_cases), "kills", true);
    check_totals(std::span<const RuleLossesCase>(rule_losses_cases), "losses", false);
    check_areas();
    check_state();
    check_units();
    check_outcomes();
    check_passes();
    return oa::test::check_exit_status();
}
