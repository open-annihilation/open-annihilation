// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat scheduling, knowledge, profile text, computer names and squad commands.
#include "oa/kingdoms/sim/ai.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/ai_shared.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>

namespace {
using namespace oa::kingdoms;
namespace k = oa::kingdoms::sim::ai::knowledge;
namespace shared = oa::sim::ai_shared;
namespace orders = oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;

void check_full_picture() {
    oa::test::expect_not_implemented("visible enemies", [] {
        KingdomsPlayer player{};
        map::SeatSearch seat{};
        k::Knowledge data{seat, player};
        orders::SeatPicture picture{};
        data.picture = &picture;
        KingdomsUnit units[2]{};
        units[1].flags = 0x01000000;
        data.pool_units = {units, units + 1};
        data.sight.context = &player;
        data.sight.owner = [](void* ctx, const KingdomsUnit&) -> const KingdomsPlayer* {
            return static_cast<const KingdomsPlayer*>(ctx);
        };
        data.sight.visible = [](void*, const KingdomsPlayer&, const KingdomsUnit&) { return 1; };
        KingdomsUnit* storage[1]{};
        picture.primary = {storage, 0, 0};
        k::sim_bucket_live_units(data);
    });
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/ai/tests/cases/knowledge_test.txt"
};

enum StepSeatBuffer : int8_t {
    step_seat_roster,
    step_seat_player,
    step_seat_game,
    step_seat_settings,
    step_seat_options
};

struct StepSeatCase {
    oa::test::Ref self{};
    oa::test::Ref roster_player{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_live{};
    uint32_t game_marks{};
    oa::test::Ref settings_options{};
    uint8_t options_enabled{};
    oa::test::Ref match{};
    oa::test::Ref config{};
    /// Index into step_seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepSeatCalled : uint8_t {
    step_seat_calls_pump,
    step_seat_calls_retarget,
    step_seat_calls_phase
};

inline const auto& step_seat_cases = reference_file.cases<StepSeatCase, 7>("step_seat");
inline const auto& step_seat_calls = reference_file.calls<StepSeatCalled, 2, 15>("step_seat");

enum StepLiveBuffer : int8_t {
    step_live_roster,
    step_live_player,
    step_live_game,
    step_live_settings,
    step_live_options,
    step_live_limits,
    step_live_units,
    step_live_definition
};

struct StepLiveCase {
    oa::test::Ref self{};
    oa::test::Ref roster_player{};
    int32_t roster_pace{};
    oa::test::Ref roster_cursor{};
    uint32_t roster_cursor_raw{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_live{};
    oa::test::Ref player_first{};
    oa::test::Ref player_last{};
    uint32_t game_marks{};
    oa::test::Ref settings_options{};
    oa::test::Ref settings_limits{};
    uint8_t options_enabled{};
    int32_t limits_quota{};
    uint32_t units_flags{};
    oa::test::Ref units_definition{};
    oa::test::Ref units_owner{};
    oa::test::Ref match{};
    oa::test::Ref config{};
    /// Index into step_live_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_live_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepLiveCalled : uint8_t { step_live_calls_phase };

inline const auto& step_live_cases = reference_file.cases<StepLiveCase, 7>("step_live");
inline const auto& step_live_changes = reference_file.changes<16>("step_live");
inline const auto& step_live_calls = reference_file.calls<StepLiveCalled, 2, 6>("step_live");

enum ClearSquadsBuffer : int8_t { clear_squads_roster, clear_squads_player, clear_squads_units };

struct ClearSquadsCase {
    oa::test::Ref self{};
    oa::test::Ref roster_player{};
    oa::test::Ref player_first{};
    oa::test::Ref player_last{};
    uint32_t units_flags0{};
    int32_t units_squad0{};
    uint32_t units_flags1{};
    int32_t units_squad1{};
    uint32_t units_flags2{};
    int32_t units_squad2{};
    uint32_t units_flags3{};
    int32_t units_squad3{};
    uint32_t units_flags4{};
    int32_t units_squad4{};
    uint32_t units_flags5{};
    int32_t units_squad5{};
    /// Index into clear_squads_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClearSquadsCalled : uint8_t { clear_squads_calls_assign };

inline const auto& clear_squads_cases = reference_file.cases<ClearSquadsCase, 2>("clear_squads");
inline const auto& clear_squads_calls =
    reference_file.calls<ClearSquadsCalled, 2, 3>("clear_squads");

enum PumpBuffer : int8_t { pump_roster, pump_game, pump_squad, pump_ops };

struct PumpCase {
    oa::test::Ref self{};
    int32_t roster_pace{};
    oa::test::Ref roster_first{};
    oa::test::Ref roster_next{};
    oa::test::Ref roster_last{};
    uint32_t game_tick{};
    oa::test::Ref squad_ops0{};
    oa::test::Ref squad_ops1{};
    oa::test::Ref squad_ops2{};
    uint32_t squad_wake0{};
    uint32_t squad_wake1{};
    uint32_t squad_wake2{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into pump_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PumpCalled : uint8_t { pump_calls_clear, pump_calls_opening, pump_calls_run };

inline const auto& pump_cases = reference_file.cases<PumpCase, 6>("pump");
inline const auto& pump_changes = reference_file.changes<9>("pump");
inline const auto& pump_calls = reference_file.calls<PumpCalled, 1, 16>("pump");

enum DefLimitBuffer : int8_t { def_limit_game, def_limit_side, def_limit_values };

struct DefLimitCase {
    uint32_t seat{};
    uint16_t index{};
    int32_t game_size{};
    oa::test::Ref side_table{};
    int32_t values_rows[4]{};
    oa::test::Ref match{};
    oa::test::Ref slot{};
    int32_t result{};
};

inline const auto& def_limit_cases = reference_file.cases<DefLimitCase, 8>("def_limit");

enum RecountBuffer : int8_t {
    recount_side,
    recount_player,
    recount_units,
    recount_live,
    recount_done
};

struct RecountCase {
    oa::test::Ref self{};
    oa::test::Ref side_owner{};
    uint32_t side_total{};
    oa::test::Ref side_live{};
    oa::test::Ref side_live_end{};
    oa::test::Ref side_done{};
    oa::test::Ref side_done_end{};
    oa::test::Ref player_first{};
    oa::test::Ref player_last{};
    uint16_t units_type0{};
    uint32_t units_flags0{};
    uint32_t units_left0{};
    uint16_t units_type1{};
    uint32_t units_flags1{};
    uint32_t units_left1{};
    uint16_t units_type2{};
    uint32_t units_flags2{};
    uint32_t units_left2{};
    uint16_t units_type3{};
    uint32_t units_flags3{};
    uint32_t units_left3{};
    uint16_t units_type4{};
    uint32_t units_flags4{};
    uint32_t units_left4{};
    uint16_t units_type5{};
    uint32_t units_flags5{};
    uint32_t units_left5{};
    uint16_t live_rows[4]{};
    uint16_t done_rows[4]{};
    /// Index into recount_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& recount_cases = reference_file.cases<RecountCase, 4>("recount");
inline const auto& recount_changes = reference_file.changes<31>("recount");

enum PictureBuffer : int8_t {
    picture_units,
    picture_side,
    picture_game,
    picture_player,
    picture_other,
    picture_defn,
    picture_weight,
    picture_enemy,
    picture_ally,
    picture_marked,
    picture_pad
};

struct PictureCase {
    oa::test::Ref self{};
    uint32_t units_flags0{};
    oa::test::Ref units_seat0{};
    oa::test::Ref units_def0{};
    uint16_t units_type0{};
    int32_t units_point0[3]{};
    uint32_t units_left0{};
    uint8_t units_active0{};
    uint32_t units_flags1{};
    oa::test::Ref units_seat1{};
    oa::test::Ref units_def1{};
    uint16_t units_type1{};
    int32_t units_point1[3]{};
    uint32_t units_left1{};
    uint8_t units_active1{};
    uint32_t units_flags2{};
    oa::test::Ref units_seat2{};
    oa::test::Ref units_def2{};
    uint16_t units_type2{};
    int32_t units_point2[3]{};
    uint32_t units_left2{};
    uint8_t units_active2{};
    oa::test::Ref side_owner{};
    oa::test::Ref side_enemy[3]{};
    oa::test::Ref side_ally[3]{};
    oa::test::Ref side_marked[3]{};
    oa::test::Ref side_pad[3]{};
    int32_t side_centre[3]{};
    uint32_t side_builders{};
    uint32_t side_upgrade{};
    oa::test::Ref side_weight{};
    oa::test::Ref game_pool{};
    oa::test::Ref game_last{};
    uint8_t player_index{};
    uint8_t player_allied[2]{};
    uint8_t other_index{};
    uint32_t defn_traits{};
    uint32_t defn_build{};
    int8_t weight_rows[2]{};
    oa::test::Ref match{};
    /// Index into picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PictureCalled : uint8_t { picture_calls_sight };

inline const auto& picture_cases = reference_file.cases<PictureCase, 17>("picture");
inline const auto& picture_changes = reference_file.changes<247>("picture");
inline const auto& picture_calls = reference_file.calls<PictureCalled, 2, 16>("picture");

enum RefreshBuffer : int8_t { refresh_side, refresh_game };

struct RefreshCase {
    oa::test::Ref self{};
    uint32_t side_previous{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into refresh_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RefreshCalled : uint8_t {
    refresh_calls_bucket,
    refresh_calls_priority,
    refresh_calls_recount
};

inline const auto& refresh_cases = reference_file.cases<RefreshCase, 7>("refresh");
inline const auto& refresh_changes = reference_file.changes<11>("refresh");
inline const auto& refresh_calls = reference_file.calls<RefreshCalled, 1, 13>("refresh");

enum SquadCreateBuffer : int8_t { squad_create_command, squad_create_game, squad_create_option };

struct SquadCreateCase {
    const char* name{};
    oa::test::Ref console{};
    uint8_t game_seat{};
    uint8_t option_first{};
    uint8_t option_second{};
    oa::test::Ref match{};
    /// Index into squad_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadCreateCalled : uint8_t {
    squad_create_calls_token_int,
    squad_create_calls_play,
    squad_create_calls_token_text,
    squad_create_calls_mark,
    squad_create_calls_assign
};

inline const auto& squad_create_cases = reference_file.cases<SquadCreateCase, 9>("squad_create");
inline const auto& squad_create_calls =
    reference_file.calls<SquadCreateCalled, 4, 33>("squad_create");

enum SquadSelectBuffer : int8_t { squad_select_command };

struct SquadSelectCase {
    const char* name{};
    oa::test::Ref console{};
    /// Index into squad_select_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadSelectCalled : uint8_t {
    squad_select_calls_token_int,
    squad_select_calls_play,
    squad_select_calls_recall
};

inline const auto& squad_select_cases = reference_file.cases<SquadSelectCase, 6>("squad_select");
inline const auto& squad_select_calls =
    reference_file.calls<SquadSelectCalled, 4, 12>("squad_select");

enum SquadAddBuffer : int8_t { squad_add_command };

struct SquadAddCase {
    const char* name{};
    oa::test::Ref console{};
    /// Index into squad_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadAddCalled : uint8_t {
    squad_add_calls_token_int,
    squad_add_calls_play,
    squad_add_calls_recall
};

inline const auto& squad_add_cases = reference_file.cases<SquadAddCase, 6>("squad_add");
inline const auto& squad_add_calls = reference_file.calls<SquadAddCalled, 4, 12>("squad_add");

enum SquadAllocateBuffer : int8_t { squad_allocate_player };

struct SquadAllocateCase {
    const char* name{};
    oa::test::Ref seat{};
    oa::test::Ref player_squads{};
    /// Index into squad_allocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_allocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadAllocateCalled : uint8_t {
    squad_allocate_calls_allocate,
    squad_allocate_calls_initialize
};

inline const auto& squad_allocate_cases =
    reference_file.cases<SquadAllocateCase, 3>("squad_allocate");
inline const auto& squad_allocate_changes = reference_file.changes<9>("squad_allocate");
inline const auto& squad_allocate_calls =
    reference_file.calls<SquadAllocateCalled, 3, 301>("squad_allocate");

struct SquadCommandTrace {
    int32_t number{};
    char option[3]{};
    uint8_t recalled{};
    int32_t console{};
    const oa::kingdoms::KingdomsPlayer* marked{};
    uint32_t calls{};
    uint32_t number_call{};
    uint32_t option_call{};
    uint32_t mark_call{};
    uint32_t assign_call{};
    uint32_t recall_call{};
    uint32_t sound_call{};
    int32_t number_index{};
    int32_t number_default{};
    int32_t option_index{};
    int32_t mark_slot{};
    int32_t formation{};
    int32_t assigned_slot{};
    int32_t recalled_slot{};
    int32_t additive{};
    int32_t priority{};
    int32_t repeat{};
    int32_t volume{};
    std::string cue{};
};

k::SquadCommandHooks squad_command_hooks(SquadCommandTrace& trace) {
    k::SquadCommandHooks hooks{};
    hooks.context = &trace;
    hooks.token_int = [](void* context, void* console, int32_t index, int32_t fallback) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.number_call = ++t.calls;
        OA_CHECK(console == &t.console);
        t.number_index = index;
        t.number_default = fallback;
        return t.number;
    };
    hooks.token_text =
        [](void* context, void* console, int32_t index, const char* fallback) -> const char* {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.option_call = ++t.calls;
        OA_CHECK(console == &t.console);
        OA_CHECK(fallback && *fallback == '\0');
        t.option_index = index;
        return t.option;
    };
    hooks.set_formation =
        [](void* context, oa::kingdoms::KingdomsPlayer& player, int32_t slot, int32_t formation) {
            auto& t = *static_cast<SquadCommandTrace*>(context);
            t.mark_call = ++t.calls;
            t.marked = &player;
            t.mark_slot = slot;
            t.formation = formation;
        };
    hooks.assign_selection = [](void* context, int32_t slot) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.assign_call = ++t.calls;
        t.assigned_slot = slot;
    };
    hooks.recall_squad = [](void* context, int32_t slot, int32_t additive) {
        auto& t = *static_cast<SquadCommandTrace*>(context);
        t.recall_call = ++t.calls;
        t.recalled_slot = slot;
        t.additive = additive;
        return t.recalled;
    };
    hooks.play_named_sound =
        [](void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume) {
            auto& t = *static_cast<SquadCommandTrace*>(context);
            t.sound_call = ++t.calls;
            t.cue = name;
            t.priority = priority;
            t.repeat = repeat;
            t.volume = volume;
        };
    return hooks;
}

template <class Case, class Call, class Command, class Called>
void check_squad_command(
    const Case& c, const Call* calls, Command command, Called number, Called sound
) {
    using oa::kingdoms::KingdomsGame;
    auto game = std::make_unique<KingdomsGame>();
    SquadCommandTrace trace{};
    const auto* first = calls + c.first_call;
    trace.number = static_cast<int32_t>(first->result.offset);
    if constexpr (requires { c.option_first; }) {
        trace.option[0] = static_cast<char>(c.option_first);
        trace.option[1] = static_cast<char>(c.option_second);
        game->local_seat = c.game_seat;
        command(&trace.console, *game, squad_command_hooks(trace));
    } else {
        if (c.call_count > 1)
            trace.recalled = static_cast<uint8_t>(first[1].result.offset);
        command(&trace.console, squad_command_hooks(trace));
    }

    OA_CHECK(trace.calls == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = first[i];
        const auto* args = call.arguments;
        const auto position = i + 1;
        if (call.called == number) {
            OA_CHECK(trace.number_call == position);
            OA_CHECK(args[0].buffer == c.console.buffer && args[0].offset == c.console.offset);
            OA_CHECK(trace.number_index == args[1].offset);
            OA_CHECK(trace.number_default == args[2].offset);
        } else if (call.called == sound) {
            OA_CHECK(trace.sound_call == position);
            OA_CHECK(trace.cue == (requires { c.option_first; } ? "CreateSquad" : "SelectSquad"));
            OA_CHECK(trace.priority == args[1].offset);
            OA_CHECK(trace.repeat == args[2].offset);
            OA_CHECK(trace.volume == args[3].offset);
        } else if constexpr (requires { c.option_first; }) {
            if (call.called == squad_create_calls_token_text) {
                OA_CHECK(trace.option_call == position);
                OA_CHECK(args[0].buffer == c.console.buffer && args[0].offset == c.console.offset);
                OA_CHECK(trace.option_index == args[1].offset);
                OA_CHECK(args[2].buffer == -3);
                OA_CHECK(call.result.buffer == squad_create_option);
            } else if (call.called == squad_create_calls_mark) {
                OA_CHECK(trace.mark_call == position);
                OA_CHECK(args[0].buffer == c.match.buffer);
                const auto* bytes = reinterpret_cast<const unsigned char*>(game.get());
                OA_CHECK(static_cast<const void*>(trace.marked) == bytes + args[0].offset);
                OA_CHECK(trace.mark_slot == args[1].offset);
                OA_CHECK(trace.formation == args[2].offset);
            } else {
                OA_CHECK(call.called == squad_create_calls_assign);
                OA_CHECK(trace.assign_call == position);
                OA_CHECK(trace.assigned_slot == args[0].offset);
            }
        } else {
            OA_CHECK(trace.recall_call == position);
            OA_CHECK(trace.recalled_slot == args[0].offset);
            OA_CHECK(trace.additive == args[1].offset);
        }
    }
}

enum SquadLiveBuffer : int8_t { squad_live_player, squad_live_slots, squad_live_references };

struct SquadLiveCase {
    oa::test::Ref seat{};
    uint32_t player_old_table{};
    oa::test::Ref references_seat_ref{};
    oa::test::Ref references_table_ref{};
    uint32_t references_owner{};
    uint32_t references_table{};
    /// Index into squad_live_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_live_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadLiveCalled : uint8_t { squad_live_calls_allocate };

inline const auto& squad_live_cases = reference_file.cases<SquadLiveCase, 1>("squad_live");
inline const auto& squad_live_changes = reference_file.changes<592>("squad_live");
inline const auto& squad_live_calls = reference_file.calls<SquadLiveCalled, 2, 1>("squad_live");

void check_squad_allocation(const SquadAllocateCase& c) {
    using oa::kingdoms::KingdomsPlayer;
    using oa::kingdoms::sim::orders::SquadState;
    const auto& allocation = squad_allocate_calls[c.first_call];
    OA_CHECK(allocation.called == squad_allocate_calls_allocate);
    const auto base = static_cast<uint32_t>(allocation.result.offset);
    KingdomsPlayer player{};
    player.squads = static_cast<uint32_t>(c.player_squads.offset);
    auto expected = player;
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = squad_allocate_changes[c.first_change + i];
        OA_CHECK(change.buffer == squad_allocate_player);
        bytes[change.offset] = std::byte{change.value};
    }

    std::array<SquadState, 100> slots{};
    OA_CHECK(sizeof slots == static_cast<size_t>(allocation.arguments[1].offset));
    const auto seat = squad_live_cases[0].references_owner;
    k::sim_alloc_squads(player, seat, base, slots);
    OA_CHECK(std::memcmp(&expected, &player, sizeof player) == 0);
    auto cursor = c.first_call + 1;
    const auto end = c.first_call + c.call_count;
    for (size_t i = 0; i < slots.size(); ++i) {
        const auto ref = base + static_cast<uint32_t>(i * sizeof(SquadState));
        if (cursor == end || squad_allocate_calls[cursor].arguments[0].offset != ref) {
            const SquadState unused{};
            OA_CHECK(std::memcmp(&slots[i], &unused, sizeof unused) == 0);
            continue;
        }
        const auto& call = squad_allocate_calls[cursor++];
        OA_CHECK(call.called == squad_allocate_calls_initialize);
        OA_CHECK(
            call.arguments[1].buffer == squad_allocate_player && call.arguments[1].offset == 0
        );
        OA_CHECK(slots[i].seat == seat && slots[i].number == call.arguments[2].offset);
    }
    OA_CHECK(cursor == end);
}

void check_squad_records(const SquadLiveCase& c) {
    KingdomsPlayer player{};
    player.squads = c.player_old_table;
    auto expected = player;
    std::array<orders::SquadState, 100> slots{};
    std::ranges::fill(std::as_writable_bytes(std::span(slots).first<1>()), std::byte{0xa5});
    auto expected_slots = slots;
    OA_CHECK(c.call_count == 1);
    const auto& allocation = squad_live_calls[c.first_call];
    OA_CHECK(
        allocation.called == squad_live_calls_allocate &&
        allocation.result.buffer == squad_live_slots
    );
    OA_CHECK(allocation.arguments[1].offset == static_cast<int64_t>(sizeof slots));
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = squad_live_changes[c.first_change + i];
        if (change.buffer == squad_live_player)
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        else {
            OA_CHECK(change.buffer == squad_live_slots);
            std::as_writable_bytes(std::span(expected_slots))[change.offset] =
                std::byte{change.value};
        }
    }
    k::sim_alloc_squads(player, c.references_owner, c.references_table, slots);
    OA_CHECK(std::memcmp(&expected, &player, sizeof player) == 0);
    OA_CHECK(std::memcmp(expected_slots.data(), slots.data(), sizeof slots) == 0);
}

void check_commands() {
    for (const auto& c : squad_create_cases)
        check_squad_command(
            c,
            squad_create_calls,
            k::sim_command_create_squad,
            squad_create_calls_token_int,
            squad_create_calls_play
        );
    for (const auto& c : squad_select_cases)
        check_squad_command(
            c,
            squad_select_calls,
            k::sim_command_select_squad,
            squad_select_calls_token_int,
            squad_select_calls_play
        );
    for (const auto& c : squad_add_cases)
        check_squad_command(
            c,
            squad_add_calls,
            k::sim_command_add_squad,
            squad_add_calls_token_int,
            squad_add_calls_play
        );
    for (const auto& c : squad_live_cases)
        check_squad_records(c);
    for (const auto& c : squad_allocate_cases)
        check_squad_allocation(c);
}

enum LoadNamesBuffer : int8_t {
    load_names_table,
    load_names_slots,
    load_names_strings,
    load_names_pattern,
    load_names_text,
    load_names_stream
};

struct LoadNamesCase {
    const char* name{};
    oa::test::Ref owner{};
    oa::test::Ref table_start{};
    oa::test::Ref table_end{};
    oa::test::Ref table_limit{};
    oa::test::Ref table_cursor{};
    uint32_t table_slots_base{};
    oa::test::Ref slots_old{};
    uint32_t slots_initial_text{};
    uint32_t slots_length{};
    uint32_t slots_capacity{};
    uint8_t strings_data[32]{};
    uint8_t pattern_data[16]{};
    uint32_t stream_seed{};
    /// Index into load_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadNamesCalled : uint8_t {
    load_names_calls_free,
    load_names_calls_variant,
    load_names_calls_open,
    load_names_calls_section,
    load_names_calls_value,
    load_names_calls_format,
    load_names_calls_allocate,
    load_names_calls_rand_state,
    load_names_calls_release
};

using LoadNamesCall = oa::test::Call<LoadNamesCalled, 3>;

inline const auto& load_names_cases = reference_file.cases<LoadNamesCase, 44>("load_names");
inline const auto& load_names_changes = reference_file.changes<461>("load_names");
inline const auto& load_names_calls = reference_file.calls<LoadNamesCalled, 3, 398>("load_names");

namespace name_reader = oa::kingdoms::data::tdf::reader;

struct NameRead {
    const LoadNamesCase& sample;
    k::AiNameList list{};
    std::array<oa::kingdoms::KingdomsStringObject, 5> slots{};
    std::array<k::AiNameText, 5> text{};
    uint32_t seed{};
    uint32_t next{};
    uint32_t key_index{};
    std::size_t allocated{};
    bool built{};
    bool described{};
    bool closed{};
    bool released{};

    const LoadNamesCall& take(LoadNamesCalled kind) {
        OA_CHECK(next < sample.call_count);
        if (next >= sample.call_count)
            std::abort();
        const auto& entry = load_names_calls[sample.first_call + next++];
        OA_CHECK(entry.called == kind);
        return entry;
    }
};

k::AiNameHooks name_hooks(NameRead& state) {
    k::AiNameHooks hooks{};
    hooks.context = &state;
    hooks.file.context = &state;
    hooks.variant = [](void* context) -> const char* {
        auto& read = *static_cast<NameRead*>(context);
        const auto& freed = read.take(load_names_calls_free);
        OA_CHECK(freed.arguments[0].buffer == load_names_text);
        OA_CHECK(
            read.slots[0].characters == 0 && read.slots[0].length == 0 &&
            read.slots[0].capacity == 0
        );
        OA_CHECK(read.list.end == read.list.begin);
        OA_CHECK(read.take(load_names_calls_variant).result.offset == 0);
        return nullptr;
    };
    hooks.build_path = [](void* context,
                          const char* variant,
                          std::span<char> dest,
                          const char* directory,
                          const char* stem,
                          const char* extension) {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(!read.built && !variant && dest.size() == 256);
        std::snprintf(dest.data(), dest.size(), "%s\\%s.%s", directory, stem, extension);
        read.built = true;
    };
    hooks.file.open_archived = [](void* context, const char* path) -> void* {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(read.built && std::string_view(path) == "GameData\\AINames.tdf");
        const auto& open = read.take(load_names_calls_open);
        OA_CHECK(open.arguments[2].offset == 0);
        return open.result.offset ? context : nullptr;
    };
    hooks.file.file_size = [](void*, void*) -> int32_t { return 1; };
    hooks.file.seek = [](void*, void*, int32_t offset) { OA_CHECK(offset == 0); };
    hooks.file.read = [](void*, void*, void* dest, int32_t size) -> int32_t {
        std::memset(dest, 0, static_cast<std::size_t>(size));
        return size;
    };
    hooks.file.file_flag = [](void*, void*) -> int32_t { return 0; };
    hooks.file.describe =
        [](void* context, name_reader::DefinitionDocument&, void*, int32_t, int32_t, const char*) {
            static_cast<NameRead*>(context)->described = true;
        };
    hooks.file.close = [](void* context, void*) { static_cast<NameRead*>(context)->closed = true; };
    hooks.section =
        [](void* context, name_reader::DefinitionDocument&, const char* name) -> int32_t {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(read.described && read.closed);
        OA_CHECK(std::string_view(name) == "AI_NAMES");
        return static_cast<int32_t>(read.take(load_names_calls_section).result.offset);
    };
    hooks.read_text = [](void* context,
                         name_reader::DefinitionDocument&,
                         char* dest,
                         const char* key,
                         uint32_t capacity,
                         const char* fallback) -> int32_t {
        auto& read = *static_cast<NameRead*>(context);
        if (read.next < read.sample.call_count &&
            load_names_calls[read.sample.first_call + read.next].called ==
                load_names_calls_allocate) {
            const auto& block = read.take(load_names_calls_allocate);
            OA_CHECK(block.arguments[0].offset == 33);
            OA_CHECK(block.result.offset == static_cast<int64_t>(33 * read.allocated));
            OA_CHECK(read.text.at(read.allocated).text[0] != 0);
            ++read.allocated;
        }
        constexpr const char* keys[]{"Name0", "Name1", "Name2", "Name3", "Name4", "Name5", "Name6"};
        OA_CHECK(read.key_index < 7 && std::string_view(key) == keys[read.key_index]);
        ++read.key_index;
        OA_CHECK(capacity == 13 && fallback[0] == 0);
        const auto& value = read.take(load_names_calls_value).result;
        const bool found = value.buffer == load_names_strings;
        const char* text =
            found ? reinterpret_cast<const char*>(read.sample.strings_data) + value.offset
                  : fallback;
        const std::size_t count = std::min<std::size_t>(std::strlen(text), capacity - 1);
        std::memcpy(dest, text, count);
        dest[count] = 0;
        return found ? 1 : 0;
    };
    hooks.lookup = [](void* context, const char* key) -> const char* {
        auto& read = *static_cast<NameRead*>(context);
        OA_CHECK(std::string_view(key) == "AI_NAME");
        OA_CHECK(read.take(load_names_calls_format).result.buffer == load_names_pattern);
        return reinterpret_cast<const char*>(read.sample.pattern_data);
    };
    hooks.release = [](void* context, name_reader::DefinitionDocument&) {
        auto& read = *static_cast<NameRead*>(context);
        auto remaining = read.allocated;
        while (remaining > 1) {
            OA_CHECK(read.take(load_names_calls_rand_state).result.buffer == load_names_stream);
            --remaining;
        }
        read.take(load_names_calls_release);
        OA_CHECK(!read.released);
        read.released = true;
    };
    return hooks;
}

void check_names() {
    for (const auto& sample : load_names_cases) {
        NameRead actual{sample};
        actual.list.begin = sample.table_slots_base;
        actual.list.end = sample.table_slots_base + static_cast<uint32_t>(sample.table_end.offset);
        actual.list.limit =
            sample.table_slots_base + static_cast<uint32_t>(sample.table_limit.offset);
        actual.list.cursor =
            sample.table_slots_base + static_cast<uint32_t>(sample.table_cursor.offset);
        actual.slots[0].characters = sample.slots_initial_text;
        actual.slots[0].length = sample.slots_length;
        actual.slots[0].capacity = sample.slots_capacity;
        actual.seed = sample.stream_seed;
        if (std::string_view(sample.name) == "one name")
            std::memset(actual.text[0].text, 'Z', sizeof actual.text[0].text);
        auto expected = actual;
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto& change = load_names_changes[sample.first_change + i];
            switch (change.buffer) {
            case load_names_table:
                reinterpret_cast<uint8_t*>(&expected.list)[change.offset] = change.value;
                break;
            case load_names_slots:
                reinterpret_cast<uint8_t*>(&expected.slots)[change.offset] = change.value;
                break;
            case load_names_text:
                reinterpret_cast<uint8_t*>(&expected.text)[change.offset] = change.value;
                break;
            case load_names_stream:
                reinterpret_cast<uint8_t*>(&expected.seed)[change.offset - 20] = change.value;
                break;
            default:
                OA_CHECK(false);
            }
        }
        const uint32_t text_begin =
            sample.slots_initial_text - static_cast<uint32_t>(sample.slots_old.offset);
        if (std::string_view(sample.name) == "drop empty names") {
            const auto check_capacity = [&](size_t slots, size_t texts, uint32_t limit) {
                oa::test::expect_abort("AI_NAMES list full\n", [&] {
                    actual.list.limit = limit;
                    k::sim_load_ai_names(
                        actual.list,
                        {std::span(actual.slots).first(slots),
                         std::span(actual.text).first(texts),
                         text_begin},
                        actual.seed,
                        name_hooks(actual)
                    );
                });
            };
            check_capacity(4, 5, actual.list.limit);
            check_capacity(5, 4, actual.list.limit);
            check_capacity(5, 5, actual.list.end);
            check_capacity(0, 5, actual.list.limit);
        }
        k::sim_load_ai_names(
            actual.list, {actual.slots, actual.text, text_begin}, actual.seed, name_hooks(actual)
        );
        OA_CHECK(actual.next == sample.call_count && actual.released);
        OA_CHECK(actual.seed == expected.seed);
        OA_CHECK(std::memcmp(&actual.list, &expected.list, sizeof actual.list) == 0);
        OA_CHECK(std::memcmp(&actual.slots, &expected.slots, sizeof actual.slots) == 0);
        OA_CHECK(std::memcmp(&actual.text, &expected.text, sizeof actual.text) == 0);
    }
}

// clang-format off
enum ScoreBuffer : int8_t { score_def, score_weapons };

struct ScoreCase {
    const char* name{};
    oa::test::Ref def_ptr{};
    uint32_t def_traits{};
    oa::test::Ref def_w1{};
    oa::test::Ref def_w2{};
    oa::test::Ref def_w3{};
    int32_t weapons_range0{};
    uint16_t weapons_damage0{};
    int32_t weapons_range1{};
    uint16_t weapons_damage1{};
    int32_t weapons_range2{};
    uint16_t weapons_damage2{};
    int8_t result{};
};

inline const auto& score_cases = reference_file.cases<ScoreCase, 14>("score");

enum ClassificationBuffer : int8_t { classification_def, classification_weapons };

struct ClassificationCase {
    const char* name{};
    oa::test::Ref def_ptr{};
    uint32_t def_traits{};
    oa::test::Ref def_w1{};
    oa::test::Ref def_w2{};
    oa::test::Ref def_w3{};
    int32_t weapons_range0{};
    uint16_t weapons_damage0{};
    int32_t weapons_range1{};
    uint16_t weapons_damage1{};
    int32_t weapons_range2{};
    uint16_t weapons_damage2{};
    int32_t result{};
};

inline const auto& classification_cases = reference_file.cases<ClassificationCase, 14>("classification");

enum WeightsBuffer : int8_t { weights_game, weights_side, weights_mask, weights_values, weights_locks };

struct WeightsCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref bits{};
    /// Bit pattern.
    uint32_t factor{};
    uint32_t lock{};
    int32_t game_type_count{};
    oa::test::Ref side_values_ptr{};
    oa::test::Ref side_locks_ptr{};
    uint32_t mask_bits{};
    uint8_t values_entries[4]{};
    uint32_t locks_items[4]{};
    oa::test::Ref game_ptr{};
    oa::test::Ref seat_ptr{};
    /// Index into weights_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& weights_cases = reference_file.cases<WeightsCase, 6>("weights");
inline const auto& weights_changes = reference_file.changes<10>("weights");

enum LimitsBuffer : int8_t { limits_game, limits_side, limits_mask, limits_values, limits_locks };

struct LimitsCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref bits{};
    int32_t limit{};
    uint32_t lock{};
    int32_t game_type_count{};
    oa::test::Ref side_values_ptr{};
    oa::test::Ref side_locks_ptr{};
    uint32_t mask_bits{};
    int32_t values_entries[4]{};
    uint32_t locks_items[4]{};
    oa::test::Ref game_ptr{};
    oa::test::Ref seat_ptr{};
    /// Index into limits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& limits_cases = reference_file.cases<LimitsCase, 3>("limits");
inline const auto& limits_changes = reference_file.changes<12>("limits");

enum WeightTextBuffer : int8_t { weight_text_game, weight_text_side, weight_text_locks, weight_text_defs };

struct WeightTextCase {
    const char* name{};
    uint32_t seat{};
    int32_t game_type_count{};
    oa::test::Ref game_defs_ptr{};
    oa::test::Ref side_weight_locks{};
    oa::test::Ref side_limit_locks{};
    uint32_t locks_weights[6]{};
    uint32_t locks_limits[6]{};
    uint32_t defs_trait0{};
    uint32_t defs_line0{};
    uint32_t defs_trait1{};
    uint32_t defs_line1{};
    uint32_t defs_trait2{};
    uint32_t defs_line2{};
    uint32_t defs_trait3{};
    uint32_t defs_line3{};
    uint32_t defs_trait4{};
    uint32_t defs_line4{};
    uint32_t defs_trait5{};
    uint32_t defs_line5{};
    oa::test::Ref game_ptr{};
    oa::test::Ref seat_ptr{};
    /// Index into weight_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WeightTextCalled : uint8_t { weight_text_calls_plan, weight_text_calls_clear, weight_text_calls_execute };

inline const auto& weight_text_cases = reference_file.cases<WeightTextCase, 2>("weight_text");
inline const auto& weight_text_calls = reference_file.calls<WeightTextCalled, 4, 6>("weight_text");

enum LimitTextBuffer : int8_t { limit_text_game, limit_text_side, limit_text_locks, limit_text_defs };

struct LimitTextCase {
    const char* name{};
    uint32_t seat{};
    int32_t game_type_count{};
    oa::test::Ref game_defs_ptr{};
    oa::test::Ref side_weight_locks{};
    oa::test::Ref side_limit_locks{};
    uint32_t locks_weights[6]{};
    uint32_t locks_limits[6]{};
    uint32_t defs_trait0{};
    uint32_t defs_line0{};
    uint32_t defs_trait1{};
    uint32_t defs_line1{};
    uint32_t defs_trait2{};
    uint32_t defs_line2{};
    uint32_t defs_trait3{};
    uint32_t defs_line3{};
    uint32_t defs_trait4{};
    uint32_t defs_line4{};
    uint32_t defs_trait5{};
    uint32_t defs_line5{};
    oa::test::Ref game_ptr{};
    oa::test::Ref seat_ptr{};
    /// Index into limit_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LimitTextCalled : uint8_t { limit_text_calls_plan, limit_text_calls_clear, limit_text_calls_execute };

inline const auto& limit_text_cases = reference_file.cases<LimitTextCase, 2>("limit_text");
inline const auto& limit_text_calls = reference_file.calls<LimitTextCalled, 4, 6>("limit_text");

enum PriorityBuffer : int8_t { priority_game, priority_side, priority_player, priority_pool, priority_tables, priority_defs, priority_priorities, priority_scores };

struct PriorityCase {
    const char* name{};
    oa::test::Ref seat{};
    int32_t game_type_count{};
    oa::test::Ref game_defs_ptr{};
    oa::test::Ref side_player{};
    oa::test::Ref side_priorities{};
    oa::test::Ref side_priorities_end{};
    oa::test::Ref side_priorities_room{};
    oa::test::Ref side_live{};
    oa::test::Ref side_finished{};
    oa::test::Ref side_scores{};
    oa::test::Ref side_scores_end{};
    oa::test::Ref side_scores_room{};
    oa::test::Ref side_limits{};
    uint16_t player_limit{};
    oa::test::Ref player_pool{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    int16_t tables_live{};
    int16_t tables_finished{};
    int32_t tables_limit{};
    uint32_t defs_traits{};
    uint32_t defs_caps{};
    /// Bit pattern.
    uint32_t defs_cost{};
    int16_t defs_depth{};
    oa::test::Ref game_ptr{};
    uint32_t random_state{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into priority_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& priority_cases = reference_file.cases<PriorityCase, 64>("priority");
inline const auto& priority_changes = reference_file.changes<132>("priority");

enum FreshRowsBuffer : int8_t { fresh_rows_game, fresh_rows_side, fresh_rows_player, fresh_rows_pool, fresh_rows_tables, fresh_rows_defs, fresh_rows_priorities, fresh_rows_scores };

struct FreshRowsCase {
    const char* name{};
    oa::test::Ref seat{};
    int32_t game_type_count{};
    oa::test::Ref game_defs_ptr{};
    oa::test::Ref side_player{};
    oa::test::Ref side_priorities{};
    oa::test::Ref side_priorities_end{};
    oa::test::Ref side_priorities_room{};
    oa::test::Ref side_live{};
    oa::test::Ref side_finished{};
    oa::test::Ref side_scores{};
    oa::test::Ref side_scores_end{};
    oa::test::Ref side_scores_room{};
    oa::test::Ref side_limits{};
    uint16_t player_limit{};
    oa::test::Ref player_pool{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    int16_t tables_live{};
    int16_t tables_finished{};
    int32_t tables_limit{};
    uint32_t defs_traits{};
    uint32_t defs_caps{};
    /// Bit pattern.
    uint32_t defs_cost{};
    int16_t defs_depth{};
    oa::test::Ref game_ptr{};
    uint32_t random_state{};
    bool random_state_written{};
    uint32_t random_state_after{};
    /// Index into fresh_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fresh_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreshRowsCalled : uint8_t { fresh_rows_calls_reserve, fresh_rows_calls_release };

inline const auto& fresh_rows_cases = reference_file.cases<FreshRowsCase, 2>("fresh_rows");
inline const auto& fresh_rows_changes = reference_file.changes<30>("fresh_rows");
inline const auto& fresh_rows_calls = reference_file.calls<FreshRowsCalled, 1, 4>("fresh_rows");

// clang-format on

template <class Case, class Score>
void check_threat(const Case& c, Score score) {
    using oa::kingdoms::KingdomsUnitDef;
    using oa::kingdoms::KingdomsWeapon;
    KingdomsUnitDef def{};
    def.trait_flags = c.def_traits;
    def.weapon_1 = c.def_w1.buffer < 0 ? 0u : 1u;
    def.weapon_2 = c.def_w2.buffer < 0 ? 0u : 2u;
    def.weapon_3 = c.def_w3.buffer < 0 ? 0u : 3u;
    KingdomsWeapon weapons[4]{};
    weapons[1].range = c.weapons_range0;
    weapons[1].damage_default = c.weapons_damage0;
    weapons[2].range = c.weapons_range1;
    weapons[2].damage_default = c.weapons_damage1;
    weapons[3].range = c.weapons_range2;
    weapons[3].damage_default = c.weapons_damage2;
    OA_CHECK(score(def, std::span<const KingdomsWeapon>(weapons)) == c.result);
}

template <class Case, class Change>
void check_priority(
    const Case& c, const Change* changes, int8_t side, int8_t score_rows, int8_t priority_rows
) {
    using oa::kingdoms::KingdomsGame;
    using oa::kingdoms::KingdomsPlayerPool;
    using oa::kingdoms::KingdomsUnitDef;
    using oa::kingdoms::sim::map::SeatSearch;
    auto game = std::make_unique<KingdomsGame>();
    game->unit_def_count = c.game_type_count;
    auto& player = game->players[0];
    player.unit_limit = c.player_limit;
    KingdomsPlayerPool pool{};
    pool.cap = std::bit_cast<float>(c.pool_cap);
    pool.level = std::bit_cast<float>(c.pool_level);
    pool.samples[0].produced = std::bit_cast<float>(c.pool_produced);
    pool.samples[0].requested = std::bit_cast<float>(c.pool_requested);
    KingdomsUnitDef definitions[2]{};
    definitions[1].trait_flags = c.defs_traits;
    definitions[1].capability_flags = c.defs_caps;
    definitions[1].build_cost = std::bit_cast<float>(c.defs_cost);
    definitions[1].min_water_depth = c.defs_depth;
    uint16_t live[] = {0, static_cast<uint16_t>(c.tables_live)};
    uint16_t finished[] = {0, static_cast<uint16_t>(c.tables_finished)};
    uint32_t limits[] = {0, static_cast<uint32_t>(c.tables_limit)};
    SeatSearch seat{};
    seat.spare.live = c.side_scores.buffer >= 0;
    seat.spare.count = static_cast<int32_t>(c.side_scores_end.offset);
    seat.spare.room = static_cast<int32_t>(c.side_scores_room.offset);
    seat.narrow.live = 1;
    seat.narrow.count = static_cast<int32_t>(c.side_priorities_end.offset);
    seat.narrow.room = static_cast<int32_t>(c.side_priorities_room.offset);
    auto expected = seat;
    std::array<uint8_t, 4> scores{0xa5, 0xa5, 0xa5, 0xa5};
    auto priorities = scores;
    auto expected_scores = scores;
    auto expected_priorities = priorities;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == score_rows)
            expected_scores.at(change.offset) = change.value;
        else if (change.buffer == priority_rows)
            expected_priorities.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == side);
            std::as_writable_bytes(std::span(&expected, 1))[change.offset] =
                std::byte{change.value};
        }
    }
    if constexpr (std::is_same_v<Case, FreshRowsCase>) {
        // A fresh table reserves one byte per definition. The seat keeps
        // the resulting live flag, count and room instead of three references.
        OA_CHECK(c.call_count == 2);
        const auto reserve = fresh_rows_calls[c.first_call];
        const auto release = fresh_rows_calls[c.first_call + 1];
        OA_CHECK(reserve.called == fresh_rows_calls_reserve && reserve.result.buffer == score_rows);
        OA_CHECK(release.called == fresh_rows_calls_release && release.arguments[0].offset == 0);
        const auto base = expected.spare.live;
        expected.spare.live = base != 0;
        expected.spare.count -= base;
        expected.spare.room -= base;
    }
    k::Knowledge data{seat, player};
    data.pool = &pool;
    data.live = live;
    data.finished = finished;
    data.limits = limits;
    data.definitions = definitions;
    data.priorities = priorities;
    data.scores = scores;
    // All samples except the first are zero.
    int calls = 0;
    data.priority.context = &calls;
    data.priority.produced = [](void* context, const KingdomsPlayerPool& p) {
        auto& count = *static_cast<int*>(context);
        OA_CHECK(count == 0);
        ++count;
        return static_cast<double>(p.samples[0].produced) * (30.0F / 29.0F);
    };
    data.priority.requested = [](void* context, const KingdomsPlayerPool& p) {
        auto& count = *static_cast<int*>(context);
        OA_CHECK(count == 1);
        ++count;
        return static_cast<double>(p.samples[0].requested) * (30.0F / 29.0F);
    };
    uint32_t state = c.random_state;
    k::sim_write_build_priority(data, *game, state);
    OA_CHECK(calls == 2);
    if constexpr (std::is_same_v<Case, FreshRowsCase>)
        OA_CHECK(seat.spare.room == fresh_rows_calls[c.first_call].arguments[0].offset);
    OA_CHECK(state == (c.random_state_written ? c.random_state_after : c.random_state));
    OA_CHECK(scores == expected_scores);
    OA_CHECK(priorities == expected_priorities);
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
}

using sim::ai::profile::ProfileEntries;
using sim::ai::profile::ProfileLines;

template <class Case, class Change>
void check_profile_entries(const Case& c, const Change* changes, int8_t values, int8_t locks) {
    using Value = std::remove_cvref_t<decltype(c.values_entries[0])>;
    using Entries = ProfileEntries<Value>;
    auto actual_values = std::to_array(c.values_entries);
    auto actual_locks = std::to_array(c.locks_items);
    Entries entries{actual_values, actual_locks};
    auto expected_values = actual_values;
    auto expected_locks = actual_locks;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == values)
            std::as_writable_bytes(std::span(expected_values))[change.offset] =
                std::byte{change.value};
        else {
            OA_CHECK(change.buffer == locks);
            std::as_writable_bytes(std::span(expected_locks))[change.offset] =
                std::byte{change.value};
        }
    }
    const auto selected = [&](uint32_t index) { return (c.mask_bits & (1u << index)) != 0; };
    const auto count = static_cast<uint32_t>(c.game_type_count);
    if constexpr (std::is_same_v<Case, WeightsCase>)
        shared::scale_weights<Entries, Entries>(
            entries,
            count,
            c.lock != 0,
            std::bit_cast<float>(c.factor),
            selected,
            oa::base::game_math::truncate_low32
        );
    else
        shared::store_limits<Entries, Entries>(entries, count, c.lock != 0, c.limit, selected);
    OA_CHECK(actual_values == expected_values);
    OA_CHECK(actual_locks == expected_locks);
}

template <class Case, class Call, class Event>
void check_profile_lines(
    const Case& c,
    const Call* calls,
    const uint32_t* locks,
    int8_t definitions,
    Event plan,
    Event clear,
    Event execute
) {
    using oa::kingdoms::KingdomsUnitDef;
    KingdomsUnitDef units[6]{};
    ProfileLines lines{units, {locks, std::size(units)}};
    const uint32_t traits[] = {
        c.defs_trait0, c.defs_trait1, c.defs_trait2, c.defs_trait3, c.defs_trait4, c.defs_trait5
    };
    const uint32_t text[] = {
        c.defs_line0, c.defs_line1, c.defs_line2, c.defs_line3, c.defs_line4, c.defs_line5
    };
    for (size_t i = 0; i < std::size(units); ++i) {
        units[i].trait_flags = traits[i];
        std::memcpy(units[i].ai_weight, &text[i], sizeof text[i]);
    }
    bool active = false;
    uint32_t seen = 0;
    auto run = [&](const char* line, size_t length, bool& matching) {
        OA_CHECK(matching);
        if (seen + 2 >= c.call_count) {
            OA_CHECK(false);
            return;
        }
        const auto& reset = calls[c.first_call + 1 + seen];
        const auto& command = calls[c.first_call + 2 + seen];
        OA_CHECK(reset.called == clear && reset.arguments[0].buffer == -2);
        OA_CHECK(command.called == execute && command.argument_count == 4);
        OA_CHECK(command.arguments[0].buffer == definitions);
        const auto offset = static_cast<size_t>(command.arguments[0].offset);
        const auto index = offset / sizeof(KingdomsUnitDef);
        OA_CHECK(offset % sizeof(KingdomsUnitDef) == offsetof(KingdomsUnitDef, ai_weight));
        OA_CHECK(index < std::size(lines.defs) && line == lines.defs[index].ai_weight);
        OA_CHECK(length == static_cast<size_t>(command.arguments[1].offset));
        OA_CHECK(command.arguments[2].buffer == -2);
        OA_CHECK(command.arguments[3].offset == UINT32_MAX);
        seen += 2;
    };
    shared::apply_downloadable<ProfileLines, ProfileLines>(
        lines, static_cast<uint32_t>(c.game_type_count), active, run
    );
    OA_CHECK(active && calls[c.first_call].called == plan);
    OA_CHECK(seen + 1 == c.call_count);
}

void check_shared() {
    for (const auto& c : score_cases)
        check_threat(c, k::sim_score_weapon_defs);
    for (const auto& c : classification_cases)
        check_threat(c, k::sim_bump_weapon_score);
    for (const auto& c : priority_cases)
        check_priority(c, priority_changes, priority_side, priority_scores, priority_priorities);
    for (const auto& c : fresh_rows_cases)
        check_priority(
            c, fresh_rows_changes, fresh_rows_side, fresh_rows_scores, fresh_rows_priorities
        );
    for (const auto& c : weights_cases)
        check_profile_entries(c, weights_changes, weights_values, weights_locks);
    for (const auto& c : limits_cases)
        check_profile_entries(c, limits_changes, limits_values, limits_locks);
    for (const auto& c : weight_text_cases)
        check_profile_lines(
            c,
            weight_text_calls,
            c.locks_weights,
            weight_text_defs,
            weight_text_calls_plan,
            weight_text_calls_clear,
            weight_text_calls_execute
        );
    for (const auto& c : limit_text_cases)
        check_profile_lines(
            c,
            limit_text_calls,
            c.locks_limits,
            limit_text_defs,
            limit_text_calls_plan,
            limit_text_calls_clear,
            limit_text_calls_execute
        );
}

template <class T, class Change>
void patch_byte(T& value, const Change& change) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = std::byte{change.value};
}

template <class T, class Case, class Change>
T changed(T before, const Case& c, const Change* changes, int buffer) {
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& d = changes[c.first_change + i];
        if (d.buffer == buffer)
            patch_byte(before, d);
    }
    return before;
}

enum SeatAllowsBuffer : int8_t { seat_allows_game, seat_allows_picture, seat_allows_limits };

struct SeatAllowsCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t count{};
    int32_t game_definitions{};
    uint8_t game_live{};
    oa::test::Ref picture_limits{};
    int32_t limits_values[4]{};
    oa::test::Ref world{};
    oa::test::Ref seat_one{};
    int32_t result{};
};

inline const auto& seat_allows_cases = reference_file.cases<SeatAllowsCase, 16>("seat_allows");

enum BelowLimitBuffer : int8_t { below_limit_game, below_limit_picture, below_limit_limits };

struct BelowLimitCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t count{};
    int32_t game_definitions{};
    uint8_t game_live{};
    oa::test::Ref picture_limits{};
    int32_t limits_values[4]{};
    oa::test::Ref world{};
    oa::test::Ref seat_one{};
    int32_t result{};
};

inline const auto& below_limit_cases = reference_file.cases<BelowLimitCase, 10>("below_limit");

enum LiveCountBuffer : int8_t { live_count_game, live_count_picture, live_count_limits };

struct LiveCountCase {
    uint32_t seat{};
    uint32_t type{};
    int32_t game_definitions{};
    uint8_t game_live{};
    oa::test::Ref picture_limits{};
    int16_t limits_values[4]{};
    oa::test::Ref world{};
    oa::test::Ref seat_one{};
    int32_t result{};
};

inline const auto& live_count_cases = reference_file.cases<LiveCountCase, 7>("live_count");

void check_definitions() {
    KingdomsPlayer player{};
    map::SeatSearch seat{};
    k::Knowledge data{seat, player};
    auto game = std::make_unique<KingdomsGame>();
    uint16_t finished[4]{};
    uint32_t limits[4]{};
    data.finished = finished;
    data.limits = limits;
    const k::Knowledge* seats[] = {nullptr, &data};
    const auto prepare = [&](const auto& row) {
        game->unit_def_count = row.game_definitions;
        game->players[1].units_live = row.game_live;
        std::memcpy(limits, row.limits_values, sizeof limits);
    };
    uint16_t live[4]{};
    data.live = live;
    for (const auto& row : live_count_cases) {
        game->unit_def_count = row.game_definitions;
        std::memcpy(live, row.limits_values, sizeof live);
        OA_CHECK(k::sim_live_type_count(*game, *seats[row.seat], row.type) == row.result);
    }
    for (const auto& row : below_limit_cases) {
        prepare(row);
        const bool below = k::sim_below_type_limit(*game, *seats[row.seat], row.type, row.count);
        OA_CHECK(static_cast<int32_t>(below) == row.result);
    }
    for (const auto& row : seat_allows_cases) {
        prepare(row);
        OA_CHECK(
            k::sim_seat_allows_type(*game, seats, row.seat, row.type, row.count) == row.result
        );
    }
    for (const auto& c : def_limit_cases) {
        game->unit_def_count = c.game_size;
        seat.seat = static_cast<uint8_t>(c.seat);
        std::memcpy(limits, c.values_rows, sizeof limits);
        OA_CHECK(k::sim_def_side_limit(*game, data, c.index) == c.result);
    }
}

void check_counts(const RecountCase& c) {
    auto live = std::to_array(c.live_rows);
    auto done = std::to_array(c.done_rows);
    map::SeatSearch seat{};
    seat.pending = static_cast<int32_t>(c.side_total);
    const auto expected = changed(seat, c, recount_changes, recount_side);
    const auto expected_live = changed(live, c, recount_changes, recount_live);
    const auto expected_done = changed(done, c, recount_changes, recount_done);
    KingdomsUnit units[6]{};
    const auto set = [&](size_t i, uint16_t type, uint32_t flags, uint32_t left) {
        units[i].type_index = type;
        units[i].flags = flags;
        units[i].build_remaining = std::bit_cast<float>(left);
    };
    set(0, c.units_type0, c.units_flags0, c.units_left0);
    set(1, c.units_type1, c.units_flags1, c.units_left1);
    set(2, c.units_type2, c.units_flags2, c.units_left2);
    set(3, c.units_type3, c.units_flags3, c.units_left3);
    set(4, c.units_type4, c.units_flags4, c.units_left4);
    set(5, c.units_type5, c.units_flags5, c.units_left5);
    KingdomsPlayer player{};
    orders::SeatPicture picture{};
    k::Knowledge data{seat, player};
    data.owned = {units, units + static_cast<size_t>(c.player_last.offset) / sizeof *units};
    OA_CHECK(c.side_live_end.buffer == recount_live && c.side_done_end.buffer == recount_done);
    if (c.side_live_end.buffer != recount_live || c.side_done_end.buffer != recount_done)
        return;
    data.live =
        std::span(live).first(static_cast<size_t>(c.side_live_end.offset) / sizeof(uint16_t));
    data.finished =
        std::span(done).first(static_cast<size_t>(c.side_done_end.offset) / sizeof(uint16_t));
    data.picture = &picture;
    k::sim_count_live_by_def(data);
    OA_CHECK(live == expected_live && done == expected_done);
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
    OA_CHECK(picture.build_dword == expected.pending);
}

void check_picture(const PictureCase& c) {
    KingdomsPlayer player{}, other{};
    player.index = c.player_index;
    other.index = c.other_index;
    player.allied[player.index] = c.player_allied[0];
    player.block_after_allied[player.index] = c.player_allied[0];
    player.allied[other.index] = c.player_allied[1];
    player.block_after_allied[other.index] = c.player_allied[1];
    KingdomsUnitDef def{};
    def.trait_flags = c.defn_traits;
    def.build_list_b = c.defn_build;
    KingdomsUnit units[3]{};
    const auto set = [&](size_t i,
                         uint16_t type,
                         uint32_t flags,
                         uint32_t left,
                         uint8_t activity,
                         const int32_t* point,
                         oa::test::Ref owner) {
        auto& unit = units[i];
        unit.type_index = type;
        unit.flags = flags;
        unit.build_remaining = std::bit_cast<float>(left);
        unit.activity = activity;
        unit.pos_x = point[0];
        unit.pos_y = point[1];
        unit.pos_z = point[2];
        unit.seat = static_cast<uint32_t>(owner.buffer);
    };
    set(0,
        c.units_type0,
        c.units_flags0,
        c.units_left0,
        c.units_active0,
        c.units_point0,
        c.units_seat0);
    set(1,
        c.units_type1,
        c.units_flags1,
        c.units_left1,
        c.units_active1,
        c.units_point1,
        c.units_seat1);
    set(2,
        c.units_type2,
        c.units_flags2,
        c.units_left2,
        c.units_active2,
        c.units_point2,
        c.units_seat2);
    map::SeatSearch seat{};
    seat.after_narrow = static_cast<int32_t>(c.side_builders);
    seat.targeting_upgrade = static_cast<int32_t>(c.side_upgrade);
    std::memcpy(seat.bare_a, c.side_centre, sizeof seat.bare_a);
    orders::SeatPicture picture{};
    picture.second_list_flag = static_cast<int32_t>(c.side_upgrade);
    KingdomsUnit* refs[4][4]{};
    orders::NearbyUnitList* lists[] = {
        &picture.primary, &picture.third, &picture.second, &picture.yard
    };
    map::ListHead* heads[] = {&seat.opened, &seat.second, &seat.third, &seat.fourth};
    const oa::test::Ref* ranges[] = {c.side_enemy, c.side_ally, c.side_marked, c.side_pad};
    for (int i = 0; i < 4; ++i) {
        heads[i]->count = static_cast<int32_t>(ranges[i][1].offset);
        *lists[i] = {refs[i], heads[i]->count / 4, 4};
    }
    auto expected = changed(seat, c, picture_changes, picture_side);

    struct Sight {
        KingdomsPlayer* viewer{};
        KingdomsPlayer* other{};
        KingdomsUnitDef* def{};
        KingdomsUnit* units{};
        uint32_t cursor{};
        uint32_t end{};
    } trace{&player, &other, &def, units, c.first_call, c.first_call + c.call_count};

    k::Knowledge data{seat, player};
    data.picture = &picture;
    data.pool_units = {units, units + static_cast<size_t>(c.game_last.offset) / sizeof *units};
    data.weights = c.weight_rows;
    data.sight.context = &trace;
    data.sight.owner = [](void* ctx, const KingdomsUnit& u) -> const KingdomsPlayer* {
        auto& t = *static_cast<Sight*>(ctx);
        return u.seat == picture_player ? t.viewer : t.other;
    };
    data.sight.definition = [](void* ctx, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return static_cast<Sight*>(ctx)->def;
    };
    data.sight.visible = [](void* ctx, const KingdomsPlayer& seat, const KingdomsUnit& u) {
        auto& t = *static_cast<Sight*>(ctx);
        OA_CHECK(t.cursor < t.end && &seat == t.viewer);
        if (t.cursor >= t.end)
            return 0;
        const auto& call = picture_calls[t.cursor++];
        OA_CHECK(call.arguments[0].buffer == picture_player);
        OA_CHECK(call.arguments[1].buffer == picture_units);
        OA_CHECK(
            static_cast<size_t>(call.arguments[1].offset) ==
            static_cast<size_t>(&u - t.units) * sizeof u
        );
        return static_cast<int32_t>(call.result.offset);
    };
    k::sim_bucket_live_units(data);
    OA_CHECK(trace.cursor == trace.end);
    for (int i = 0; i < 4; ++i) {
        // The four list ends are byte positions in the cases and counts in the match.
        OA_CHECK(lists[i]->count == heads[i]->count);
        heads[i]->count *= 4;
        // The case's unit span starts one page into its window. Check every stored reference.
        std::array<uint32_t, 4> initial{};
        initial.fill(4096);
        const auto items = changed(initial, c, picture_changes, ranges[i][0].buffer);
        for (int j = 0; j < 4; ++j) {
            if (refs[i][j])
                initial[j] += static_cast<uint32_t>((refs[i][j] - units) * sizeof *units);
        }
        OA_CHECK(initial == items);
    }
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
    OA_CHECK(picture.stored_dword == expected.after_narrow);
    OA_CHECK(picture.second_list_flag == expected.targeting_upgrade);
    OA_CHECK(std::memcmp(&picture.anchor, expected.bare_a, sizeof picture.anchor) == 0);
}

void check_clear(const ClearSquadsCase& c) {
    KingdomsUnit units[6]{};
    const uint32_t flags[] = {
        c.units_flags0,
        c.units_flags1,
        c.units_flags2,
        c.units_flags3,
        c.units_flags4,
        c.units_flags5
    };
    const int32_t squads[] = {
        c.units_squad0,
        c.units_squad1,
        c.units_squad2,
        c.units_squad3,
        c.units_squad4,
        c.units_squad5
    };
    for (size_t i = 0; i < 6; ++i) {
        units[i].flags = flags[i];
        units[i].squad_index = static_cast<uint32_t>(squads[i]);
    }

    struct Assign {
        KingdomsUnit* units{};
        uint32_t at{};
        uint32_t end{};
    } trace{units, c.first_call, c.first_call + c.call_count};

    orders::BuildQueueHooks hooks{};
    hooks.context = &trace;
    hooks.assign_squad = [](void* ctx, KingdomsUnit& u, int32_t index) {
        auto& t = *static_cast<Assign*>(ctx);
        OA_CHECK(t.at < t.end);
        if (t.at >= t.end)
            return;
        const auto& call = clear_squads_calls[t.at++];
        OA_CHECK(call.called == clear_squads_calls_assign);
        OA_CHECK(call.arguments[0].buffer == clear_squads_units);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset) ==
            static_cast<size_t>(&u - t.units) * sizeof u
        );
        OA_CHECK(static_cast<uint32_t>(index) == call.arguments[1].offset);
        u.squad_index = static_cast<uint32_t>(index);
    };
    k::sim_clear_flagged_squads(
        {units, units + static_cast<size_t>(c.player_last.offset) / sizeof *units}, hooks
    );
    OA_CHECK(trace.at == trace.end);
}

void check_pump(const PumpCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = c.game_tick;
    orders::BuildSquadTable roster{};
    roster.order_countdown = static_cast<uint32_t>(c.roster_pace);
    roster.squads[0] = 1;
    roster.squads[1] = 2;
    roster.squads[98] = 3;
    auto expected = changed(roster, c, pump_changes, pump_roster);
    KingdomsUnit flagged{};
    flagged.flags = 0x01001000;

    struct Trace {
        orders::BuildSquadTable* roster{};
        KingdomsUnit* member{};
        orders::BuildSquad squads[3]{};
        uint32_t at{};
        uint32_t end{};

        void opening() {
            if (at < end && pump_calls[at].called == pump_calls_opening) {
                OA_CHECK(roster->opening_done == 1);
                ++at;
            } else {
                OA_CHECK(roster->opening_done == 0);
            }
        }
    } trace{};

    trace.roster = &roster;
    trace.member = &flagged;
    trace.at = c.first_call;
    trace.end = c.first_call + c.call_count;
    trace.squads[0].wake_tick = c.squad_wake0;
    trace.squads[1].wake_tick = c.squad_wake1;
    trace.squads[2].wake_tick = c.squad_wake2;
    k::SeatHooks hooks{};
    hooks.context = &trace;
    hooks.orders.context = &trace;
    hooks.orders.sites.links.context = &trace;
    hooks.orders.sites.links.squad_at = [](void* ctx, oa_ref32 ref) {
        return &static_cast<Trace*>(ctx)->squads[ref - 1];
    };
    hooks.orders.assign_squad = [](void* ctx, KingdomsUnit& u, int32_t index) {
        auto& t = *static_cast<Trace*>(ctx);
        OA_CHECK(t.at < t.end && pump_calls[t.at].called == pump_calls_clear);
        OA_CHECK(index == -1 && t.roster->opening_done == 0);
        ++t.at;
        u.squad_index = static_cast<uint32_t>(index);
    };
    hooks.run_squad = [](void* ctx, orders::BuildSquad& squad) {
        auto& t = *static_cast<Trace*>(ctx);
        if (t.at < t.end && pump_calls[t.at].called == pump_calls_opening)
            t.opening();
        OA_CHECK(t.at < t.end);
        if (t.at >= t.end)
            return;
        const auto& call = pump_calls[t.at++];
        // A squad can claim a member again before the next due squad runs.
        t.member->squad_index = 1;
        OA_CHECK(call.called == pump_calls_run && call.arguments[0].buffer == pump_squad);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset) ==
            static_cast<size_t>(&squad - t.squads) * sizeof squad
        );
    };
    uint32_t seed = c.seed;
    k::sim_pump_ai_callbacks(roster, *game, {&flagged, &flagged}, seed, hooks);
    if (trace.at < trace.end)
        trace.opening();
    OA_CHECK(trace.at == trace.end);
    OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(
        roster.order_countdown == expected.order_countdown &&
        roster.after_countdown == expected.after_countdown
    );
}

