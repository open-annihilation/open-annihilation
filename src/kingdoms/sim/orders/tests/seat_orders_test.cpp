// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat order slots, flyer build and repair, and the two console commands.

#include "oa/kingdoms/sim/orders/seat_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {

namespace orders = oa::kingdoms::sim::orders;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using orders::SeatEnv;
using orders::KingdomsOrder;
namespace movement = oa::kingdoms::sim::movement;
using movement::VtolGoal;
using oa::kingdoms::sim::map::CellPoint;

void abort_missing() {
    KingdomsUnit unit{};
    SeatEnv env{};
    orders::sim_scale_build_progress(unit, 1, env);
}

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/seat_orders_test.txt"};

enum TurnBuffer : int8_t { turn_unit, turn_order, turn_definition, turn_motion, turn_game };

struct TurnCase {
    const char* name{};
    oa::test::Ref p_unit{};
    oa::test::Ref p_order{};
    uint32_t reason{};
    oa::test::Ref unit_motion{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    uint8_t order_state{};
    uint32_t order_pieces{};
    uint32_t order_wake_tick{};
    int32_t order_count{};
    uint16_t definition_rate{};
    int32_t definition_road{};
    int32_t definition_water{};
    uint16_t motion_flags{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    int32_t result{};
    /// Index into turn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into turn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TurnCalled : uint8_t { turn_calls_clear, turn_calls_set };

inline const auto& turn_cases = reference_file.cases<TurnCase, 13>("turn");
inline const auto& turn_changes = reference_file.changes<29>("turn");
inline const auto& turn_calls = reference_file.calls<TurnCalled, 2, 7>("turn");

// clang-format on

// clang-format off
enum CommandBuffer : int8_t { command_console, command_text, command_game };

struct CommandCase {
    const char* name{};
    oa::test::Ref p_console{};
    int32_t console_count{};
    uint8_t text_script{};
    int32_t text_first{};
    int32_t text_second{};
    uint32_t game_keys{};
    oa::test::Ref match{};
    /// Index into command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CommandCalled : uint8_t { command_calls_text, command_calls_lookup, command_calls_number, command_calls_issue };
using CommandCall = oa::test::Call<CommandCalled, 7>;

inline const auto& command_cases = reference_file.cases<CommandCase, 4>("command");
inline const auto& command_calls = reference_file.calls<CommandCalled, 7, 17>("command");

// clang-format on

// clang-format off
enum TokenBuffer : int8_t { token_console, token_text };

struct TokenCase {
    oa::test::Ref p_console{};
    int32_t console_count{};
    /// Index into token_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TokenCalled : uint8_t { token_calls_text, token_calls_store };
using TokenCall = oa::test::Call<TokenCalled, 3>;

inline const auto& token_cases = reference_file.cases<TokenCase, 5>("token");
inline const auto& token_calls = reference_file.calls<TokenCalled, 3, 7>("token");

// clang-format on

// clang-format off
enum ModeBuffer : int8_t { mode_game };

struct ModeCase {
    uint8_t value{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    oa::test::Ref match{};
    /// Index into mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& mode_cases = reference_file.cases<ModeCase, 4>("mode");
inline const auto& mode_changes = reference_file.changes<7>("mode");

// clang-format on

// clang-format off
enum ScaleBuffer : int8_t { scale_unit };

struct ScaleCase {
    oa::test::Ref p_unit{};
    int32_t amount{};
    /// Index into scale_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScaleCalled : uint8_t { scale_calls_advance };

inline const auto& scale_cases = reference_file.cases<ScaleCase, 9>("scale");
inline const auto& scale_calls = reference_file.calls<ScaleCalled, 3, 9>("scale");

// clang-format on

/// Applies every changed byte to a copy, including bytes the routine clears.
template <class Record, class Case, class Change>
void apply_small_changes(Record& expected, const Case& c, const Change* changes, int8_t buffer) {
    auto* bytes = reinterpret_cast<unsigned char*>(&expected);
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        OA_CHECK(change.buffer == buffer && change.offset < sizeof expected);
        if (change.buffer == buffer && change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
}

/// Checks the complete order, including the wake tick on wrap.
void check_turn_cases() {
    for (const auto& c : turn_cases) {
        struct TurnState {
            KingdomsUnitDef definition{};
            movement::Motion record{};
            TurnCalled called{};
            uint32_t calls{};
            uint32_t motion{};
            uint16_t heading{};
        } input;

        input.record.flags = c.motion_flags;
        input.definition.turn_in_place_rate = c.definition_rate;
        input.definition.road_multiplier = c.definition_road;
        input.definition.water_multiplier = c.definition_water;
        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.definition_of = [](void* context, uint32_t ref) -> const KingdomsUnitDef* {
            OA_CHECK(ref == static_cast<uint32_t>(turn_definition));
            return &static_cast<TurnState*>(context)->definition;
        };
        env.hooks.motion_from = [](void* context, uint32_t ref) {
            OA_CHECK(ref == static_cast<uint32_t>(turn_motion));
            return &static_cast<TurnState*>(context)->record;
        };
        env.hooks.clear_heading = [](void* context, uint32_t motion) {
            auto& state = *static_cast<TurnState*>(context);
            ++state.calls;
            state.called = turn_calls_clear;
            state.motion = motion;
        };
        env.hooks.set_heading = [](void* context, uint32_t motion, uint16_t heading) {
            auto& state = *static_cast<TurnState*>(context);
            ++state.calls;
            state.called = turn_calls_set;
            state.motion = motion;
            state.heading = heading;
        };
        auto game = std::make_unique<KingdomsGame>();
        game->sim_tick = c.game_tick;
        KingdomsUnit unit{};
        unit.motion = c.unit_motion.buffer < 0 ? 0u : static_cast<uint32_t>(c.unit_motion.buffer);
        unit.heading = c.unit_heading;
        unit.def = static_cast<uint32_t>(c.unit_definition.buffer);
        orders::KingdomsOrder order{};
        order.state = c.order_state;
        order.pieces = c.order_pieces;
        order.wake_tick = c.order_wake_tick;
        order.count = c.order_count;
        auto expected = order;
        apply_small_changes(expected, c, turn_changes, turn_order);
        const auto before = unit;
        OA_CHECK(orders::sim_order_turn(unit, order, c.reason, *game, env) == c.result);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
        OA_CHECK(order.pieces == expected.pieces && order.wake_tick == expected.wake_tick);
        OA_CHECK(std::memcmp(&order, &expected, sizeof order) == 0);
        OA_CHECK(input.calls == c.call_count);
        if (c.call_count != 0) {
            const auto& call = turn_calls[c.first_call];
            OA_CHECK(input.called == call.called);
            OA_CHECK(input.motion == static_cast<uint32_t>(call.arguments[0].buffer));
            if (call.called == turn_calls_set)
                OA_CHECK(input.heading == static_cast<uint16_t>(call.arguments[1].offset));
        }
    }
}

/// Checks both references and the exact float the worker receives.
void check_scale_cases() {
    for (const auto& c : scale_cases) {
        struct Progress {
            KingdomsUnit unit{};
            uint32_t calls{};
            uint32_t bits{};
        } input;

        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.advance_build = [](void* context,
                                     KingdomsUnit& worker,
                                     KingdomsUnit& subject,
                                     float amount) -> int32_t {
            auto& state = *static_cast<Progress*>(context);
            ++state.calls;
            OA_CHECK(&worker == &state.unit && &subject == &state.unit);
            state.bits = std::bit_cast<uint32_t>(amount);
            return 0;
        };
        const auto before = input.unit;
        orders::sim_scale_build_progress(input.unit, c.amount, env);
        OA_CHECK(std::memcmp(&input.unit, &before, sizeof before) == 0);
        OA_CHECK(input.calls == c.call_count);
        const auto& call = scale_calls[c.first_call];
        OA_CHECK(call.arguments[0].buffer == c.p_unit.buffer);
        OA_CHECK(call.arguments[1].buffer == c.p_unit.buffer);
        OA_CHECK(input.bits == static_cast<uint32_t>(call.arguments[2].offset));
    }
}

/// Checks the console object, token number, default and stored category in sequence.
void check_token_cases() {
    for (const auto& c : token_cases) {
        struct Category {
            const TokenCase& row;
            const char text[5]{"horn"};
            uint32_t calls{};

            const TokenCall& next() {
                OA_CHECK(calls < row.call_count);
                const auto& call =
                    token_calls[row.first_call + (calls < row.call_count ? calls : 0)];
                ++calls;
                return call;
            }
        } input{c};

        SeatEnv env{};
        env.hooks.context = &input;
        env.hooks.token_count = [](void* context, void* console) {
            OA_CHECK(console == context);
            return static_cast<Category*>(context)->row.console_count;
        };
        env.hooks.token_text = [](
                                   void* context, void* console, int32_t index, const char* fallback
                               ) {
            auto& state = *static_cast<Category*>(context);
            const auto& call = state.next();
            OA_CHECK(call.called == token_calls_text);
            OA_CHECK(console == context && call.arguments[0].buffer == token_console);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].buffer == -3 && fallback != nullptr && *fallback == '\0');
            return state.text;
        };
        env.hooks.store_category = [](void* context, const char* text) {
            auto& state = *static_cast<Category*>(context);
            const auto& call = state.next();
            OA_CHECK(call.called == token_calls_store);
            OA_CHECK(text == (call.arguments[0].buffer == token_text ? state.text : nullptr));
        };
        orders::sim_command_order_token(&input, env);
        OA_CHECK(input.calls == c.call_count);
    }
}

/// Uses a selected unit so the issue is visible as a real order in its queue.
void check_command_cases() {
    for (const auto& c : command_cases) {
        struct Console {
            const CommandCase& row;
            const char text[3]{"go"};
            uint32_t calls{};
            uint32_t drops{};
            orders::ScriptKind scripts[256]{};
            std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
            const CommandCall* issued{};

            const CommandCall& next(CommandCalled kind) {
                OA_CHECK(calls < row.call_count);
                const auto& call =
                    command_calls[row.first_call + (calls < row.call_count ? calls : 0)];
                ++calls;
                OA_CHECK(call.called == kind);
                return call;
            }
        } input{c};

        uint32_t random_state = 1;
        SeatEnv env{};
        env.random_state = &random_state;
        env.hooks.context = &input;
        env.hooks.token_text = [](
                                   void* context, void* console, int32_t index, const char* fallback
                               ) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_text);
            OA_CHECK(console == context && call.arguments[0].buffer == command_console);
            OA_CHECK(index == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].buffer == -3 && fallback != nullptr && *fallback == '\0');
            return state.text;
        };
        env.hooks.script_id = [](void* context, const char* text) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_lookup);
            OA_CHECK(call.arguments[1].buffer == command_text && text == state.text);
            return state.row.text_script;
        };
        env.hooks.token_int = [](void* context, void* console, int32_t index, int32_t fallback) {
            auto& state = *static_cast<Console*>(context);
            const auto& call = state.next(command_calls_number);
            OA_CHECK(console == context && call.arguments[0].buffer == command_console);
            OA_CHECK(index == call.arguments[1].offset && fallback == call.arguments[2].offset);
            const int32_t value = index == 1 ? state.row.text_first : state.row.text_second;
            OA_CHECK(value == static_cast<int32_t>(call.result.offset));
            return value;
        };
        auto& game = *input.game;
        game.mouse_keys = c.game_keys;
        game.unit_array_begin = 1;
        game.unit_array_end = 1;
        auto& player = game.players[0];
        player.units_begin = 1;
        player.units_end = 1;
        player.occupied = 1;
        player.status = 2;
        KingdomsUnit unit{};
        unit.flags = 0x01000010u;
        unit.seat = 1;
        orders::KingdomsOrder slots[2]{};
        uint8_t used[2]{};
        orders::OrderStore store{slots, used, 2, 0};
        auto& queue = env.queue;
        queue.game = &game;
        queue.units = &unit;
        queue.unit_count = 1;
        queue.orders = &store;
        queue.hooks.context = &input;
        queue.hooks.player_from_ref = [](void* context, uint32_t seat) {
            OA_CHECK(seat == 1);
            return &static_cast<Console*>(context)->game->players[0];
        };
        queue.hooks.script_at = [](void* context, uint8_t kind) -> const orders::ScriptKind* {
            return &static_cast<Console*>(context)->scripts[kind];
        };
        queue.hooks.kind_for_name = [](void*, const char*) -> uint8_t { return 0; };
        queue.hooks.drop_marked_orders = [](void* context, KingdomsUnit&, int32_t flag) {
            OA_CHECK(flag == 0);
            ++static_cast<Console*>(context)->drops;
        };
        uint32_t chance = 1;
        orders::CommandIssue issue{};
        issue.crt_seed = &chance;
        issue.tables.units = &unit;
        issue.tables.unit_count = 1;
        issue.tables.scripts = input.scripts;
        issue.hooks.envs.queue = &queue;
        issue.hooks.context = &input;
        // A hover check identifies the script and both zero command gates.
        input.scripts[c.text_script].marks = 0x200;
        issue.hooks.hover_unit = [](void* context, KingdomsGame& match) -> KingdomsUnit* {
            auto& state = *static_cast<Console*>(context);
            OA_CHECK(&match == state.game.get());
            state.issued = &state.next(command_calls_issue);
            return nullptr;
        };
        const auto before = std::make_unique<KingdomsGame>(game);
        orders::sim_command_order_at(&input, game, env, issue);
        OA_CHECK(std::memcmp(&game, before.get(), sizeof game) == 0);
        OA_CHECK(input.calls == c.call_count);
        OA_CHECK((chance != 1) == (input.issued != nullptr));
        if (input.issued == nullptr) {
            OA_CHECK(unit.node_list == 0 && used[1] == 0);
            continue;
        }
        const auto& args = input.issued->arguments;
        OA_CHECK(
            args[0].buffer == command_game &&
            args[0].offset == static_cast<int64_t>(offsetof(KingdomsGame, mouse_x))
        );
        OA_CHECK(args[1].offset == 0 && args[3].offset == 0 && args[6].offset == 0);
        OA_CHECK(unit.node_list == 1 && used[1] == 1);
        OA_CHECK(args[2].buffer == command_console && slots[1].kind == args[2].offset);
        OA_CHECK(slots[1].count == static_cast<int32_t>(args[4].offset));
        OA_CHECK(slots[1].extra == static_cast<int32_t>(args[5].offset));
        OA_CHECK(slots[1].pos_x == 0 && slots[1].pos_y == 0 && slots[1].pos_z == 0);
        OA_CHECK(input.drops == (c.game_keys == 0 ? 1u : 0u));
    }
}

/// Checks the complete match after the two successive command flag clears.
void check_small_cases() {
    for (const auto& c : mode_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->order_mode = c.game_mode;
        game->command_flags = c.game_flags;
        auto expected = std::make_unique<KingdomsGame>(*game);
        apply_small_changes(*expected, c, mode_changes, mode_game);
        orders::sim_set_order_mode(*game, c.value);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
    check_turn_cases();
    check_scale_cases();
    check_token_cases();
    check_command_cases();
}

enum SeatStartBuffer : int8_t { seat_start_player, seat_start_table };

struct SeatStartCase {
    const char* name{};
    oa::test::Ref table_ref{};
    uint32_t player_ref{};
    uint32_t player_occupied{};
    uint32_t player_units_end{};
    uint32_t player_squads{};
    uint8_t player_status{};
    uint8_t player_index{};
    oa::test::Ref result{};
    /// Index into seat_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatStartCalled : uint8_t {
    seat_start_calls_allocate,
    seat_start_calls_builder,
    seat_start_calls_strike,
    seat_start_calls_backup,
    seat_start_calls_vtol,
    seat_start_calls_helper
};

inline const auto& seat_start_cases = reference_file.cases<SeatStartCase, 3>("seat_start");
inline const auto& seat_start_changes = reference_file.changes<425>("seat_start");
inline const auto& seat_start_calls = reference_file.calls<SeatStartCalled, 5, 588>("seat_start");

enum SquadCallBuffer : int8_t {
    squad_call_helper,
    squad_call_state,
    squad_call_members,
    squad_call_unit,
    squad_call_position
};

struct SquadCallCase {
    oa::test::Ref self{};
    oa::test::Ref point{};
    oa::test::Ref helper_state{};
    oa::test::Ref state_begin{};
    oa::test::Ref state_end{};
    oa::test::Ref members_first{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    /// Index into squad_call_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadCallCalled : uint8_t { squad_call_calls_average };

inline const auto& squad_call_cases = reference_file.cases<SquadCallCase, 1>("squad_call");
inline const auto& squad_call_calls = reference_file.calls<SquadCallCalled, 3, 1>("squad_call");

enum SquadAverageBuffer : int8_t {
    squad_average_helper,
    squad_average_state,
    squad_average_members,
    squad_average_unit,
    squad_average_position
};

struct SquadAverageCase {
    oa::test::Ref self{};
    oa::test::Ref point{};
    oa::test::Ref helper_state{};
    oa::test::Ref state_begin{};
    oa::test::Ref state_end{};
    oa::test::Ref members_first{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    /// Index into squad_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into squad_average_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SquadAverageCalled : uint8_t { squad_average_calls_category };

inline const auto& squad_average_cases = reference_file.cases<SquadAverageCase, 2>("squad_average");
inline const auto& squad_average_changes = reference_file.changes<12>("squad_average");
inline const auto& squad_average_calls =
    reference_file.calls<SquadAverageCalled, 2, 2>("squad_average");

/// Resolves each constructor's table and state in the order the seat builds them.
struct SeatSquads {
    orders::BuildSquadTable table{};
    orders::SeatSquadStore store{};
    orders::SeatSquadBindings bindings{
        {},
        41,
        seat_start_calls_builder,
        seat_start_calls_strike,
        seat_start_calls_backup,
        seat_start_calls_vtol,
        seat_start_calls_helper
    };
    std::array<orders::SquadState, 99> states{};
    KingdomsPlayer player{};
    uint32_t seat{};
    uint32_t seen{};
    uint32_t lookups{};
    KingdomsUnit member{};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    uint32_t random_state{123};

    SeatSquads() {
        bindings.links.context = this;
        bindings.links.seat_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.seat);
            return &s.player;
        };
        bindings.links.table_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.bindings.table);
            // Every constructor asks for the table. The previous slot must
            // already hold its helper and the new slot must still be empty.
            const uint32_t count = s.store.count;
            OA_CHECK(count >= 1 && count <= 98);
            if (count != s.seen && count >= 1 && count <= 98) {
                OA_CHECK(count == s.seen + 1);
                OA_CHECK(s.table.squads[s.seen] == s.seen);
                OA_CHECK(s.table.squads[count] == 0);
                OA_CHECK(s.table.after_squads == 0);
                s.seen = count;
            }
            return &s.table;
        };
        bindings.links.state_at = [](void* context, uint32_t ref) {
            auto& s = *static_cast<SeatSquads*>(context);
            const uint32_t offset = ref - s.player.squads;
            OA_CHECK(offset % 196 == 0);
            if (s.seen < 98)
                OA_CHECK(offset / 196 == s.store.count);
            return &s.states.at(offset / 196);
        };
        bindings.links.squad_at = [](void* context, uint32_t ref) -> orders::BuildSquad* {
            auto& s = *static_cast<SeatSquads*>(context);
            if (!ref)
                return nullptr;
            return &s.store.helpers.at(ref - s.store.first);
        };
        bindings.links.list_entry = [](void* context, uint32_t ref) -> uint32_t {
            auto& s = *static_cast<SeatSquads*>(context);
            OA_CHECK(ref == s.states[1].units_begin);
            ++s.lookups;
            return squad_average_unit;
        };
        bindings.links.unit_at = [](void* context, uint32_t ref) {
            OA_CHECK(ref == squad_average_unit);
            return &static_cast<SeatSquads*>(context)->member;
        };
        for (int32_t i = 1; i <= 98; ++i)
            states[i].number = i;
    }

    orders::BuildSquadTable& start(const SeatStartCase& c) {
        player.index = c.player_index;
        player.status = c.player_status;
        player.occupied = c.player_occupied;
        player.squads = c.player_squads;
        player.units_end = c.player_units_end;
        seat = c.player_ref;
        return orders::sim_init_seat_orders(
            table, seat, player, store, *game, random_state, bindings
        );
    }
};

/// Checks the allocation, kind, table, state and extra arguments of each constructor.
void check_squad_start() {
    std::array<uint8_t, 423> initial{};
    initial.fill(0xa5);
    for (const auto& c : seat_start_cases) {
        SeatSquads s;
        s.table = std::bit_cast<orders::BuildSquadTable>(initial);
        auto expected = s.table;
        apply_small_changes(expected, c, seat_start_changes, seat_start_table);
        if (c.first_change == 0)
            initial = std::bit_cast<decltype(initial)>(expected);
        auto& result = s.start(c);
        OA_CHECK(
            &result == &s.table && c.result.buffer == seat_start_table && c.result.offset == 0
        );
        OA_CHECK(result.order_countdown == expected.order_countdown);
        OA_CHECK(result.after_countdown == expected.after_countdown);
        OA_CHECK(std::memcmp(&expected, &result, sizeof expected) == 0);
        OA_CHECK(s.seen == 98 && s.store.count == 98 && s.store.helpers.size() == 98);
        OA_CHECK(c.call_count == 196);
        for (uint32_t i = 0; i < c.call_count; i += 2) {
            const auto& alloc = seat_start_calls[c.first_call + i];
            const auto& call = seat_start_calls[c.first_call + i + 1];
            const auto slot = i / 2 + 1;
            const auto& node = s.store.helpers.at(i / 2);
            const auto& state = s.states.at(slot);
            OA_CHECK(alloc.called == seat_start_calls_allocate && alloc.argument_count == 1);
            OA_CHECK(alloc.arguments[0].offset == static_cast<int64_t>(sizeof node));
            OA_CHECK(alloc.result.offset == result.squads[slot]);
            OA_CHECK(call.arguments[0].offset == alloc.result.offset);
            OA_CHECK(call.result.offset == result.squads[slot]);
            OA_CHECK(node.operations == call.called);
            OA_CHECK(
                call.arguments[1].buffer == c.table_ref.buffer && call.arguments[1].offset == 0
            );
            OA_CHECK(node.table == s.bindings.table && node.state == call.arguments[2].offset);
            OA_CHECK(node.seat_index == c.player_index && node.wake_tick == 0);
            if (call.argument_count > 3)
                OA_CHECK(state.values[0] == call.arguments[3].offset);
            if (call.argument_count > 4)
                OA_CHECK(state.values[1] == call.arguments[4].offset);
        }
    }
}

/// Runs the first allocated helper on the seat's recorded member list.
struct SquadPosition {
    SeatSquads seat{};
    std::array<int32_t, 3> out{};

    template <typename Case>
    void run(const Case& c) {
        auto& table = seat.start(seat_start_cases[0]);
        orders::BuilderSquadHooks hooks{};
        hooks.links = seat.bindings.links;
        auto& links = hooks.links;
        OA_CHECK(links.squad_at(links.context, table.squads[0]) == nullptr);
        auto* helper = links.squad_at(links.context, table.squads[1]);
        OA_CHECK(helper == &seat.store.helpers[0]);
        auto* state = links.state_at(links.context, helper->state);
        OA_CHECK(state == &seat.states[1]);
        state->units_begin = 16 + static_cast<uint32_t>(c.state_begin.offset);
        state->units_end = 16 + static_cast<uint32_t>(c.state_end.offset);
        seat.member.flags = c.unit_flags;
        seat.member.pos_x = c.unit_x;
        seat.member.pos_y = c.unit_y;
        seat.member.pos_z = c.unit_z;
        out.fill(static_cast<int32_t>(0xa5a5a5a5u));
        (void)orders::sim_average_squad_position(*helper, out.data(), 0, hooks);
    }
};

void check_seat_squads() {
    check_squad_start();
    for (const auto& c : squad_call_cases) {
        SquadPosition s;
        s.run(c);
        OA_CHECK(s.seat.lookups == c.call_count);
        const auto& call = squad_call_calls[c.first_call];
        OA_CHECK(call.called == squad_call_calls_average && call.argument_count == 3);
        OA_CHECK(
            call.arguments[0].buffer == c.self.buffer && call.arguments[1].buffer == c.point.buffer
        );
        OA_CHECK(call.arguments[2].offset == 0);
        for (int32_t coordinate : s.out)
            OA_CHECK(coordinate == static_cast<int32_t>(0xa5a5a5a5u));
    }
    for (const auto& c : squad_average_cases) {
        SquadPosition s;
        s.run(c);
        OA_CHECK(s.seat.lookups == c.call_count);
        const auto& call = squad_average_calls[c.first_call];
        OA_CHECK(
            call.arguments[0].buffer == c.members_first.buffer && call.arguments[1].offset == 0
        );
        std::array<int32_t, 3> expected{};
        expected.fill(static_cast<int32_t>(0xa5a5a5a5u));
        apply_small_changes(expected, c, squad_average_changes, squad_average_position);
        OA_CHECK(s.out == expected);
    }
}

void abort_squads() {
    SeatSquads s;
    s.store.count = 98;
    s.start(seat_start_cases[0]);
}

// clang-format off
enum FlightEffectsBuffer : int8_t { flight_effects_subject, flight_effects_worker, flight_effects_order, flight_effects_store, flight_effects_builder, flight_effects_built, flight_effects_player, flight_effects_pool, flight_effects_world, flight_effects_motion };

struct FlightEffectsCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t reason{};
    uint8_t order_state{};
    uint32_t order_bound{};
    uint16_t motion_flags{};
    oa::test::Ref current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into flight_effects_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_effects_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlightEffectsCalled : uint8_t { flight_effects_calls_activity, flight_effects_calls_alloc, flight_effects_calls_attach_goal, flight_effects_calls_start_line, flight_effects_calls_clear_weapons, flight_effects_calls_post, flight_effects_calls_make_link };

inline const auto& flight_effects_cases = reference_file.cases<FlightEffectsCase, 2>("flight_effects");
inline const auto& flight_effects_changes = reference_file.changes<21>("flight_effects");
inline const auto& flight_effects_calls = reference_file.calls<FlightEffectsCalled, 4, 9>("flight_effects");

// clang-format on

/// Captures the calls at the flight order's boundaries. Orders and activity
/// changes go through the match queue, including script and seat lookups.
struct Rig {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit units[2]{};
    KingdomsUnit& unit = units[0];
    KingdomsUnit& subject = units[1];
    KingdomsUnitDef builder_def{}, built_def{};
    KingdomsPlayer player{};
    KingdomsPlayerPool pool{};
    KingdomsOrder order{}, made[4]{};
    uint8_t order_used[4]{}, goal_used[4]{};
    uint8_t storage[4 * orders::goal_slot_bytes]{};
    orders::OrderStore orders_store{made, order_used, 4, 0};
    orders::GoalStore goals{storage, goal_used, 4, 0};
    orders::IssueOrderHooks activity_hooks{};
    orders::ScriptKind script{};
    SeatEnv env{};
    uint32_t random_state = 1;
    std::vector<std::string_view> trace;
    int says{}, activities{}, weapons{}, flights{}, lines{}, follows{}, cells{}, places{};
    int rebinds{}, adjusts{}, blocked{}, reports{}, advances{}, repairs{}, sparks{};
    int goals_made{}, attached{};
    std::string said[4]{};
    movement::Motion motion{};
    std::string played{}, posted{};
    std::vector<FlightEffectsCalled> effects;
    int32_t activity_code[4]{}, activity_value[4]{};
    int32_t weapon_mode = -1;
    uint32_t line_script{};
    int32_t line_a{}, line_b{};
    int32_t follow_limit{}, follow_result = 1;
    uint32_t cell_packed[4]{};
    int32_t cell_zero[4]{}, cell_mark[4]{}, cell_which[4]{}, cell_answer[4]{1, 1, 1, 1};
    uint8_t place_seat{}, blocked_seat{}, report_seat{};
    uint16_t place_type{}, blocked_type{}, report_type{};
    int32_t place_x{}, place_y{}, place_z{}, place_tail[5]{};
    uint32_t place_result{}, rebound{}, reported_count{};
    uint16_t adjusted{};
    uint32_t blocked_count_result = 3;
    int32_t report_result{}, advance_result = 1;
    float advanced{}, repaired{};
    int32_t repair_tail{};
    uint32_t spark_machine[4]{};
    int32_t spark_code[4]{}, spark_tail[4]{};
    CellPoint goal_pos{}, site{};
    VtolGoal planted{};
    uint32_t attach_flags{}, goal_token{};
    uint8_t script_word = 1;
    std::string script_name{}, line_name{};
    int32_t repair_ok = 1;
    int32_t built_index = -1;

    int32_t build(uint32_t reason) {
        before_activity = unit.activity;
        return orders::sim_order_vtol_build(unit, order, reason, *game, env);
    }

    int32_t repair(uint32_t reason) {
        before_activity = unit.activity;
        return orders::sim_order_vtol_repair(unit, order, reason, *game, env);
    }

    static Rig& self(void* context) { return *static_cast<Rig*>(context); }

    Rig() {
        order.bound = 0x21034567;
        motion.flags = 5;
        unit.def = 1;
        subject.def = 2;
        unit.seat = 7;
        builder_def.build_distance = 7;
        built_def.max_damage = 100;
        built_def.footprint_x = 1;
        built_def.footprint_z = 4;
        player.occupied = 1;
        player.status = 2;
        player.float_object = 9;
        game->players[3].units_live = 1;
        game->unit_defs = 4;
        unit.script = 6;
        unit.script_machine = 11;
        subject.script_machine = 12;
        env.random_state = &random_state;
        game->unit_array_begin = 1;
        env.queue.game = game.get();
        env.queue.units = units;
        env.queue.unit_count = 2;
        env.queue.orders = &orders_store;
        env.queue.goals = &goals;
        env.queue.activity_hooks = &activity_hooks;
        auto& q = env.queue.hooks;
        q.context = this;
        q.player_from_ref = [](void* c, uint32_t ref) {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.seat || ref == r.subject.seat);
            return &r.player;
        };
        q.script_at = [](void* c, uint8_t kind) -> const orders::ScriptKind* {
            auto& r = self(c);
            r.trace.emplace_back("script_at");
            OA_CHECK(kind == r.script_word);
            r.script.marks = r.script_name == "GETBUILT" ? 0x200u : 0;
            return &r.script;
        };
        q.find_script = [](void* c, KingdomsUnit& u, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("adjust_heading");
            OA_CHECK(&u == &r.unit && std::strcmp(name, "StartBuilding") == 0);
            return 42;
        };
        q.start_script = [](void* c,
                            KingdomsUnit& u,
                            int32_t index,
                            int32_t a,
                            int32_t b,
                            int32_t d,
                            int32_t word,
                            int32_t e,
                            int32_t f,
                            int32_t g) {
            auto& r = self(c);
            OA_CHECK(
                &u == &r.unit && index == 42 && a == 0 && b == 0 && d == 2 && e == 1 && f == 0 &&
                g == 0
            );
            r.adjusted = static_cast<uint16_t>(word);
            ++r.adjusts;
        };
        q.send_script_call = [](void* c,
                                uint32_t token,
                                int32_t index,
                                int32_t a,
                                int32_t word,
                                int32_t b,
                                int32_t d,
                                int32_t e) {
            OA_CHECK(
                token == 1 && index == 42 && a == 2 && word == self(c).adjusted && b == 1 &&
                d == 0 && e == 0
            );
        };

        activity_hooks.context = this;
        activity_hooks.start_script =
            [](void* c, uint32_t machine, const char* name, int32_t a, int32_t b) {
                OA_CHECK(
                    machine == self(c).unit.script && std::strcmp(name, "StopBuilding") == 0 &&
                    a == 0 && b == 1
                );
            };
        activity_hooks.player_from_ref = [](void* c, uint32_t ref) {
            auto& r = self(c);
            r.trace.emplace_back("activity");
            OA_CHECK(ref == r.unit.seat);
            r.activity_code[r.activities] = r.unit.activity ^ r.before_activity;
            r.activity_value[r.activities++] = (r.unit.activity & 8) != 0;
            return &r.player;
        };
        activity_hooks.send_notice = [](void* c,
                                        uint32_t destination,
                                        const orders::ActivityNotice& notice) {
            auto& r = self(c);
            OA_CHECK(destination == r.player.directplay_id && notice.activity == r.unit.activity);
        };

        auto& h = env.hooks;
        h.context = this;
        h.definition_of = [](void* c, uint32_t ref) -> const KingdomsUnitDef* {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.def || ref == r.subject.def);
            return ref == r.unit.def ? &r.builder_def : &r.built_def;
        };
        h.definition_at = [](void* c, uint32_t table, int32_t index) -> const KingdomsUnitDef* {
            auto& r = self(c);
            OA_CHECK(table == r.game->unit_defs);
            r.built_index = index;
            return &r.built_def;
        };
        h.unit_from = [](void* c, uint32_t ref) -> KingdomsUnit* {
            auto& r = self(c);
            return ref == 2 ? &r.subject : ref == 1 ? &r.unit : nullptr;
        };
        h.player_from = [](void* c, uint32_t ref) {
            OA_CHECK(ref == self(c).unit.seat);
            return &self(c).player;
        };
        h.pool_from = [](void* c, uint32_t ref) -> const KingdomsPlayerPool* {
            OA_CHECK(ref == self(c).player.float_object);
            return &self(c).pool;
        };
        h.script_id = [](void* c, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("script_id");
            r.script_name = name;
            return r.script_word;
        };
        h.follow_near = [](void* c, KingdomsUnit& u, KingdomsOrder& o, int32_t limit) {
            auto& r = self(c);
            r.trace.emplace_back("follow_near");
            OA_CHECK(&u == &r.unit && &o == &r.order);
            ++r.follows;
            r.follow_limit = limit;
            return r.follow_result;
        };
        env.goal_hooks.context = this;
        env.goal_hooks.link_make =
            [](void* c, movement::AirborneLink* link, KingdomsUnit* target, uint32_t extra) {
                auto& r = self(c);
                OA_CHECK(link != nullptr && target == nullptr && extra == 0);
                r.trace.emplace_back("construct_goal");
                r.effects.push_back(flight_effects_calls_make_link);
                ++r.goals_made;
            };
        h.attach_goal = [](void* c, KingdomsOrder& o, uint32_t token) {
            auto& r = self(c);
            r.trace.emplace_back("attach_goal");
            OA_CHECK(&o == &r.order && token > 0 && token <= 4);
            if (token > 0 && token <= 4) {
                OA_CHECK(r.goal_used[token - 1] == 1);
                std::memcpy(&r.planted, r.storage + (token - 1) * 56, sizeof r.planted);
            }
            OA_CHECK(r.goals_made == 1 && r.attached == 0);
            OA_CHECK(r.planted.owner.kind == 2 && r.planted.owner.order == o.self);
            OA_CHECK(r.planted.unit == o.bound && r.planted.piece == -1);
            OA_CHECK(r.planted.height_bias == 0 && r.planted.target == 0);
            r.goal_pos = {r.planted.position_x, r.planted.position_y, r.planted.position_z};
            r.effects.push_back(flight_effects_calls_attach_goal);
            ++r.attached;
            r.attach_flags = o.pieces;
            r.goal_token = token;
        };
        h.start_line = [](void* c, uint32_t machine, const char* name, int32_t a, int32_t b) {
            auto& r = self(c);
            r.trace.emplace_back("start_line");
            r.effects.push_back(flight_effects_calls_start_line);
            ++r.lines;
            r.line_script = machine;
            r.line_name = name;
            r.line_a = a;
            r.line_b = b;
        };
        h.motion_from = [](void* c, uint32_t ref) {
            auto& r = self(c);
            OA_CHECK(ref == r.unit.motion && ref != 0);
            return &r.motion;
        };
        auto& ground = env.ground_hooks;
        ground.context = this;
        ground.clear_weapon_busy = [](void* c, KingdomsUnit* u, int32_t slots) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit && slots == 3);
            r.trace.emplace_back("begin_flight");
            r.effects.push_back(flight_effects_calls_clear_weapons);
            ++r.flights;
        };
        ground.toggle_activity = [](void* c, KingdomsUnit* u, int32_t kind, int32_t value) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit && kind == 1 && value == 1);
            r.effects.push_back(flight_effects_calls_activity);
        };
        ground.play_and_post =
            [](void* c, uint32_t script_ref, const char* name, int32_t a, int32_t b) {
                auto& r = self(c);
                OA_CHECK(script_ref == r.unit.script && a == 0 && b == 1);
                r.played = name;
                r.effects.push_back(flight_effects_calls_start_line);
            };
        ground.post_script_event = [](void* c, KingdomsUnit* u, const char* name) {
            auto& r = self(c);
            OA_CHECK(u == &r.unit);
            r.posted = name;
            r.effects.push_back(flight_effects_calls_post);
        };
        env.class_hooks.context = this;
        env.class_hooks.send_activity = [](void* c, KingdomsUnit& u, int32_t kind, int32_t active) {
            auto& r = self(c);
            OA_CHECK(&u == &r.unit && kind == 1 && active == 1 && r.motion.flags == 5);
            r.effects.push_back(flight_effects_calls_activity);
        };
        h.cell_open = [](void* c,
                         const KingdomsUnitDef& def,
                         int32_t zero,
                         uint32_t cells,
                         int32_t mark,
                         int32_t which) {
            auto& r = self(c);
            r.trace.emplace_back("cell_open");
            OA_CHECK(&def == &r.built_def);
            const int at = r.cells++;
            r.cell_zero[at] = zero;
            r.cell_packed[at] = cells;
            r.cell_mark[at] = mark;
            r.cell_which[at] = which;
            return r.cell_answer[at];
        };
        h.prepare_site = [](void* c, const KingdomsUnitDef& def, CellPoint& pos) {
            auto& r = self(c);
            r.trace.emplace_back("prepare_site");
            OA_CHECK(&def == &r.built_def);
            r.site = pos;
        };
        h.place_unit = [](void* c,
                          uint8_t seat,
                          uint16_t type,
                          int32_t x,
                          int32_t y,
                          int32_t z,
                          int32_t a,
                          int32_t b,
                          int32_t d,
                          int32_t e,
                          int32_t f) {
            auto& r = self(c);
            r.trace.emplace_back("place_unit");
            ++r.places;
            r.place_seat = seat;
            r.place_type = type;
            r.place_x = x;
            r.place_y = y;
            r.place_z = z;
            OA_CHECK(x == r.site.x && y == r.site.y && z == r.site.z);
            r.place_tail[0] = a;
            r.place_tail[1] = b;
            r.place_tail[2] = d;
            r.place_tail[3] = e;
            r.place_tail[4] = f;
            return r.place_result;
        };
        h.rebind = [](void* c, KingdomsOrder& o, uint32_t ref) {
            auto& r = self(c);
            r.trace.emplace_back("rebind");
            OA_CHECK(&o == &r.order);
            ++r.rebinds;
            r.rebound = ref;
            o.target = ref;
        };
        h.blocked_count = [](void* c, uint8_t seat, uint16_t type) {
            auto& r = self(c);
            r.trace.emplace_back("blocked_count");
            ++r.blocked;
            r.blocked_seat = seat;
            r.blocked_type = type;
            return r.blocked_count_result;
        };
        h.report_blocked = [](void* c, uint8_t seat, uint16_t type, uint32_t count) {
            auto& r = self(c);
            r.trace.emplace_back("report_blocked");
            ++r.reports;
            r.report_seat = seat;
            r.report_type = type;
            r.reported_count = count;
            return r.report_result;
        };
        h.clear_weapons = [](void* c, KingdomsUnit& u, int32_t mode) {
            auto& r = self(c);
            r.trace.emplace_back("clear_weapons");
            OA_CHECK(&u == &r.unit);
            ++r.weapons;
            r.weapon_mode = mode;
        };
        h.repair_allowed = [](void* c, KingdomsUnit& u, KingdomsUnit& target) {
            auto& r = self(c);
            r.trace.emplace_back("repair_allowed");
            OA_CHECK(&u == &r.unit && &target == &r.subject);
            return r.repair_ok;
        };
        h.advance_build = [](void* c, KingdomsUnit& u, KingdomsUnit& target, float value) {
            auto& r = self(c);
            r.trace.emplace_back("advance_build");
            OA_CHECK(&u == &r.unit && &target == &r.subject);
            ++r.advances;
            r.advanced = value;
            return r.advance_result;
        };
        h.apply_repair =
            [](void* c, KingdomsUnit& u, KingdomsUnit& target, float value, int32_t tail) {
                auto& r = self(c);
                r.trace.emplace_back("apply_repair");
                OA_CHECK(&u == &r.unit && &target == &r.subject);
                ++r.repairs;
                r.repaired = value;
                r.repair_tail = tail;
            };
        h.emit_spark = [](void* c, uint32_t machine, int32_t code, int32_t tail) {
            auto& r = self(c);
            r.trace.emplace_back("emit_spark");
            r.spark_machine[r.sparks] = machine;
            r.spark_code[r.sparks] = code;
            r.spark_tail[r.sparks++] = tail;
        };
        h.say = [](void* c, KingdomsUnit& u, const char* name) {
            auto& r = self(c);
            r.trace.emplace_back("say");
            OA_CHECK(&u == &r.unit);
            r.said[r.says++] = name;
        };
    }

    uint8_t before_activity{};
};

