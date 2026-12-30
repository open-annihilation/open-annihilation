// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece queue, the step, and the self-destruct order.

#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/kingdoms/sim/orders/landing_orders.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <source_location>
#include <string>

namespace {

namespace orders = oa::kingdoms::sim::orders;
using orders::KingdomsOrder;
using orders::OrderPieceEnv;
using orders::SelectedUnits;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x00001000u;
constexpr uint32_t k_flagged_script = 0x00020000u;
constexpr uint32_t k_keep = 0x4u;
constexpr uint32_t k_not_head = 0x8000u;
constexpr uint32_t k_typed = 0x2000u;
constexpr uint32_t k_clear = 0x00200000u;
constexpr uint32_t k_follow = 0x00400000u;
constexpr int32_t k_cap = 10000000;
constexpr int32_t k_force = -10000000;

struct World {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::unique_ptr<KingdomsUnitDef> def = std::make_unique<KingdomsUnitDef>();
    KingdomsPlayer player{};
    KingdomsUnit units[2]{};
    KingdomsUnit& unit = units[0];
    KingdomsUnit& extra = units[1];
    KingdomsOrder pieces[8]{};
    uint8_t used[8]{};
    orders::OrderPieceStore store{};
    orders::ScriptKind scripts[256]{};
    orders::OrderQueueEnv queue{};
    orders::IssueOrderHooks issue{};
    orders::IssueTables tables{};
    orders::UnitList collected{}, local{};
    uint32_t crt_seed = 1;
    int signals = 0;
    int drops = 0;
    int pickup_names = 0;
    OrderPieceEnv env{};
    uint32_t draw = 1;
    bool no_player = false;
    bool no_def = false;
    int fills = 0;
    uint32_t gates_seen[4]{}, wake_marks_seen[4]{}, masks_seen[4]{}, args_seen[4]{};
    uint8_t kinds_seen[4]{};
    oa_ref32 carrier_ref{};

    int handler_calls = 0;
    int32_t handler_results[4]{7, 7, 7, 7};
    int handler_result_count = 1;
    int handler_result_index = 0;
    uint32_t last_mask = 0;
    uint8_t steps_seen[4]{};

    int chooses = 0;
    uint8_t order_id = 9;
    uint8_t move_id = 3;
    int name_lookups = 0;
    std::string last_name;
    uint8_t name_id = 4;
    int selected_count = 0;
    KingdomsUnit* selected[500]{};
    std::string lookup_key;
    const char* lookup_text = "posted-line";
    int posts = 0;
    std::string posted_text;
    uint32_t posted_kind = 0;
    uint32_t posted_zero = 1;
    uint8_t posted_seat = 0;
    bool clear_alive = false;

    World() {
        store = {pieces, used, 8};
        unit.flags = k_alive;
        player.occupied = 1;
        player.status = 1;
        game->unit_array_begin = 0x12345678;
        game->unit_array_end = 0x123457b0;
        game->sim_tick = 100;
        scripts[6].marks = 0x200;
        scripts[9].marks = 0x200;
        queue.game = game.get();
        queue.units = units;
        queue.unit_count = 2;
        queue.orders = &store;
        queue.hooks.context = this;
        queue.hooks.script_at = on_script;
        queue.hooks.player_from_ref = [](void* c, oa_ref32) { return &self(c)->player; };
        queue.hooks.signal_effect = [](void* c, KingdomsUnit& owner, int32_t code) {
            auto& w = *self(c);
            OA_CHECK(&owner == &w.unit && code == 3);
            ++w.signals;
        };
        queue.hooks.kind_for_name = [](void* c, const char* name) -> uint8_t {
            auto& w = *self(c);
            OA_CHECK(std::strcmp(name, w.pickup_names == 0 ? "GROUND_PICKUP" : "VTOL_PICKUP") == 0);
            ++w.pickup_names;
            return 0;
        };
        queue.hooks.drop_marked_orders = [](void* c, KingdomsUnit& owner, int32_t flag) {
            auto& w = *self(c);
            OA_CHECK(&owner == &w.unit && flag == 0);
            ++w.drops;
            orders::sim_drop_order_pieces(owner, static_cast<uint32_t>(flag), w.env);
        };
        tables.units = units;
        tables.unit_count = 2;
        tables.definitions = def.get();
        tables.definition_count = 1;
        tables.scripts = scripts;
        tables.nodes = pieces;
        tables.node_count = 8;
        issue.envs.queue = &queue;
        env.queue = &queue;
        env.issue_tables = &tables;
        env.issue_hooks = &issue;
        env.collected = &collected;
        env.local_units = &local;
        env.crt_seed = &crt_seed;
        env.draw_state = &draw;
        env.hooks.context = this;
        env.hooks.script_by_kind = &World::on_script;
        env.hooks.script_id_by_name = &World::on_name;
        env.hooks.run_handler = &World::on_handler;
        env.hooks.unit_for_ref = [](void* c, oa_ref32 ref) {
            self(c)->carrier_ref = ref;
            return &self(c)->extra;
        };
        extra.flags = k_alive;
        player.units_live = 1;
        player.allied[0] = 1;
        def->capability_flags = OA_KINGDOMS_CAP_CAN_MOVE;
        env.choice.context = this;
        env.choice.definition_of = [](void* c, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return self(c)->def.get();
        };
        env.choice.seat_of = [](void* c, const KingdomsUnit&) { return &self(c)->player; };
        env.choice.can_help_build =
            [](void* c, const KingdomsUnit& owner, const KingdomsUnit& target) -> int32_t {
            OA_CHECK(&owner == &self(c)->unit && &target == &self(c)->extra);
            return 1;
        };
        env.choice.script_index = [](void* c, const char* name) {
            auto& world = *self(c);
            ++world.chooses;
            if (std::strcmp(name, "HELPBUILD") == 0)
                return world.order_id;
            OA_CHECK(std::strcmp(name, "QMOVE") == 0 || std::strcmp(name, "MOVE_GROUND") == 0);
            return world.move_id;
        };
        env.hooks.definition = &World::on_definition;
        env.hooks.player_for_seat = &World::on_player;
        env.hooks.fill_selected = &World::on_fill;
        env.hooks.lookup_text = &World::on_lookup;
        env.hooks.post_text = &World::on_post;
    }

    void select_one(uint8_t seat, uint32_t keys) {
        unit.flags |= orders::k_order_selected;
        game->local_seat = seat;
        game->players[seat].units_begin = game->unit_array_begin;
        game->players[seat].units_end = game->unit_array_begin;
        game->mouse_keys = keys;
        selected_count = 1;
        selected[0] = &unit;
    }

    void place(uint32_t slot, uint8_t kind, uint32_t next) {
        used[slot] = 1;
        pieces[slot].kind = kind;
        pieces[slot].next = next;
        pieces[slot].wake_tick = 0xffffffffu;
    }

    static World* self(void* context) { return static_cast<World*>(context); }

    static const orders::ScriptKind* on_script(void* context, uint8_t kind) {
        return &self(context)->scripts[kind];
    }

    static uint8_t on_name(void* context, const char* name) {
        World* world = self(context);
        world->last_name = name;
        world->name_lookups += 1;
        return world->name_id;
    }

    static int32_t on_handler(
        void* context,
        const orders::ScriptKind&,
        uint32_t argument,
        KingdomsOrder& piece,
        uint32_t mask
    ) {
        World* world = self(context);
        const int call = world->handler_calls;
        if (call < 4) {
            world->steps_seen[call] = piece.state;
            world->gates_seen[call] = piece.pieces;
            world->wake_marks_seen[call] = piece.tail_a;
            world->masks_seen[call] = mask;
            world->args_seen[call] = argument;
            world->kinds_seen[call] = piece.kind;
        }
        world->last_mask = mask;
        world->handler_calls += 1;
        if (world->clear_alive) {
            world->unit.flags = 0;
        }
        const int index = world->handler_result_index;
        if (index + 1 < world->handler_result_count) {
            world->handler_result_index += 1;
        }
        return world->handler_results[index];
    }

    static const KingdomsUnitDef* on_definition(void* context, oa_ref32) {
        World* world = self(context);
        return world->no_def ? nullptr : world->def.get();
    }

    static const KingdomsPlayer* on_player(void* context, oa_ref32) {
        World* world = self(context);
        return world->no_player ? nullptr : &world->player;
    }

    static void
    on_fill(void* context, void* output, orders::OrderPieceHooks::AppendSelected append) {
        World* world = self(context);
        ++world->fills;
        for (int index = 0; index < world->selected_count; ++index) {
            append(output, world->selected[index]);
        }
    }

    static const char* on_lookup(void* context, const char* key) {
        World* world = self(context);
        world->lookup_key = key;
        return world->lookup_text;
    }