void check_step(const StepSeatCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    auto& player = game->players[0];
    player.occupied = c.player_occupied;
    player.status = c.player_status;
    player.units_live = c.player_live;
    game->phase_timer.phase_marks = c.game_marks;
    game->phase_timer.sampling = 1;
    orders::BuildSquadTable roster{};
    roster.cursor = 1;
    roster.seat = 1;
    roster.order_countdown = 5;
    roster.squads[1] = 1;

    struct Step {
        KingdomsPlayer* player{};
        KingdomsPlayer enemy{};
        KingdomsUnit units[3]{};
        KingdomsUnitDef def{};
        KingdomsWeapon weapon{};
        orders::BuildSquad sleeping{};
        uint32_t allowed{};
        uint32_t probes{};
        uint32_t cycles{};
    } trace{};

    trace.player = &player;
    trace.sleeping.wake_tick = 1;
    trace.enemy.index = 1;
    trace.units[1].flags = 0x09080000;
    trace.units[1].weapons[0].flags = 4;
    trace.weapon.flags = 0x20000;
    trace.units[2].flags = 0x01000001;
    k::SeatHooks hooks{};
    hooks.enabled = c.options_enabled;
    hooks.clock.context = &trace;
    hooks.clock.read_cycles = [](void* ctx) -> uint64_t {
        return ++static_cast<Step*>(ctx)->cycles;
    };
    auto& orders = hooks.orders;
    orders.context = &trace;
    auto& links = orders.sites.links;
    links.context = &trace;
    links.seat_at = [](void* ctx, oa_ref32) { return static_cast<Step*>(ctx)->player; };
    links.squad_at = [](void* ctx, oa_ref32) {
        auto& t = *static_cast<Step*>(ctx);
        ++t.probes;
        return &t.sleeping;
    };
    links.unit_at = [](void* ctx, oa_ref32) { return static_cast<Step*>(ctx)->units; };
    orders.unit_definition = [](void* ctx, const KingdomsUnit&) -> const KingdomsUnitDef* {
        return &static_cast<Step*>(ctx)->def;
    };
    orders.slot_weapon = [](void* ctx, const KingdomsUnit&, int32_t slot) -> const KingdomsWeapon* {
        return slot == 0 ? &static_cast<Step*>(ctx)->weapon : nullptr;
    };
    orders.current_target = [](void* ctx, KingdomsUnit&, int32_t slot) {
        auto& t = *static_cast<Step*>(ctx);
        OA_CHECK(slot == 0);
        ++t.allowed;
        return &t.units[2];
    };
    orders.unit_owner = [](void* ctx, const KingdomsUnit&) {
        return &static_cast<Step*>(ctx)->enemy;
    };
    orders.behavior_byte = [](void*, const KingdomsWeapon&, int32_t) -> uint8_t { return 0; };
    orders.bad_target = [](void*, const KingdomsUnitDef&, int32_t, uint16_t) { return false; };
    uint32_t seed = 1;
    k::sim_step_ai_seat(roster, *game, {trace.units, trace.units + 1}, seed, hooks);
    uint32_t cycles = 0, pumps = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = step_seat_calls[c.first_call + i];
        if (call.called == step_seat_calls_phase) {
            ++cycles;
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
            OA_CHECK(game->phase_timer.accum[call.arguments[1].offset].low == 1);
        } else if (call.called == step_seat_calls_pump) {
            ++pumps;
        } else {
            OA_CHECK(call.called == step_seat_calls_retarget);
            OA_CHECK(trace.allowed == call.arguments[1].offset);
        }
    }
    OA_CHECK(trace.cycles == cycles);
    OA_CHECK(trace.probes == pumps);
}