void check_store_slots() {
    Rig r;
    r.unit.stage = 8;
    r.game->altitude_limit = 1;
    r.orders_store.cursor = 3;
    r.order_used[1] = r.order_used[3] = 1;
    r.player.occupied = 1;
    r.player.status = 2;
    r.unit.activity = 8;
    r.build(0);
    OA_CHECK(r.unit.node_list == 2 && r.order_used[2] == 1 && r.orders_store.cursor == 2);
    // Wrap with just the first order slot free. It becomes the new head.
    r.orders_store.cursor = 3;
    r.order_used[1] = 0;
    r.build(0);
    OA_CHECK(r.unit.node_list == 1 && r.order_used[1] == 1 && r.orders_store.cursor == 1);
    OA_CHECK(r.made[1].next == 2);
    // The last candidate is the cursor itself. Slots 1 and 2 are both live.
    r.orders_store.cursor = 3;
    r.order_used[3] = 0;
    r.build(0);
    OA_CHECK(r.unit.node_list == 3 && r.order_used[3] == 1 && r.orders_store.cursor == 3);
    OA_CHECK(r.made[3].next == 1);
    r.order.self = 3;
    r.goals.cursor = 2;
    r.goal_used[3] = r.goal_used[1] = r.goal_used[2] = 1;
    r.unit.held_altitude = 1;
    r.build(0);
    OA_CHECK(r.goal_token == 1 && r.goals.cursor == 0);
    OA_CHECK(r.planted.owner.order == 3);
}

