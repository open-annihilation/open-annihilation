// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission key registration, unit events, victory accounts and match outcomes.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"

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

// Reference cases, generated: set qxvxgqnykr, 10 cases. Do not edit by hand.
enum EndCheckBuffer : int8_t { end_check_control, end_check_game, end_check_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndCheckRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndCheckCase {
    const char* name{};
    EndCheckRef target{};
    int32_t control_enabled{};
    int32_t control_scripted{};
    int32_t control_won{};
    EndCheckRef game_mission{};
    int32_t game_position{};
    uint32_t game_tick{};
    int32_t mission_kind{};
    EndCheckRef match{};
    int32_t result{};
    /// Index into end_check_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndCheckCase end_check_cases[] = {
    {"off",
     {end_check_control, 0},
     0,
     1,
     1,
     {end_check_mission, 0},
     0,
     899u,
     1,
     {end_check_game, 0},
     0,
     0,
     0},
    {"script victory",
     {end_check_control, 0},
     -1,
     2,
     -7,
     {end_check_mission, 0},
     0,
     899u,
     4,
     {end_check_game, 0},
     1,
     0,
     0},
    {"script defeat",
     {end_check_control, 0},
     1,
     1,
     0,
     {end_check_mission, 0},
     0,
     899u,
     1,
     {end_check_game, 0},
     0,
     0,
     1},
    {"campaign victory",
     {end_check_control, 0},
     1,
     0,
     1,
     {end_check_mission, 0},
     0,
     899u,
     1,
     {end_check_game, 0},
     1,
     1,
     1},
    {"skirmish victory",
     {end_check_control, 0},
     1,
     0,
     0,
     {end_check_mission, 0},
     1,
     899u,
     2,
     {end_check_game, 0},
     1,
     2,
     1},
    {"skirmish live",
     {end_check_control, 0},
     1,
     0,
     1,
     {end_check_mission, 0},
     0,
     899u,
     2,
     {end_check_game, 0},
     0,
     3,
     1},
    {"multiplayer live",
     {end_check_control, 0},
     1,
     1,
     0,
     {end_check_mission, 0},
     0,
     899u,
     3,
     {end_check_game, 0},
     0,
     4,
     1},
    {"multiplayer victory",
     {end_check_control, 0},
     1,
     0,
     0,
     {end_check_mission, 0},
     0,
     900u,
     3,
     {end_check_game, 0},
     1,
     5,
     1},
    {"unknown",
     {end_check_control, 0},
     1,
     0,
     0,
     {end_check_mission, 0},
     0,
     899u,
     4,
     {end_check_game, 0},
     0,
     6,
     0},
    {"zero kind",
     {end_check_control, 0},
     1,
     0,
     0,
     {end_check_mission, 0},
     0,
     899u,
     0,
     {end_check_game, 0},
     0,
     6,
     0},
};

enum EndCheckCalled : uint8_t {
    end_check_calls_campaign,
    end_check_calls_skirmish,
    end_check_calls_multiplayer
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndCheckCall {
    EndCheckCalled called{};
    uint8_t argument_count{};
    EndCheckRef arguments[1]{};
    EndCheckRef result{};
};

inline constexpr EndCheckCall end_check_calls[] = {
    {end_check_calls_campaign, 1, {{end_check_control, 0}}, {-1, 0}},
    {end_check_calls_campaign, 1, {{end_check_control, 0}}, {-1, 1}},
    {end_check_calls_skirmish, 1, {{end_check_control, 0}}, {-1, 1}},
    {end_check_calls_skirmish, 1, {{end_check_control, 0}}, {-1, 0}},
    {end_check_calls_multiplayer, 1, {{end_check_control, 0}}, {-1, 0}},
    {end_check_calls_multiplayer, 1, {{end_check_control, 0}}, {-1, 1}},
};

// End of reference cases qxvxgqnykr.
// Reference cases, generated: set qttnpqjpmq, 4 cases. Do not edit by hand.
enum RadiusScanBuffer : int8_t { radius_scan_condition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadiusScanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadiusScanCase {
    const char* name{};
    RadiusScanRef target{};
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

inline constexpr RadiusScanCase radius_scan_cases[] = {
    {"outside", {radius_scan_condition, 0}, 0, 3, 4, -5, 0, 0, 0, 0, 0, 1},
    {"inside", {radius_scan_condition, 0}, 0, 1048576, 0, 2097152, 7340032, 1, 0, 2, 1, 1},
    {"already met", {radius_scan_condition, 0}, -12345, -100, 123, 98765, -56, -12345, 2, 0, 2, 1},
    {"refresh", {radius_scan_condition, 0}, 9, -13, 27, 0, 16, 1, 2, 2, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadiusScanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadiusScanChange radius_scan_changes[] = {
    {radius_scan_condition, 4, 0x01},
    {radius_scan_condition, 8, 0x01},
    {radius_scan_condition, 4, 0x01},
    {radius_scan_condition, 8, 0x01},
};

enum RadiusScanCalled : uint8_t { radius_scan_calls_visit };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadiusScanCall {
    RadiusScanCalled called{};
    uint8_t argument_count{};
    RadiusScanRef arguments[3]{};
    RadiusScanRef result{};
};

inline constexpr RadiusScanCall radius_scan_calls[] = {
    {radius_scan_calls_visit,
     3,
     {{radius_scan_condition, 48}, {-1, 0}, {radius_scan_condition, 12}},
     {-1, 0}},
    {radius_scan_calls_visit,
     3,
     {{radius_scan_condition, 48}, {-1, 7340032}, {radius_scan_condition, 12}},
     {-1, 0}},
    {radius_scan_calls_visit,
     3,
     {{radius_scan_condition, 48}, {-1, 4294967240}, {radius_scan_condition, 12}},
     {-1, 0}},
    {radius_scan_calls_visit,
     3,
     {{radius_scan_condition, 48}, {-1, 16}, {radius_scan_condition, 12}},
     {-1, 0}},
};

// End of reference cases qttnpqjpmq.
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

// Reference cases, generated: set rqgmzsjnjv, 7 cases. Do not edit by hand.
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

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindRulesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindRulesCase {
    const char* name{};
    BindRulesRef controller{};
    BindRulesRef header{};
    int32_t owner_victories{};
    int32_t owner_defeats{};
    int32_t mission_kind{};
    BindRulesRef match{};
    /// Index into bind_rules_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_rules_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BindRulesCase bind_rules_cases[] = {
    {"empty campaign",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     1,
     {bind_rules_game, 0},
     0,
     1,
     0,
     19},
    {"empty skirmish",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     2,
     {bind_rules_game, 0},
     1,
     2,
     19,
     20},
    {"all keys",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     1,
     {bind_rules_game, 0},
     3,
     51,
     39,
     36},
    {"typed circle",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     2,
     {bind_rules_game, 0},
     54,
     13,
     75,
     20},
    {"missing Z value",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     1,
     {bind_rules_game, 0},
     67,
     13,
     95,
     21},
    {"last slots",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     15,
     15,
     1,
     {bind_rules_game, 0},
     80,
     2,
     116,
     20},
    {"missing X after circle",
     {bind_rules_owner, 0},
     {bind_rules_document, 0},
     0,
     0,
     1,
     {bind_rules_game, 0},
     82,
     16,
     136,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindRulesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindRulesChange bind_rules_changes[] = {
    {bind_rules_owner, 132, 0x01},    {bind_rules_owner, 64, 0x01},
    {bind_rules_owner, 132, 0x01},    {bind_rules_owner, 64, 0x0b},
    {bind_rules_owner, 132, 0x07},    {bind_rules_build, 16, 0x42},
    {bind_rules_build, 17, 0x75},     {bind_rules_build, 18, 0x69},
    {bind_rules_build, 19, 0x6c},     {bind_rules_build, 20, 0x64},
    {bind_rules_capture, 12, 0x46},   {bind_rules_capture, 13, 0x6f},
    {bind_rules_capture, 14, 0x65},   {bind_rules_kill_all, 16, 0x53},
    {bind_rules_kill_all, 17, 0x61},  {bind_rules_kill_all, 18, 0x69},
    {bind_rules_kill_all, 19, 0x6c},  {bind_rules_kill, 12, 0x53},
    {bind_rules_kill, 13, 0x68},      {bind_rules_kill, 14, 0x69},
    {bind_rules_kill, 15, 0x70},      {bind_rules_kill, 16, 0x5f},
    {bind_rules_kill, 17, 0x32},      {bind_rules_kill, 44, 0x03},
    {bind_rules_move, 50, 0x30},      {bind_rules_move, 58, 0xb0},
    {bind_rules_move, 59, 0xff},      {bind_rules_move, 62, 0x70},
    {bind_rules_pass_x, 16, 0x41},    {bind_rules_pass_x, 17, 0x69},
    {bind_rules_pass_x, 18, 0x64},    {bind_rules_pass_x, 19, 0x5f},
    {bind_rules_pass_x, 20, 0x33},    {bind_rules_pass_x, 48, 0x20},
    {bind_rules_pass_z, 48, 0x08},    {bind_rules_timer, 12, 0xe2},
    {bind_rules_timer, 13, 0xff},     {bind_rules_timer, 14, 0xff},
    {bind_rules_timer, 15, 0xff},     {bind_rules_type_down, 16, 0x53},
    {bind_rules_type_down, 17, 0x6b}, {bind_rules_type_down, 18, 0x69},
    {bind_rules_type_down, 19, 0x66}, {bind_rules_type_down, 20, 0x66},
    {bind_rules_counted, 12, 0x57},   {bind_rules_counted, 13, 0x6f},
    {bind_rules_counted, 14, 0x6c},   {bind_rules_counted, 15, 0x66},
    {bind_rules_counted, 16, 0x5f},   {bind_rules_counted, 17, 0x33},
    {bind_rules_counted, 44, 0x05},   {bind_rules_death, 12, 0x0e},
    {bind_rules_death, 13, 0x01},     {bind_rules_cross_z, 16, 0x31},
    {bind_rules_owner, 64, 0x01},     {bind_rules_owner, 132, 0x01},
    {bind_rules_move, 16, 0x53},      {bind_rules_move, 17, 0x63},
    {bind_rules_move, 18, 0x6f},      {bind_rules_move, 19, 0x75},
    {bind_rules_move, 20, 0x74},      {bind_rules_move, 21, 0x5f},
    {bind_rules_move, 22, 0x32},      {bind_rules_move, 50, 0x50},
    {bind_rules_move, 58, 0xb0},      {bind_rules_move, 62, 0x10},
    {bind_rules_move, 63, 0x01},      {bind_rules_owner, 64, 0x02},
    {bind_rules_owner, 132, 0x01},    {bind_rules_pass_x, 16, 0x53},
    {bind_rules_pass_x, 17, 0x68},    {bind_rules_pass_x, 18, 0x69},
    {bind_rules_pass_x, 19, 0x70},    {bind_rules_pass_x, 48, 0x23},
    {bind_rules_pass_z, 16, 0x53},    {bind_rules_pass_z, 17, 0x77},
    {bind_rules_pass_z, 18, 0x6f},    {bind_rules_pass_z, 19, 0x72},
    {bind_rules_pass_z, 20, 0x64},    {bind_rules_pass_z, 48, 0x23},
    {bind_rules_owner, 64, 0x10},     {bind_rules_owner, 132, 0x10},
    {bind_rules_owner, 64, 0x02},     {bind_rules_owner, 132, 0x01},
    {bind_rules_move, 16, 0x53},      {bind_rules_move, 17, 0x63},
    {bind_rules_move, 18, 0x6f},      {bind_rules_move, 19, 0x75},
    {bind_rules_move, 20, 0x74},      {bind_rules_move, 50, 0xd0},
    {bind_rules_move, 58, 0x80},      {bind_rules_move, 59, 0x01},
    {bind_rules_move, 62, 0x20},      {bind_rules_pass_x, 16, 0x53},
    {bind_rules_pass_x, 17, 0x68},    {bind_rules_pass_x, 18, 0x69},
    {bind_rules_pass_x, 19, 0x70},    {bind_rules_pass_x, 48, 0x0d},
};

enum BindRulesCalled : uint8_t { bind_rules_calls_read, bind_rules_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BindRulesCall {
    BindRulesCalled called{};
    uint8_t argument_count{};
    BindRulesRef arguments[2]{};
    BindRulesRef result{};
};

inline constexpr BindRulesCall bind_rules_calls[] = {
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_destroy, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_commander, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 32}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_destroy, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 64}},
    {bind_rules_calls_allocate, 1, {{-1, 17}}, {bind_rules_mobile, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 96}},
    {bind_rules_calls_allocate, 1, {{-1, 50}}, {bind_rules_build, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 128}},
    {bind_rules_calls_allocate, 1, {{-1, 44}}, {bind_rules_capture, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 160}},
    {bind_rules_calls_allocate, 1, {{-1, 51}}, {bind_rules_kill_all, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 192}},
    {bind_rules_calls_allocate, 1, {{-1, 48}}, {bind_rules_kill, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 224}},
    {bind_rules_calls_allocate, 1, {{-1, 64}}, {bind_rules_move, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 256}},
    {bind_rules_calls_allocate, 1, {{-1, 52}}, {bind_rules_pass_x, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 288}},
    {bind_rules_calls_allocate, 1, {{-1, 52}}, {bind_rules_pass_z, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 320}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_timer, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 352}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_commander_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 384}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 416}},
    {bind_rules_calls_allocate, 1, {{-1, 51}}, {bind_rules_type_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 448}},
    {bind_rules_calls_allocate, 1, {{-1, 48}}, {bind_rules_counted, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 480}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_death, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 512}},
    {bind_rules_calls_allocate, 1, {{-1, 20}}, {bind_rules_cross_x, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 544}},
    {bind_rules_calls_allocate, 1, {{-1, 20}}, {bind_rules_cross_z, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 224}},
    {bind_rules_calls_allocate, 1, {{-1, 64}}, {bind_rules_move, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 320}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 480}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 512}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 544}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 256}},
    {bind_rules_calls_allocate, 1, {{-1, 52}}, {bind_rules_pass_x, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 288}},
    {bind_rules_calls_allocate, 1, {{-1, 52}}, {bind_rules_pass_z, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_commander, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 352}},
    {bind_rules_calls_allocate, 1, {{-1, 12}}, {bind_rules_commander_down, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 224}},
    {bind_rules_calls_allocate, 1, {{-1, 64}}, {bind_rules_move, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {bind_rules_values, 256}},
    {bind_rules_calls_allocate, 1, {{-1, 52}}, {bind_rules_pass_x, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_read, 2, {{bind_rules_cursor, 0}, {-3, 0}}, {-1, 0}},
    {bind_rules_calls_allocate, 1, {{-1, 16}}, {bind_rules_all_down, 0}},
};
// End of reference cases rqgmzsjnjv.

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

// Reference cases, generated: set prkwrgyqsg, 3 cases. Do not edit by hand.
enum ConditionResultBuffer : int8_t { condition_result_condition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConditionResultRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConditionResultCase {
    ConditionResultRef owner{};
    uint32_t condition_satisfied{};
    uint32_t result{};
};

inline constexpr ConditionResultCase condition_result_cases[] = {
    {{condition_result_condition, 0}, 0u, 0u},
    {{condition_result_condition, 0}, 1u, 1u},
    {{condition_result_condition, 0}, 553521u, 553521u},
};
// End of reference cases prkwrgyqsg.

// Reference cases, generated: set nmsmrzpgxq, 3 cases. Do not edit by hand.
enum PlacementEventBuffer : int8_t { placement_event_condition, placement_event_slot };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacementEventRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlacementEventCase {
    PlacementEventRef owner{};
    PlacementEventRef unit{};
    uint32_t condition_satisfied{};
};

inline constexpr PlacementEventCase placement_event_cases[] = {
    {{placement_event_condition, 0}, {placement_event_slot, 0}, 0u},
    {{placement_event_condition, 0}, {placement_event_slot, 0}, 1u},
    {{placement_event_condition, 0}, {placement_event_slot, 0}, 553521u},
};
// End of reference cases nmsmrzpgxq.

// Reference cases, generated: set twmpgjmwzm, 7 cases. Do not edit by hand.
enum DestroyAllBuffer : int8_t { destroy_all_condition, destroy_all_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyAllRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyAllCase {
    DestroyAllRef self{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    uint16_t game_live{};
    DestroyAllRef match{};
    uint32_t result{};
    /// Index into destroy_all_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyAllCase destroy_all_cases[] = {
    {{destroy_all_condition, 0}, 0, 0, 0u, {destroy_all_game, 0}, 1u, 0, 1, 0, 1},
    {{destroy_all_condition, 0}, 1, 0, 1u, {destroy_all_game, 0}, 0u, 1, 0, 1, 0},
    {{destroy_all_condition, 0}, -1, 0, 65535u, {destroy_all_game, 0}, 0u, 1, 0, 1, 0},
    {{destroy_all_condition, 0}, 3, 1, 0u, {destroy_all_game, 0}, 1u, 1, 0, 1, 0},
    {{destroy_all_condition, 0}, -17, 0, 0u, {destroy_all_game, 0}, 1u, 1, 1, 1, 1},
    {{destroy_all_condition, 0}, 0, -1, 0u, {destroy_all_game, 0}, 1u, 2, 0, 2, 0},
    {{destroy_all_condition, 0}, 4, 0, 256u, {destroy_all_game, 0}, 0u, 2, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyAllChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyAllChange destroy_all_changes[] = {
    {destroy_all_condition, 8, 0x01},
    {destroy_all_condition, 8, 0x01},
};

enum DestroyAllCalled : uint8_t { destroy_all_calls_cue };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyAllCall {
    DestroyAllCalled called{};
    uint8_t argument_count{};
    DestroyAllRef arguments[4]{};
    DestroyAllRef result{};
};

inline constexpr DestroyAllCall destroy_all_calls[] = {
    {destroy_all_calls_cue, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {destroy_all_calls_cue, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases twmpgjmwzm.

// Reference cases, generated: set hgtwxsgvwv, 10 cases. Do not edit by hand.
enum CheckDeadlineBuffer : int8_t { check_deadline_condition, check_deadline_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckDeadlineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckDeadlineCase {
    CheckDeadlineRef self{};
    uint32_t condition_deadline{};
    uint32_t game_tick{};
    CheckDeadlineRef match{};
    uint32_t result{};
};

inline constexpr CheckDeadlineCase check_deadline_cases[] = {
    {{check_deadline_condition, 0}, 0u, 0u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 1u, 0u, {check_deadline_game, 0}, 0u},
    {{check_deadline_condition, 0}, 0u, 1u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 90u, 89u, {check_deadline_game, 0}, 0u},
    {{check_deadline_condition, 0}, 90u, 90u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 90u, 91u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 2147483647u, 2147483648u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 2147483648u, 2147483647u, {check_deadline_game, 0}, 0u},
    {{check_deadline_condition, 0}, 4294967295u, 4294967295u, {check_deadline_game, 0}, 1u},
    {{check_deadline_condition, 0}, 4294967295u, 0u, {check_deadline_game, 0}, 0u},
};
// End of reference cases hgtwxsgvwv.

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
    static_assert(std::size(fields) == std::size(bind_rules_cases));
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
// Reference cases, generated: set ymkmzykqpx, 6 cases. Do not edit by hand.
enum BuildWalkBuffer : int8_t { build_walk_state, build_walk_game, build_walk_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildWalkCase {
    const char* name{};
    BuildWalkRef object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint16_t state_type{};
    uint8_t state_key[2]{};
    BuildWalkRef game_first{};
    BuildWalkRef game_last{};
    uint16_t pair_first_type{};
    uint32_t pair_first_flags{};
    /// Bit pattern.
    uint32_t pair_first_build{};
    uint16_t pair_last_type{};
    uint32_t pair_last_flags{};
    /// Bit pattern.
    uint32_t pair_last_build{};
    BuildWalkRef match{};
    int32_t result{};
    /// Index into build_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildWalkCase build_walk_cases[] = {
    {"resolved",
     {build_walk_state, 0},
     0,
     0,
     0u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     394u,
     16777216u,
     0x00000000u,
     0u,
     0u,
     0x00000000u,
     {build_walk_game, 0},
     1,
     0,
     4,
     0,
     2},
    {"unmatched",
     {build_walk_state, 0},
     0,
     0,
     0u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     1u,
     16777216u,
     0x00000000u,
     2u,
     16777216u,
     0x00000000u,
     {build_walk_game, 0},
     0,
     4,
     2,
     2,
     1},
    {"known",
     {build_walk_state, 0},
     0,
     0,
     5u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     6u,
     16777216u,
     0x00000000u,
     5u,
     16777216u,
     0x00000000u,
     {build_walk_game, 0},
     1,
     6,
     2,
     3,
     1},
    {"in progress",
     {build_walk_state, 0},
     0,
     0,
     5u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     5u,
     16777216u,
     0x3f000000u,
     5u,
     0u,
     0x00000000u,
     {build_walk_game, 0},
     0,
     8,
     0,
     4,
     0},
    {"skipped",
     {build_walk_state, 0},
     0,
     0,
     5u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     5u,
     16781312u,
     0x00000000u,
     5u,
     0u,
     0x00000000u,
     {build_walk_game, 0},
     0,
     8,
     0,
     4,
     0},
    {"already met",
     {build_walk_state, 0},
     7,
     0,
     0u,
     {65u, 120u},
     {build_walk_pair, 0},
     {build_walk_pair, 312},
     0u,
     0u,
     0x00000000u,
     0u,
     0u,
     0x00000000u,
     {build_walk_game, 0},
     1,
     8,
     0,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildWalkChange build_walk_changes[] = {
    {build_walk_state, 4, 0x01},
    {build_walk_state, 8, 0x01},
    {build_walk_state, 48, 0x8a},
    {build_walk_state, 49, 0x01},
    {build_walk_state, 48, 0x8a},
    {build_walk_state, 49, 0x01},
    {build_walk_state, 4, 0x01},
    {build_walk_state, 8, 0x01},
};

enum BuildWalkCalled : uint8_t { build_walk_calls_sound, build_walk_calls_type };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildWalkCall {
    BuildWalkCalled called{};
    uint8_t argument_count{};
    BuildWalkRef arguments[4]{};
    BuildWalkRef result{};
};

inline constexpr BuildWalkCall build_walk_calls[] = {
    {build_walk_calls_type, 1, {{build_walk_state, 16}}, {-1, 394}},
    {build_walk_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {build_walk_calls_type, 1, {{build_walk_state, 16}}, {-1, 394}},
    {build_walk_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases ymkmzykqpx.
// Reference cases, generated: set yggtpjnwjj, 9 cases. Do not edit by hand.
enum CaptureBuffer : int8_t { capture_state, capture_unit, capture_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaptureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CaptureCase {
    const char* name{};
    CaptureRef object{};
    CaptureRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint8_t unit_owner{};
    CaptureRef unit_def{};
    uint8_t definition_key[2]{};
    /// Index into capture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into capture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CaptureCase capture_cases[] = {
    {"match",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {65u, 120u},
     1u,
     {capture_definition, 0},
     {97u, 88u},
     0,
     2,
     0,
     1},
    {"local",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {65u, 120u},
     0u,
     {capture_definition, 0},
     {97u, 88u},
     2,
     0,
     1,
     0},
    {"other",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {65u, 120u},
     2u,
     {capture_definition, 0},
     {97u, 88u},
     2,
     0,
     1,
     0},
    {"case limits",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {90u, 65u},
     1u,
     {capture_definition, 0},
     {122u, 97u},
     2,
     2,
     1,
     1},
    {"outside letters",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {91u, 65u},
     1u,
     {capture_definition, 0},
     {123u, 97u},
     4,
     0,
     2,
     0},
    {"below letters",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {64u, 65u},
     1u,
     {capture_definition, 0},
     {96u, 97u},
     4,
     0,
     2,
     0},
    {"mismatch",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     0,
     {65u, 120u},
     1u,
     {capture_definition, 0},
     {97u, 89u},
     4,
     0,
     2,
     0},
    {"quiet",
     {capture_state, 0},
     {capture_unit, 0},
     0,
     4,
     {65u, 120u},
     1u,
     {capture_definition, 0},
     {97u, 88u},
     4,
     1,
     2,
     0},
    {"already met",
     {capture_state, 0},
     {capture_unit, 0},
     1,
     0,
     {65u, 120u},
     1u,
     {capture_definition, 0},
     {97u, 88u},
     5,
     1,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CaptureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CaptureChange capture_changes[] = {
    {capture_state, 4, 0x01},
    {capture_state, 8, 0x01},
    {capture_state, 4, 0x01},
    {capture_state, 8, 0x01},
    {capture_state, 4, 0x01},
    {capture_state, 8, 0x01},
};

enum CaptureCalled : uint8_t { capture_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CaptureCall {
    CaptureCalled called{};
    uint8_t argument_count{};
    CaptureRef arguments[4]{};
    CaptureRef result{};
};

inline constexpr CaptureCall capture_calls[] = {
    {capture_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {capture_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {capture_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases yggtpjnwjj.
// Reference cases, generated: set ywrttjgqnq, 7 cases. Do not edit by hand.
enum EliminateBuffer : int8_t {
    eliminate_state,
    eliminate_unit,
    eliminate_definition,
    eliminate_game,
    eliminate_pair
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EliminateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EliminateCase {
    const char* name{};
    EliminateRef object{};
    EliminateRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint16_t state_type{};
    uint8_t state_count{};
    uint8_t unit_owner{};
    EliminateRef unit_def{};
    uint8_t definition_key[2]{};
    EliminateRef game_first{};
    EliminateRef game_last{};
    uint32_t pair_first_flags{};
    uint16_t pair_first_type{};
    uint32_t pair_last_flags{};
    uint16_t pair_last_type{};
    EliminateRef match{};
    /// Index into eliminate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into eliminate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EliminateCase eliminate_cases[] = {
    {"first remains",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     0,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     16777216u,
     394u,
     0u,
     0u,
     {eliminate_game, 0},
     0,
     3,
     0,
     1},
    {"last remains",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     0,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     16777216u,
     4u,
     16777216u,
     394u,
     {eliminate_game, 0},
     3,
     3,
     1,
     1},
    {"excluded",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     0,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     16781312u,
     394u,
     0u,
     394u,
     {eliminate_game, 0},
     6,
     5,
     2,
     2},
    {"quiet",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     1,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     0u,
     394u,
     0u,
     0u,
     {eliminate_game, 0},
     11,
     4,
     4,
     1},
    {"already met",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     1,
     0,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     0u,
     0u,
     0u,
     0u,
     {eliminate_game, 0},
     15,
     0,
     5,
     0},
    {"local",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     0,
     {65u, 120u},
     9u,
     4u,
     0u,
     {eliminate_definition, 0},
     {97u, 88u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     0u,
     0u,
     0u,
     0u,
     {eliminate_game, 0},
     15,
     0,
     5,
     0},
    {"mismatch",
     {eliminate_state, 0},
     {eliminate_unit, 0},
     0,
     0,
     {65u, 120u},
     9u,
     4u,
     1u,
     {eliminate_definition, 0},
     {97u, 89u},
     {eliminate_pair, 0},
     {eliminate_pair, 312},
     0u,
     0u,
     0u,
     0u,
     {eliminate_game, 0},
     15,
     0,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EliminateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EliminateChange eliminate_changes[] = {
    {eliminate_state, 48, 0x8a},
    {eliminate_state, 49, 0x01},
    {eliminate_state, 50, 0x01},
    {eliminate_state, 48, 0x8a},
    {eliminate_state, 49, 0x01},
    {eliminate_state, 50, 0x01},
    {eliminate_state, 4, 0x01},
    {eliminate_state, 8, 0x01},
    {eliminate_state, 48, 0x8a},
    {eliminate_state, 49, 0x01},
    {eliminate_state, 50, 0x00},
    {eliminate_state, 4, 0x01},
    {eliminate_state, 48, 0x8a},
    {eliminate_state, 49, 0x01},
    {eliminate_state, 50, 0x00},
};

enum EliminateCalled : uint8_t { eliminate_calls_sound, eliminate_calls_type };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EliminateCall {
    EliminateCalled called{};
    uint8_t argument_count{};
    EliminateRef arguments[4]{};
    EliminateRef result{};
};

inline constexpr EliminateCall eliminate_calls[] = {
    {eliminate_calls_type, 1, {{eliminate_state, 16}}, {-1, 394}},
    {eliminate_calls_type, 1, {{eliminate_state, 16}}, {-1, 394}},
    {eliminate_calls_type, 1, {{eliminate_state, 16}}, {-1, 394}},
    {eliminate_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {eliminate_calls_type, 1, {{eliminate_state, 16}}, {-1, 394}},
};

// End of reference cases ywrttjgqnq.
// Reference cases, generated: set nnzrsjyzyw, 8 cases. Do not edit by hand.
enum FinishedBuffer : int8_t { finished_state, finished_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FinishedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FinishedCase {
    const char* name{};
    FinishedRef object{};
    FinishedRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint16_t state_type{};
    uint16_t unit_type{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t result{};
    /// Index into finished_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into finished_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FinishedCase finished_cases[] = {
    {"done",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     13u,
     16777216u,
     0x00000000u,
     0u,
     0,
     2,
     0,
     1},
    {"unordered",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     13u,
     16777216u,
     0x7fc01100u,
     0u,
     2,
     2,
     1,
     1},
    {"unfinished",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     13u,
     16777216u,
     0x3e800000u,
     1u,
     4,
     0,
     2,
     0},
    {"not alive",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     13u,
     0u,
     0x00000000u,
     1u,
     4,
     0,
     2,
     0},
    {"excluded",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     13u,
     16781312u,
     0x00000000u,
     1u,
     4,
     0,
     2,
     0},
    {"mismatch",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     0,
     13u,
     14u,
     16777216u,
     0x00000000u,
     1u,
     4,
     0,
     2,
     0},
    {"quiet",
     {finished_state, 12},
     {finished_unit, 0},
     0,
     5,
     13u,
     13u,
     16777216u,
     0x00000000u,
     0u,
     4,
     1,
     2,
     0},
    {"met already",
     {finished_state, 12},
     {finished_unit, 0},
     4,
     0,
     13u,
     14u,
     0u,
     0x3f800000u,
     0u,
     5,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FinishedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FinishedChange finished_changes[] = {
    {finished_state, 4, 0x01},
    {finished_state, 8, 0x01},
    {finished_state, 4, 0x01},
    {finished_state, 8, 0x01},
    {finished_state, 4, 0x01},
};

enum FinishedCalled : uint8_t { finished_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FinishedCall {
    FinishedCalled called{};
    uint8_t argument_count{};
    FinishedRef arguments[4]{};
    FinishedRef result{};
};

inline constexpr FinishedCall finished_calls[] = {
    {finished_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {finished_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases nnzrsjyzyw.
// Reference cases, generated: set nkrvjymvgm, 8 cases. Do not edit by hand.
enum KillCountBuffer : int8_t { kill_count_state, kill_count_unit, kill_count_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KillCountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KillCountCase {
    const char* name{};
    KillCountRef object{};
    KillCountRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_kills{};
    uint8_t unit_owner{};
    KillCountRef unit_def{};
    uint8_t definition_key[2]{};
    /// Index into kill_count_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into kill_count_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr KillCountCase kill_count_cases[] = {
    {"one left",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     2,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     0,
     1,
     0,
     0},
    {"last",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     1,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     1,
     3,
     0,
     1},
    {"quiet",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     1,
     {65u, 120u},
     1,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     4,
     2,
     1,
     0},
    {"none left",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     0,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     6,
     0,
     1,
     0},
    {"negative",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     -2,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     6,
     0,
     1,
     0},
    {"other owner",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     1,
     0u,
     {kill_count_definition, 0},
     {97u, 88u},
     6,
     0,
     1,
     0},
    {"mismatch",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     1,
     1u,
     {kill_count_definition, 0},
     {97u, 89u},
     6,
     0,
     1,
     0},
    {"borrow",
     {kill_count_state, 0},
     {kill_count_unit, 0},
     0,
     0,
     {65u, 120u},
     256,
     1u,
     {kill_count_definition, 0},
     {97u, 88u},
     6,
     2,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KillCountChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr KillCountChange kill_count_changes[] = {
    {kill_count_state, 44, 0x01},
    {kill_count_state, 4, 0x01},
    {kill_count_state, 8, 0x01},
    {kill_count_state, 44, 0x00},
    {kill_count_state, 4, 0x01},
    {kill_count_state, 44, 0x00},
    {kill_count_state, 44, 0xff},
    {kill_count_state, 45, 0x00},
};

enum KillCountCalled : uint8_t { kill_count_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KillCountCall {
    KillCountCalled called{};
    uint8_t argument_count{};
    KillCountRef arguments[4]{};
    KillCountRef result{};
};

inline constexpr KillCountCall kill_count_calls[] = {
    {kill_count_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases nkrvjymvgm.
// Reference cases, generated: set qyqghvgnyg, 8 cases. Do not edit by hand.
enum MobileBuffer : int8_t { mobile_state, mobile_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MobileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MobileCase {
    const char* name{};
    MobileRef object{};
    MobileRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_count{};
    uint32_t unit_flags{};
    uint32_t unit_motion{};
    uint32_t result{};
    /// Index into mobile_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MobileCase mobile_cases[] = {
    {"mobile", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 16777216u, 5u, 0u, 0, 1},
    {"low bit", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 16777217u, 1u, 0u, 1, 1},
    {"dead low bit", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 1u, 1u, 1u, 2, 0},
    {"no motion", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 16777216u, 0u, 1u, 2, 0},
    {"not alive", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 0u, 5u, 1u, 2, 0},
    {"excluded", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 0u, 16781312u, 5u, 1u, 2, 0},
    {"prior count", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 2u, 16777216u, 5u, 0u, 2, 1},
    {"prior count kept", {mobile_state, 12}, {mobile_unit, 0}, 0, 0, 2u, 16777216u, 0u, 1u, 3, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MobileChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MobileChange mobile_changes[] = {
    {mobile_state, 16, 0x01},
    {mobile_state, 16, 0x01},
    {mobile_state, 16, 0x01},
};

// End of reference cases qyqghvgnyg.
// Reference cases, generated: set hhpzxqtmwp, 7 cases. Do not edit by hand.
enum MobilesBuffer : int8_t { mobiles_state, mobiles_unit, mobiles_game, mobiles_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MobilesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MobilesCase {
    const char* name{};
    MobilesRef object{};
    MobilesRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_count{};
    uint8_t unit_owner{};
    uint32_t unit_motion{};
    MobilesRef game_first{};
    MobilesRef game_last{};
    uint32_t pair_first_flags{};
    uint32_t pair_first_motion{};
    uint32_t pair_last_flags{};
    uint32_t pair_last_motion{};
    MobilesRef match{};
    /// Index into mobiles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mobiles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MobilesCase mobiles_cases[] = {
    {"one remains",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     1u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     0u,
     1u,
     16777216u,
     1u,
     {mobiles_game, 0},
     0,
     1,
     0,
     0},
    {"first alive",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     1u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     16777216u,
     1u,
     16777216u,
     0u,
     {mobiles_game, 0},
     1,
     1,
     0,
     0},
    {"none",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     1u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     0u,
     1u,
     16777216u,
     0u,
     {mobiles_game, 0},
     2,
     3,
     0,
     1},
    {"excluded",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     1u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     16781312u,
     1u,
     0u,
     1u,
     {mobiles_game, 0},
     5,
     3,
     1,
     1},
    {"celebrated",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     2,
     5u,
     1u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     0u,
     1u,
     0u,
     1u,
     {mobiles_game, 0},
     8,
     2,
     2,
     0},
    {"other owner",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     0u,
     1u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     0u,
     1u,
     0u,
     1u,
     {mobiles_game, 0},
     10,
     0,
     2,
     0},
    {"immobile",
     {mobiles_state, 0},
     {mobiles_unit, 0},
     0,
     0,
     5u,
     1u,
     0u,
     {mobiles_pair, 0},
     {mobiles_pair, 312},
     0u,
     1u,
     0u,
     1u,
     {mobiles_game, 0},
     10,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MobilesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MobilesChange mobiles_changes[] = {
    {mobiles_state, 16, 0x01},
    {mobiles_state, 16, 0x01},
    {mobiles_state, 4, 0x01},
    {mobiles_state, 8, 0x01},
    {mobiles_state, 16, 0x00},
    {mobiles_state, 4, 0x01},
    {mobiles_state, 8, 0x01},
    {mobiles_state, 16, 0x00},
    {mobiles_state, 4, 0x01},
    {mobiles_state, 16, 0x00},
};

enum MobilesCalled : uint8_t { mobiles_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MobilesCall {
    MobilesCalled called{};
    uint8_t argument_count{};
    MobilesRef arguments[4]{};
    MobilesRef result{};
};

inline constexpr MobilesCall mobiles_calls[] = {
    {mobiles_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {mobiles_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases hhpzxqtmwp.
// Reference cases, generated: set pzhvkjzymt, 12 cases. Do not edit by hand.
enum PassXBuffer : int8_t { pass_x_state, pass_x_unit, pass_x_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PassXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PassXCase {
    const char* name{};
    PassXRef object{};
    PassXRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t unit_flags{};
    PassXRef unit_def{};
    uint8_t definition_key[2]{};
    uint8_t result{};
    /// Index into pass_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pass_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PassXCase pass_x_cases[] = {
    {"match",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -7,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     0,
     2,
     0,
     1},
    {"two below",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -9,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     2,
     2,
     1,
     1},
    {"two above",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -5,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     4,
     2,
     2,
     1},
    {"three above",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -4,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     1u,
     6,
     0,
     3,
     0},
    {"three below",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -10,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     1u,
     6,
     0,
     3,
     0},
    {"wrap",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     (-2147483647 - 1),
     0,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     6,
     2,
     3,
     1},
    {"dead",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -7,
     50,
     0u,
     {pass_x_definition, 0},
     {97u, 88u},
     1u,
     8,
     0,
     4,
     0},
    {"excluded",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -7,
     50,
     16781312u,
     {pass_x_definition, 0},
     {97u, 88u},
     1u,
     8,
     0,
     4,
     0},
    {"mismatch",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     -7,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 89u},
     1u,
     8,
     0,
     4,
     0},
    {"any",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     0,
     {0u, 0u},
     -7,
     -7,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 89u},
     0u,
     8,
     2,
     4,
     1},
    {"met",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     1,
     0,
     {65u, 120u},
     -7,
     -7,
     50,
     0u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     10,
     0,
     5,
     0},
    {"quiet",
     {pass_x_state, 12},
     {pass_x_unit, 0},
     0,
     2,
     {65u, 120u},
     -7,
     -7,
     50,
     16777216u,
     {pass_x_definition, 0},
     {97u, 88u},
     0u,
     10,
     1,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PassXChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PassXChange pass_x_changes[] = {
    {pass_x_state, 4, 0x01},
    {pass_x_state, 8, 0x01},
    {pass_x_state, 4, 0x01},
    {pass_x_state, 8, 0x01},
    {pass_x_state, 4, 0x01},
    {pass_x_state, 8, 0x01},
    {pass_x_state, 4, 0x01},
    {pass_x_state, 8, 0x01},
    {pass_x_state, 4, 0x01},
    {pass_x_state, 8, 0x01},
    {pass_x_state, 4, 0x01},
};

enum PassXCalled : uint8_t { pass_x_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PassXCall {
    PassXCalled called{};
    uint8_t argument_count{};
    PassXRef arguments[4]{};
    PassXRef result{};
};

inline constexpr PassXCall pass_x_calls[] = {
    {pass_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases pzhvkjzymt.
// Reference cases, generated: set kmvmgwqmhk, 12 cases. Do not edit by hand.
enum PassZBuffer : int8_t { pass_z_state, pass_z_unit, pass_z_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PassZRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PassZCase {
    const char* name{};
    PassZRef object{};
    PassZRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint32_t unit_flags{};
    PassZRef unit_def{};
    uint8_t definition_key[2]{};
    uint8_t result{};
    /// Index into pass_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pass_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PassZCase pass_z_cases[] = {
    {"match",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -7,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     0,
     2,
     0,
     1},
    {"two below",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -9,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     2,
     2,
     1,
     1},
    {"two above",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -5,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     4,
     2,
     2,
     1},
    {"three above",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -4,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     1u,
     6,
     0,
     3,
     0},
    {"three below",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -10,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     1u,
     6,
     0,
     3,
     0},
    {"wrap",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     (-2147483647 - 1),
     40,
     0,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     6,
     2,
     3,
     1},
    {"dead",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -7,
     0u,
     {pass_z_definition, 0},
     {97u, 88u},
     1u,
     8,
     0,
     4,
     0},
    {"excluded",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -7,
     16781312u,
     {pass_z_definition, 0},
     {97u, 88u},
     1u,
     8,
     0,
     4,
     0},
    {"mismatch",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {65u, 120u},
     -7,
     40,
     -7,
     16777216u,
     {pass_z_definition, 0},
     {97u, 89u},
     1u,
     8,
     0,
     4,
     0},
    {"any",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     0,
     {0u, 0u},
     -7,
     40,
     -7,
     16777216u,
     {pass_z_definition, 0},
     {97u, 89u},
     0u,
     8,
     2,
     4,
     1},
    {"met",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     1,
     0,
     {65u, 120u},
     -7,
     40,
     -7,
     0u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     10,
     0,
     5,
     0},
    {"quiet",
     {pass_z_state, 12},
     {pass_z_unit, 0},
     0,
     2,
     {65u, 120u},
     -7,
     40,
     -7,
     16777216u,
     {pass_z_definition, 0},
     {97u, 88u},
     0u,
     10,
     1,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PassZChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PassZChange pass_z_changes[] = {
    {pass_z_state, 4, 0x01},
    {pass_z_state, 8, 0x01},
    {pass_z_state, 4, 0x01},
    {pass_z_state, 8, 0x01},
    {pass_z_state, 4, 0x01},
    {pass_z_state, 8, 0x01},
    {pass_z_state, 4, 0x01},
    {pass_z_state, 8, 0x01},
    {pass_z_state, 4, 0x01},
    {pass_z_state, 8, 0x01},
    {pass_z_state, 4, 0x01},
};

enum PassZCalled : uint8_t { pass_z_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PassZCall {
    PassZCalled called{};
    uint8_t argument_count{};
    PassZRef arguments[4]{};
    PassZRef result{};
};

inline constexpr PassZCall pass_z_calls[] = {
    {pass_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {pass_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases kmvmgwqmhk.
// Reference cases, generated: set hwxkgtvpys, 16 cases. Do not edit by hand.
enum SettledBuffer : int8_t { settled_state, settled_unit, settled_definition, settled_carrier };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SettledRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SettledCase {
    const char* name{};
    SettledRef object{};
    SettledRef subject{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    uint32_t unit_flags{};
    uint8_t unit_owner{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint32_t unit_occupy{};
    SettledRef unit_carrier{};
    SettledRef unit_def{};
    uint8_t definition_key[2]{};
    uint32_t carrier_flags{};
    /// Index into settled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SettledCase settled_cases[] = {
    {"match",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     0,
     2,
     0,
     1},
    {"any name",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {0u, 0u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 89u},
     0u,
     2,
     2,
     1,
     1},
    {"wrong name",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 89u},
     0u,
     4,
     0,
     2,
     0},
    {"dead",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     32u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     4,
     0,
     2,
     0},
    {"low bit",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777217u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     4,
     0,
     2,
     0},
    {"unrelated carrier flag",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {settled_carrier, 0},
     {settled_definition, 0},
     {97u, 88u},
     1u,
     4,
     0,
     2,
     0},
    {"low flag ready",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777249u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     4,
     2,
     2,
     1},
    {"excluded",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16781344u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     0,
     3,
     0},
    {"enemy",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     1u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     0,
     3,
     0},
    {"not ready",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777216u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     0,
     3,
     0},
    {"occupied",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     2u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     0,
     3,
     0},
    {"unfinished",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x3dcccccdu,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     0,
     3,
     0},
    {"unordered",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x7fc01011u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     6,
     2,
     3,
     1},
    {"carried",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {settled_carrier, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     8,
     0,
     4,
     0},
    {"airbase",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     0,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {settled_carrier, 0},
     {settled_definition, 0},
     {97u, 88u},
     67108864u,
     8,
     2,
     4,
     1},
    {"quiet",
     {settled_state, 12},
     {settled_unit, 0},
     0,
     2,
     {65u, 120u},
     16777248u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     {settled_definition, 0},
     {97u, 88u},
     0u,
     10,
     1,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SettledChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SettledChange settled_changes[] = {
    {settled_state, 4, 0x01},
    {settled_state, 8, 0x01},
    {settled_state, 4, 0x01},
    {settled_state, 8, 0x01},
    {settled_state, 4, 0x01},
    {settled_state, 8, 0x01},
    {settled_state, 4, 0x01},
    {settled_state, 8, 0x01},
    {settled_state, 4, 0x01},
    {settled_state, 8, 0x01},
    {settled_state, 4, 0x01},
};

enum SettledCalled : uint8_t { settled_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SettledCall {
    SettledCalled called{};
    uint8_t argument_count{};
    SettledRef arguments[4]{};
    SettledRef result{};
};

inline constexpr SettledCall settled_calls[] = {
    {settled_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {settled_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {settled_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {settled_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {settled_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases hwxkgtvpys.
// Reference cases, generated: set nvvnrnxxxn, 4 cases. Do not edit by hand.
enum WalkXBuffer : int8_t { walk_x_state, walk_x_game, walk_x_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WalkXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WalkXCase {
    const char* name{};
    WalkXRef object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    WalkXRef game_first{};
    WalkXRef game_last{};
    int16_t pair_first_x{};
    int16_t pair_first_z{};
    uint32_t pair_first_flags{};
    int16_t pair_last_x{};
    int16_t pair_last_z{};
    uint32_t pair_last_flags{};
    WalkXRef match{};
    int32_t result{};
    /// Index into walk_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WalkXCase walk_x_cases[] = {
    {"first",
     {walk_x_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_x_pair, 0},
     {walk_x_pair, 312},
     10,
     0,
     16777216u,
     0,
     0,
     0u,
     {walk_x_game, 0},
     1,
     0,
     2,
     0,
     1},
    {"last",
     {walk_x_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_x_pair, 0},
     {walk_x_pair, 312},
     5,
     0,
     16777216u,
     8,
     0,
     16777216u,
     {walk_x_game, 0},
     1,
     2,
     2,
     1,
     1},
    {"none",
     {walk_x_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_x_pair, 0},
     {walk_x_pair, 312},
     8,
     0,
     16781312u,
     10,
     0,
     0u,
     {walk_x_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"met",
     {walk_x_state, 0},
     5,
     0,
     {0u, 0u},
     10,
     {walk_x_pair, 0},
     {walk_x_pair, 312},
     10,
     0,
     16777216u,
     10,
     0,
     16777216u,
     {walk_x_game, 0},
     5,
     4,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WalkXChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WalkXChange walk_x_changes[] = {
    {walk_x_state, 4, 0x01},
    {walk_x_state, 8, 0x01},
    {walk_x_state, 4, 0x01},
    {walk_x_state, 8, 0x01},
};

enum WalkXCalled : uint8_t { walk_x_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WalkXCall {
    WalkXCalled called{};
    uint8_t argument_count{};
    WalkXRef arguments[4]{};
    WalkXRef result{};
};

inline constexpr WalkXCall walk_x_calls[] = {
    {walk_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {walk_x_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};

// End of reference cases nvvnrnxxxn.
// Reference cases, generated: set rhyshgvpsh, 4 cases. Do not edit by hand.
enum WalkZBuffer : int8_t { walk_z_state, walk_z_game, walk_z_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WalkZRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WalkZCase {
    const char* name{};
    WalkZRef object{};
    int32_t state_satisfied{};
    int32_t state_celebrated{};
    uint8_t state_key[2]{};
    int32_t state_line{};
    WalkZRef game_first{};
    WalkZRef game_last{};
    int16_t pair_first_x{};
    int16_t pair_first_z{};
    uint32_t pair_first_flags{};
    int16_t pair_last_x{};
    int16_t pair_last_z{};
    uint32_t pair_last_flags{};
    WalkZRef match{};
    int32_t result{};
    /// Index into walk_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WalkZCase walk_z_cases[] = {
    {"first",
     {walk_z_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_z_pair, 0},
     {walk_z_pair, 312},
     0,
     10,
     16777216u,
     0,
     0,
     0u,
     {walk_z_game, 0},
     1,
     0,
     2,
     0,
     1},
    {"last",
     {walk_z_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_z_pair, 0},
     {walk_z_pair, 312},
     0,
     5,
     16777216u,
     0,
     8,
     16777216u,
     {walk_z_game, 0},
     1,
     2,
     2,
     1,
     1},
    {"none",
     {walk_z_state, 0},
     0,
     0,
     {0u, 0u},
     10,
     {walk_z_pair, 0},
     {walk_z_pair, 312},
     0,
     8,
     16781312u,
     0,
     10,
     0u,
     {walk_z_game, 0},
     0,
     4,
     0,
     2,
     0},
    {"met",
     {walk_z_state, 0},
     5,
     0,
     {0u, 0u},
     10,
     {walk_z_pair, 0},
     {walk_z_pair, 312},
     0,
     10,
     16777216u,
     0,
     10,
     16777216u,
     {walk_z_game, 0},
     5,
     4,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WalkZChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WalkZChange walk_z_changes[] = {
    {walk_z_state, 4, 0x01},
    {walk_z_state, 8, 0x01},
    {walk_z_state, 4, 0x01},
    {walk_z_state, 8, 0x01},
};

enum WalkZCalled : uint8_t { walk_z_calls_sound };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WalkZCall {
    WalkZCalled called{};
    uint8_t argument_count{};
    WalkZRef arguments[4]{};
    WalkZRef result{};
};

inline constexpr WalkZCall walk_z_calls[] = {
    {walk_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {walk_z_calls_sound, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases rhyshgvpsh.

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
        if constexpr (requires { input.unit_type; })
            unit.type_index = input.unit_type;
        if constexpr (requires { input.unit_build; })
            unit.build_remaining = std::bit_cast<float>(input.unit_build);
        if constexpr (requires { input.unit_x; }) {
            unit.cell[0] = input.unit_x;
            unit.cell[1] = input.unit_z;
        }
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
    for (const auto& input : mobile_cases) {
        v::Condition state{};
        state.kind = v::Kind::kill_all_mobile_units;
        state.satisfied = input.state_satisfied;
        state.celebrated = input.state_celebrated;
        state.units_counted = input.state_count;
        const auto before = state;
        KingdomsUnit unit{};
        unit.flags = input.unit_flags;
        unit.motion = input.unit_motion;
        OA_CHECK(static_cast<uint32_t>(v::sim_note_live_mobile_unit(state, unit)) == input.result);
        check_unit_changes(input, mobile_changes, before, state);
    }
    check_units(
        mobiles_cases,
        mobiles_changes,
        mobiles_calls,
        v::Kind::kill_all_mobile_units,
        v::sim_test_kill_all_mobile_units
    );
    check_units(
        finished_cases,
        finished_changes,
        finished_calls,
        v::Kind::build_unit_type,
        v::sim_test_build_unit_type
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
        pass_x_cases,
        pass_x_changes,
        pass_x_calls,
        v::Kind::unit_type_passes_x,
        v::sim_test_unit_type_passes_x
    );
    check_units(
        pass_z_cases,
        pass_z_changes,
        pass_z_calls,
        v::Kind::unit_type_passes_z,
        v::sim_test_unit_type_passes_z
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

// Reference cases, generated: set mjgvwkwqtq, 1 case. Do not edit by hand.
enum SaveKillAllMobileUnitsBuffer : int8_t {
    save_kill_all_mobile_units_condition,
    save_kill_all_mobile_units_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveKillAllMobileUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveKillAllMobileUnitsCase {
    const char* name{};
    SaveKillAllMobileUnitsRef target{};
    SaveKillAllMobileUnitsRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_all_mobile_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveKillAllMobileUnitsCase save_kill_all_mobile_units_cases[] = {
    {"present",
     {save_kill_all_mobile_units_condition, 0},
     {save_kill_all_mobile_units_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveKillAllMobileUnitsCalled : uint8_t {
    save_kill_all_mobile_units_calls_open,
    save_kill_all_mobile_units_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveKillAllMobileUnitsCall {
    SaveKillAllMobileUnitsCalled called{};
    uint8_t argument_count{};
    SaveKillAllMobileUnitsRef arguments[3]{};
    SaveKillAllMobileUnitsRef result{};
};

inline constexpr SaveKillAllMobileUnitsCall save_kill_all_mobile_units_calls[] = {
    {save_kill_all_mobile_units_calls_open,
     2,
     {{save_kill_all_mobile_units_bank, 0}, {-3, 0}},
     {-1, 0}},
    {save_kill_all_mobile_units_calls_store,
     3,
     {{save_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_kill_all_mobile_units_calls_store,
     3,
     {{save_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases mjgvwkwqtq.

// Reference cases, generated: set hqjhsgtpsh, 2 cases. Do not edit by hand.
enum LoadKillAllMobileUnitsBuffer : int8_t {
    load_kill_all_mobile_units_condition,
    load_kill_all_mobile_units_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadKillAllMobileUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadKillAllMobileUnitsCase {
    const char* name{};
    LoadKillAllMobileUnitsRef target{};
    LoadKillAllMobileUnitsRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_all_mobile_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_all_mobile_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadKillAllMobileUnitsCase load_kill_all_mobile_units_cases[] = {
    {"present",
     {load_kill_all_mobile_units_condition, 0},
     {load_kill_all_mobile_units_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_kill_all_mobile_units_condition, 0},
     {load_kill_all_mobile_units_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadKillAllMobileUnitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadKillAllMobileUnitsChange load_kill_all_mobile_units_changes[] = {
    {load_kill_all_mobile_units_condition, 4, 0xf4},
    {load_kill_all_mobile_units_condition, 5, 0xff},
    {load_kill_all_mobile_units_condition, 6, 0xff},
    {load_kill_all_mobile_units_condition, 7, 0xff},
    {load_kill_all_mobile_units_condition, 8, 0x02},
    {load_kill_all_mobile_units_condition, 9, 0x01},
    {load_kill_all_mobile_units_condition, 4, 0x00},
    {load_kill_all_mobile_units_condition, 5, 0x00},
    {load_kill_all_mobile_units_condition, 6, 0x00},
    {load_kill_all_mobile_units_condition, 7, 0x00},
    {load_kill_all_mobile_units_condition, 8, 0x00},
    {load_kill_all_mobile_units_condition, 9, 0x00},
};

enum LoadKillAllMobileUnitsCalled : uint8_t {
    load_kill_all_mobile_units_calls_open,
    load_kill_all_mobile_units_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadKillAllMobileUnitsCall {
    LoadKillAllMobileUnitsCalled called{};
    uint8_t argument_count{};
    LoadKillAllMobileUnitsRef arguments[3]{};
    LoadKillAllMobileUnitsRef result{};
};

inline constexpr LoadKillAllMobileUnitsCall load_kill_all_mobile_units_calls[] = {
    {load_kill_all_mobile_units_calls_open,
     2,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}},
     {-1, 1}},
    {load_kill_all_mobile_units_calls_fetch,
     3,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_kill_all_mobile_units_calls_fetch,
     3,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_kill_all_mobile_units_calls_open,
     2,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}},
     {-1, 0}},
    {load_kill_all_mobile_units_calls_fetch,
     3,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_kill_all_mobile_units_calls_fetch,
     3,
     {{load_kill_all_mobile_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases hqjhsgtpsh.

// Reference cases, generated: set znkzskqjzp, 1 case. Do not edit by hand.
enum SaveKillUnitTypeBuffer : int8_t { save_kill_unit_type_condition, save_kill_unit_type_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveKillUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveKillUnitTypeCase {
    const char* name{};
    SaveKillUnitTypeRef target{};
    SaveKillUnitTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    int32_t condition_kills_left{};
    /// Index into save_kill_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveKillUnitTypeCase save_kill_unit_type_cases[] = {
    {"present",
     {save_kill_unit_type_condition, 0},
     {save_kill_unit_type_bank, 0},
     -12,
     258,
     71,
     0,
     4},
};

enum SaveKillUnitTypeCalled : uint8_t {
    save_kill_unit_type_calls_open,
    save_kill_unit_type_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveKillUnitTypeCall {
    SaveKillUnitTypeCalled called{};
    uint8_t argument_count{};
    SaveKillUnitTypeRef arguments[3]{};
    SaveKillUnitTypeRef result{};
};

inline constexpr SaveKillUnitTypeCall save_kill_unit_type_calls[] = {
    {save_kill_unit_type_calls_open, 2, {{save_kill_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_kill_unit_type_calls_store,
     3,
     {{save_kill_unit_type_bank, 0}, {-3, 0}, {-1, 71}},
     {-1, 1}},
    {save_kill_unit_type_calls_store,
     3,
     {{save_kill_unit_type_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_kill_unit_type_calls_store,
     3,
     {{save_kill_unit_type_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases znkzskqjzp.

// Reference cases, generated: set mvygtkvnyv, 2 cases. Do not edit by hand.
enum LoadKillUnitTypeBuffer : int8_t { load_kill_unit_type_condition, load_kill_unit_type_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadKillUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadKillUnitTypeCase {
    const char* name{};
    LoadKillUnitTypeRef target{};
    LoadKillUnitTypeRef account{};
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

inline constexpr LoadKillUnitTypeCase load_kill_unit_type_cases[] = {
    {"present",
     {load_kill_unit_type_condition, 0},
     {load_kill_unit_type_bank, 0},
     0,
     0,
     0,
     0,
     7,
     0,
     4},
    {"absent",
     {load_kill_unit_type_condition, 0},
     {load_kill_unit_type_bank, 0},
     -12,
     258,
     71,
     7,
     7,
     4,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadKillUnitTypeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadKillUnitTypeChange load_kill_unit_type_changes[] = {
    {load_kill_unit_type_condition, 4, 0xf4},
    {load_kill_unit_type_condition, 5, 0xff},
    {load_kill_unit_type_condition, 6, 0xff},
    {load_kill_unit_type_condition, 7, 0xff},
    {load_kill_unit_type_condition, 8, 0x02},
    {load_kill_unit_type_condition, 9, 0x01},
    {load_kill_unit_type_condition, 44, 0x47},
    {load_kill_unit_type_condition, 4, 0x00},
    {load_kill_unit_type_condition, 5, 0x00},
    {load_kill_unit_type_condition, 6, 0x00},
    {load_kill_unit_type_condition, 7, 0x00},
    {load_kill_unit_type_condition, 8, 0x00},
    {load_kill_unit_type_condition, 9, 0x00},
    {load_kill_unit_type_condition, 44, 0x00},
};

enum LoadKillUnitTypeCalled : uint8_t {
    load_kill_unit_type_calls_open,
    load_kill_unit_type_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadKillUnitTypeCall {
    LoadKillUnitTypeCalled called{};
    uint8_t argument_count{};
    LoadKillUnitTypeRef arguments[3]{};
    LoadKillUnitTypeRef result{};
};

inline constexpr LoadKillUnitTypeCall load_kill_unit_type_calls[] = {
    {load_kill_unit_type_calls_open, 2, {{load_kill_unit_type_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 71}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_kill_unit_type_calls_open, 2, {{load_kill_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_kill_unit_type_calls_fetch,
     3,
     {{load_kill_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases mvygtkvnyv.

// Reference cases, generated: set ynkpwjmxmm, 1 case. Do not edit by hand.
enum SaveCaptureUnitTypeBuffer : int8_t {
    save_capture_unit_type_condition,
    save_capture_unit_type_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveCaptureUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveCaptureUnitTypeCase {
    const char* name{};
    SaveCaptureUnitTypeRef target{};
    SaveCaptureUnitTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_capture_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveCaptureUnitTypeCase save_capture_unit_type_cases[] = {
    {"present",
     {save_capture_unit_type_condition, 0},
     {save_capture_unit_type_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveCaptureUnitTypeCalled : uint8_t {
    save_capture_unit_type_calls_open,
    save_capture_unit_type_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveCaptureUnitTypeCall {
    SaveCaptureUnitTypeCalled called{};
    uint8_t argument_count{};
    SaveCaptureUnitTypeRef arguments[3]{};
    SaveCaptureUnitTypeRef result{};
};

inline constexpr SaveCaptureUnitTypeCall save_capture_unit_type_calls[] = {
    {save_capture_unit_type_calls_open, 2, {{save_capture_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_capture_unit_type_calls_store,
     3,
     {{save_capture_unit_type_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_capture_unit_type_calls_store,
     3,
     {{save_capture_unit_type_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases ynkpwjmxmm.

// Reference cases, generated: set rvryhkwzwp, 2 cases. Do not edit by hand.
enum LoadCaptureUnitTypeBuffer : int8_t {
    load_capture_unit_type_condition,
    load_capture_unit_type_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadCaptureUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCaptureUnitTypeCase {
    const char* name{};
    LoadCaptureUnitTypeRef target{};
    LoadCaptureUnitTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_capture_unit_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_capture_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCaptureUnitTypeCase load_capture_unit_type_cases[] = {
    {"present",
     {load_capture_unit_type_condition, 0},
     {load_capture_unit_type_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_capture_unit_type_condition, 0},
     {load_capture_unit_type_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadCaptureUnitTypeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadCaptureUnitTypeChange load_capture_unit_type_changes[] = {
    {load_capture_unit_type_condition, 4, 0xf4},
    {load_capture_unit_type_condition, 5, 0xff},
    {load_capture_unit_type_condition, 6, 0xff},
    {load_capture_unit_type_condition, 7, 0xff},
    {load_capture_unit_type_condition, 8, 0x02},
    {load_capture_unit_type_condition, 9, 0x01},
    {load_capture_unit_type_condition, 4, 0x00},
    {load_capture_unit_type_condition, 5, 0x00},
    {load_capture_unit_type_condition, 6, 0x00},
    {load_capture_unit_type_condition, 7, 0x00},
    {load_capture_unit_type_condition, 8, 0x00},
    {load_capture_unit_type_condition, 9, 0x00},
};

enum LoadCaptureUnitTypeCalled : uint8_t {
    load_capture_unit_type_calls_open,
    load_capture_unit_type_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCaptureUnitTypeCall {
    LoadCaptureUnitTypeCalled called{};
    uint8_t argument_count{};
    LoadCaptureUnitTypeRef arguments[3]{};
    LoadCaptureUnitTypeRef result{};
};

inline constexpr LoadCaptureUnitTypeCall load_capture_unit_type_calls[] = {
    {load_capture_unit_type_calls_open, 2, {{load_capture_unit_type_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_capture_unit_type_calls_fetch,
     3,
     {{load_capture_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_capture_unit_type_calls_fetch,
     3,
     {{load_capture_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_capture_unit_type_calls_open, 2, {{load_capture_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_capture_unit_type_calls_fetch,
     3,
     {{load_capture_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_capture_unit_type_calls_fetch,
     3,
     {{load_capture_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases rvryhkwzwp.

// Reference cases, generated: set rpmpmhgmpy, 1 case. Do not edit by hand.
enum SaveUnitTypePassesZBuffer : int8_t {
    save_unit_type_passes_z_condition,
    save_unit_type_passes_z_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveUnitTypePassesZRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveUnitTypePassesZCase {
    const char* name{};
    SaveUnitTypePassesZRef target{};
    SaveUnitTypePassesZRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_unit_type_passes_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveUnitTypePassesZCase save_unit_type_passes_z_cases[] = {
    {"present",
     {save_unit_type_passes_z_condition, 0},
     {save_unit_type_passes_z_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveUnitTypePassesZCalled : uint8_t {
    save_unit_type_passes_z_calls_open,
    save_unit_type_passes_z_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveUnitTypePassesZCall {
    SaveUnitTypePassesZCalled called{};
    uint8_t argument_count{};
    SaveUnitTypePassesZRef arguments[3]{};
    SaveUnitTypePassesZRef result{};
};

inline constexpr SaveUnitTypePassesZCall save_unit_type_passes_z_calls[] = {
    {save_unit_type_passes_z_calls_open, 2, {{save_unit_type_passes_z_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_unit_type_passes_z_calls_store,
     3,
     {{save_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_unit_type_passes_z_calls_store,
     3,
     {{save_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases rpmpmhgmpy.

// Reference cases, generated: set grmqpwyhwp, 2 cases. Do not edit by hand.
enum LoadUnitTypePassesZBuffer : int8_t {
    load_unit_type_passes_z_condition,
    load_unit_type_passes_z_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadUnitTypePassesZRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadUnitTypePassesZCase {
    const char* name{};
    LoadUnitTypePassesZRef target{};
    LoadUnitTypePassesZRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_unit_type_passes_z_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_unit_type_passes_z_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadUnitTypePassesZCase load_unit_type_passes_z_cases[] = {
    {"present",
     {load_unit_type_passes_z_condition, 0},
     {load_unit_type_passes_z_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_unit_type_passes_z_condition, 0},
     {load_unit_type_passes_z_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadUnitTypePassesZChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadUnitTypePassesZChange load_unit_type_passes_z_changes[] = {
    {load_unit_type_passes_z_condition, 4, 0xf4},
    {load_unit_type_passes_z_condition, 5, 0xff},
    {load_unit_type_passes_z_condition, 6, 0xff},
    {load_unit_type_passes_z_condition, 7, 0xff},
    {load_unit_type_passes_z_condition, 8, 0x02},
    {load_unit_type_passes_z_condition, 9, 0x01},
    {load_unit_type_passes_z_condition, 4, 0x00},
    {load_unit_type_passes_z_condition, 5, 0x00},
    {load_unit_type_passes_z_condition, 6, 0x00},
    {load_unit_type_passes_z_condition, 7, 0x00},
    {load_unit_type_passes_z_condition, 8, 0x00},
    {load_unit_type_passes_z_condition, 9, 0x00},
};

enum LoadUnitTypePassesZCalled : uint8_t {
    load_unit_type_passes_z_calls_open,
    load_unit_type_passes_z_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadUnitTypePassesZCall {
    LoadUnitTypePassesZCalled called{};
    uint8_t argument_count{};
    LoadUnitTypePassesZRef arguments[3]{};
    LoadUnitTypePassesZRef result{};
};

inline constexpr LoadUnitTypePassesZCall load_unit_type_passes_z_calls[] = {
    {load_unit_type_passes_z_calls_open, 2, {{load_unit_type_passes_z_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_unit_type_passes_z_calls_fetch,
     3,
     {{load_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_unit_type_passes_z_calls_fetch,
     3,
     {{load_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_unit_type_passes_z_calls_open, 2, {{load_unit_type_passes_z_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_unit_type_passes_z_calls_fetch,
     3,
     {{load_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_unit_type_passes_z_calls_fetch,
     3,
     {{load_unit_type_passes_z_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases grmqpwyhwp.

// Reference cases, generated: set kpyntvjvrg, 1 case. Do not edit by hand.
enum SaveMoveUnitToRadiusBuffer : int8_t {
    save_move_unit_to_radius_condition,
    save_move_unit_to_radius_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveMoveUnitToRadiusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveMoveUnitToRadiusCase {
    const char* name{};
    SaveMoveUnitToRadiusRef target{};
    SaveMoveUnitToRadiusRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_move_unit_to_radius_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveMoveUnitToRadiusCase save_move_unit_to_radius_cases[] = {
    {"present",
     {save_move_unit_to_radius_condition, 0},
     {save_move_unit_to_radius_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveMoveUnitToRadiusCalled : uint8_t {
    save_move_unit_to_radius_calls_open,
    save_move_unit_to_radius_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveMoveUnitToRadiusCall {
    SaveMoveUnitToRadiusCalled called{};
    uint8_t argument_count{};
    SaveMoveUnitToRadiusRef arguments[3]{};
    SaveMoveUnitToRadiusRef result{};
};

inline constexpr SaveMoveUnitToRadiusCall save_move_unit_to_radius_calls[] = {
    {save_move_unit_to_radius_calls_open,
     2,
     {{save_move_unit_to_radius_bank, 0}, {-3, 0}},
     {-1, 0}},
    {save_move_unit_to_radius_calls_store,
     3,
     {{save_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_move_unit_to_radius_calls_store,
     3,
     {{save_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases kpyntvjvrg.

// Reference cases, generated: set mhqryjnxjx, 2 cases. Do not edit by hand.
enum LoadMoveUnitToRadiusBuffer : int8_t {
    load_move_unit_to_radius_condition,
    load_move_unit_to_radius_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadMoveUnitToRadiusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadMoveUnitToRadiusCase {
    const char* name{};
    LoadMoveUnitToRadiusRef target{};
    LoadMoveUnitToRadiusRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_move_unit_to_radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_move_unit_to_radius_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadMoveUnitToRadiusCase load_move_unit_to_radius_cases[] = {
    {"present",
     {load_move_unit_to_radius_condition, 0},
     {load_move_unit_to_radius_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_move_unit_to_radius_condition, 0},
     {load_move_unit_to_radius_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadMoveUnitToRadiusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadMoveUnitToRadiusChange load_move_unit_to_radius_changes[] = {
    {load_move_unit_to_radius_condition, 4, 0xf4},
    {load_move_unit_to_radius_condition, 5, 0xff},
    {load_move_unit_to_radius_condition, 6, 0xff},
    {load_move_unit_to_radius_condition, 7, 0xff},
    {load_move_unit_to_radius_condition, 8, 0x02},
    {load_move_unit_to_radius_condition, 9, 0x01},
    {load_move_unit_to_radius_condition, 4, 0x00},
    {load_move_unit_to_radius_condition, 5, 0x00},
    {load_move_unit_to_radius_condition, 6, 0x00},
    {load_move_unit_to_radius_condition, 7, 0x00},
    {load_move_unit_to_radius_condition, 8, 0x00},
    {load_move_unit_to_radius_condition, 9, 0x00},
};

enum LoadMoveUnitToRadiusCalled : uint8_t {
    load_move_unit_to_radius_calls_open,
    load_move_unit_to_radius_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadMoveUnitToRadiusCall {
    LoadMoveUnitToRadiusCalled called{};
    uint8_t argument_count{};
    LoadMoveUnitToRadiusRef arguments[3]{};
    LoadMoveUnitToRadiusRef result{};
};

inline constexpr LoadMoveUnitToRadiusCall load_move_unit_to_radius_calls[] = {
    {load_move_unit_to_radius_calls_open,
     2,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}},
     {-1, 1}},
    {load_move_unit_to_radius_calls_fetch,
     3,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_move_unit_to_radius_calls_fetch,
     3,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_move_unit_to_radius_calls_open,
     2,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}},
     {-1, 0}},
    {load_move_unit_to_radius_calls_fetch,
     3,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_move_unit_to_radius_calls_fetch,
     3,
     {{load_move_unit_to_radius_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases mhqryjnxjx.

// Reference cases, generated: set xnjpswngty, 1 case. Do not edit by hand.
enum SaveKillEnemyCommanderBuffer : int8_t {
    save_kill_enemy_commander_condition,
    save_kill_enemy_commander_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveKillEnemyCommanderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveKillEnemyCommanderCase {
    const char* name{};
    SaveKillEnemyCommanderRef target{};
    SaveKillEnemyCommanderRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_enemy_commander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveKillEnemyCommanderCase save_kill_enemy_commander_cases[] = {
    {"present",
     {save_kill_enemy_commander_condition, 0},
     {save_kill_enemy_commander_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveKillEnemyCommanderCalled : uint8_t {
    save_kill_enemy_commander_calls_open,
    save_kill_enemy_commander_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveKillEnemyCommanderCall {
    SaveKillEnemyCommanderCalled called{};
    uint8_t argument_count{};
    SaveKillEnemyCommanderRef arguments[3]{};
    SaveKillEnemyCommanderRef result{};
};

inline constexpr SaveKillEnemyCommanderCall save_kill_enemy_commander_calls[] = {
    {save_kill_enemy_commander_calls_open,
     2,
     {{save_kill_enemy_commander_bank, 0}, {-3, 0}},
     {-1, 0}},
    {save_kill_enemy_commander_calls_store,
     3,
     {{save_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_kill_enemy_commander_calls_store,
     3,
     {{save_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases xnjpswngty.

// Reference cases, generated: set rtztgsmvxj, 2 cases. Do not edit by hand.
enum LoadKillEnemyCommanderBuffer : int8_t {
    load_kill_enemy_commander_condition,
    load_kill_enemy_commander_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadKillEnemyCommanderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadKillEnemyCommanderCase {
    const char* name{};
    LoadKillEnemyCommanderRef target{};
    LoadKillEnemyCommanderRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_enemy_commander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_enemy_commander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadKillEnemyCommanderCase load_kill_enemy_commander_cases[] = {
    {"present",
     {load_kill_enemy_commander_condition, 0},
     {load_kill_enemy_commander_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_kill_enemy_commander_condition, 0},
     {load_kill_enemy_commander_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadKillEnemyCommanderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadKillEnemyCommanderChange load_kill_enemy_commander_changes[] = {
    {load_kill_enemy_commander_condition, 4, 0xf4},
    {load_kill_enemy_commander_condition, 5, 0xff},
    {load_kill_enemy_commander_condition, 6, 0xff},
    {load_kill_enemy_commander_condition, 7, 0xff},
    {load_kill_enemy_commander_condition, 8, 0x02},
    {load_kill_enemy_commander_condition, 9, 0x01},
    {load_kill_enemy_commander_condition, 4, 0x00},
    {load_kill_enemy_commander_condition, 5, 0x00},
    {load_kill_enemy_commander_condition, 6, 0x00},
    {load_kill_enemy_commander_condition, 7, 0x00},
    {load_kill_enemy_commander_condition, 8, 0x00},
    {load_kill_enemy_commander_condition, 9, 0x00},
};

enum LoadKillEnemyCommanderCalled : uint8_t {
    load_kill_enemy_commander_calls_open,
    load_kill_enemy_commander_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadKillEnemyCommanderCall {
    LoadKillEnemyCommanderCalled called{};
    uint8_t argument_count{};
    LoadKillEnemyCommanderRef arguments[3]{};
    LoadKillEnemyCommanderRef result{};
};

inline constexpr LoadKillEnemyCommanderCall load_kill_enemy_commander_calls[] = {
    {load_kill_enemy_commander_calls_open,
     2,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}},
     {-1, 1}},
    {load_kill_enemy_commander_calls_fetch,
     3,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_kill_enemy_commander_calls_fetch,
     3,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_kill_enemy_commander_calls_open,
     2,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}},
     {-1, 0}},
    {load_kill_enemy_commander_calls_fetch,
     3,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_kill_enemy_commander_calls_fetch,
     3,
     {{load_kill_enemy_commander_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases rtztgsmvxj.

// Reference cases, generated: set rprnjsqvvk, 1 case. Do not edit by hand.
enum SaveDestroyAllUnitsBuffer : int8_t {
    save_destroy_all_units_condition,
    save_destroy_all_units_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveDestroyAllUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveDestroyAllUnitsCase {
    const char* name{};
    SaveDestroyAllUnitsRef target{};
    SaveDestroyAllUnitsRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_destroy_all_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveDestroyAllUnitsCase save_destroy_all_units_cases[] = {
    {"present",
     {save_destroy_all_units_condition, 0},
     {save_destroy_all_units_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveDestroyAllUnitsCalled : uint8_t {
    save_destroy_all_units_calls_open,
    save_destroy_all_units_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveDestroyAllUnitsCall {
    SaveDestroyAllUnitsCalled called{};
    uint8_t argument_count{};
    SaveDestroyAllUnitsRef arguments[3]{};
    SaveDestroyAllUnitsRef result{};
};

inline constexpr SaveDestroyAllUnitsCall save_destroy_all_units_calls[] = {
    {save_destroy_all_units_calls_open, 2, {{save_destroy_all_units_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_destroy_all_units_calls_store,
     3,
     {{save_destroy_all_units_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_destroy_all_units_calls_store,
     3,
     {{save_destroy_all_units_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases rprnjsqvvk.

// Reference cases, generated: set zrhxskhptz, 2 cases. Do not edit by hand.
enum LoadDestroyAllUnitsBuffer : int8_t {
    load_destroy_all_units_condition,
    load_destroy_all_units_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadDestroyAllUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadDestroyAllUnitsCase {
    const char* name{};
    LoadDestroyAllUnitsRef target{};
    LoadDestroyAllUnitsRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_destroy_all_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_destroy_all_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadDestroyAllUnitsCase load_destroy_all_units_cases[] = {
    {"present",
     {load_destroy_all_units_condition, 0},
     {load_destroy_all_units_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_destroy_all_units_condition, 0},
     {load_destroy_all_units_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadDestroyAllUnitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadDestroyAllUnitsChange load_destroy_all_units_changes[] = {
    {load_destroy_all_units_condition, 4, 0xf4},
    {load_destroy_all_units_condition, 5, 0xff},
    {load_destroy_all_units_condition, 6, 0xff},
    {load_destroy_all_units_condition, 7, 0xff},
    {load_destroy_all_units_condition, 8, 0x02},
    {load_destroy_all_units_condition, 9, 0x01},
    {load_destroy_all_units_condition, 4, 0x00},
    {load_destroy_all_units_condition, 5, 0x00},
    {load_destroy_all_units_condition, 6, 0x00},
    {load_destroy_all_units_condition, 7, 0x00},
    {load_destroy_all_units_condition, 8, 0x00},
    {load_destroy_all_units_condition, 9, 0x00},
};

enum LoadDestroyAllUnitsCalled : uint8_t {
    load_destroy_all_units_calls_open,
    load_destroy_all_units_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadDestroyAllUnitsCall {
    LoadDestroyAllUnitsCalled called{};
    uint8_t argument_count{};
    LoadDestroyAllUnitsRef arguments[3]{};
    LoadDestroyAllUnitsRef result{};
};

inline constexpr LoadDestroyAllUnitsCall load_destroy_all_units_calls[] = {
    {load_destroy_all_units_calls_open, 2, {{load_destroy_all_units_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_destroy_all_units_calls_fetch,
     3,
     {{load_destroy_all_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_destroy_all_units_calls_fetch,
     3,
     {{load_destroy_all_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_destroy_all_units_calls_open, 2, {{load_destroy_all_units_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_destroy_all_units_calls_fetch,
     3,
     {{load_destroy_all_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_destroy_all_units_calls_fetch,
     3,
     {{load_destroy_all_units_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases zrhxskhptz.

// Reference cases, generated: set qtrqhnrvxp, 1 case. Do not edit by hand.
enum SaveBuildUnitTypeBuffer : int8_t { save_build_unit_type_condition, save_build_unit_type_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveBuildUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveBuildUnitTypeCase {
    const char* name{};
    SaveBuildUnitTypeRef target{};
    SaveBuildUnitTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_build_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveBuildUnitTypeCase save_build_unit_type_cases[] = {
    {"present",
     {save_build_unit_type_condition, 0},
     {save_build_unit_type_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveBuildUnitTypeCalled : uint8_t {
    save_build_unit_type_calls_open,
    save_build_unit_type_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveBuildUnitTypeCall {
    SaveBuildUnitTypeCalled called{};
    uint8_t argument_count{};
    SaveBuildUnitTypeRef arguments[3]{};
    SaveBuildUnitTypeRef result{};
};

inline constexpr SaveBuildUnitTypeCall save_build_unit_type_calls[] = {
    {save_build_unit_type_calls_open, 2, {{save_build_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_build_unit_type_calls_store,
     3,
     {{save_build_unit_type_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_build_unit_type_calls_store,
     3,
     {{save_build_unit_type_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases qtrqhnrvxp.

// Reference cases, generated: set mhxtthzypj, 2 cases. Do not edit by hand.
enum LoadBuildUnitTypeBuffer : int8_t { load_build_unit_type_condition, load_build_unit_type_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadBuildUnitTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadBuildUnitTypeCase {
    const char* name{};
    LoadBuildUnitTypeRef target{};
    LoadBuildUnitTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_build_unit_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_build_unit_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadBuildUnitTypeCase load_build_unit_type_cases[] = {
    {"present",
     {load_build_unit_type_condition, 0},
     {load_build_unit_type_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_build_unit_type_condition, 0},
     {load_build_unit_type_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadBuildUnitTypeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadBuildUnitTypeChange load_build_unit_type_changes[] = {
    {load_build_unit_type_condition, 4, 0xf4},
    {load_build_unit_type_condition, 5, 0xff},
    {load_build_unit_type_condition, 6, 0xff},
    {load_build_unit_type_condition, 7, 0xff},
    {load_build_unit_type_condition, 8, 0x02},
    {load_build_unit_type_condition, 9, 0x01},
    {load_build_unit_type_condition, 4, 0x00},
    {load_build_unit_type_condition, 5, 0x00},
    {load_build_unit_type_condition, 6, 0x00},
    {load_build_unit_type_condition, 7, 0x00},
    {load_build_unit_type_condition, 8, 0x00},
    {load_build_unit_type_condition, 9, 0x00},
};

enum LoadBuildUnitTypeCalled : uint8_t {
    load_build_unit_type_calls_open,
    load_build_unit_type_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadBuildUnitTypeCall {
    LoadBuildUnitTypeCalled called{};
    uint8_t argument_count{};
    LoadBuildUnitTypeRef arguments[3]{};
    LoadBuildUnitTypeRef result{};
};

inline constexpr LoadBuildUnitTypeCall load_build_unit_type_calls[] = {
    {load_build_unit_type_calls_open, 2, {{load_build_unit_type_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_build_unit_type_calls_fetch,
     3,
     {{load_build_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_build_unit_type_calls_fetch,
     3,
     {{load_build_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_build_unit_type_calls_open, 2, {{load_build_unit_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_build_unit_type_calls_fetch,
     3,
     {{load_build_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_build_unit_type_calls_fetch,
     3,
     {{load_build_unit_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases mhxtthzypj.

// Reference cases, generated: set rnxmmrgrqg, 1 case. Do not edit by hand.
enum SaveVictoryTimerBuffer : int8_t { save_victory_timer_condition, save_victory_timer_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveVictoryTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveVictoryTimerCase {
    const char* name{};
    SaveVictoryTimerRef target{};
    SaveVictoryTimerRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_victory_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveVictoryTimerCase save_victory_timer_cases[] = {
    {"present", {save_victory_timer_condition, 0}, {save_victory_timer_bank, 0}, -12, 258, 0, 3},
};

enum SaveVictoryTimerCalled : uint8_t {
    save_victory_timer_calls_open,
    save_victory_timer_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveVictoryTimerCall {
    SaveVictoryTimerCalled called{};
    uint8_t argument_count{};
    SaveVictoryTimerRef arguments[3]{};
    SaveVictoryTimerRef result{};
};

inline constexpr SaveVictoryTimerCall save_victory_timer_calls[] = {
    {save_victory_timer_calls_open, 2, {{save_victory_timer_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_victory_timer_calls_store,
     3,
     {{save_victory_timer_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_victory_timer_calls_store,
     3,
     {{save_victory_timer_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases rnxmmrgrqg.

// Reference cases, generated: set zpkgkxjmxg, 2 cases. Do not edit by hand.
enum LoadVictoryTimerBuffer : int8_t { load_victory_timer_condition, load_victory_timer_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadVictoryTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadVictoryTimerCase {
    const char* name{};
    LoadVictoryTimerRef target{};
    LoadVictoryTimerRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_victory_timer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_victory_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadVictoryTimerCase load_victory_timer_cases[] = {
    {"present", {load_victory_timer_condition, 0}, {load_victory_timer_bank, 0}, 0, 0, 0, 6, 0, 3},
    {"absent",
     {load_victory_timer_condition, 0},
     {load_victory_timer_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadVictoryTimerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadVictoryTimerChange load_victory_timer_changes[] = {
    {load_victory_timer_condition, 4, 0xf4},
    {load_victory_timer_condition, 5, 0xff},
    {load_victory_timer_condition, 6, 0xff},
    {load_victory_timer_condition, 7, 0xff},
    {load_victory_timer_condition, 8, 0x02},
    {load_victory_timer_condition, 9, 0x01},
    {load_victory_timer_condition, 4, 0x00},
    {load_victory_timer_condition, 5, 0x00},
    {load_victory_timer_condition, 6, 0x00},
    {load_victory_timer_condition, 7, 0x00},
    {load_victory_timer_condition, 8, 0x00},
    {load_victory_timer_condition, 9, 0x00},
};

enum LoadVictoryTimerCalled : uint8_t {
    load_victory_timer_calls_open,
    load_victory_timer_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadVictoryTimerCall {
    LoadVictoryTimerCalled called{};
    uint8_t argument_count{};
    LoadVictoryTimerRef arguments[3]{};
    LoadVictoryTimerRef result{};
};

inline constexpr LoadVictoryTimerCall load_victory_timer_calls[] = {
    {load_victory_timer_calls_open, 2, {{load_victory_timer_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_victory_timer_calls_fetch,
     3,
     {{load_victory_timer_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_victory_timer_calls_fetch,
     3,
     {{load_victory_timer_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_victory_timer_calls_open, 2, {{load_victory_timer_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_victory_timer_calls_fetch, 3, {{load_victory_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {load_victory_timer_calls_fetch, 3, {{load_victory_timer_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases zpkgkxjmxg.

// Reference cases, generated: set zysrhhyxrq, 1 case. Do not edit by hand.
enum SaveUnitTypePassesXBuffer : int8_t {
    save_unit_type_passes_x_condition,
    save_unit_type_passes_x_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveUnitTypePassesXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveUnitTypePassesXCase {
    const char* name{};
    SaveUnitTypePassesXRef target{};
    SaveUnitTypePassesXRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_unit_type_passes_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveUnitTypePassesXCase save_unit_type_passes_x_cases[] = {
    {"present",
     {save_unit_type_passes_x_condition, 0},
     {save_unit_type_passes_x_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveUnitTypePassesXCalled : uint8_t {
    save_unit_type_passes_x_calls_open,
    save_unit_type_passes_x_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveUnitTypePassesXCall {
    SaveUnitTypePassesXCalled called{};
    uint8_t argument_count{};
    SaveUnitTypePassesXRef arguments[3]{};
    SaveUnitTypePassesXRef result{};
};

inline constexpr SaveUnitTypePassesXCall save_unit_type_passes_x_calls[] = {
    {save_unit_type_passes_x_calls_open, 2, {{save_unit_type_passes_x_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_unit_type_passes_x_calls_store,
     3,
     {{save_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_unit_type_passes_x_calls_store,
     3,
     {{save_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases zysrhhyxrq.

// Reference cases, generated: set yyvqymmvks, 2 cases. Do not edit by hand.
enum LoadUnitTypePassesXBuffer : int8_t {
    load_unit_type_passes_x_condition,
    load_unit_type_passes_x_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadUnitTypePassesXRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadUnitTypePassesXCase {
    const char* name{};
    LoadUnitTypePassesXRef target{};
    LoadUnitTypePassesXRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_unit_type_passes_x_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_unit_type_passes_x_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadUnitTypePassesXCase load_unit_type_passes_x_cases[] = {
    {"present",
     {load_unit_type_passes_x_condition, 0},
     {load_unit_type_passes_x_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_unit_type_passes_x_condition, 0},
     {load_unit_type_passes_x_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadUnitTypePassesXChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadUnitTypePassesXChange load_unit_type_passes_x_changes[] = {
    {load_unit_type_passes_x_condition, 4, 0xf4},
    {load_unit_type_passes_x_condition, 5, 0xff},
    {load_unit_type_passes_x_condition, 6, 0xff},
    {load_unit_type_passes_x_condition, 7, 0xff},
    {load_unit_type_passes_x_condition, 8, 0x02},
    {load_unit_type_passes_x_condition, 9, 0x01},
    {load_unit_type_passes_x_condition, 4, 0x00},
    {load_unit_type_passes_x_condition, 5, 0x00},
    {load_unit_type_passes_x_condition, 6, 0x00},
    {load_unit_type_passes_x_condition, 7, 0x00},
    {load_unit_type_passes_x_condition, 8, 0x00},
    {load_unit_type_passes_x_condition, 9, 0x00},
};

enum LoadUnitTypePassesXCalled : uint8_t {
    load_unit_type_passes_x_calls_open,
    load_unit_type_passes_x_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadUnitTypePassesXCall {
    LoadUnitTypePassesXCalled called{};
    uint8_t argument_count{};
    LoadUnitTypePassesXRef arguments[3]{};
    LoadUnitTypePassesXRef result{};
};

inline constexpr LoadUnitTypePassesXCall load_unit_type_passes_x_calls[] = {
    {load_unit_type_passes_x_calls_open, 2, {{load_unit_type_passes_x_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_unit_type_passes_x_calls_fetch,
     3,
     {{load_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_unit_type_passes_x_calls_fetch,
     3,
     {{load_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_unit_type_passes_x_calls_open, 2, {{load_unit_type_passes_x_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_unit_type_passes_x_calls_fetch,
     3,
     {{load_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_unit_type_passes_x_calls_fetch,
     3,
     {{load_unit_type_passes_x_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases yyvqymmvks.

// Reference cases, generated: set xgrjsvphmm, 1 case. Do not edit by hand.
enum SaveKillAllOfTypeBuffer : int8_t {
    save_kill_all_of_type_condition,
    save_kill_all_of_type_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveKillAllOfTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveKillAllOfTypeCase {
    const char* name{};
    SaveKillAllOfTypeRef target{};
    SaveKillAllOfTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into save_kill_all_of_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveKillAllOfTypeCase save_kill_all_of_type_cases[] = {
    {"present",
     {save_kill_all_of_type_condition, 0},
     {save_kill_all_of_type_bank, 0},
     -12,
     258,
     0,
     3},
};

enum SaveKillAllOfTypeCalled : uint8_t {
    save_kill_all_of_type_calls_open,
    save_kill_all_of_type_calls_store
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveKillAllOfTypeCall {
    SaveKillAllOfTypeCalled called{};
    uint8_t argument_count{};
    SaveKillAllOfTypeRef arguments[3]{};
    SaveKillAllOfTypeRef result{};
};

inline constexpr SaveKillAllOfTypeCall save_kill_all_of_type_calls[] = {
    {save_kill_all_of_type_calls_open, 2, {{save_kill_all_of_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_kill_all_of_type_calls_store,
     3,
     {{save_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 4294967284}},
     {-1, 1}},
    {save_kill_all_of_type_calls_store,
     3,
     {{save_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 258}},
     {-1, 1}},
};
// End of reference cases xgrjsvphmm.

// Reference cases, generated: set vvvjnzwmjz, 2 cases. Do not edit by hand.
enum LoadKillAllOfTypeBuffer : int8_t {
    load_kill_all_of_type_condition,
    load_kill_all_of_type_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadKillAllOfTypeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadKillAllOfTypeCase {
    const char* name{};
    LoadKillAllOfTypeRef target{};
    LoadKillAllOfTypeRef account{};
    int32_t condition_satisfied{};
    int32_t condition_celebrated{};
    /// Index into load_kill_all_of_type_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_kill_all_of_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadKillAllOfTypeCase load_kill_all_of_type_cases[] = {
    {"present",
     {load_kill_all_of_type_condition, 0},
     {load_kill_all_of_type_bank, 0},
     0,
     0,
     0,
     6,
     0,
     3},
    {"absent",
     {load_kill_all_of_type_condition, 0},
     {load_kill_all_of_type_bank, 0},
     -12,
     258,
     6,
     6,
     3,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadKillAllOfTypeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadKillAllOfTypeChange load_kill_all_of_type_changes[] = {
    {load_kill_all_of_type_condition, 4, 0xf4},
    {load_kill_all_of_type_condition, 5, 0xff},
    {load_kill_all_of_type_condition, 6, 0xff},
    {load_kill_all_of_type_condition, 7, 0xff},
    {load_kill_all_of_type_condition, 8, 0x02},
    {load_kill_all_of_type_condition, 9, 0x01},
    {load_kill_all_of_type_condition, 4, 0x00},
    {load_kill_all_of_type_condition, 5, 0x00},
    {load_kill_all_of_type_condition, 6, 0x00},
    {load_kill_all_of_type_condition, 7, 0x00},
    {load_kill_all_of_type_condition, 8, 0x00},
    {load_kill_all_of_type_condition, 9, 0x00},
};

enum LoadKillAllOfTypeCalled : uint8_t {
    load_kill_all_of_type_calls_open,
    load_kill_all_of_type_calls_fetch
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadKillAllOfTypeCall {
    LoadKillAllOfTypeCalled called{};
    uint8_t argument_count{};
    LoadKillAllOfTypeRef arguments[3]{};
    LoadKillAllOfTypeRef result{};
};

inline constexpr LoadKillAllOfTypeCall load_kill_all_of_type_calls[] = {
    {load_kill_all_of_type_calls_open, 2, {{load_kill_all_of_type_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_kill_all_of_type_calls_fetch,
     3,
     {{load_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 4294967284}},
    {load_kill_all_of_type_calls_fetch,
     3,
     {{load_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 258}},
    {load_kill_all_of_type_calls_open, 2, {{load_kill_all_of_type_bank, 0}, {-3, 0}}, {-1, 0}},
    {load_kill_all_of_type_calls_fetch,
     3,
     {{load_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {load_kill_all_of_type_calls_fetch,
     3,
     {{load_kill_all_of_type_bank, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases vvvjnzwmjz.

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
    OA_CHECK(v::not_implemented_routines().empty());
    check_circle();
    check_end();
    check_clock_and_live_count();
    check_base_events();
    check_binding();
    victory_units::check_victory_units();
    account_tests::check_victory_accounts();
}