// The pump and retarget both run. Apply every changed byte before mapping the
// resulting cursor from the recorded pool into the match's reference range.
void check_step_live(const StepLiveCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    auto& player = game->players[0];
    player.occupied = c.player_occupied;
    player.status = c.player_status;
    player.units_live = c.player_live;
    game->phase_timer.phase_marks = c.game_marks;
    game->phase_timer.sampling = 1;

    constexpr oa_ref32 pool_base = 1;
    const auto unit_ref = [](oa::test::Ref ref) {
        OA_CHECK(ref.buffer == step_live_units);
        return pool_base + static_cast<oa_ref32>(ref.offset);
    };
    player.units_begin = unit_ref(c.player_first);
    player.units_end = unit_ref(c.player_last);
    orders::BuildSquadTable roster{};
    roster.seat = static_cast<oa_ref32>(c.roster_player.buffer);
    roster.order_countdown = static_cast<uint32_t>(c.roster_pace);
    roster.cursor = c.roster_cursor_raw;
    auto expected = changed(roster, c, step_live_changes, step_live_roster);
    roster.cursor = unit_ref(c.roster_cursor);
    expected.cursor = roster.cursor + (expected.cursor - c.roster_cursor_raw);

    struct Step {
        KingdomsPlayer* player{};
        KingdomsUnit units[2]{};
        KingdomsUnitDef definition{};
        uint32_t cycles{};
    } trace{};

    trace.player = &player;
    trace.units[1].flags = c.units_flags;
    trace.units[1].def = static_cast<oa_ref32>(c.units_definition.buffer);
    trace.units[1].seat = static_cast<oa_ref32>(c.units_owner.buffer);
    k::SeatHooks hooks{};
    hooks.enabled = c.options_enabled;
    hooks.units_per_player = c.limits_quota;
    hooks.clock.context = &trace;
    hooks.clock.read_cycles = [](void* ctx) -> uint64_t {
        return ++static_cast<Step*>(ctx)->cycles;
    };
    hooks.orders.context = &trace;
    auto& links = hooks.orders.sites.links;
    links.context = &trace;
    links.seat_at = [](void* ctx, oa_ref32 ref) {
        OA_CHECK(ref == step_live_player);
        return static_cast<Step*>(ctx)->player;
    };
    links.unit_at = [](void* ctx, oa_ref32 ref) {
        auto& t = *static_cast<Step*>(ctx);
        OA_CHECK(ref == t.player->units_begin);
        return t.units;
    };
    hooks.orders.unit_definition = [](void* ctx,
                                      const KingdomsUnit& unit) -> const KingdomsUnitDef* {
        OA_CHECK(unit.def == step_live_definition && unit.seat == step_live_player);
        return &static_cast<Step*>(ctx)->definition;
    };
    hooks.orders.slot_weapon = [](void*, const KingdomsUnit&, int32_t) -> const KingdomsWeapon* {
        return nullptr;
    };
    uint32_t seed = 1;
    k::sim_step_ai_seat(roster, *game, {trace.units, trace.units + 1}, seed, hooks);
    OA_CHECK(roster.order_countdown == expected.order_countdown);
    OA_CHECK(roster.cursor == expected.cursor);
    OA_CHECK(trace.cycles == c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = step_live_calls[c.first_call + i];
        OA_CHECK(call.called == step_live_calls_phase);
        OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, phase_timer));
        OA_CHECK(game->phase_timer.accum[call.arguments[1].offset].low == 1);
    }
}