void abort_orders() {
    Rig r;
    r.game->altitude_limit = 1;
    r.unit.stage = 8;
    r.order_used[1] = r.order_used[2] = r.order_used[3] = 1;
    r.build(0);
}

void abort_goals() {
    Rig r;
    r.goal_used[0] = r.goal_used[1] = r.goal_used[2] = r.goal_used[3] = 1;
    r.build(0);
}

// clang-format off
enum AirBuildBuffer : int8_t { air_build_subject, air_build_worker, air_build_order, air_build_store, air_build_builder, air_build_built, air_build_player, air_build_pool, air_build_world };

struct AirBuildCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t reason{};
    int32_t subject_x{};
    uint32_t subject_flags{};
    /// Bit pattern.
    uint32_t subject_remaining{};
    int16_t subject_health{};
    uint32_t worker_motion{};
    int32_t worker_x{};
    int32_t worker_z{};
    int16_t worker_foot{};
    uint8_t worker_activity{};
    int8_t worker_stage{};
    uint32_t worker_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
    uint32_t order_token{};
    int32_t order_x{};
    int32_t order_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    /// Bit pattern.
    uint32_t builder_worker{};
    uint32_t builder_traits{};
    /// Bit pattern.
    uint32_t built_income{};
    uint32_t built_traits{};
    uint8_t player_index{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t world_limit{};
    uint32_t world_tick{};
    int32_t world_width{};
    oa::test::Ref current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirBuildCalled : uint8_t { air_build_calls_activity, air_build_calls_say, air_build_calls_rebind, air_build_calls_alloc, air_build_calls_free, air_build_calls_construct_goal, air_build_calls_mark_reach, air_build_calls_mark_heading, air_build_calls_attach_goal, air_build_calls_script_id, air_build_calls_construct_order, air_build_calls_queue_order, air_build_calls_destroy_order, air_build_calls_start_line, air_build_calls_begin_flight, air_build_calls_apply_help, air_build_calls_cell_open, air_build_calls_clear_weapons, air_build_calls_prepare_site, air_build_calls_place_unit, air_build_calls_queue_named, air_build_calls_adjust_heading, air_build_calls_blocked_count, air_build_calls_report_blocked, air_build_calls_follow_near, air_build_calls_advance_build, air_build_calls_emit_spark, air_build_calls_repair_allowed, air_build_calls_apply_repair };

inline const auto& air_build_cases = reference_file.cases<AirBuildCase, 72>("air_build");
inline const auto& air_build_changes = reference_file.changes<114>("air_build");
inline const auto& air_build_calls = reference_file.calls<AirBuildCalled, 13, 190>("air_build");

enum AirRepairBuffer : int8_t { air_repair_subject, air_repair_worker, air_repair_order, air_repair_store, air_repair_builder, air_repair_built, air_repair_player, air_repair_pool, air_repair_world };

struct AirRepairCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    oa::test::Ref order_arg{};
    uint32_t reason{};
    int32_t subject_x{};
    uint32_t subject_flags{};
    /// Bit pattern.
    uint32_t subject_remaining{};
    int16_t subject_health{};
    uint32_t worker_motion{};
    int32_t worker_x{};
    int32_t worker_z{};
    int16_t worker_foot{};
    uint8_t worker_activity{};
    int8_t worker_stage{};
    uint32_t worker_flags{};
    uint8_t order_state{};
    oa::test::Ref order_target{};
    uint32_t order_token{};
    int32_t order_x{};
    int32_t order_z{};
    int32_t order_extra{};
    int32_t order_limit{};
    /// Bit pattern.
    uint32_t builder_worker{};
    uint32_t builder_traits{};
    /// Bit pattern.
    uint32_t built_income{};
    uint32_t built_traits{};
    uint8_t player_index{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    int32_t world_limit{};
    uint32_t world_tick{};
    int32_t world_width{};
    oa::test::Ref current_game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into air_repair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into air_repair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AirRepairCalled : uint8_t { air_repair_calls_activity, air_repair_calls_say, air_repair_calls_rebind, air_repair_calls_alloc, air_repair_calls_free, air_repair_calls_construct_goal, air_repair_calls_mark_reach, air_repair_calls_mark_heading, air_repair_calls_attach_goal, air_repair_calls_script_id, air_repair_calls_construct_order, air_repair_calls_queue_order, air_repair_calls_destroy_order, air_repair_calls_start_line, air_repair_calls_begin_flight, air_repair_calls_apply_help, air_repair_calls_cell_open, air_repair_calls_clear_weapons, air_repair_calls_prepare_site, air_repair_calls_place_unit, air_repair_calls_queue_named, air_repair_calls_adjust_heading, air_repair_calls_blocked_count, air_repair_calls_report_blocked, air_repair_calls_follow_near, air_repair_calls_advance_build, air_repair_calls_emit_spark, air_repair_calls_repair_allowed, air_repair_calls_apply_repair };

inline const auto& air_repair_cases = reference_file.cases<AirRepairCase, 35>("air_repair");
inline const auto& air_repair_changes = reference_file.changes<106>("air_repair");
inline const auto& air_repair_calls = reference_file.calls<AirRepairCalled, 13, 65>("air_repair");

// clang-format on
/// The two tables use the same buffers and calls, in the same order.
/// A change to a call in either table requires updating both descriptions.
constexpr std::string_view flight_calls[] = {
    "activity",
    "say",
    "rebind",
    "alloc",
    "free",
    "construct_goal",
    "mark_reach",
    "mark_heading",
    "attach_goal",
    "script_id",
    "construct_order",
    "queue_order",
    "destroy_order",
    "start_line",
    "begin_flight",
    "apply_help",
    "cell_open",
    "clear_weapons",
    "prepare_site",
    "place_unit",
    "queue_named",
    "adjust_heading",
    "blocked_count",
    "report_blocked",
    "follow_near",
    "advance_build",
    "emit_spark",
    "repair_allowed",
    "apply_repair"
};

/// Supplies the unit, site and player records and the replies to the outside calls.
template <class Case, class Call>
void set_flight_inputs(Rig& rig, const Case& c, const Call* calls) {
    rig.unit.seat = 1;
    rig.subject.seat = 1;
    rig.player.float_object = 1;
    rig.unit.motion = c.worker_motion;
    rig.unit.pos_x = c.worker_x;
    rig.unit.pos_y = 29;
    rig.unit.pos_z = c.worker_z;
    rig.unit.footprint_x = c.worker_foot;
    rig.unit.heading = 23;
    rig.unit.seat_byte = 3;
    rig.unit.stage = c.worker_stage;
    rig.unit.flags = c.worker_flags;
    rig.unit.activity = c.worker_activity;
    rig.subject.pos_x = c.subject_x;
    rig.subject.pos_y = 33;
    rig.subject.flags = c.subject_flags;
    rig.subject.health = c.subject_health;
    rig.subject.build_remaining = std::bit_cast<float>(c.subject_remaining);
    rig.order.state = c.order_state;
    rig.order.pieces = 128;
    rig.order.target = c.order_target.buffer == air_build_subject ? 2u : 0u;
    rig.order.pos_x = c.order_x;
    rig.order.pos_y = 41;
    rig.order.pos_z = c.order_z;
    rig.order.count = 1;
    rig.order.extra = c.order_extra;
    rig.order.limit = c.order_limit;
    rig.builder_def.worker_time = std::bit_cast<float>(c.builder_worker);
    rig.builder_def.trait_flags = c.builder_traits;
    rig.built_def.mogrium_income = std::bit_cast<float>(c.built_income);
    rig.built_def.trait_flags = c.built_traits;
    rig.pool.ratio = std::bit_cast<float>(c.pool_ratio);
    rig.player.index = c.player_index;
    rig.game->players[9].units_live = 1;
    rig.game->players[10].units_live = 1;
    rig.game->screen_div_x = c.world_width;
    rig.game->screen_div_y = 512;
    rig.game->altitude_limit = c.world_limit;
    rig.game->sim_tick = c.world_tick;
    rig.random_state = c.seed;
    rig.script_word = std::string_view(c.name) == "step refused" ? 0 : 3;
    int cells = 0;
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const auto& call = calls[i];
        const int32_t result = static_cast<int32_t>(call.result.offset);
        switch (static_cast<AirBuildCalled>(call.called)) {
        case air_build_calls_follow_near:
            rig.follow_result = result;
            break;
        case air_build_calls_cell_open:
            rig.cell_answer[cells++] = result;
            break;
        case air_build_calls_place_unit:
            rig.place_result = call.result.buffer == air_build_subject ? 2u : 0u;
            break;
        case air_build_calls_blocked_count:
            rig.blocked_count_result = static_cast<uint32_t>(result);
            break;
        case air_build_calls_report_blocked:
            rig.report_result = result;
            break;
        case air_build_calls_repair_allowed:
            rig.repair_ok = result;
            break;
        case air_build_calls_advance_build:
            rig.advance_result = result;
            break;
        default:
            break;
        }
    }
}

/// Checks the position passed to the goal and the order flags at the time of attachment.
void check_flight_point(const Rig& rig, std::string_view name, bool repair) {
    const auto& p = rig.goal_pos;
    if (name == "push")
        OA_CHECK(p.x == 50768640 && p.y == 29 && p.z == 8455680);
    else if (name == "narrow")
        OA_CHECK(p.x == -39781888 && p.y == 29 && p.z == 14696960);
    else if (name == "edge")
        OA_CHECK(p.x == 49658111 && p.y == 29 && p.z == 49658111);
    else if (name == "upper edge")
        OA_CHECK(p.x == -16103679 && p.y == 29 && p.z == -16103679);
    else if (name == "orbit")
        OA_CHECK(p.x == 575616 && p.y == 33 && p.z == 121152);
    else if (repair)
        OA_CHECK(p.x == 65536 && p.y == 33 && p.z == 0);
    else
        OA_CHECK(p.x == 3670016 && p.y == 41 && p.z == 10485760);
    const bool pushed =
        name == "push" || name == "edge" || name == "upper edge" || name == "narrow";
    OA_CHECK(rig.attach_flags == (pushed ? 0x780u : 0x80u));
}

/// Checks which line the pilot says. The air order sometimes changes the same
/// activity bit with and without a line.
std::string_view pilot_line(std::string_view name, bool repair) {
    if (repair)
        return name == "denied" ? "UNITCHATTER_REPAIRMISSIONFAILED"
                                : "UNITCHATTER_REPAIRSUNSUCCESSFULL";
    if (name == "wait 6")
        return "UNITCHATTER_WAITFORTARGETTOCLEAR";
    if (name == "wait 31" || name == "closed")
        return "UNITCHATTER_TARGETBLOCKED";
    if (name == "income high" || name == "past seat" || name == "no builder mark" ||
        name == "income no mark")
        return "UNITCHATTER_NOMOREUNITS";
    return "UNITCHATTER_CONSTRUCTIONTERMINATED";
}

/// Checks the order and changed bytes as well as call ordering and the arguments
/// visible at the module boundaries. Script kind lookup and queue links make the
/// effects of a direct order construction visible.
template <class Case, class Change, class Call>
void check_flight_case(const Case& c, const Change* changes, const Call* calls, bool repair) {
    Rig rig;
    set_flight_inputs(rig, c, calls);
    auto expected = rig.order;
    expected.target = c.order_token;
    auto worker = rig.unit;
    auto subject = rig.subject;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer == air_build_order && change.offset < sizeof expected)
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        else {
            OA_CHECK(change.buffer == air_build_store && change.offset == 4u);
            OA_CHECK(change.value == rig.script_word);
        }
    }
    // The two tables use a single target token. The fixture resolves it as slot 2.
    if (expected.target != 0) {
        OA_CHECK(expected.target == air_build_cases[0].order_token);
        expected.target = 2;
    }
    const int32_t result = repair ? rig.repair(c.reason) : rig.build(c.reason);
    OA_CHECK(result == c.result);
    OA_CHECK(rig.order.pieces == expected.pieces && rig.order.wake_tick == expected.wake_tick);
    OA_CHECK(std::memcmp(&rig.order, &expected, sizeof expected) == 0);
    OA_CHECK(rig.random_state == (c.seed_written ? c.seed_after : c.seed));

    std::vector<std::string_view> trace;
    const std::string_view name = c.name;
    int cell = 0;
    int spark = 0;
    const auto& made = rig.made[1];
    for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
        const auto& call = calls[i];
        const auto& a = call.arguments;
        const auto which = static_cast<AirBuildCalled>(call.called);
        switch (which) {
        case air_build_calls_alloc:
            OA_CHECK(a[0].offset == (c.worker_stage == 8 ? 114 : 54));
            continue;
        case air_build_calls_construct_order:
            trace.emplace_back("script_at");
            OA_CHECK(made.kind == static_cast<uint8_t>(a[1].offset));
            OA_CHECK(made.target == a[2].offset && made.pos_x == a[3].offset);
            OA_CHECK(made.pos_y == 0 && made.pos_z == 0);
            OA_CHECK(static_cast<uint32_t>(made.count) == a[4].offset);
            OA_CHECK(made.extra == a[5].offset && made.limit == a[6].offset);
            OA_CHECK(made.span_a == a[7].offset && made.span_b == a[8].offset);
            OA_CHECK(made.span_c == a[9].offset && made.span_d == a[10].offset);
            OA_CHECK(made.span_e == a[11].offset && made.span_f == a[12].offset);
            continue;
        case air_build_calls_queue_order:
            OA_CHECK(rig.order_used[1] == 1 && made.bound == 1);
            worker.node_list = 1;
            continue;
        case air_build_calls_destroy_order:
            OA_CHECK(made.kind == 0 && made.bound == 0);
            continue;
        case air_build_calls_free:
            OA_CHECK(rig.order_used[1] == 0);
            continue;
        case air_build_calls_apply_help:
            trace.emplace_back("script_at");
            OA_CHECK(rig.order.kind == static_cast<uint8_t>(a[1].offset));
            continue;
        case air_build_calls_queue_named:
            trace.emplace_back("script_at");
            OA_CHECK(rig.order_used[1] == 1 && made.kind == static_cast<uint8_t>(a[0].offset));
            OA_CHECK(made.bound == 313 && a[2].buffer == air_build_subject);
            // Queue mode zero inserts the interrupt order.
            OA_CHECK(a[7].offset == 0 && (made.marks & 0x1000u) != 0);
            subject.node_list = 1;
            if (a[3].buffer == air_build_worker)
                worker.callback_list = 1;
            OA_CHECK(made.target == worker.callback_list);
            OA_CHECK(made.pos_x == a[4].offset && made.pos_y == 0 && made.pos_z == 0);
            OA_CHECK(made.count == a[5].offset && made.extra == a[6].offset);
            OA_CHECK(made.limit == 0 && made.span_a == 0 && made.span_b == 0 && made.span_c == 0);
            OA_CHECK(made.span_d == 0 && made.span_e == 0 && made.span_f == 0);
            continue;
        case air_build_calls_activity:
            worker.activity = a[2].offset == 0 ? 0 : static_cast<uint8_t>(a[1].offset);
            OA_CHECK(rig.unit.activity == worker.activity);
            OA_CHECK(rig.activities == 1 && rig.activity_code[0] == a[1].offset);
            OA_CHECK(rig.activity_value[0] == a[2].offset);
            break;
        case air_build_calls_script_id:
            if (name == "unfinished")
                OA_CHECK(std::string_view(rig.script_name) == "VTOL_HelpBuild");
            else if (name == "placed")
                OA_CHECK(std::string_view(rig.script_name) == "GETBUILT");
            else if (name == "park" || name == "park grounded")
                OA_CHECK(std::string_view(rig.script_name) == "PARK");
            else
                OA_CHECK(std::string_view(rig.script_name) == "VTOL_StepOutNoFormation");
            break;
        case air_build_calls_say:
            OA_CHECK(rig.says == 1 && std::string_view(rig.said[0]) == pilot_line(name, repair));
            break;
        case air_build_calls_start_line:
            OA_CHECK(
                rig.line_script == a[0].offset && std::string_view(rig.line_name) == "MaybeBuilding"
            );
            OA_CHECK(rig.line_a == a[2].offset && rig.line_b == a[3].offset);
            break;
        case air_build_calls_begin_flight:
            OA_CHECK(a[2].offset == 0 && a[3].offset == 0);
            OA_CHECK(rig.flights == 1 && rig.motion.flags == 6);
            OA_CHECK(rig.played == "BeginFlight" && rig.posted == "BeginFlight");
            break;
        case air_build_calls_construct_goal:
            check_flight_point(rig, name, repair);
            break;
        case air_build_calls_mark_reach:
            OA_CHECK(rig.planted.flags == 0x30 && rig.planted.arrival_radius == a[1].offset);
            OA_CHECK(rig.planted.bearing == 0);
            continue;
        case air_build_calls_mark_heading:
            OA_CHECK(rig.planted.flags == 0x60 && rig.planted.bearing == a[1].offset);
            OA_CHECK(rig.planted.arrival_radius == 0);
            continue;
        case air_build_calls_attach_goal:
            OA_CHECK(rig.goal_token == 2 && rig.attached == 1);
            break;
        case air_build_calls_cell_open:
            OA_CHECK(rig.built_index == 1 && rig.cell_zero[cell] == a[1].offset);
            OA_CHECK(rig.cell_packed[cell] == a[2].offset);
            OA_CHECK(rig.cell_mark[cell] == a[3].offset && rig.cell_which[cell] == a[4].offset);
            ++cell;
            break;
        case air_build_calls_clear_weapons:
            OA_CHECK(rig.weapon_mode == a[1].offset);
            break;
        case air_build_calls_prepare_site:
            OA_CHECK(rig.built_index == 1);
            break;
        case air_build_calls_place_unit:
            OA_CHECK(rig.place_seat == 3 && rig.place_type == a[1].offset);
            OA_CHECK(
                rig.place_x == a[2].offset && rig.place_y == a[3].offset &&
                rig.place_z == a[4].offset
            );
            for (int k = 0; k < 5; ++k)
                OA_CHECK(rig.place_tail[k] == a[5 + k].offset);
            break;
        case air_build_calls_rebind:
            OA_CHECK(rig.rebound == (a[1].buffer == air_build_subject ? 2u : 0u));
            break;
        case air_build_calls_adjust_heading:
            OA_CHECK(rig.adjusted == a[2].offset);
            break;
        case air_build_calls_blocked_count:
            OA_CHECK(rig.blocked_seat == a[0].offset && rig.blocked_type == a[1].offset);
            break;
        case air_build_calls_report_blocked:
            OA_CHECK(rig.report_seat == a[0].offset && rig.report_type == 1);
            OA_CHECK(rig.reported_count == a[2].offset);
            break;
        case air_build_calls_follow_near:
            OA_CHECK(rig.follow_limit == a[2].offset);
            break;
        case air_build_calls_advance_build:
            OA_CHECK(std::bit_cast<uint32_t>(rig.advanced) == a[2].offset);
            break;
        case air_build_calls_emit_spark:
            OA_CHECK(rig.spark_machine[spark] == a[0].offset);
            OA_CHECK(rig.spark_code[spark] == a[1].offset && rig.spark_tail[spark] == a[2].offset);
            ++spark;
            break;
        case air_build_calls_repair_allowed:
            break;
        case air_build_calls_apply_repair:
            OA_CHECK(
                std::bit_cast<uint32_t>(rig.repaired) == a[2].offset &&
                rig.repair_tail == a[3].offset
            );
            break;
        }
        trace.emplace_back(flight_calls[which]);
    }
    OA_CHECK(rig.trace == trace);
    OA_CHECK(std::memcmp(&worker, &rig.unit, sizeof worker) == 0);
    OA_CHECK(std::memcmp(&subject, &rig.subject, sizeof subject) == 0);
}