    static void
    on_post(void* context, const char* text, uint32_t kind, uint32_t zero, uint8_t seat) {
        World* world = self(context);
        world->posts += 1;
        world->posted_text = text;
        world->posted_kind = kind;
        world->posted_zero = zero;
        world->posted_seat = seat;
    }
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/order_pieces_test.txt"
};

enum UnitChatBuffer : int8_t {
    unit_chat_unit,
    unit_chat_game,
    unit_chat_settings,
    unit_chat_interface,
    unit_chat_key,
    unit_chat_line
};

struct UnitChatCase {
    const char* name{};
    oa::test::Ref actor{};
    oa::test::Ref label{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_flags{};
    uint8_t game_local{};
    oa::test::Ref settings_options{};
    uint8_t interface_level{};
    oa::test::Ref session{};
    oa::test::Ref preferences{};
    /// Index into unit_chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitChatCalled : uint8_t { unit_chat_calls_lookup, unit_chat_calls_post };

inline const auto& unit_chat_cases = reference_file.cases<UnitChatCase, 8>("unit_chat");
inline const auto& unit_chat_calls = reference_file.calls<UnitChatCalled, 4, 8>("unit_chat");

const char* chat_text(oa::test::Ref ref) {
    if (ref.buffer == unit_chat_key)
        return "UNITCHATTER_CONSTRUCTIONSTOPPED";
    if (ref.buffer == unit_chat_line)
        return "Construction stopped";
    OA_CHECK(ref.buffer == -1 && ref.offset == 0);
    return nullptr;
}

void check_unit_chat() {
    World world;
    for (const auto& c : unit_chat_cases) {
        auto& unit = world.unit;
        unit.slot_index = c.unit_slot;
        unit.seat_byte = c.unit_seat;
        unit.flags = c.unit_flags;
        world.game->local_seat = c.game_local;
        const auto before = unit;

        struct Calls {
            uint32_t next;
            uint32_t end;
        } calls{c.first_call, c.first_call + c.call_count};

        orders::OrderPieceHooks hooks{};
        hooks.context = &calls;
        hooks.lookup_text = [](void* context, const char* key) -> const char* {
            auto& log = *static_cast<Calls*>(context);
            OA_CHECK(log.next < log.end);
            if (log.next >= log.end)
                return nullptr;
            const auto& call = unit_chat_calls[log.next++];
            OA_CHECK(call.called == unit_chat_calls_lookup);
            OA_CHECK(key == chat_text(call.arguments[0]));
            return chat_text(call.result);
        };
        hooks.post_text =
            [](void* context, const char* text, uint32_t kind, uint32_t code, uint8_t seat) {
                auto& log = *static_cast<Calls*>(context);
                OA_CHECK(log.next < log.end);
                if (log.next >= log.end)
                    return;
                const auto& call = unit_chat_calls[log.next++];
                OA_CHECK(call.called == unit_chat_calls_post);
                OA_CHECK(text == chat_text(call.arguments[0]));
                OA_CHECK(kind == call.arguments[1].offset);
                OA_CHECK(code == static_cast<uint16_t>(call.arguments[2].offset));
                OA_CHECK(seat == call.arguments[3].offset);
            };
        orders::sim_send_local_unit_chat(
            *world.game, unit, chat_text(c.label), c.interface_level, hooks
        );
        OA_CHECK(calls.next == calls.end);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
        OA_CHECK(world.game->local_seat == c.game_local);
    }
}

enum AdjustPieceCountBuffer : int8_t {
    adjust_piece_count_unit,
    adjust_piece_count_piece,
    adjust_piece_count_scripts
};

struct AdjustPieceCountCase {
    uint32_t type_word{};
    oa::test::Ref owner{};
    uint32_t parameter{};
    int32_t amount{};
    oa::test::Ref unit_head{};
    uint8_t piece_kind{};
    int32_t piece_count{};
    int32_t piece_extra{};
    oa::test::Ref table{};
    /// Index into adjust_piece_count_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& adjust_piece_count_cases =
    reference_file.cases<AdjustPieceCountCase, 8>("adjust_piece_count");
inline const auto& adjust_piece_count_changes = reference_file.changes<4>("adjust_piece_count");

enum ClearPieceBitBuffer : int8_t { clear_piece_bit_piece };

struct ClearPieceBitCase {
    uint32_t ignored{};
    oa::test::Ref order{};
    uint32_t piece_marks{};
    uint32_t result{};
    /// Index into clear_piece_bit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_piece_bit_cases =
    reference_file.cases<ClearPieceBitCase, 5>("clear_piece_bit");
inline const auto& clear_piece_bit_changes = reference_file.changes<3>("clear_piece_bit");

enum CurrentPieceFlagsBuffer : int8_t { current_piece_flags_unit, current_piece_flags_piece };

struct CurrentPieceFlagsCase {
    oa::test::Ref owner{};
    oa::test::Ref unit_head{};
    uint32_t piece_marks{};
    uint32_t piece_target{};
    uint32_t result{};
};

inline const auto& current_piece_flags_cases =
    reference_file.cases<CurrentPieceFlagsCase, 6>("current_piece_flags");

enum DropOrderPiecesBuffer : int8_t { drop_order_pieces_unit, drop_order_pieces_piece };

struct DropOrderPiecesCase {
    oa::test::Ref owner{};
    uint32_t flag{};
    oa::test::Ref unit_head{};
    uint32_t piece_marks{};
    /// Index into drop_order_pieces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_order_pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DropOrderPiecesCalled : uint8_t {
    drop_order_pieces_calls_destroy,
    drop_order_pieces_calls_release
};

inline const auto& drop_order_pieces_cases =
    reference_file.cases<DropOrderPiecesCase, 2>("drop_order_pieces");
inline const auto& drop_order_pieces_changes = reference_file.changes<2>("drop_order_pieces");
inline const auto& drop_order_pieces_calls =
    reference_file.calls<DropOrderPiecesCalled, 1, 2>("drop_order_pieces");

enum FindPieceBuffer : int8_t { find_piece_unit, find_piece_piece, find_piece_scripts };

struct FindPieceCase {
    oa::test::Ref owner{};
    uint32_t type_word{};
    oa::test::Ref unit_head{};
    uint8_t piece_kind{};
    uint32_t scripts_marks{};
    oa::test::Ref table{};
    oa::test::Ref result{};
};

inline const auto& find_piece_cases = reference_file.cases<FindPieceCase, 3>("find_piece");

struct OrderCodePassesCase {
    uint32_t code{};
    uint32_t result{};
};

inline const auto& order_code_passes_cases =
    reference_file.cases<OrderCodePassesCase, 15>("order_code_passes");

struct OrderSelfDestructCase {
    uint32_t ignored{};
    /// Index into order_self_destruct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OrderSelfDestructCalled : uint8_t {
    order_self_destruct_calls_fill,
    order_self_destruct_calls_finish
};

inline const auto& order_self_destruct_cases =
    reference_file.cases<OrderSelfDestructCase, 1>("order_self_destruct");
inline const auto& order_self_destruct_calls =
    reference_file.calls<OrderSelfDestructCalled, 1, 2>("order_self_destruct");

enum QueueBecarriedBuffer : int8_t { queue_becarried_unit };

struct QueueBecarriedCase {
    oa::test::Ref owner{};
    uint32_t unit_carrier{};
};

inline const auto& queue_becarried_cases =
    reference_file.cases<QueueBecarriedCase, 1>("queue_becarried");

enum QueueTypedPieceBuffer : int8_t { queue_typed_piece_unit, queue_typed_piece_piece };

struct QueueTypedPieceCase {
    oa::test::Ref owner{};
    uint32_t type_word{};
    uint32_t piece_marks{};
    /// Index into queue_typed_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into queue_typed_piece_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum QueueTypedPieceCalled : uint8_t {
    queue_typed_piece_calls_allocate,
    queue_typed_piece_calls_construct,
    queue_typed_piece_calls_queue
};

inline const auto& queue_typed_piece_cases =
    reference_file.cases<QueueTypedPieceCase, 2>("queue_typed_piece");
inline const auto& queue_typed_piece_changes = reference_file.changes<2>("queue_typed_piece");
inline const auto& queue_typed_piece_calls =
    reference_file.calls<QueueTypedPieceCalled, 13, 3>("queue_typed_piece");

enum SleepPieceBuffer : int8_t { sleep_piece_piece, sleep_piece_game };

struct SleepPieceCase {
    oa::test::Ref order{};
    uint32_t delay{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into sleep_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& sleep_piece_cases = reference_file.cases<SleepPieceCase, 3>("sleep_piece");
inline const auto& sleep_piece_changes = reference_file.changes<5>("sleep_piece");

enum StepOrderBuffer : int8_t { step_order_unit, step_order_piece, step_order_game };

struct StepOrderCase {
    oa::test::Ref owner{};
    oa::test::Ref unit_head{};
    uint32_t unit_flags{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    /// Index into step_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& step_order_cases = reference_file.cases<StepOrderCase, 4>("step_order");
inline const auto& step_order_changes = reference_file.changes<5>("step_order");

enum StepQueuedPiecesBuffer : int8_t {
    step_queued_pieces_unit,
    step_queued_pieces_piece,
    step_queued_pieces_game,
    step_queued_pieces_scripts
};

struct StepQueuedPiecesCase {
    oa::test::Ref owner{};
    oa::test::Ref unit_head{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint8_t piece_state{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    uint32_t game_tick{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    uint32_t draw{};
    bool draw_written{};
    uint32_t draw_after{};
    /// Index into step_queued_pieces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_queued_pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepQueuedPiecesCalled : uint8_t { step_queued_pieces_calls_handler };

inline const auto& step_queued_pieces_cases =
    reference_file.cases<StepQueuedPiecesCase, 2>("step_queued_pieces");
inline const auto& step_queued_pieces_changes = reference_file.changes<2>("step_queued_pieces");
inline const auto& step_queued_pieces_calls =
    reference_file.calls<StepQueuedPiecesCalled, 3, 2>("step_queued_pieces");

// clang-format off
enum SelfGestureBuffer : int8_t { self_gesture_game, self_gesture_unit, self_gesture_scripts, self_gesture_list, self_gesture_text, self_gesture_piece, self_gesture_player };

struct SelfGestureCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    oa::test::Ref list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into self_gesture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into self_gesture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelfGestureCalled : uint8_t { self_gesture_calls_fill, self_gesture_calls_name, self_gesture_calls_issue, self_gesture_calls_text_lookup, self_gesture_calls_post, self_gesture_calls_finish, self_gesture_calls_release, self_gesture_calls_signal };

inline const auto& self_gesture_cases = reference_file.cases<SelfGestureCase, 6>("self_gesture");
inline const auto& self_gesture_changes = reference_file.changes<19>("self_gesture");
inline const auto& self_gesture_calls = reference_file.calls<SelfGestureCalled, 7, 30>("self_gesture");

enum SelfIssueBuffer : int8_t { self_issue_game, self_issue_unit, self_issue_scripts, self_issue_list, self_issue_text, self_issue_piece, self_issue_player, self_issue_defn };

struct SelfIssueCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    oa::test::Ref list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into self_issue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelfIssueCalled : uint8_t { self_issue_calls_fill, self_issue_calls_name, self_issue_calls_text_lookup, self_issue_calls_post, self_issue_calls_finish, self_issue_calls_release, self_issue_calls_signal, self_issue_calls_rand_draw, self_issue_calls_pickup };

inline const auto& self_issue_cases = reference_file.cases<SelfIssueCase, 3>("self_issue");
inline const auto& self_issue_calls = reference_file.calls<SelfIssueCalled, 10, 21>("self_issue");

enum SelfQueueBuffer : int8_t { self_queue_game, self_queue_unit, self_queue_scripts, self_queue_list, self_queue_text, self_queue_piece, self_queue_player, self_queue_defn, self_queue_prior };

struct SelfQueueCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    oa::test::Ref list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t prior_kind{};
    oa::test::Ref prior_bound{};
    uint32_t prior_marks{};
    oa::test::Ref prior_next{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into self_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into self_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SelfQueueCalled : uint8_t { self_queue_calls_fill, self_queue_calls_name, self_queue_calls_text_lookup, self_queue_calls_post, self_queue_calls_finish, self_queue_calls_release, self_queue_calls_signal, self_queue_calls_rand_draw, self_queue_calls_allocate };

inline const auto& self_queue_cases = reference_file.cases<SelfQueueCase, 3>("self_queue");
inline const auto& self_queue_changes = reference_file.changes<73>("self_queue");
inline const auto& self_queue_calls = reference_file.calls<SelfQueueCalled, 4, 29>("self_queue");

enum TypedQueueBuffer : int8_t { typed_queue_game, typed_queue_unit, typed_queue_scripts, typed_queue_piece, typed_queue_player };

struct TypedQueueCase {
    oa::test::Ref owner{};
    uint32_t type_word{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into typed_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into typed_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TypedQueueCalled : uint8_t { typed_queue_calls_allocate, typed_queue_calls_release, typed_queue_calls_signal };

inline const auto& typed_queue_cases = reference_file.cases<TypedQueueCase, 4>("typed_queue");
inline const auto& typed_queue_changes = reference_file.changes<63>("typed_queue");
inline const auto& typed_queue_calls = reference_file.calls<TypedQueueCalled, 1, 4>("typed_queue");

enum FailedCarrierBuffer : int8_t { failed_carrier_game, failed_carrier_unit, failed_carrier_scripts, failed_carrier_piece, failed_carrier_player };

struct FailedCarrierCase {
    oa::test::Ref owner{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into failed_carrier_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into failed_carrier_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FailedCarrierCalled : uint8_t { failed_carrier_calls_allocate, failed_carrier_calls_release, failed_carrier_calls_signal, failed_carrier_calls_missing };

inline const auto& failed_carrier_cases = reference_file.cases<FailedCarrierCase, 1>("failed_carrier");
inline const auto& failed_carrier_changes = reference_file.changes<14>("failed_carrier");
inline const auto& failed_carrier_calls = reference_file.calls<FailedCarrierCalled, 2, 3>("failed_carrier");

enum IdleMissionBuffer : int8_t { idle_mission_game, idle_mission_unit, idle_mission_scripts, idle_mission_piece, idle_mission_player, idle_mission_defn };

struct IdleMissionCase {
    oa::test::Ref owner{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t defn_mission{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into idle_mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into idle_mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum IdleMissionCalled : uint8_t { idle_mission_calls_allocate, idle_mission_calls_signal, idle_mission_calls_release };

inline const auto& idle_mission_cases = reference_file.cases<IdleMissionCase, 3>("idle_mission");
inline const auto& idle_mission_changes = reference_file.changes<44>("idle_mission");
inline const auto& idle_mission_calls = reference_file.calls<IdleMissionCalled, 1, 2>("idle_mission");

enum FullSelectionBuffer : int8_t { full_selection_game, full_selection_unit, full_selection_scripts, full_selection_list, full_selection_text, full_selection_piece, full_selection_player };

struct FullSelectionCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t unit_flags{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_flagged{};
    oa::test::Ref unit_seat{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
    uint32_t scripts_marks{};
    oa::test::Ref list_entry[500]{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    oa::test::Ref piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref match{};
    oa::test::Ref table{};
    /// Index into full_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into full_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FullSelectionCalled : uint8_t { full_selection_calls_fill, full_selection_calls_name, full_selection_calls_issue, full_selection_calls_text_lookup, full_selection_calls_post, full_selection_calls_finish, full_selection_calls_release, full_selection_calls_signal };

inline const auto& full_selection_cases = reference_file.cases<FullSelectionCase, 1>("full_selection");
inline const auto& full_selection_changes = reference_file.changes<9>("full_selection");
inline const auto& full_selection_calls = reference_file.calls<FullSelectionCalled, 2, 5>("full_selection");

// clang-format on

template <class Case, class Change>
void check_piece_changes(
    const Case& row,
    const Change* changes,
    int8_t buffer,
    orders::KingdomsOrder before,
    const orders::KingdomsOrder& after
) {
    auto* bytes = reinterpret_cast<unsigned char*>(&before);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(before));
        if (change.offset < sizeof(before)) {
            bytes[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof(before)) == 0);
}

template <class Case, class Query>
void check_head_case(const Case& row, Query query) {
    World world;
    if (row.unit_head.buffer >= 0) {
        world.unit.node_list = 1;
        world.used[1] = 1;
        world.pieces[1].marks = row.piece_marks;
        world.pieces[1].target = row.piece_target;
    }
    const auto before = world.pieces[1];
    OA_CHECK(query(row.owner.buffer >= 0 ? &world.unit : nullptr, world.store) == row.result);
    OA_CHECK(std::memcmp(&before, &world.pieces[1], sizeof(before)) == 0);
}

void check_reference_pieces() {
    for (const auto& row : order_code_passes_cases) {
        OA_CHECK(orders::sim_order_code_passes(row.code) == row.result);
    }
    for (const auto& row : clear_piece_bit_cases) {
        orders::KingdomsOrder piece{};
        piece.marks = row.piece_marks;
        const auto before = piece;
        OA_CHECK(orders::sim_clear_piece_bit(row.ignored, piece) == row.result);
        check_piece_changes(row, clear_piece_bit_changes, clear_piece_bit_piece, before, piece);
    }
    for (const auto& row : current_piece_flags_cases) {
        check_head_case(row, orders::sim_current_piece_flags);
    }
    for (const auto& row : sleep_piece_cases) {
        World world;
        world.game->sim_tick = row.game_tick;
        orders::KingdomsOrder piece{};
        piece.pieces = row.piece_gate;
        piece.wake_tick = row.piece_wake;
        const auto before = piece;
        orders::sim_sleep_piece(piece, row.delay, *world.game);
        check_piece_changes(row, sleep_piece_changes, sleep_piece_piece, before, piece);
    }
    for (const auto& row : adjust_piece_count_cases) {
        World world;
        world.unit.node_list = 1;
        world.used[1] = 1;
        auto& piece = world.pieces[1];
        piece.kind = row.piece_kind;
        piece.count = row.piece_count;
        piece.extra = row.piece_extra;
        const auto before = piece;
        orders::sim_adjust_piece_count(
            world.unit, row.type_word, row.parameter, row.amount, world.env
        );
        check_piece_changes(
            row, adjust_piece_count_changes, adjust_piece_count_piece, before, piece
        );
        OA_CHECK(world.unit.node_list == 1u);
        OA_CHECK(world.store.cursor == 0 && world.used[1] == 1);
    }
}

void check_reference_steps() {
    for (const auto& row : find_piece_cases) {
        World world;
        world.unit.node_list = 1;
        world.place(1, row.piece_kind, 0);
        world.scripts[static_cast<uint8_t>(row.type_word)].marks = row.scripts_marks;
        auto* expected = row.result.buffer == find_piece_piece ? &world.pieces[1] : nullptr;
        OA_CHECK(orders::sim_find_piece(world.unit, row.type_word, world.env) == expected);
    }
    for (const auto& row : drop_order_pieces_cases) {
        World world;
        world.unit.node_list = 1;
        world.used[1] = 1;
        world.pieces[1].marks = row.piece_marks;
        orders::sim_drop_order_pieces(world.unit, row.flag, world.env);
        // The list head is a slot. Clearing the reference clears the entire slot number.
        OA_CHECK(world.unit.node_list == (row.change_count == 0 ? 1u : 0u));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = drop_order_pieces_changes[row.first_change + i];
            OA_CHECK(change.buffer == drop_order_pieces_unit);
            OA_CHECK(change.offset >= offsetof(KingdomsUnit, node_list));
            OA_CHECK(change.offset < offsetof(KingdomsUnit, node_list) + sizeof(oa_ref32));
            OA_CHECK(world.unit.node_list == change.value);
        }
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = drop_order_pieces_calls[row.first_call + i];
            OA_CHECK(call.arguments[0].buffer == drop_order_pieces_piece);
            if (call.called == drop_order_pieces_calls_destroy) {
                OA_CHECK(world.used[1] == 0 && world.pieces[1].marks == row.piece_marks);
            } else {
                OA_CHECK(world.used[1] == 0);
            }
        }
        if (row.call_count == 0) {
            OA_CHECK(world.used[1] == 1);
        }
    }
    for (const auto& row : step_order_cases) {
        World world;
        world.game->sim_tick = row.game_tick;
        world.unit.flags = row.unit_flags;
        world.unit.node_list = 1;
        world.used[1] = 1;
        auto& piece = world.pieces[1];
        piece.pieces = row.piece_gate;
        piece.wake_tick = row.piece_wake;
        const auto before = piece;
        orders::sim_step_order(world.unit, world.env);
        check_piece_changes(row, step_order_changes, step_order_piece, before, piece);
        OA_CHECK(world.handler_calls == 0);
    }
    for (const auto& row : step_queued_pieces_cases) {
        World world;
        world.game->sim_tick = row.game_tick;
        world.draw = row.draw;
        world.unit.flagged_node_list = 1;
        world.place(1, row.piece_kind, 0);
        auto& piece = world.pieces[1];
        piece.pieces = row.piece_gate;
        piece.wake_tick = row.piece_wake;
        piece.state = row.piece_state;
        piece.marks = row.piece_marks;
        const auto before = piece;
        world.handler_result_count = static_cast<int>(row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = step_queued_pieces_calls[row.first_call + i];
            world.handler_results[i] = static_cast<int32_t>(call.result.offset);
        }
        orders::sim_step_queued_pieces(world.unit, world.env);
        check_piece_changes(
            row, step_queued_pieces_changes, step_queued_pieces_piece, before, piece
        );
        OA_CHECK(world.draw == (row.draw_written ? row.draw_after : row.draw));
        OA_CHECK(world.handler_calls == static_cast<int>(row.call_count));
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = step_queued_pieces_calls[row.first_call + i];
            OA_CHECK(piece.bound == call.arguments[0].offset);
            OA_CHECK(call.arguments[1].buffer == step_queued_pieces_piece);
            OA_CHECK(world.last_mask == call.arguments[2].offset);
        }
    }
}

// Link tokens in the queue are slots. The method words belong to the object's
// own dispatch tables, while the bound unit, self and next are checked as links.
template <class Case, class Change>
void check_order_fields(
    const Case& row,
    const Change* changes,
    int8_t buffer,
    KingdomsOrder expected,
    KingdomsOrder actual
) {
    auto* bytes = reinterpret_cast<unsigned char*>(&expected);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == buffer && change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
    expected.method = 0;
    expected.callback_method = 0;
    expected.bound = 0;
    actual.bound = 0;
    expected.self = 0;
    actual.self = 0;
    expected.next = 0;
    actual.next = 0;
    OA_CHECK(std::memcmp(&expected, &actual, sizeof actual) == 0);
}

template <class Case>
void select_recorded(World& w, const Case& row) {
    w.game->sim_tick = row.game_tick;
    w.game->mouse_x = row.game_x;
    w.game->mouse_y = row.game_y;
    w.unit.flags = row.unit_flags;
    w.select_one(row.game_seat, row.game_keys);
    w.scripts[4].marks = row.scripts_marks;
    w.player.occupied = row.player_occupied;
    w.player.status = row.player_status;
}

void check_gestures() {
    for (const auto& row : full_selection_cases) {
        World w;
        select_recorded(w, row);
        auto others = std::make_unique<KingdomsUnit[]>(499);
        w.selected_count = 0;
        for (const auto& entry : row.list_entry) {
            OA_CHECK(entry.buffer == full_selection_unit);
            const auto index = static_cast<uint32_t>(entry.offset) / sizeof(KingdomsUnit);
            w.selected[w.selected_count++] = index == 0 ? &w.unit : &others[index - 1];
        }
        w.place(1, row.piece_kind, 0);
        w.pieces[1].marks = row.piece_marks;
        w.pieces[1].bound = w.game->unit_array_begin;
        w.unit.node_list = 1;
        const auto before = w.pieces[1];
        KingdomsUnit* slots[500]{};
        SelectedUnits selection{slots, 500, 0};
        orders::sim_order_self_destruct(row.ignored, selection, w.env);
        OA_CHECK(selection.count == 500 && slots[499] == &w.unit);
        OA_CHECK(w.name_lookups == 1 && w.posts == 0 && w.crt_seed == 1);
        OA_CHECK(w.store.cursor == 0 && w.pickup_names == 0 && w.unit.node_list == 0);
        OA_CHECK(full_selection_calls[row.first_call + 2].called == full_selection_calls_signal);
        OA_CHECK(full_selection_calls[row.first_call + 3].called == full_selection_calls_release);
        OA_CHECK(w.signals == 1 && w.used[1] == 0);
        check_order_fields(row, full_selection_changes, full_selection_piece, before, w.pieces[1]);
    }
    for (const auto& row : self_gesture_cases) {
        World w;
        select_recorded(w, row);
        const bool existing = row.piece_kind != 0;
        if (existing) {
            w.place(1, row.piece_kind, 0);
            w.pieces[1].marks = row.piece_marks;
            w.pieces[1].bound = w.game->unit_array_begin;
            w.unit.node_list = row.unit_node.buffer == self_gesture_piece ? 1 : 0;
            w.unit.flagged_node_list = row.unit_flagged.buffer == self_gesture_piece ? 1 : 0;
        }
        const auto before = w.pieces[1];
        SelectedUnits selection{w.selected, 4, 0};
        orders::sim_order_self_destruct(row.ignored, selection, w.env);
        OA_CHECK(w.fills == 1 && selection.count == 1 && w.last_name == "SELFDESTRUCT");
        int signals = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = self_gesture_calls[row.first_call + i];
            const auto* args = call.arguments;
            if (call.called == self_gesture_calls_issue) {
                OA_CHECK(args[0].buffer == self_gesture_game);
                OA_CHECK(args[0].offset == offsetof(KingdomsGame, mouse_x));
                OA_CHECK(w.unit.node_list == 1 && w.pieces[1].kind == args[2].offset);
                OA_CHECK(
                    w.pieces[1].count == args[4].offset && w.pieces[1].extra == args[5].offset
                );
                OA_CHECK(w.drops == (row.game_keys == 0 ? 1 : 0));
                OA_CHECK(w.pieces[1].marks == (row.game_keys == 8 ? 1u : 0x1001u));
            } else if (call.called == self_gesture_calls_post) {
                OA_CHECK(w.posts == 1 && w.posted_kind == args[1].offset);
                OA_CHECK(w.posted_zero == args[2].offset && w.posted_seat == args[3].offset);
                OA_CHECK(w.posted_text == w.lookup_text);
            } else if (call.called == self_gesture_calls_signal) {
                ++signals;
                OA_CHECK(args[0].buffer == self_gesture_unit && args[1].offset == 3);
            } else if (call.called == self_gesture_calls_release) {
                OA_CHECK(w.used[1] == 0 && args[0].buffer == self_gesture_piece);
            }
        }
        OA_CHECK(w.signals == signals);
        if (existing) {
            check_order_fields(row, self_gesture_changes, self_gesture_piece, before, w.pieces[1]);
            const bool missed = row.change_count == 0;
            OA_CHECK(w.unit.node_list == 0 && w.unit.flagged_node_list == (missed ? 1u : 0u));
            OA_CHECK(w.used[1] == (missed ? 1 : 0));
            OA_CHECK(w.store.cursor == 0 && w.crt_seed == 1 && w.pickup_names == 0);
            OA_CHECK(w.posts == 0 && w.lookup_key.empty());
        }
    }
    for (const auto& row : self_issue_cases) {
        World w;
        select_recorded(w, row);
        SelectedUnits selection{w.selected, 4, 0};
        orders::sim_order_self_destruct(row.ignored, selection, w.env);
        OA_CHECK(w.crt_seed != 1 && w.fills == 1 && w.posts == 1);
        OA_CHECK(w.pickup_names == 2 && w.used[1] == 1);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = self_issue_calls[row.first_call + i];
            if (call.called != self_issue_calls_pickup)
                continue;
            const auto* args = call.arguments;
            OA_CHECK(w.pieces[1].kind == args[0].offset);
            OA_CHECK(w.drops == (args[1].offset == 0 ? 1 : 0));
            OA_CHECK(w.pieces[1].marks == (args[2].offset == 0 ? 0x1001u : 1u));
            OA_CHECK(w.pieces[1].bound == 0x12345678 && args[3].buffer == self_issue_unit);
            OA_CHECK(w.pieces[1].target == args[4].offset && w.pieces[1].pos_x == args[5].offset);
            OA_CHECK(w.pieces[1].count == args[6].offset && w.pieces[1].extra == args[7].offset);
        }
    }
    for (const auto& row : self_queue_cases) {
        World w;
        select_recorded(w, row);
        w.place(1, row.prior_kind, 0);
        w.pieces[1].marks = row.prior_marks;
        w.pieces[1].bound = w.game->unit_array_begin;
        w.unit.node_list = 1;
        const auto prior = w.pieces[1];
        SelectedUnits selection{w.selected, 4, 0};
        orders::sim_order_self_destruct(row.ignored, selection, w.env);
        int releases = 0;
        int signals = 0;
        int names = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = self_queue_calls[row.first_call + i];
            if (call.called == self_queue_calls_signal)
                ++signals;
            if (call.called == self_queue_calls_release)
                ++releases;
            if (call.called == self_queue_calls_name)
                ++names;
        }
        OA_CHECK(w.name_lookups + w.pickup_names == names && w.posts == 1);
        OA_CHECK(w.drops == releases && w.signals == signals);
        OA_CHECK(w.used[0] == 0 && w.used[1] == 1 - releases && w.used[2] == 1);
        OA_CHECK(w.pieces[2].bound == 0x12345678 && w.pieces[2].self == 2);
        check_order_fields(row, self_queue_changes, self_queue_prior, prior, w.pieces[1]);
        check_order_fields(row, self_queue_changes, self_queue_piece, {}, w.pieces[2]);
        if (row.game_keys == 4) {
            OA_CHECK(w.unit.node_list == 1 && w.pieces[1].next == 2 && w.pieces[2].next == 0);
        } else {
            OA_CHECK(w.unit.node_list == 2 && w.pieces[2].next == (row.game_keys == 8 ? 1u : 0u));
        }
    }
}

void check_store_ownership() {
    {
        World w;
        auto slots = std::make_unique<KingdomsOrder[]>(120003);
        auto used = std::make_unique<uint8_t[]>(120003);
        w.store = {slots.get(), used.get(), 120003, 120001};
        orders::sim_queue_typed_piece(w.unit, 0x1204, w.env);
        OA_CHECK(w.unit.node_list == 120002 && used[120002] == 1 && used[0] == 0);
        OA_CHECK(orders::sim_current_piece_flags(&w.unit, w.store) == 0x2000);
        orders::sim_drop_order_pieces(w.unit, 1, w.env);
        OA_CHECK(used[120002] == 0 && w.unit.node_list == 0);
        orders::sim_queue_typed_piece(w.unit, 0x1204, w.env);
        OA_CHECK(w.unit.node_list == 1 && used[1] == 1 && used[0] == 0);
    }
    for (const auto& row : idle_mission_cases) {
        World w;
        w.player.occupied = row.player_occupied;
        w.player.status = row.player_status;
        w.unit.flags = row.unit_flags;
        w.game->sim_tick = row.game_tick;
        w.def->mission = row.defn_mission;
        w.scripts[row.defn_mission].marks = row.scripts_marks;
        orders::sim_step_order(w.unit, w.env);
        OA_CHECK(w.handler_calls == 0 && w.used[0] == 0);
        OA_CHECK(w.used[1] == row.call_count && w.unit.node_list == row.call_count);
        if (row.call_count != 0) {
            const auto& call = idle_mission_calls[row.first_call];
            OA_CHECK(call.called == idle_mission_calls_allocate);
            OA_CHECK(call.arguments[0].offset == sizeof(KingdomsOrder));
            OA_CHECK(w.pieces[1].bound == w.game->unit_array_begin);
            OA_CHECK(w.pieces[1].self == 1 && w.pieces[1].next == 0);
        }
        check_order_fields(row, idle_mission_changes, idle_mission_piece, {}, w.pieces[1]);
    }
    for (const auto& row : typed_queue_cases) {
        World w;
        w.store.capacity = 2;
        w.game->sim_tick = row.game_tick;
        w.player.occupied = row.player_occupied;
        w.player.status = row.player_status;
        w.unit.flags = row.unit_flags;
        w.scripts[4].marks = row.scripts_marks;
        orders::sim_queue_typed_piece(w.unit, row.type_word, w.env);
        bool allocated = false;
        bool released = false;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = typed_queue_calls[row.first_call + i];
            if (call.called == typed_queue_calls_allocate) {
                allocated = true;
                OA_CHECK(call.arguments[0].offset == sizeof(KingdomsOrder));
            } else if (call.called == typed_queue_calls_release) {
                released = true;
                OA_CHECK(call.arguments[0].buffer == typed_queue_piece);
            }
        }
        const bool live = allocated && !released;
        const bool flagged = (row.scripts_marks & 0x20000u) != 0;
        OA_CHECK(
            w.used[0] == 0 && w.used[1] == (live ? 1 : 0) && w.store.cursor == (allocated ? 1u : 0u)
        );
        OA_CHECK(w.unit.node_list == (live && !flagged ? 1u : 0u));
        OA_CHECK(w.unit.flagged_node_list == (live && flagged ? 1u : 0u));
        OA_CHECK(w.pieces[1].bound == (live ? 0x12345678u : 0u));
        OA_CHECK(w.pieces[1].self == (allocated ? 1u : 0u) && w.pieces[1].next == 0);
        check_order_fields(row, typed_queue_changes, typed_queue_piece, {}, w.pieces[1]);
        OA_CHECK(w.signals == 0);
        if (released) {
            w.player.occupied = 1;
            orders::sim_queue_typed_piece(w.unit, 4, w.env);
            OA_CHECK(w.used[1] == 1 && w.unit.node_list == 1 && w.pieces[1].next == 0);
        }
    }
    for (const auto& row : failed_carrier_cases) {
        World w;
        w.game->sim_tick = row.game_tick;
        w.unit.carrier = 1;
        w.env.hooks.unit_for_ref = [](void* c, oa_ref32) { return &World::self(c)->unit; };
        w.name_id = 0;
        w.store.capacity = 2;
        orders::sim_queue_becarried(w.unit, w.env);
        OA_CHECK(w.name_lookups == 1 && w.last_name == "BECARRIED");
        OA_CHECK(w.store.cursor == 1 && w.used[0] == 0 && w.used[1] == 0);
        OA_CHECK(w.unit.node_list == 0 && w.unit.callback_list == 0 && w.signals == 0);
        OA_CHECK(w.pieces[1].kind == 0 && w.pieces[1].self == 1 && w.pieces[1].bound == 0);
        check_order_fields(row, failed_carrier_changes, failed_carrier_piece, {}, w.pieces[1]);
        OA_CHECK(
            failed_carrier_calls[row.first_call + row.call_count - 1].called ==
            failed_carrier_calls_release
        );
        orders::sim_queue_typed_piece(w.unit, 5, w.env);
        OA_CHECK(w.unit.node_list == 1 && w.used[1] == 1 && w.pieces[1].kind == 5);
    }
}

template <class Call>
void check_constructor_call(const KingdomsOrder& piece, const Call& call) {
    const auto* args = call.arguments;
    OA_CHECK(piece.kind == static_cast<uint8_t>(args[1].offset));
    OA_CHECK(piece.pos_x == args[3].offset && piece.pos_y == 0 && piece.pos_z == 0);
    OA_CHECK(piece.count == args[4].offset && piece.extra == args[5].offset);
    OA_CHECK(piece.limit == args[6].offset);
    OA_CHECK(piece.span_a == args[7].offset && piece.span_b == args[8].offset);
    OA_CHECK(piece.span_c == args[9].offset && piece.span_d == args[10].offset);
    OA_CHECK(piece.span_e == args[11].offset && piece.span_f == args[12].offset);
}

void check_reference_queues() {
    check_gestures();
    check_store_ownership();
    for (const auto& row : queue_becarried_cases) {
        World world;
        world.unit.carrier = row.unit_carrier;
        orders::sim_queue_becarried(world.unit, world.env);
        OA_CHECK(world.name_lookups == 0 && world.store.cursor == 0 && world.unit.node_list == 0);
    }
    for (const auto& row : queue_typed_piece_cases) {
        World world;
        auto& piece = world.pieces[1];
        world.scripts[4].marks = row.piece_marks;
        orders::sim_queue_typed_piece(world.unit, row.type_word, world.env);
        if (row.call_count == 0)
            OA_CHECK(world.store.cursor == 0 && world.unit.node_list == 0);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = queue_typed_piece_changes[row.first_change + i];
            OA_CHECK(reinterpret_cast<const unsigned char*>(&piece)[change.offset] == change.value);
        }
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = queue_typed_piece_calls[row.first_call + i];
            if (call.called == queue_typed_piece_calls_allocate) {
                OA_CHECK(world.used[1] == 1 && call.arguments[0].offset == sizeof(piece));
            } else if (call.called == queue_typed_piece_calls_construct) {
                check_constructor_call(piece, call);
                OA_CHECK(piece.target == call.arguments[2].offset);
            } else {
                OA_CHECK(world.unit.node_list == 1 && piece.self == 1);
                OA_CHECK(call.arguments[0].buffer == row.owner.buffer);
                OA_CHECK(call.arguments[1].buffer == queue_typed_piece_piece);
            }
        }
    }
    for (const auto& row : order_self_destruct_cases) {
        World world;
        SelectedUnits selected{world.selected, 4, 1};
        orders::sim_order_self_destruct(row.ignored, selected, world.env);
        OA_CHECK(world.fills == 1 && selected.count == 0);
        OA_CHECK(world.name_lookups == 0 && world.store.cursor == 0 && world.posts == 0);
        OA_CHECK(
            order_self_destruct_calls[row.first_call].called == order_self_destruct_calls_fill
        );
    }
}

void check_drop_and_reuse() {
    World forced;
    forced.place(1, 5, 0);
    forced.pieces[1].marks = 4;
    forced.unit.node_list = 1;
    forced.place(2, 6, 0);
    forced.pieces[2].marks = 0x20000;
    forced.unit.flagged_node_list = 2;
    OA_CHECK(orders::sim_find_piece(forced.unit, 0x0105, forced.env) == &forced.pieces[1]);
    orders::sim_drop_order_pieces(forced.unit, 2, forced.env);
    OA_CHECK(forced.used[1] == 0 && forced.used[2] == 0);
    OA_CHECK(forced.unit.node_list == 0 && forced.unit.flagged_node_list == 0);

    World both;
    both.place(1, 6, 2);
    both.place(2, 6, 0);
    both.pieces[1].marks = 0x20000;
    both.pieces[2].marks = 0x20000;
    both.unit.flagged_node_list = 1;
    orders::sim_drop_order_pieces(both.unit, 1, both.env);
    OA_CHECK(both.pieces[1].marks == 0x28000 && both.unit.flagged_node_list == 0);
    OA_CHECK(both.used[1] == 0 && both.used[2] == 0);

    World chain;
    chain.place(1, 5, 2);
    chain.place(2, 6, 3);
    chain.place(3, 7, 4);
    chain.place(4, 8, 0);
    chain.unit.node_list = 1;
    chain.pieces[1].marks = 4;
    chain.pieces[2].marks = 1;
    chain.pieces[3].marks = 2;
    chain.pieces[4].marks = 4;
    orders::sim_drop_order_pieces(chain.unit, 0, chain.env);
    OA_CHECK(chain.used[1] == 1 && chain.used[4] == 1 && chain.unit.node_list == 1);
    OA_CHECK(chain.pieces[1].next == 4 && chain.pieces[4].next == 0);
    OA_CHECK(chain.used[2] == 0 && chain.used[3] == 0);

    World routed;
    routed.place(1, 5, 2);
    routed.place(2, 6, 0);
    routed.unit.node_list = 1;
    OA_CHECK(orders::sim_find_piece(routed.unit, 6, routed.env) == &routed.pieces[2]);

    World reuse;
    reuse.store.capacity = 2;
    reuse.place(1, 5, 0);
    reuse.pieces[1].marks = 0x100;
    reuse.unit.node_list = 1;
    orders::sim_drop_order_pieces(reuse.unit, 0, reuse.env);
    OA_CHECK(reuse.used[1] == 0 && reuse.unit.node_list == 0);
    orders::sim_queue_typed_piece(reuse.unit, 4, reuse.env);
    OA_CHECK(reuse.unit.node_list == 1 && reuse.pieces[1].self == 1);
    OA_CHECK(reuse.used[1] == 1 && reuse.pieces[1].kind == 4);
}

void check_primary_events() {
    World idle;
    idle.player.occupied = 1;
    idle.player.status = 0;
    idle.def->mission = 9;
    orders::sim_step_order(idle.unit, idle.env);
    OA_CHECK(idle.store.cursor == 0);
    idle.player.status = 1;
    idle.def->mission = 0;
    orders::sim_step_order(idle.unit, idle.env);
    OA_CHECK(idle.store.cursor == 0);

    World due;
    due.place(1, 1, 0);
    due.unit.node_list = 1;
    due.game->sim_tick = 5;
    due.pieces[1].pieces = 2;
    due.pieces[1].wake_tick = 5;
    orders::sim_step_order(due.unit, due.env);
    OA_CHECK(due.handler_calls == 0);
    OA_CHECK(due.pieces[1].wake_tick == 0xffffffffu && due.pieces[1].tail_a == 1);

    World timer;
    timer.place(1, 1, 0);
    timer.unit.node_list = 1;
    timer.pieces[1].pieces = 1;
    timer.pieces[1].wake_tick = 0;
    timer.handler_results[0] = 7;
    orders::sim_step_order(timer.unit, timer.env);
    OA_CHECK(timer.handler_calls == 1 && timer.masks_seen[0] == 1);
    OA_CHECK(timer.wake_marks_seen[0] == 0 && timer.gates_seen[0] == 0);

    World dirty;
    dirty.place(1, 1, 0);
    dirty.unit.node_list = 1;
    dirty.unit.dirty_bits = 4;
    dirty.pieces[1].pieces = 4;
    dirty.handler_results[0] = 2;
    dirty.handler_results[1] = 7;
    dirty.handler_result_count = 2;
    orders::sim_step_order(dirty.unit, dirty.env);
    OA_CHECK(dirty.handler_calls == 2 && dirty.unit.dirty_bits == 0);
    OA_CHECK(dirty.masks_seen[0] == 4 && dirty.masks_seen[1] == 0);
    OA_CHECK(dirty.gates_seen[0] == 0 && dirty.gates_seen[1] == 0);
}

void check_primary_clear(int32_t result, int calls) {
    World world;
    world.place(1, 1, 0);
    world.pieces[1].marks = 4;
    world.unit.node_list = 1;
    world.place(2, 2, 0);
    world.pieces[2].marks = 0x20000;
    world.unit.flagged_node_list = 2;
    world.handler_results[0] = result;
    orders::sim_step_order(world.unit, world.env);
    OA_CHECK(world.handler_calls == calls);
    OA_CHECK(world.used[1] == 0 && world.used[2] == 0);
    OA_CHECK(world.unit.node_list == 0 && world.unit.flagged_node_list == 0);
}

void check_primary_rotation() {
    World world;
    world.place(1, 1, 2);
    world.place(2, 2, 3);
    world.place(3, 3, 0);
    world.unit.node_list = 1;
    world.handler_results[0] = 6;
    world.clear_alive = true;
    orders::sim_step_order(world.unit, world.env);
    OA_CHECK(world.handler_calls == 1);
    OA_CHECK(world.unit.node_list == 2 && world.pieces[2].next == 3);
    OA_CHECK(world.pieces[3].next == 1 && world.pieces[1].next == 0);

    // The handler queues a new head before returning the rotation result.
    World inserted;
    inserted.place(1, 1, 2);
    inserted.place(2, 2, 3);
    inserted.place(3, 3, 0);
    inserted.unit.node_list = 1;
    inserted.env.hooks.run_handler =
        [](void* c, const orders::ScriptKind&, uint32_t, KingdomsOrder&, uint32_t) -> int32_t {
        auto& w = *World::self(c);
        w.place(4, 4, w.unit.node_list);
        w.unit.node_list = 4;
        w.unit.flags = 0;
        return 6;
    };
    orders::sim_step_order(inserted.unit, inserted.env);
    OA_CHECK(inserted.unit.node_list == 4 && inserted.pieces[4].next == 2);
    OA_CHECK(inserted.pieces[2].next == 3 && inserted.pieces[3].next == 1);
    OA_CHECK(inserted.pieces[1].next == 0);

    World zero;
    zero.place(1, 0, 2);
    zero.place(2, 2, 0);
    zero.unit.node_list = 1;
    zero.handler_results[0] = 6;
    zero.clear_alive = true;
    orders::sim_step_order(zero.unit, zero.env);
    OA_CHECK(zero.unit.node_list == 1 && zero.pieces[1].next == 2);
    OA_CHECK(zero.pieces[2].next == 0);
}

void check_secondary_events() {
    World due;
    due.place(1, 1, 0);
    due.pieces[1].marks = 0x20000;
    due.unit.flagged_node_list = 1;
    due.pieces[1].pieces = 1;
    due.pieces[1].wake_tick = 100;
    due.game->sim_tick = 100;
    due.handler_results[0] = 6;
    orders::sim_step_queued_pieces(due.unit, due.env);
    OA_CHECK(due.handler_calls == 1 && due.used[1] == 0);
    OA_CHECK(due.masks_seen[0] == 0 && due.gates_seen[0] == 0);
    OA_CHECK(due.unit.flagged_node_list == 0);

    World repeat;
    repeat.place(1, 1, 0);
    repeat.pieces[1].marks = 0x20000;
    repeat.unit.flagged_node_list = 1;
    repeat.pieces[1].pieces = 1;
    repeat.pieces[1].wake_tick = 0;
    repeat.handler_results[0] = 2;
    repeat.handler_results[1] = 6;
    repeat.handler_result_count = 2;
    orders::sim_step_queued_pieces(repeat.unit, repeat.env);
    OA_CHECK(repeat.handler_calls == 2);
    OA_CHECK(repeat.gates_seen[0] == 0 && repeat.gates_seen[1] == 0);
    OA_CHECK(repeat.masks_seen[0] == 0 && repeat.masks_seen[1] == 0);
}

void check_secondary_phase(int32_t result, uint8_t next_phase) {
    World world;
    world.place(1, 1, 2);
    world.place(2, 2, 0);
    world.unit.flagged_node_list = 1;
    world.pieces[1].marks = 0x20000;
    world.pieces[1].pieces = 1;
    world.pieces[1].wake_tick = 0xffffffffu;
    world.pieces[2].marks = 0x20000;
    world.pieces[2].state = 4;
    world.handler_results[0] = result;
    world.handler_results[1] = 6;
    world.handler_result_count = 2;
    orders::sim_step_queued_pieces(world.unit, world.env);
    OA_CHECK(world.handler_calls == 2 && world.used[2] == 0 && world.used[1] == 1);
    OA_CHECK(world.kinds_seen[0] == 2 && world.kinds_seen[1] == 2);
    OA_CHECK(world.steps_seen[0] == 4 && world.steps_seen[1] == next_phase);
    OA_CHECK(world.unit.flagged_node_list == 1 && world.pieces[1].next == 0);
}

void check_scheduler_edges() {
    check_drop_and_reuse();
    check_primary_events();
    check_primary_clear(2, 100);
    check_primary_clear(7, 1);
    check_primary_clear(10, 1);
    check_primary_rotation();
    check_secondary_events();
    check_secondary_phase(0, 0);
    check_secondary_phase(1, 5);
    check_secondary_phase(4, 4);
}

// Exercise the pickup handler's phase-three wait through the shared order record.
void check_pickup_timer() {
    World w;
    orders::OrderQueueEnv queue{};
    queue.game = w.game.get();
    queue.hooks.context = &w;
    queue.hooks.unit_definition = &World::on_definition;
    orders::LandingHooks hooks{};
    hooks.held_altitude = [](void*, const KingdomsUnit&) -> int32_t { return 0; };
    w.game->altitude_limit = 50;
    w.game->sim_tick = 10;
    w.def->capability_flags = 1536;
    w.unit.chain = 1;
    auto& order = w.pieces[1];
    order.kind = 1;
    order.state = 3;
    order.count = 2;
    order.extra = 4;
    OA_CHECK(orders::sim_order_vtol_pickup(w.unit, order, 0, w.draw, queue, hooks) == 4);
    OA_CHECK(order.pieces == 1 && order.wake_tick == 20);
    OA_CHECK(order.state == 1 && order.extra == 0);
}

void check_layout() {
    OA_CHECK(orders::order_piece_slots == 120003u);
    OA_CHECK(orders::selected_unit_slots == 1500u);
    KingdomsUnit unit{};
    KingdomsUnit* slots[1500]{};
    SelectedUnits all{slots, 1500, 0};
    for (unsigned i = 0; i < 1500; ++i)
        orders::selection_push(all, &unit);
    OA_CHECK(all.count == 1500 && slots[1499] == &unit);
    OA_CHECK(sizeof(KingdomsOrder) == 0x72u);
    OA_CHECK(offsetof(KingdomsOrder, kind) == 0x4u);
    OA_CHECK(offsetof(KingdomsOrder, state) == 0x5u);
    OA_CHECK(offsetof(KingdomsOrder, pieces) == 0x6u);
    OA_CHECK(offsetof(KingdomsOrder, wake_tick) == 0xau);
    OA_CHECK(offsetof(KingdomsOrder, bound) == 0xeu);
    OA_CHECK(offsetof(KingdomsOrder, target) == 0x16u);
    OA_CHECK(offsetof(KingdomsOrder, mark_x) == 0x2eu);
    OA_CHECK(offsetof(KingdomsOrder, mark_z) == 0x30u);
    OA_CHECK(offsetof(KingdomsOrder, count) == 0x4eu);
    OA_CHECK(offsetof(KingdomsOrder, extra) == 0x52u);
    OA_CHECK(offsetof(KingdomsOrder, marks) == 0x5au);
    OA_CHECK(offsetof(KingdomsOrder, next) == 0x66u);
    OA_CHECK(offsetof(KingdomsOrder, tail_a) == 0x6au);
    OA_CHECK(sizeof(orders::ScriptKind) == 0x19u);
    OA_CHECK(offsetof(orders::ScriptKind, marks) == 0x11u);
}

void check_leaves() {
    KingdomsOrder piece{};
    piece.marks = k_clear | 0x3u;
    OA_CHECK(orders::sim_clear_piece_bit(99u, piece) == 0x3u);
    OA_CHECK(piece.marks == 0x3u);
    OA_CHECK(orders::sim_clear_piece_bit(1u, piece) == 0x3u);

    World world;
    OA_CHECK(orders::sim_current_piece_flags(nullptr, world.store) == 0u);
    OA_CHECK(orders::sim_current_piece_flags(&world.unit, world.store) == 0u);
    world.place(1, 1, 0);
    world.pieces[1].marks = 0x2au;
    world.unit.node_list = 1;
    OA_CHECK(orders::sim_current_piece_flags(&world.unit, world.store) == 0x2au);

    piece.pieces = 0x4u;
    orders::sim_sleep_piece(piece, 5u, *world.game);
    OA_CHECK(piece.pieces == 0x5u);
    OA_CHECK(piece.wake_tick == 105u);
    world.game->sim_tick = 0xffffffffu;
    piece.pieces = 0;
    orders::sim_sleep_piece(piece, 1u, *world.game);
    OA_CHECK(piece.pieces == 1u);
    OA_CHECK(piece.wake_tick == 0u);

    OA_CHECK(orders::sim_order_code_passes(5u) == 0u);
    OA_CHECK(orders::sim_order_code_passes(10u) == 0u);
    OA_CHECK(orders::sim_order_code_passes(14u) == 0u);
    OA_CHECK(orders::sim_order_code_passes(0u) == 1u);
    OA_CHECK(orders::sim_order_code_passes(4u) == 1u);
    OA_CHECK(orders::sim_order_code_passes(6u) == 1u);
    OA_CHECK(orders::sim_order_code_passes(15u) == 1u);
    OA_CHECK(orders::sim_order_code_passes(0x105u) == 0u);
    OA_CHECK(orders::sim_order_code_passes(0x10au) == 0u);
    OA_CHECK(orders::sim_order_code_passes(0x10eu) == 0u);
    OA_CHECK(orders::sim_order_code_passes(0x106u) == 1u);
}

void check_find_and_drop() {
    World world;
    world.place(1, 5, 2);
    world.place(2, 5, 0);
    world.unit.node_list = 1;
    KingdomsOrder* found = orders::sim_find_piece(world.unit, 5u, world.env);
    OA_CHECK(found == &world.pieces[1]);
    OA_CHECK(orders::sim_find_piece(world.unit, 9u, world.env) == nullptr);

    world.scripts[5].marks = k_flagged_script;
    world.place(3, 5, 0);
    world.unit.flagged_node_list = 3;
    OA_CHECK(orders::sim_find_piece(world.unit, 5u, world.env) == &world.pieces[3]);
    world.scripts[5].marks = 1u;
    OA_CHECK(orders::sim_find_piece(world.unit, 5u, world.env) == &world.pieces[1]);

    World drop;
    drop.place(1, 1, 2);
    drop.place(2, 1, 3);
    drop.place(3, 1, 0);
    drop.pieces[2].marks = k_keep;
    drop.pieces[3].marks = 0;
    drop.unit.node_list = 1;
    drop.place(4, 1, 0);
    drop.unit.flagged_node_list = 4;
    orders::sim_drop_order_pieces(drop.unit, 0u, drop.env);
    OA_CHECK(drop.unit.node_list == 2u);
    OA_CHECK(drop.pieces[2].next == 0u);
    OA_CHECK(drop.unit.flagged_node_list == 4u);
    OA_CHECK(drop.used[1] == 0 && drop.used[3] == 0);
    OA_CHECK(drop.pieces[1].marks == 0u);
    OA_CHECK(drop.pieces[3].marks == k_not_head);
    OA_CHECK(drop.used[4] == 1);

    World forced;
    forced.place(1, 1, 0);
    forced.pieces[1].marks = k_keep;
    forced.unit.node_list = 1;
    forced.place(4, 2, 0);
    forced.unit.flagged_node_list = 4;
    forced.pieces[4].marks = 0x20000;
    orders::sim_drop_order_pieces(forced.unit, 1u, forced.env);
    OA_CHECK(forced.used[1] == 0);
    OA_CHECK(forced.used[4] == 0);
    OA_CHECK(forced.unit.flagged_node_list == 0u);
    OA_CHECK(forced.unit.node_list == 0u);
}

void check_adjust() {
    World none;
    orders::sim_adjust_piece_count(none.unit, 0u, 1u, 5, none.env);
    orders::sim_adjust_piece_count(none.unit, 3u, 1u, 0, none.env);
    OA_CHECK(none.store.cursor == 0);
    OA_CHECK(none.chooses == 0);

    World fresh;
    orders::sim_adjust_piece_count(fresh.unit, 0x0104u, 7u, 5, fresh.env);
    OA_CHECK(fresh.unit.node_list == 1 && fresh.used[1] == 1);
    const auto& issued = fresh.pieces[1];
    OA_CHECK(issued.kind == 4 && issued.count == 7 && issued.extra == 5);
    OA_CHECK(issued.bound == 0x12345678 && issued.target == 0);
    OA_CHECK(issued.marks == 0x1001 && issued.limit == 0 && issued.next == 0);
    OA_CHECK(issued.pos_x == 0 && issued.pos_y == 0 && issued.pos_z == 0);
    OA_CHECK(issued.span_a == 0 && issued.span_b == 0 && issued.span_c == 0);
    OA_CHECK(issued.span_d == 0 && issued.span_e == 0 && issued.span_f == 0);
    OA_CHECK(fresh.drops == 0);
    none.env.hooks.script_by_kind = nullptr;
    orders::sim_adjust_piece_count(none.unit, 0x0100, 4, 5, none.env);
    OA_CHECK(none.store.cursor == 0);

    World lists;
    lists.place(1, 5, 0);
    lists.unit.flagged_node_list = 1;
    lists.pieces[1].bound = lists.game->unit_array_begin;
    orders::order_unlink_and_destroy(lists.unit, lists.pieces[1], lists.queue);
    OA_CHECK(lists.signals == 0 && lists.used[1] == 1 && lists.unit.flagged_node_list == 1);
    lists.pieces[1].marks = 0x20000;
    orders::order_unlink_and_destroy(lists.unit, lists.pieces[1], lists.queue);
    OA_CHECK(lists.signals == 0 && lists.used[1] == 0 && lists.unit.flagged_node_list == 0);
    OA_CHECK(lists.pieces[1].marks == 0x28000);

    World exact;
    exact.place(1, 3, 0);
    exact.unit.node_list = 1;
    exact.pieces[1].count = 4;
    exact.pieces[1].extra = 20;
    orders::sim_adjust_piece_count(exact.unit, 3, 4, -20, exact.env);
    OA_CHECK(exact.used[1] == 0 && exact.unit.node_list == 0);

    World over;
    over.place(1, 3, 2);
    over.place(2, 3, 0);
    over.unit.node_list = 1;
    over.pieces[1].count = over.pieces[2].count = 4;
    over.pieces[1].extra = 5;
    over.pieces[2].extra = 10000000;
    orders::sim_adjust_piece_count(over.unit, 3, 4, -1, over.env);
    OA_CHECK(over.used[1] == 0 && over.used[2] == 0 && over.unit.node_list == 0);

    World skip;
    skip.place(1, 3, 2);
    skip.place(2, 3, 0);
    skip.unit.node_list = 1;
    skip.pieces[1].count = skip.pieces[2].count = 4;
    skip.pieces[1].extra = 4;
    skip.pieces[2].extra = -1;
    orders::sim_adjust_piece_count(skip.unit, 3, 4, -3, skip.env);
    OA_CHECK(skip.used[2] == 0 && skip.used[1] == 1 && skip.pieces[1].extra == 1);

    World add;
    add.place(1, 3, 2);
    add.place(2, 3, 0);
    add.pieces[1].count = 7;
    add.pieces[1].extra = 10;
    add.pieces[2].count = 7;
    add.pieces[2].extra = 20;
    add.unit.node_list = 1;
    orders::sim_adjust_piece_count(add.unit, 3u, 7u, 4, add.env);
    OA_CHECK(add.pieces[1].extra == 10);
    OA_CHECK(add.pieces[2].extra == 24);
    OA_CHECK(add.store.cursor == 0);

    World capped;
    capped.place(1, 3, 0);
    capped.pieces[1].count = 7;
    capped.pieces[1].extra = k_cap;
    capped.unit.node_list = 1;
    orders::sim_adjust_piece_count(capped.unit, 3u, 9u, 5, capped.env);
    OA_CHECK(capped.pieces[1].extra == k_cap);
    OA_CHECK(capped.store.cursor == 0);

    World clamp;
    clamp.place(1, 3, 0);
    clamp.pieces[1].count = 7;
    clamp.pieces[1].extra = k_cap - 1;
    clamp.unit.node_list = 1;
    orders::sim_adjust_piece_count(clamp.unit, 3u, 7u, 2, clamp.env);
    OA_CHECK(clamp.pieces[1].extra == k_cap);

    World differ;
    differ.place(1, 3, 0);
    differ.pieces[1].count = 1;
    differ.pieces[1].extra = 10;
    differ.unit.node_list = 1;
    orders::sim_adjust_piece_count(differ.unit, 3u, 2u, 4, differ.env);
    OA_CHECK(differ.pieces[1].extra == 10);
    OA_CHECK(
        differ.used[2] == 1 && differ.pieces[1].next == 2 && differ.pieces[2].count == 2 &&
        differ.pieces[2].extra == 4
    );

    World wrapped;
    wrapped.place(1, 3, 0);
    wrapped.pieces[1].count = 1;
    wrapped.pieces[1].extra = k_cap - 1;
    wrapped.unit.node_list = 1;
    orders::sim_adjust_piece_count(wrapped.unit, 3u, 1u, 2147483647, wrapped.env);
    OA_CHECK(wrapped.pieces[1].extra == -2137483650);
    OA_CHECK(wrapped.store.cursor == 0);

    World partial;
    partial.place(1, 3, 0);
    partial.pieces[1].count = 4;
    partial.pieces[1].extra = 50;
    partial.unit.node_list = 1;
    orders::sim_adjust_piece_count(partial.unit, 3u, 4u, -20, partial.env);
    OA_CHECK(partial.pieces[1].extra == 30);
    OA_CHECK(partial.used[1] == 1);

    World exhaust;
    exhaust.place(1, 3, 2);
    exhaust.place(2, 3, 0);
    exhaust.pieces[1].count = 4;
    exhaust.pieces[1].extra = 100;
    exhaust.pieces[2].count = 4;
    exhaust.pieces[2].extra = 20;
    exhaust.unit.node_list = 1;
    orders::sim_adjust_piece_count(exhaust.unit, 3u, 4u, -50, exhaust.env);
    OA_CHECK(exhaust.used[2] == 0 && exhaust.used[1] == 1);
    OA_CHECK(exhaust.unit.node_list == 1u);
    OA_CHECK(exhaust.pieces[1].extra == 70);

    World force;
    force.place(1, 3, 2);
    force.place(2, 3, 0);
    force.pieces[1].count = 4;
    force.pieces[1].extra = 10;
    force.pieces[2].count = 4;
    force.pieces[2].extra = 10;
    force.unit.node_list = 1;
    orders::sim_adjust_piece_count(force.unit, 3u, 4u, k_force, force.env);
    OA_CHECK(force.used[1] == 0 && force.used[2] == 0);
    OA_CHECK(force.unit.node_list == 0u);

    World wipe;
    wipe.place(1, 3, 2);
    wipe.place(2, 3, 0);
    wipe.pieces[1].count = 4;
    wipe.pieces[1].extra = 5000000;
    wipe.pieces[2].count = 4;
    wipe.pieces[2].extra = 6000000;
    wipe.unit.node_list = 1;
    orders::sim_adjust_piece_count(wipe.unit, 3u, 4u, k_force, wipe.env);
    OA_CHECK(wipe.used[1] == 0 && wipe.used[2] == 0);
    OA_CHECK(wipe.pieces[2].extra == 6000000);

    World near;
    near.place(1, 3, 2);
    near.place(2, 3, 0);
    near.pieces[1].count = 4;
    near.pieces[1].extra = 5000000;
    near.pieces[2].count = 4;
    near.pieces[2].extra = 6000000;
    near.unit.node_list = 1;
    orders::sim_adjust_piece_count(near.unit, 3u, 4u, k_force + 1, near.env);
    OA_CHECK(near.used[2] == 0 && near.used[1] == 1);
    OA_CHECK(near.pieces[1].extra == 1000001);

    World negative;
    negative.place(1, 3, 0);
    negative.pieces[1].count = 4;
    negative.pieces[1].extra = -5;
    negative.unit.node_list = 1;
    orders::sim_adjust_piece_count(negative.unit, 3u, 4u, -3, negative.env);
    OA_CHECK(negative.used[1] == 0);

    World flagged;
    flagged.scripts[3].marks = k_flagged_script;
    flagged.place(1, 3, 0);
    flagged.pieces[1].count = 1;
    flagged.pieces[1].extra = 8;
    flagged.unit.node_list = 1;
    flagged.place(2, 3, 0);
    flagged.pieces[2].count = 1;
    flagged.pieces[2].extra = 1;
    flagged.unit.flagged_node_list = 2;
    orders::sim_adjust_piece_count(flagged.unit, 3u, 1u, 6, flagged.env);
    OA_CHECK(flagged.pieces[1].extra == 8);
    OA_CHECK(flagged.pieces[2].extra == 7);
}

void check_queue_paths() {
    World carried;
    OA_CHECK(carried.unit.carrier == 0u);
    orders::sim_queue_becarried(carried.unit, carried.env);
    OA_CHECK(carried.store.cursor == 0);
    carried.place(1, 5, 2);
    carried.place(2, 3, 0);
    carried.place(3, 2, 0);
    carried.pieces[1].marks = 4;
    carried.pieces[3].marks = 0x20000;
    carried.unit.node_list = 1;
    carried.unit.flagged_node_list = 3;
    carried.unit.carrier = 0x44u;
    carried.name_id = 6;
    orders::sim_queue_becarried(carried.unit, carried.env);
    OA_CHECK(carried.last_name == "BECARRIED");
    OA_CHECK(carried.pieces[2].kind == 6 && carried.carrier_ref == 0x44u);
    OA_CHECK(carried.pieces[2].target == 0x123457b0 && carried.extra.callback_list == 2);
    OA_CHECK(carried.unit.node_list == 2 && carried.pieces[2].next == 1);
    OA_CHECK(carried.pieces[2].limit == 0 && carried.pieces[2].pos_x == 0);
    OA_CHECK(carried.used[1] == 1 && carried.used[2] == 1 && carried.pieces[1].next == 0);
    OA_CHECK(carried.unit.flagged_node_list == 3 && carried.used[3] == 1);
    // Dropping the queue detaches the callback the order put on the carrier.
    orders::sim_drop_order_pieces(carried.unit, 1, carried.env);
    OA_CHECK(carried.extra.callback_list == 0 && carried.used[2] == 0);

    World typed;
    orders::sim_queue_typed_piece(typed.unit, 0u, typed.env);
    orders::sim_queue_typed_piece(typed.unit, 0x0100, typed.env);
    OA_CHECK(typed.store.cursor == 0);
    typed.scripts[4].marks = 5;
    orders::sim_queue_typed_piece(typed.unit, 0x1204u, typed.env);
    OA_CHECK(typed.pieces[1].kind == 4 && typed.unit.node_list == 1);
    OA_CHECK(typed.pieces[1].marks == 0x2005u);
}

void check_step() {
    World dead;
    dead.place(1, 1, 0);
    dead.unit.node_list = 1;
    dead.unit.flags = 0;
    orders::sim_step_order(dead.unit, dead.env);
    OA_CHECK(dead.handler_calls == 0);

    World dies;
    dies.place(1, 1, 0);
    dies.unit.node_list = 1;
    dies.clear_alive = true;
    dies.handler_results[0] = 0;
    orders::sim_step_order(dies.unit, dies.env);
    OA_CHECK(dies.handler_calls == 1);
    OA_CHECK(dies.used[1] == 1);

    World held;
    held.place(1, 1, 0);
    held.unit.node_list = 1;
    held.unit.flags = k_alive | k_held;
    orders::sim_step_order(held.unit, held.env);
    OA_CHECK(held.handler_calls == 0);

    World low_bit;
    low_bit.place(1, 1, 0);
    low_bit.unit.node_list = 1;
    low_bit.unit.flags = k_alive | 1u;
    low_bit.handler_results[0] = 7;
    orders::sim_step_order(low_bit.unit, low_bit.env);
    OA_CHECK(low_bit.handler_calls == 1);

    World asleep;
    asleep.place(1, 1, 0);
    asleep.unit.node_list = 1;
    asleep.pieces[1].pieces = 2;
    asleep.pieces[1].wake_tick = 0;
    asleep.game->sim_tick = 5;
    orders::sim_step_order(asleep.unit, asleep.env);
    OA_CHECK(asleep.handler_calls == 0);
    OA_CHECK(asleep.pieces[1].wake_tick == 0xffffffffu);
    OA_CHECK(asleep.pieces[1].tail_a == 1u);
    OA_CHECK(asleep.pieces[1].pieces == 2u);

    World dirty;
    dirty.place(1, 1, 0);
    dirty.unit.node_list = 1;
    dirty.pieces[1].pieces = 1;
    dirty.pieces[1].wake_tick = 0xffffffffu;
    dirty.unit.dirty_bits = 0x5u;
    dirty.handler_results[0] = 7;
    orders::sim_step_order(dirty.unit, dirty.env);
    OA_CHECK(dirty.handler_calls == 1);
    OA_CHECK(dirty.last_mask == 1u);
    OA_CHECK(dirty.unit.dirty_bits == 4u);

    World limit;
    limit.place(1, 1, 0);
    limit.unit.node_list = 1;
    limit.handler_results[0] = 2;
    orders::sim_step_order(limit.unit, limit.env);
    OA_CHECK(limit.handler_calls == 100);
    OA_CHECK(limit.used[1] == 0);

    World reset;
    reset.place(1, 1, 0);
    reset.pieces[1].state = 9;
    reset.unit.node_list = 1;
    reset.unit.flags = k_alive;
    reset.handler_results[0] = 0;
    reset.handler_results[1] = 7;
    reset.handler_result_count = 2;
    reset.handler_calls = 0;
    orders::sim_step_order(reset.unit, reset.env);
    OA_CHECK(reset.steps_seen[1] == 0);
    OA_CHECK(reset.handler_calls == 2);

    World advanced;
    advanced.place(1, 1, 0);
    advanced.pieces[1].state = 4;
    advanced.unit.node_list = 1;
    advanced.handler_results[0] = 1;
    advanced.handler_results[1] = 7;
    advanced.handler_result_count = 2;
    orders::sim_step_order(advanced.unit, advanced.env);
    OA_CHECK(advanced.steps_seen[1] == 5);

    World slept;
    slept.place(1, 1, 0);
    slept.unit.node_list = 1;
    slept.handler_results[0] = 3;
    orders::sim_step_order(slept.unit, slept.env);
    OA_CHECK(slept.handler_calls == 1);
    OA_CHECK(slept.pieces[1].pieces == 1u);
    OA_CHECK(slept.pieces[1].wake_tick == 122u);
    OA_CHECK(slept.draw == 16807u);

    World again;
    again.place(1, 1, 0);
    again.unit.node_list = 1;
    again.handler_results[0] = 2;
    again.handler_results[1] = 7;
    again.handler_result_count = 2;
    orders::sim_step_order(again.unit, again.env);
    OA_CHECK(again.handler_calls == 2);

    World repeat;
    repeat.place(1, 1, 0);
    repeat.unit.node_list = 1;
    repeat.handler_results[0] = 4;
    repeat.handler_results[1] = 7;
    repeat.handler_result_count = 2;
    orders::sim_step_order(repeat.unit, repeat.env);
    OA_CHECK(repeat.handler_calls == 2);

    World shifted;
    shifted.place(1, 1, 0);
    shifted.unit.node_list = 1;
    shifted.handler_results[0] = 6;
    shifted.handler_results[1] = 7;
    shifted.handler_result_count = 2;
    orders::sim_step_order(shifted.unit, shifted.env);

    OA_CHECK(shifted.handler_calls == 2);

    World cleared;
    cleared.place(1, 1, 2);
    cleared.place(2, 1, 0);
    cleared.unit.node_list = 1;
    cleared.handler_results[0] = 7;
    cleared.handler_results[1] = 6;
    cleared.handler_result_count = 2;
    orders::sim_step_order(cleared.unit, cleared.env);
    OA_CHECK(cleared.handler_calls == 1);

    OA_CHECK(cleared.used[1] == 0 && cleared.used[2] == 0);

    World removed;
    removed.place(1, 1, 2);
    removed.place(2, 2, 0);
    removed.unit.node_list = 1;
    removed.handler_results[0] = 8;
    removed.handler_results[1] = 7;
    removed.handler_result_count = 2;
    orders::sim_step_order(removed.unit, removed.env);
    OA_CHECK(removed.handler_calls == 2 && removed.kinds_seen[1] == 2);
    OA_CHECK(removed.used[1] == 0 && removed.used[2] == 0);

    World unlinked;
    unlinked.place(1, 1, 2);
    unlinked.place(2, 1, 0);
    unlinked.unit.node_list = 1;
    unlinked.handler_results[0] = 5;
    unlinked.handler_results[1] = 7;
    unlinked.handler_result_count = 2;
    orders::sim_step_order(unlinked.unit, unlinked.env);
    OA_CHECK(unlinked.handler_calls == 2);
    OA_CHECK(unlinked.used[1] == 0 && unlinked.used[2] == 0);

    World followed;
    followed.place(1, 1, 0);
    followed.pieces[1].state = 4;
    followed.unit.node_list = 1;
    followed.handler_results[0] = 9;
    orders::sim_step_order(followed.unit, followed.env);
    OA_CHECK(followed.handler_calls == 1);
    OA_CHECK(followed.pieces[1].marks == k_follow);
    OA_CHECK(followed.pieces[1].state == 0);
    OA_CHECK(followed.pieces[1].pieces == 1u);
    OA_CHECK(followed.used[1] == 1);
    OA_CHECK(followed.pieces[1].wake_tick == 122u);

    World successor;
    successor.place(1, 1, 2);
    successor.place(2, 2, 0);
    successor.pieces[1].marks = 0x10;
    successor.pieces[1].bound = 0x12345678;
    successor.unit.node_list = 1;
    successor.handler_results[0] = 9;
    successor.handler_results[1] = 7;
    successor.handler_result_count = 2;
    orders::sim_step_order(successor.unit, successor.env);
    OA_CHECK(successor.handler_calls == 2 && successor.kinds_seen[1] == 2);
    OA_CHECK(successor.args_seen[0] == 0x12345678 && successor.pieces[1].marks == 0x400010);
    OA_CHECK(successor.draw == 1);

    World past;
    past.place(1, 1, 2);
    past.place(2, 1, 0);
    past.unit.node_list = 1;
    past.handler_results[0] = 10;
    orders::sim_step_order(past.unit, past.env);
    OA_CHECK(past.handler_calls == 1);
    OA_CHECK(past.used[1] == 0 && past.used[2] == 0);

    World mission;
    mission.player.occupied = 1;
    mission.player.status = 1;
    mission.def->mission = 9;
    orders::sim_step_order(mission.unit, mission.env);
    OA_CHECK(mission.used[1] == 1);
    OA_CHECK(mission.pieces[1].kind == 9u);
    OA_CHECK(mission.unit.node_list == 1);
    OA_CHECK(mission.pieces[1].marks == k_typed);

    World allied;
    allied.player.occupied = 1;
    allied.player.status = 2;
    allied.def->mission = 3;
    orders::sim_step_order(allied.unit, allied.env);
    OA_CHECK(allied.used[1] == 1 && allied.unit.node_list == 1);

    World quiet;
    quiet.player.occupied = 1;
    quiet.player.status = 3;
    quiet.def->mission = 9;
    orders::sim_step_order(quiet.unit, quiet.env);
    OA_CHECK(quiet.store.cursor == 0);
    quiet.player.status = 1;
    quiet.player.occupied = 0;
    orders::sim_step_order(quiet.unit, quiet.env);
    OA_CHECK(quiet.store.cursor == 0);
}

void check_queued_and_destruct() {
    World skip;
    skip.place(1, 1, 2);
    skip.place(2, 1, 0);
    skip.pieces[1].pieces = 1;
    skip.pieces[1].wake_tick = 0xffffffffu;
    skip.unit.flagged_node_list = 1;
    skip.pieces[1].marks = 0x20000;
    skip.pieces[2].marks = 0x20000;

    skip.handler_results[0] = 6;
    orders::sim_step_queued_pieces(skip.unit, skip.env);
    OA_CHECK(skip.handler_calls == 1);
    OA_CHECK(skip.pieces[1].pieces == 1u);
    OA_CHECK(skip.used[2] == 0 && skip.used[1] == 1);
    OA_CHECK(skip.pieces[2].marks == 0x28000);
    OA_CHECK(skip.unit.flagged_node_list == 1u);
    OA_CHECK(skip.pieces[1].next == 0u);

    World stop;
    stop.place(1, 1, 2);
    stop.place(2, 1, 3);
    stop.place(3, 1, 0);
    stop.pieces[1].pieces = 1;
    stop.pieces[1].wake_tick = 0xffffffffu;
    stop.unit.flagged_node_list = 1;
    stop.pieces[1].marks = 0x20000;
    stop.pieces[2].marks = 0x20000;
    stop.pieces[3].marks = 0x20000;

    stop.handler_results[0] = 6;
    orders::sim_step_queued_pieces(stop.unit, stop.env);
    OA_CHECK(stop.handler_calls == 1);
    OA_CHECK(stop.used[2] == 0 && stop.used[1] == 1);
    OA_CHECK(stop.unit.flagged_node_list == 1u);
    OA_CHECK(stop.pieces[1].next == 3u);

    World continues;
    continues.place(1, 1, 2);
    continues.place(2, 1, 0);
    continues.unit.flagged_node_list = 1;
    continues.pieces[1].marks = 0x20000;
    continues.pieces[2].marks = 0x20000;

    continues.handler_results[0] = 8;
    continues.handler_results[1] = 6;
    continues.handler_result_count = 2;
    orders::sim_step_queued_pieces(continues.unit, continues.env);
    OA_CHECK(continues.handler_calls == 2);

    World stopped;
    stopped.place(1, 1, 2);
    stopped.place(2, 1, 0);
    stopped.unit.flagged_node_list = 1;
    stopped.pieces[1].marks = 0x20000;
    stopped.pieces[2].marks = 0x20000;

    stopped.handler_results[0] = 7;
    stopped.handler_results[1] = 6;
    stopped.handler_result_count = 2;
    orders::sim_step_queued_pieces(stopped.unit, stopped.env);
    OA_CHECK(stopped.handler_calls == 1);
    OA_CHECK(stopped.used[1] == 0);

    World empty;
    SelectedUnits none{empty.selected, 4, 0};
    orders::sim_order_self_destruct(0u, none, empty.env);
    OA_CHECK(empty.name_lookups == 0);

    World hit;
    hit.place(1, 4, 0);
    hit.unit.node_list = 1;
    hit.name_id = 4;
    hit.selected_count = 1;
    hit.selected[0] = &hit.unit;
    SelectedUnits one{hit.selected, 4, 9};
    orders::sim_order_self_destruct(0u, one, hit.env);
    OA_CHECK(hit.last_name == "SELFDESTRUCT");
    OA_CHECK(hit.used[1] == 0 && hit.unit.node_list == 0);
    OA_CHECK(hit.crt_seed == 1 && hit.posts == 0 && hit.store.cursor == 0);
    OA_CHECK(one.count == 1u);

    World pair;
    pair.place(1, 4, 0);
    pair.place(2, 4, 0);
    pair.unit.node_list = 1;
    pair.extra.node_list = 2;
    pair.select_one(0, 0);
    pair.selected_count = 2;
    pair.selected[0] = &pair.unit;
    pair.selected[1] = &pair.extra;
    SelectedUnits two{pair.selected, 2, 0};
    orders::sim_order_self_destruct(0, two, pair.env);
    OA_CHECK(pair.used[1] == 0 && pair.used[2] == 0 && pair.posts == 0);
    OA_CHECK(pair.crt_seed == 1 && pair.store.cursor == 0 && pair.pickup_names == 0);
    OA_CHECK(pair.unit.node_list == 0 && pair.extra.node_list == 0);

    World post;
    post.select_one(4, 0);
    post.name_id = 8;
    SelectedUnits units{post.selected, 4, 0};
    orders::sim_order_self_destruct(7u, units, post.env);
    OA_CHECK(post.unit.node_list == 1 && post.pieces[1].kind == 8);
    OA_CHECK(post.pickup_names == 2 && post.crt_seed != 1);
    OA_CHECK(post.lookup_key == "SELF DESTRUCT ENGAGED");
    OA_CHECK(post.posts == 1);
    OA_CHECK(post.posted_text == post.lookup_text);
    OA_CHECK(post.posted_kind == 1u);
    OA_CHECK(post.posted_zero == 0u);
    OA_CHECK(post.posted_seat == 4u);
}

template <class Call>
void expect_program_end(
    const char* expected, Call call, std::source_location where = std::source_location::current()
) {
    oa::test::expect_abort(
        expected,
        [&] {
            World world;
            call(world);
        },
        where
    );
}

void check_ends() {
    expect_program_end("list full: order\n", [](World& w) {
        w.store.capacity = 1;
        orders::sim_queue_typed_piece(w.unit, 4, w.env);
    });
    expect_program_end("list full: order pieces\n", [](World& w) {
        auto pieces = std::make_unique<KingdomsOrder[]>(120004);
        auto used = std::make_unique<uint8_t[]>(120004);
        std::memset(used.get(), 1, 120003);
        w.store = {pieces.get(), used.get(), 120004};
        orders::sim_queue_typed_piece(w.unit, 4, w.env);
    });
    expect_program_end("order piece reference outside store\n", [](World& w) {
        w.unit.node_list = w.store.capacity;
        (void)orders::sim_current_piece_flags(&w.unit, w.store);
    });
    expect_program_end("order piece reference outside store\n", [](World& w) {
        auto slots = std::make_unique<KingdomsOrder[]>(120004);
        w.store.orders = slots.get();
        w.store.capacity = 120004;
        w.unit.node_list = 120003;
        (void)orders::sim_current_piece_flags(&w.unit, w.store);
    });
    expect_program_end("missing order piece arrays\n", [](World& w) {
        w.queue.orders = nullptr;
        orders::sim_queue_typed_piece(w.unit, 4, w.env);
    });
    expect_program_end("missing order piece arrays\n", [](World& w) {
        w.store.orders = nullptr;
        orders::sim_queue_typed_piece(w.unit, 4, w.env);
    });
    expect_program_end("missing order piece arrays\n", [](World& w) {
        w.store.in_use = nullptr;
        orders::sim_queue_typed_piece(w.unit, 4, w.env);
    });
    expect_program_end("missing order piece array\n", [](World& w) {
        w.store.orders = nullptr;
        w.unit.node_list = 1;
        (void)orders::sim_current_piece_flags(&w.unit, w.store);
    });
    expect_program_end("list full: selected units\n", [](World& w) {
        w.selected_count = 2;
        SelectedUnits list{w.selected, 1, 0};
        orders::sim_order_self_destruct(0, list, w.env);
    });
    expect_program_end("list full: selected units\n", [](World& w) {
        SelectedUnits list{w.selected, 1, 1};
        orders::selection_push(list, &w.unit);
    });
    expect_program_end("list full: selected units\n", [](World& w) {
        KingdomsUnit* slots[1501]{};
        SelectedUnits list{slots, 1501, 1500};
        orders::selection_push(list, &w.unit);
    });
    expect_program_end("list full: selected units\n", [](World& w) {
        w.env.hooks.fill_selected =
            [](void* c, void* output, orders::OrderPieceHooks::AppendSelected append) {
                for (int i = 0; i < 1501; ++i)
                    append(output, &World::self(c)->unit);
            };
        KingdomsUnit* slots[1501]{};
        SelectedUnits list{slots, 1501, 0};
        orders::sim_order_self_destruct(0, list, w.env);
    });
    expect_program_end("missing selected unit array\n", [](World& w) {
        SelectedUnits list{nullptr, 1, 0};
        orders::selection_push(list, &w.unit);
    });
    expect_program_end("not implemented: draw_state\n", [](World& w) {
        w.env.draw_state = nullptr;
        w.place(1, 1, 0);
        w.unit.node_list = 1;
        w.handler_results[0] = 3;
        orders::sim_step_order(w.unit, w.env);
    });
    expect_program_end("not implemented: script_by_kind\n", [](World& w) {
        w.env.hooks.script_by_kind = nullptr;
        (void)orders::sim_find_piece(w.unit, 5, w.env);
    });
    expect_program_end("not implemented: script_id_by_name\n", [](World& w) {
        w.env.hooks.script_id_by_name = nullptr;
        w.unit.carrier = 1;
        orders::sim_queue_becarried(w.unit, w.env);
    });
    expect_program_end("not implemented: unit_for_ref\n", [](World& w) {
        w.env.hooks.unit_for_ref = [](void*, oa_ref32) -> KingdomsUnit* { return nullptr; };
        w.unit.carrier = 1;
        orders::sim_queue_becarried(w.unit, w.env);
    });
    expect_program_end("not implemented: unit_for_ref\n", [](World& w) {
        w.env.hooks.unit_for_ref = nullptr;
        w.unit.carrier = 1;
        orders::sim_queue_becarried(w.unit, w.env);
    });
    expect_program_end("not implemented: run_handler\n", [](World& w) {
        w.env.hooks.run_handler = nullptr;
        w.place(1, 1, 0);
        w.unit.node_list = 1;
        orders::sim_step_order(w.unit, w.env);
    });
    expect_program_end("not implemented: order queue\n", [](World& w) {
        w.env.queue = nullptr;
        orders::sim_queue_typed_piece(w.unit, 5, w.env);
    });
    expect_program_end("not implemented: player_for_seat\n", [](World& w) {
        w.env.hooks.player_for_seat = nullptr;
        orders::sim_step_order(w.unit, w.env);
    });
    const auto engage = [](World& w) {
        w.select_one(0, 0);
        SelectedUnits list{w.selected, 1, 0};
        orders::sim_order_self_destruct(0, list, w.env);
    };
    expect_program_end("not implemented: fill_selected\n", [engage](World& w) {
        w.env.hooks.fill_selected = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: issue tables\n", [engage](World& w) {
        w.env.issue_tables = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: issue hooks\n", [engage](World& w) {
        w.env.issue_hooks = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: collected units\n", [engage](World& w) {
        w.env.collected = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: local units\n", [engage](World& w) {
        w.env.local_units = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: crt seed\n", [engage](World& w) {
        w.env.crt_seed = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: draw_state\n", [engage](World& w) {
        w.env.draw_state = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: lookup_text\n", [engage](World& w) {
        w.env.hooks.lookup_text = nullptr;
        engage(w);
    });
    expect_program_end("not implemented: post_text\n", [engage](World& w) {
        w.env.hooks.post_text = nullptr;
        engage(w);
    });
}

} // namespace

int main() {
    check_unit_chat();
    check_layout();
    check_pickup_timer();
    check_scheduler_edges();
    check_reference_pieces();
    check_reference_steps();
    check_reference_queues();
    check_leaves();
    check_find_and_drop();
    check_adjust();
    check_queue_paths();
    check_step();
    check_queued_and_destruct();
    check_ends();
    if (oa::test::failed_checks() == 0) {
        std::printf("order pieces ok\n");
    }
    return oa::test::check_exit_status();
}