void check_refresh(const RefreshCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = c.game_tick;
    map::SeatSearch seat{};
    seat.before_patrol = static_cast<int32_t>(c.side_previous);
    const auto expected = changed(seat, c, refresh_changes, refresh_side);
    seat.pending = 9;
    seat.after_narrow = 6;
    k::Knowledge data{seat, game->players[0]};
    orders::SeatPicture picture{};
    data.picture = &picture;
    KingdomsPlayerPool pool{};
    data.pool = &pool;

    struct Draw {
        map::SeatSearch* seat{};
        uint32_t reads{};
    } trace{&seat};

    data.priority.context = &trace;
    data.priority.produced = [](void* ctx, const KingdomsPlayerPool&) {
        auto& t = *static_cast<Draw*>(ctx);
        OA_CHECK(t.seat->pending == 9 && t.seat->after_narrow == 0);
        ++t.reads;
        return 0.0;
    };
    data.priority.requested = [](void*, const KingdomsPlayerPool&) { return 0.0; };
    uint32_t state = c.seed;
    k::sim_refresh_ai_counts(data, *game, state);
    OA_CHECK(state == (c.seed_written ? c.seed_after : c.seed));
    OA_CHECK(seat.before_patrol == expected.before_patrol);
    int builders = 6;
    uint32_t reads = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = refresh_calls[c.first_call + i];
        OA_CHECK(call.arguments[0].buffer == refresh_side);
        if (call.called == refresh_calls_bucket)
            builders = 0;
        if (call.called == refresh_calls_priority)
            ++reads;
        if (call.called == refresh_calls_recount)
            OA_CHECK(seat.pending == 0);
    }
    OA_CHECK(seat.after_narrow == builders && reads == trace.reads);
}
} // namespace

void check_knowledge() {
    check_definitions();
    for (const auto& c : recount_cases)
        check_counts(c);
    for (const auto& c : picture_cases)
        check_picture(c);
    for (const auto& c : clear_squads_cases)
        check_clear(c);
    for (const auto& c : pump_cases)
        check_pump(c);
    for (const auto& c : step_seat_cases)
        check_step(c);
    for (const auto& c : step_live_cases)
        check_step_live(c);
    for (const auto& c : refresh_cases)
        check_refresh(c);
    check_shared();
    check_commands();
    check_names();
    check_full_picture();
}