/// Runs takeoff and the first climb with the movement routines active.
void check_flight_effects() {
    for (const auto& c : flight_effects_cases) {
        Rig rig;
        for (const auto& input : air_build_cases) {
            if (std::string_view(input.name) == c.name)
                set_flight_inputs(rig, input, air_build_calls);
        }
        OA_CHECK(rig.order.state == c.order_state);
        rig.order.bound = c.order_bound;
        rig.motion.flags = c.motion_flags;
        auto expected_order = rig.order;
        auto expected_motion = rig.motion;
        VtolGoal expected_goal{};
        expected_goal.owner = {2, rig.order.self};
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = flight_effects_changes[i];
            if (change.buffer == flight_effects_order)
                reinterpret_cast<unsigned char*>(&expected_order)[change.offset] = change.value;
            else if (change.buffer == flight_effects_motion)
                reinterpret_cast<unsigned char*>(&expected_motion)[change.offset] = change.value;
            else {
                OA_CHECK(
                    change.buffer == flight_effects_store && change.offset < sizeof expected_goal
                );
                // The first eight bytes are the method and navigator references.
                if (change.offset >= 8 && change.offset < sizeof expected_goal)
                    reinterpret_cast<unsigned char*>(&expected_goal)[change.offset] = change.value;
            }
        }
        OA_CHECK(rig.build(c.reason) == c.result);
        OA_CHECK(std::memcmp(&rig.order, &expected_order, sizeof expected_order) == 0);
        OA_CHECK(std::memcmp(&rig.motion, &expected_motion, sizeof expected_motion) == 0);
        std::vector<FlightEffectsCalled> effects;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = flight_effects_calls[i];
            if (call.called == flight_effects_calls_alloc) {
                OA_CHECK(call.arguments[0].offset == 54 && rig.goal_token == 2);
                continue;
            }
            effects.push_back(call.called);
        }
        OA_CHECK(rig.effects == effects);
        if (c.order_state == 1) {
            OA_CHECK(std::memcmp(&rig.planted, &expected_goal, sizeof expected_goal) == 0);
            OA_CHECK(
                rig.goal_pos.x == expected_goal.position_x &&
                rig.goal_pos.y == expected_goal.position_y &&
                rig.goal_pos.z == expected_goal.position_z
            );
        }
    }
}

/// Checks every build and repair phase and the decisions before each phase.
void check_flight_cases() {
    for (const auto& c : air_build_cases)
        check_flight_case(c, air_build_changes, air_build_calls, false);
    for (const auto& c : air_repair_cases)
        check_flight_case(c, air_repair_changes, air_repair_calls, true);
}

} // namespace

int main() {
    check_small_cases();
    oa::test::expect_abort("missing call: advance_build\n", abort_missing);
    check_seat_squads();
    oa::test::expect_abort("list full: seat squad helpers\n", abort_squads);
    check_store_slots();
    oa::test::expect_abort("list full: goal\n", abort_goals);
    oa::test::expect_abort("list full: order\n", abort_orders);
    check_flight_cases();
    check_flight_effects();
    return oa::test::check_exit_status();
}
