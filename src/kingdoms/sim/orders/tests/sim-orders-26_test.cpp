// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece queue, the step, and the self-destruct order.

#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/kingdoms/sim/orders/landing_orders.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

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
constexpr uint32_t k_move_maneuver = 0x00010000u;
constexpr uint32_t k_move_script = 0x00020000u;
constexpr uint32_t k_move_both = 0x00030000u;
constexpr uint32_t k_flagged_script = 0x00020000u;
constexpr uint32_t k_keep = 0x4u;
constexpr uint32_t k_not_head = 0x8000u;
constexpr uint32_t k_typed = 0x2000u;
constexpr uint32_t k_gated = 0x8u;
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

// Reference cases, generated: set shgttmwspn, 8 cases. Do not edit by hand.
enum UnitChatBuffer : int8_t {
    unit_chat_unit,
    unit_chat_game,
    unit_chat_settings,
    unit_chat_interface,
    unit_chat_key,
    unit_chat_line
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitChatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitChatCase {
    const char* name{};
    UnitChatRef actor{};
    UnitChatRef label{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_flags{};
    uint8_t game_local{};
    UnitChatRef settings_options{};
    uint8_t interface_level{};
    UnitChatRef session{};
    UnitChatRef preferences{};
    /// Index into unit_chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnitChatCase unit_chat_cases[] = {
    {"local",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     181u,
     1u,
     16777216u,
     1u,
     {unit_chat_interface, 0},
     1u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     0,
     2},
    {"computer",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     172u,
     1u,
     16777216u,
     0u,
     {unit_chat_interface, 0},
     1u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     2,
     0},
    {"off",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     5u,
     0u,
     16777216u,
     0u,
     {unit_chat_interface, 0},
     0u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     2,
     0},
    {"dead",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     1u,
     2u,
     4278190079u,
     2u,
     {unit_chat_interface, 0},
     1u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     2,
     0},
    {"high slot",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     65535u,
     9u,
     4294967295u,
     9u,
     {unit_chat_interface, 0},
     128u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     2,
     2},
    {"zero slot",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     0u,
     0u,
     16781312u,
     0u,
     {unit_chat_interface, 0},
     2u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     4,
     2},
    {"absent",
     {unit_chat_unit, 0},
     {-1, 0},
     32768u,
     4u,
     16777216u,
     4u,
     {unit_chat_interface, 0},
     255u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     6,
     2},
    {"adjacent flag",
     {unit_chat_unit, 0},
     {unit_chat_key, 0},
     2u,
     5u,
     1u,
     5u,
     {unit_chat_interface, 0},
     1u,
     {unit_chat_game, 0},
     {unit_chat_settings, 0},
     8,
     0},
};

enum UnitChatCalled : uint8_t { unit_chat_calls_lookup, unit_chat_calls_post };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitChatCall {
    UnitChatCalled called{};
    uint8_t argument_count{};
    UnitChatRef arguments[4]{};
    UnitChatRef result{};
};

inline constexpr UnitChatCall unit_chat_calls[] = {
    {unit_chat_calls_lookup, 1, {{unit_chat_key, 0}}, {unit_chat_line, 0}},
    {unit_chat_calls_post, 4, {{unit_chat_line, 0}, {-1, 1}, {-1, 939524277}, {-1, 10}}, {-1, 0}},
    {unit_chat_calls_lookup, 1, {{unit_chat_key, 0}}, {unit_chat_line, 0}},
    {unit_chat_calls_post, 4, {{unit_chat_line, 0}, {-1, 1}, {-1, 939589631}, {-1, 10}}, {-1, 0}},
    {unit_chat_calls_lookup, 1, {{unit_chat_key, 0}}, {unit_chat_key, 0}},
    {unit_chat_calls_post, 4, {{unit_chat_key, 0}, {-1, 1}, {-1, 939524096}, {-1, 10}}, {-1, 0}},
    {unit_chat_calls_lookup, 1, {{-1, 0}}, {-1, 0}},
    {unit_chat_calls_post, 4, {{-1, 0}, {-1, 1}, {-1, 939556864}, {-1, 10}}, {-1, 0}},
};
// End of reference cases shgttmwspn.

const char* chat_text(UnitChatRef ref) {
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

// Reference cases, generated: set pxsrvsmpqj, 8 cases. Do not edit by hand.
enum AdjustPieceCountBuffer : int8_t {
    adjust_piece_count_unit,
    adjust_piece_count_piece,
    adjust_piece_count_scripts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdjustPieceCountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdjustPieceCountCase {
    uint32_t type_word{};
    AdjustPieceCountRef owner{};
    uint32_t parameter{};
    int32_t amount{};
    AdjustPieceCountRef unit_head{};
    uint8_t piece_kind{};
    int32_t piece_count{};
    int32_t piece_extra{};
    AdjustPieceCountRef table{};
    /// Index into adjust_piece_count_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AdjustPieceCountCase adjust_piece_count_cases[] = {
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     2147483647,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     6,
     {adjust_piece_count_scripts, 0},
     0,
     2},
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     2,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     9999999,
     {adjust_piece_count_scripts, 0},
     2,
     1},
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     1,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     10000000,
     {adjust_piece_count_scripts, 0},
     3,
     0},
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     -20,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     50,
     {adjust_piece_count_scripts, 0},
     3,
     1},
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     -20,
     {adjust_piece_count_piece, 0},
     3u,
     9,
     50,
     {adjust_piece_count_scripts, 0},
     4,
     0},
    {256u,
     {adjust_piece_count_unit, 0},
     4u,
     5,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     5,
     {adjust_piece_count_scripts, 0},
     4,
     0},
    {3u,
     {adjust_piece_count_unit, 0},
     4u,
     0,
     {adjust_piece_count_piece, 0},
     3u,
     4,
     10,
     {adjust_piece_count_scripts, 0},
     4,
     0},
    {256u,
     {adjust_piece_count_unit, 0},
     4u,
     5,
     {adjust_piece_count_piece, 0},
     0u,
     4,
     6,
     {adjust_piece_count_scripts, 0},
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdjustPieceCountChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdjustPieceCountChange adjust_piece_count_changes[] = {
    {adjust_piece_count_piece, 82, 0x05},
    {adjust_piece_count_piece, 85, 0x80},
    {adjust_piece_count_piece, 82, 0x80},
    {adjust_piece_count_piece, 82, 0x1e},
};

// End of reference cases pxsrvsmpqj.
// Reference cases, generated: set pmjqtjtqsq, 5 cases. Do not edit by hand.
enum ClearPieceBitBuffer : int8_t { clear_piece_bit_piece };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearPieceBitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearPieceBitCase {
    uint32_t ignored{};
    ClearPieceBitRef order{};
    uint32_t piece_marks{};
    uint32_t result{};
    /// Index into clear_piece_bit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearPieceBitCase clear_piece_bit_cases[] = {
    {99u, {clear_piece_bit_piece, 0}, 2097155u, 3u, 0, 1},
    {99u, {clear_piece_bit_piece, 0}, 3u, 3u, 1, 0},
    {99u, {clear_piece_bit_piece, 0}, 4294967295u, 4292870143u, 1, 1},
    {99u, {clear_piece_bit_piece, 0}, 4292870143u, 4292870143u, 2, 0},
    {99u, {clear_piece_bit_piece, 0}, 2097152u, 0u, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearPieceBitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearPieceBitChange clear_piece_bit_changes[] = {
    {clear_piece_bit_piece, 92, 0x00},
    {clear_piece_bit_piece, 92, 0xdf},
    {clear_piece_bit_piece, 92, 0x00},
};

// End of reference cases pmjqtjtqsq.
// Reference cases, generated: set ytxstvvyhs, 6 cases. Do not edit by hand.
enum CurrentPieceFlagsBuffer : int8_t { current_piece_flags_unit, current_piece_flags_piece };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CurrentPieceFlagsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CurrentPieceFlagsCase {
    CurrentPieceFlagsRef owner{};
    CurrentPieceFlagsRef unit_head{};
    uint32_t piece_marks{};
    uint32_t piece_target{};
    uint32_t result{};
};

inline constexpr CurrentPieceFlagsCase current_piece_flags_cases[] = {
    {{-1, 0}, {-1, 0}, 0u, 0u, 0u},
    {{current_piece_flags_unit, 0}, {-1, 0}, 0u, 0u, 0u},
    {{current_piece_flags_unit, 0}, {current_piece_flags_piece, 0}, 42u, 85u, 42u},
    {{current_piece_flags_unit, 0}, {current_piece_flags_piece, 0}, 2048u, 85u, 2048u},
    {{current_piece_flags_unit, 0}, {current_piece_flags_piece, 0}, 8u, 85u, 8u},
    {{current_piece_flags_unit, 0}, {current_piece_flags_piece, 0}, 4294967287u, 85u, 4294967287u},
};

// End of reference cases ytxstvvyhs.
// Reference cases, generated: set xsjjwkqkrx, 2 cases. Do not edit by hand.
enum DropOrderPiecesBuffer : int8_t { drop_order_pieces_unit, drop_order_pieces_piece };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropOrderPiecesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropOrderPiecesCase {
    DropOrderPiecesRef owner{};
    uint32_t flag{};
    DropOrderPiecesRef unit_head{};
    uint32_t piece_marks{};
    /// Index into drop_order_pieces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_order_pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DropOrderPiecesCase drop_order_pieces_cases[] = {
    {{drop_order_pieces_unit, 0}, 0u, {drop_order_pieces_piece, 0}, 4u, 0, 0, 0, 0},
    {{drop_order_pieces_unit, 0}, 2u, {drop_order_pieces_piece, 0}, 4u, 0, 2, 0, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropOrderPiecesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DropOrderPiecesChange drop_order_pieces_changes[] = {
    {drop_order_pieces_unit, 97, 0x00},
    {drop_order_pieces_unit, 99, 0x00},
};

enum DropOrderPiecesCalled : uint8_t {
    drop_order_pieces_calls_destroy,
    drop_order_pieces_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropOrderPiecesCall {
    DropOrderPiecesCalled called{};
    uint8_t argument_count{};
    DropOrderPiecesRef arguments[1]{};
    DropOrderPiecesRef result{};
};

inline constexpr DropOrderPiecesCall drop_order_pieces_calls[] = {
    {drop_order_pieces_calls_destroy, 1, {{drop_order_pieces_piece, 0}}, {-1, 0}},
    {drop_order_pieces_calls_release, 1, {{drop_order_pieces_piece, 0}}, {-1, 0}},
};

// End of reference cases xsjjwkqkrx.
// Reference cases, generated: set wrxnyymrrk, 3 cases. Do not edit by hand.
enum FindPieceBuffer : int8_t { find_piece_unit, find_piece_piece, find_piece_scripts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindPieceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindPieceCase {
    FindPieceRef owner{};
    uint32_t type_word{};
    FindPieceRef unit_head{};
    uint8_t piece_kind{};
    uint32_t scripts_marks{};
    FindPieceRef table{};
    FindPieceRef result{};
};

inline constexpr FindPieceCase find_piece_cases[] = {
    {{find_piece_unit, 0},
     261u,
     {find_piece_piece, 0},
     5u,
     0u,
     {find_piece_scripts, 0},
     {find_piece_piece, 0}},
    {{find_piece_unit, 0},
     5u,
     {find_piece_piece, 0},
     5u,
     131072u,
     {find_piece_scripts, 0},
     {-1, 0}},
    {{find_piece_unit, 0}, 4u, {find_piece_piece, 0}, 5u, 0u, {find_piece_scripts, 0}, {-1, 0}},
};

// End of reference cases wrxnyymrrk.
// Reference cases, generated: set zzxtnwqrpx, 15 cases. Do not edit by hand.
struct OrderCodePassesCase {
    uint32_t code{};
    uint32_t result{};
};

inline constexpr OrderCodePassesCase order_code_passes_cases[] = {
    {5u, 0u},
    {10u, 0u},
    {14u, 0u},
    {0u, 1u},
    {4u, 1u},
    {6u, 1u},
    {9u, 1u},
    {11u, 1u},
    {13u, 1u},
    {15u, 1u},
    {261u, 0u},
    {266u, 0u},
    {270u, 0u},
    {262u, 1u},
    {4294967054u, 0u},
};

// End of reference cases zzxtnwqrpx.
// Reference cases, generated: set ymzhhvnkjk, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderSelfDestructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OrderSelfDestructCase {
    uint32_t ignored{};
    /// Index into order_self_destruct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OrderSelfDestructCase order_self_destruct_cases[] = {
    {123u, 0, 2},
};

enum OrderSelfDestructCalled : uint8_t {
    order_self_destruct_calls_fill,
    order_self_destruct_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderSelfDestructCall {
    OrderSelfDestructCalled called{};
    uint8_t argument_count{};
    OrderSelfDestructRef arguments[1]{};
    OrderSelfDestructRef result{};
};

inline constexpr OrderSelfDestructCall order_self_destruct_calls[] = {
    {order_self_destruct_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {order_self_destruct_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases ymzhhvnkjk.
// Reference cases, generated: set mmsnsgjwhx, 6 cases. Do not edit by hand.
enum PieceValueIfBitBuffer : int8_t { piece_value_if_bit_unit, piece_value_if_bit_piece };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceValueIfBitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PieceValueIfBitCase {
    PieceValueIfBitRef owner{};
    PieceValueIfBitRef unit_head{};
    uint32_t piece_marks{};
    uint32_t piece_target{};
    uint32_t result{};
};

inline constexpr PieceValueIfBitCase piece_value_if_bit_cases[] = {
    {{-1, 0}, {-1, 0}, 0u, 0u, 0u},
    {{piece_value_if_bit_unit, 0}, {-1, 0}, 0u, 0u, 0u},
    {{piece_value_if_bit_unit, 0}, {piece_value_if_bit_piece, 0}, 42u, 85u, 85u},
    {{piece_value_if_bit_unit, 0}, {piece_value_if_bit_piece, 0}, 2048u, 85u, 0u},
    {{piece_value_if_bit_unit, 0}, {piece_value_if_bit_piece, 0}, 8u, 85u, 85u},
    {{piece_value_if_bit_unit, 0}, {piece_value_if_bit_piece, 0}, 4294967287u, 85u, 0u},
};

// End of reference cases mmsnsgjwhx.
// Reference cases, generated: set yjhwkvmmgq, 1 case. Do not edit by hand.
enum QueueBecarriedBuffer : int8_t { queue_becarried_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueueBecarriedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueueBecarriedCase {
    QueueBecarriedRef owner{};
    uint32_t unit_carrier{};
};

inline constexpr QueueBecarriedCase queue_becarried_cases[] = {
    {{queue_becarried_unit, 0}, 0u},
};

// End of reference cases yjhwkvmmgq.
// Reference cases, generated: set xwxypzgsqv, 2 cases. Do not edit by hand.
enum QueueChosenScriptBuffer : int8_t {
    queue_chosen_script_unit,
    queue_chosen_script_other,
    queue_chosen_script_piece
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueueChosenScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueueChosenScriptCase {
    QueueChosenScriptRef owner{};
    QueueChosenScriptRef target{};
    uint32_t extra{};
    uint32_t unit_flags{};
    int32_t unit_x{};
    int32_t unit_z{};
    uint32_t other_flags{};
    int16_t piece_mark_x{};
    int16_t piece_mark_z{};
    uint32_t result{};
    /// Index into queue_chosen_script_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into queue_chosen_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QueueChosenScriptCase queue_chosen_script_cases[] = {
    {{queue_chosen_script_unit, 0},
     {queue_chosen_script_other, 0},
     0u,
     16908288u,
     305419896,
     -1698898192,
     16777216u,
     30583,
     -30584,
     1u,
     0,
     1,
     0,
     4},
    {{queue_chosen_script_unit, 0},
     {queue_chosen_script_other, 0},
     1u,
     16908288u,
     305419896,
     -1698898192,
     16777216u,
     30583,
     -30584,
     0u,
     1,
     0,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QueueChosenScriptChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QueueChosenScriptChange queue_chosen_script_changes[] = {
    {queue_chosen_script_piece, 4, 0x09},
};

enum QueueChosenScriptCalled : uint8_t {
    queue_chosen_script_calls_choose,
    queue_chosen_script_calls_allocate,
    queue_chosen_script_calls_construct,
    queue_chosen_script_calls_queue
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueueChosenScriptCall {
    QueueChosenScriptCalled called{};
    uint8_t argument_count{};
    QueueChosenScriptRef arguments[13]{};
    QueueChosenScriptRef result{};
};

inline constexpr QueueChosenScriptCall queue_chosen_script_calls[] = {
    {queue_chosen_script_calls_choose,
     6,
     {{-2, 0},
      {-1, 8},
      {queue_chosen_script_unit, 0},
      {queue_chosen_script_other, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 3141623}},
    {queue_chosen_script_calls_allocate, 1, {{-1, 114}}, {queue_chosen_script_piece, 0}},
    {queue_chosen_script_calls_construct,
     13,
     {{queue_chosen_script_piece, 0},
      {-1, 3435921417},
      {queue_chosen_script_other, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {queue_chosen_script_piece, 0}},
    {queue_chosen_script_calls_queue,
     2,
     {{queue_chosen_script_unit, 0}, {queue_chosen_script_piece, 0}},
     {-1, 0}},
    {queue_chosen_script_calls_choose,
     6,
     {{-2, 0},
      {-1, 8},
      {queue_chosen_script_unit, 0},
      {queue_chosen_script_other, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 3141623}},
};

// End of reference cases xwxypzgsqv.
// Reference cases, generated: set ngtkgtysrm, 2 cases. Do not edit by hand.
enum QueueTypedPieceBuffer : int8_t { queue_typed_piece_unit, queue_typed_piece_piece };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueueTypedPieceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueueTypedPieceCase {
    QueueTypedPieceRef owner{};
    uint32_t type_word{};
    uint32_t piece_marks{};
    /// Index into queue_typed_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into queue_typed_piece_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QueueTypedPieceCase queue_typed_piece_cases[] = {
    {{queue_typed_piece_unit, 0}, 256u, 0u, 0, 0, 0, 0},
    {{queue_typed_piece_unit, 0}, 4612u, 5u, 0, 2, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QueueTypedPieceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QueueTypedPieceChange queue_typed_piece_changes[] = {
    {queue_typed_piece_piece, 4, 0x04},
    {queue_typed_piece_piece, 91, 0x20},
};

enum QueueTypedPieceCalled : uint8_t {
    queue_typed_piece_calls_allocate,
    queue_typed_piece_calls_construct,
    queue_typed_piece_calls_queue
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueueTypedPieceCall {
    QueueTypedPieceCalled called{};
    uint8_t argument_count{};
    QueueTypedPieceRef arguments[13]{};
    QueueTypedPieceRef result{};
};

inline constexpr QueueTypedPieceCall queue_typed_piece_calls[] = {
    {queue_typed_piece_calls_allocate, 1, {{-1, 114}}, {queue_typed_piece_piece, 0}},
    {queue_typed_piece_calls_construct,
     13,
     {{queue_typed_piece_piece, 0},
      {-1, 4612},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {queue_typed_piece_piece, 0}},
    {queue_typed_piece_calls_queue,
     2,
     {{queue_typed_piece_unit, 0}, {queue_typed_piece_piece, 0}},
     {-1, 0}},
};

// End of reference cases ngtkgtysrm.
// Reference cases, generated: set vszgsrrwjz, 3 cases. Do not edit by hand.
enum SleepPieceBuffer : int8_t { sleep_piece_piece, sleep_piece_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SleepPieceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SleepPieceCase {
    SleepPieceRef order{};
    uint32_t delay{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    SleepPieceRef match{};
    /// Index into sleep_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SleepPieceCase sleep_piece_cases[] = {
    {{sleep_piece_piece, 0}, 5u, 4u, 0u, 100u, {sleep_piece_game, 0}, 0, 2},
    {{sleep_piece_piece, 0}, 1u, 1u, 105u, 4294967295u, {sleep_piece_game, 0}, 2, 1},
    {{sleep_piece_piece, 0}, 44u, 65538u, 0u, 4294967280u, {sleep_piece_game, 0}, 3, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SleepPieceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SleepPieceChange sleep_piece_changes[] = {
    {sleep_piece_piece, 6, 0x05},
    {sleep_piece_piece, 10, 0x69},
    {sleep_piece_piece, 10, 0x00},
    {sleep_piece_piece, 6, 0x03},
    {sleep_piece_piece, 10, 0x1c},
};

// End of reference cases vszgsrrwjz.
// Reference cases, generated: set syhmrmhtty, 4 cases. Do not edit by hand.
enum StepOrderBuffer : int8_t { step_order_unit, step_order_piece, step_order_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepOrderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepOrderCase {
    StepOrderRef owner{};
    StepOrderRef unit_head{};
    uint32_t unit_flags{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint32_t game_tick{};
    StepOrderRef match{};
    /// Index into step_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StepOrderCase step_order_cases[] = {
    {{step_order_unit, 0},
     {step_order_piece, 0},
     16777216u,
     2u,
     5u,
     5u,
     {step_order_game, 0},
     0,
     5},
    {{step_order_unit, 0},
     {step_order_piece, 0},
     16777216u,
     2u,
     6u,
     5u,
     {step_order_game, 0},
     5,
     0},
    {{step_order_unit, 0},
     {step_order_piece, 0},
     16781312u,
     2u,
     5u,
     5u,
     {step_order_game, 0},
     5,
     0},
    {{step_order_unit, 0}, {step_order_piece, 0}, 0u, 2u, 5u, 5u, {step_order_game, 0}, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepOrderChange step_order_changes[] = {
    {step_order_piece, 10, 0xff},
    {step_order_piece, 11, 0xff},
    {step_order_piece, 12, 0xff},
    {step_order_piece, 13, 0xff},
    {step_order_piece, 106, 0x01},
};

// End of reference cases syhmrmhtty.
// Reference cases, generated: set znpjhpqyxw, 2 cases. Do not edit by hand.
enum StepQueuedPiecesBuffer : int8_t {
    step_queued_pieces_unit,
    step_queued_pieces_piece,
    step_queued_pieces_game,
    step_queued_pieces_scripts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepQueuedPiecesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepQueuedPiecesCase {
    StepQueuedPiecesRef owner{};
    StepQueuedPiecesRef unit_head{};
    uint32_t piece_gate{};
    uint32_t piece_wake{};
    uint8_t piece_state{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    uint32_t game_tick{};
    StepQueuedPiecesRef match{};
    StepQueuedPiecesRef table{};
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

inline constexpr StepQueuedPiecesCase step_queued_pieces_cases[] = {
    {{step_queued_pieces_unit, 0},
     {step_queued_pieces_piece, 0},
     1u,
     100u,
     4u,
     5u,
     131072u,
     100u,
     {step_queued_pieces_game, 0},
     {step_queued_pieces_scripts, 0},
     1u,
     true,
     16807u,
     0,
     2,
     0,
     2},
    {{step_queued_pieces_unit, 0},
     {step_queued_pieces_piece, 0},
     1u,
     101u,
     4u,
     5u,
     131072u,
     100u,
     {step_queued_pieces_game, 0},
     {step_queued_pieces_scripts, 0},
     1u,
     false,
     0,
     2,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepQueuedPiecesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepQueuedPiecesChange step_queued_pieces_changes[] = {
    {step_queued_pieces_piece, 5, 0x05},
    {step_queued_pieces_piece, 10, 0x7a},
};

enum StepQueuedPiecesCalled : uint8_t { step_queued_pieces_calls_handler };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepQueuedPiecesCall {
    StepQueuedPiecesCalled called{};
    uint8_t argument_count{};
    StepQueuedPiecesRef arguments[3]{};
    StepQueuedPiecesRef result{};
};

inline constexpr StepQueuedPiecesCall step_queued_pieces_calls[] = {
    {step_queued_pieces_calls_handler,
     3,
     {{-1, 0}, {step_queued_pieces_piece, 0}, {-1, 0}},
     {-1, 1}},
    {step_queued_pieces_calls_handler,
     3,
     {{-1, 0}, {step_queued_pieces_piece, 0}, {-1, 0}},
     {-1, 3}},
};

// End of reference cases znpjhpqyxw.
// clang-format off
// Reference cases, generated: set swhyxtpyzp, 6 cases. Do not edit by hand.
enum SelfGestureBuffer : int8_t { self_gesture_game, self_gesture_unit, self_gesture_scripts, self_gesture_list, self_gesture_text, self_gesture_piece, self_gesture_player };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelfGestureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelfGestureCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    SelfGestureRef game_begin{};
    SelfGestureRef game_end{};
    SelfGestureRef game_first{};
    SelfGestureRef game_last{};
    uint32_t unit_flags{};
    SelfGestureRef unit_node{};
    SelfGestureRef unit_flagged{};
    SelfGestureRef unit_seat{};
    SelfGestureRef unit_carrier{};
    SelfGestureRef unit_definition{};
    uint32_t scripts_marks{};
    SelfGestureRef list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    SelfGestureRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    SelfGestureRef match{};
    SelfGestureRef table{};
    /// Index into self_gesture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into self_gesture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelfGestureCase self_gesture_cases[] = {
    {123u, 1u, 99, -17, 0u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 0u, {self_gesture_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 0, 0, 0, 6},
    {123u, 1u, 99, -17, 4u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 0u, {self_gesture_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 0, 0, 6, 6},
    {123u, 1u, 99, -17, 8u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 0u, {self_gesture_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 0, 0, 12, 6},
    {123u, 1u, 99, -17, 0u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {self_gesture_piece, 0}, {-1, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 0u, {self_gesture_unit, 0}, 4u, 0u, {self_gesture_unit, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 0, 9, 18, 5},
    {123u, 1u, 99, -17, 0u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {-1, 0}, {self_gesture_piece, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 131072u, {self_gesture_unit, 0}, 4u, 131072u, {self_gesture_unit, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 9, 10, 23, 4},
    {123u, 1u, 99, -17, 0u, 100u, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, {self_gesture_unit, 0}, 16777232u, {-1, 0}, {self_gesture_piece, 0}, {self_gesture_player, 0}, {-1, 0}, {-1, 0}, 131072u, {self_gesture_unit, 0}, 4u, 0u, {self_gesture_unit, 0}, 1u, 1u, {self_gesture_game, 0}, {self_gesture_scripts, 0}, 19, 0, 27, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelfGestureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SelfGestureChange self_gesture_changes[] = {
    {self_gesture_unit, 97, 0x00},
    {self_gesture_unit, 98, 0x00},
    {self_gesture_unit, 99, 0x00},
    {self_gesture_piece, 0, 0x10},
    {self_gesture_piece, 1, 0xa5},
    {self_gesture_piece, 2, 0xc7},
    {self_gesture_piece, 18, 0x10},
    {self_gesture_piece, 19, 0x57},
    {self_gesture_piece, 20, 0xcd},
    {self_gesture_unit, 101, 0x00},
    {self_gesture_unit, 102, 0x00},
    {self_gesture_unit, 103, 0x00},
    {self_gesture_piece, 0, 0x10},
    {self_gesture_piece, 1, 0xa5},
    {self_gesture_piece, 2, 0xc7},
    {self_gesture_piece, 18, 0x10},
    {self_gesture_piece, 19, 0x57},
    {self_gesture_piece, 20, 0xcd},
    {self_gesture_piece, 91, 0x80},
};
enum SelfGestureCalled : uint8_t { self_gesture_calls_fill, self_gesture_calls_name, self_gesture_calls_issue, self_gesture_calls_text_lookup, self_gesture_calls_post, self_gesture_calls_finish, self_gesture_calls_release, self_gesture_calls_signal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelfGestureCall {
    SelfGestureCalled called{};
    uint8_t argument_count{};
    SelfGestureRef arguments[7]{};
    SelfGestureRef result{};
};
inline constexpr SelfGestureCall self_gesture_calls[] = {
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_issue, 7, {{self_gesture_game, 95712}, {-1, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_gesture_calls_text_lookup, 1, {{-3, 0}}, {self_gesture_text, 0}},
    {self_gesture_calls_post, 4, {{self_gesture_text, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_issue, 7, {{self_gesture_game, 95712}, {-1, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_gesture_calls_text_lookup, 1, {{-3, 0}}, {self_gesture_text, 0}},
    {self_gesture_calls_post, 4, {{self_gesture_text, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_issue, 7, {{self_gesture_game, 95712}, {-1, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_gesture_calls_text_lookup, 1, {{-3, 0}}, {self_gesture_text, 0}},
    {self_gesture_calls_post, 4, {{self_gesture_text, 0}, {-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_signal, 2, {{self_gesture_unit, 0}, {-1, 3}}, {-1, 0}},
    {self_gesture_calls_release, 1, {{self_gesture_piece, 0}}, {-1, 0}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_release, 1, {{self_gesture_piece, 0}}, {-1, 0}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_gesture_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_gesture_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases swhyxtpyzp.
// Reference cases, generated: set yshpnnhxtw, 3 cases. Do not edit by hand.
enum SelfIssueBuffer : int8_t { self_issue_game, self_issue_unit, self_issue_scripts, self_issue_list, self_issue_text, self_issue_piece, self_issue_player, self_issue_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelfIssueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelfIssueCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    SelfIssueRef game_begin{};
    SelfIssueRef game_end{};
    SelfIssueRef game_first{};
    SelfIssueRef game_last{};
    uint32_t unit_flags{};
    SelfIssueRef unit_node{};
    SelfIssueRef unit_flagged{};
    SelfIssueRef unit_seat{};
    SelfIssueRef unit_carrier{};
    SelfIssueRef unit_definition{};
    uint32_t scripts_marks{};
    SelfIssueRef list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    SelfIssueRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    SelfIssueRef match{};
    SelfIssueRef table{};
    /// Index into self_issue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelfIssueCase self_issue_cases[] = {
    {123u, 1u, 99, -17, 0u, 100u, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_issue_player, 0}, {-1, 0}, {self_issue_defn, 0}, 0u, {self_issue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_issue_game, 0}, {self_issue_scripts, 0}, 0, 7},
    {123u, 1u, 99, -17, 4u, 100u, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_issue_player, 0}, {-1, 0}, {self_issue_defn, 0}, 0u, {self_issue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_issue_game, 0}, {self_issue_scripts, 0}, 7, 7},
    {123u, 1u, 99, -17, 8u, 100u, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, {self_issue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {self_issue_player, 0}, {-1, 0}, {self_issue_defn, 0}, 0u, {self_issue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, {self_issue_game, 0}, {self_issue_scripts, 0}, 14, 7},
};
enum SelfIssueCalled : uint8_t { self_issue_calls_fill, self_issue_calls_name, self_issue_calls_text_lookup, self_issue_calls_post, self_issue_calls_finish, self_issue_calls_release, self_issue_calls_signal, self_issue_calls_rand_draw, self_issue_calls_pickup };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelfIssueCall {
    SelfIssueCalled called{};
    uint8_t argument_count{};
    SelfIssueRef arguments[10]{};
    SelfIssueRef result{};
};
inline constexpr SelfIssueCall self_issue_calls[] = {
    {self_issue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_issue_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_issue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_issue_calls_pickup, 10, {{-1, 4}, {-1, 0}, {-1, 0}, {self_issue_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_issue_calls_text_lookup, 1, {{-3, 0}}, {self_issue_text, 0}},
    {self_issue_calls_post, 4, {{self_issue_text, 0}, {-1, 1}, {-1, 0}, {self_issue_game, 9473}}, {-1, 0}},
    {self_issue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_issue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_issue_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_issue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_issue_calls_pickup, 10, {{-1, 4}, {-1, 1}, {-1, 0}, {self_issue_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_issue_calls_text_lookup, 1, {{-3, 0}}, {self_issue_text, 0}},
    {self_issue_calls_post, 4, {{self_issue_text, 0}, {-1, 1}, {-1, 0}, {self_issue_game, 9473}}, {-1, 0}},
    {self_issue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_issue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_issue_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {self_issue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_issue_calls_pickup, 10, {{-1, 4}, {-1, 1}, {-1, 1}, {self_issue_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {self_issue_calls_text_lookup, 1, {{-3, 0}}, {self_issue_text, 0}},
    {self_issue_calls_post, 4, {{self_issue_text, 0}, {-1, 1}, {-1, 0}, {self_issue_game, 9473}}, {-1, 0}},
    {self_issue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases yshpnnhxtw.
// Reference cases, generated: set ztxkhmnzrv, 3 cases. Do not edit by hand.
enum SelfQueueBuffer : int8_t { self_queue_game, self_queue_unit, self_queue_scripts, self_queue_list, self_queue_text, self_queue_piece, self_queue_player, self_queue_defn, self_queue_prior };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelfQueueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelfQueueCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    SelfQueueRef game_begin{};
    SelfQueueRef game_end{};
    SelfQueueRef game_first{};
    SelfQueueRef game_last{};
    uint32_t unit_flags{};
    SelfQueueRef unit_node{};
    SelfQueueRef unit_flagged{};
    SelfQueueRef unit_seat{};
    SelfQueueRef unit_carrier{};
    SelfQueueRef unit_definition{};
    uint32_t scripts_marks{};
    SelfQueueRef list_entry{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    SelfQueueRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t prior_kind{};
    SelfQueueRef prior_bound{};
    uint32_t prior_marks{};
    SelfQueueRef prior_next{};
    SelfQueueRef match{};
    SelfQueueRef table{};
    /// Index into self_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into self_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelfQueueCase self_queue_cases[] = {
    {123u, 1u, 99, -17, 0u, 100u, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, 16777232u, {self_queue_prior, 0}, {-1, 0}, {self_queue_player, 0}, {-1, 0}, {self_queue_defn, 0}, 0u, {self_queue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 3u, {self_queue_unit, 0}, 0u, {-1, 0}, {self_queue_game, 0}, {self_queue_scripts, 0}, 0, 27, 0, 11},
    {123u, 1u, 99, -17, 4u, 100u, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, 16777232u, {self_queue_prior, 0}, {-1, 0}, {self_queue_player, 0}, {-1, 0}, {self_queue_defn, 0}, 0u, {self_queue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 3u, {self_queue_unit, 0}, 0u, {-1, 0}, {self_queue_game, 0}, {self_queue_scripts, 0}, 27, 23, 11, 9},
    {123u, 1u, 99, -17, 8u, 100u, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, {self_queue_unit, 0}, 16777232u, {self_queue_prior, 0}, {-1, 0}, {self_queue_player, 0}, {-1, 0}, {self_queue_defn, 0}, 0u, {self_queue_unit, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 3u, {self_queue_unit, 0}, 0u, {-1, 0}, {self_queue_game, 0}, {self_queue_scripts, 0}, 50, 23, 20, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelfQueueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SelfQueueChange self_queue_changes[] = {
    {self_queue_unit, 97, 0xb6},
    {self_queue_piece, 0, 0x10},
    {self_queue_piece, 1, 0xa5},
    {self_queue_piece, 2, 0xc7},
    {self_queue_piece, 4, 0x04},
    {self_queue_piece, 10, 0xff},
    {self_queue_piece, 11, 0xff},
    {self_queue_piece, 12, 0xff},
    {self_queue_piece, 13, 0xff},
    {self_queue_piece, 15, 0xb1},
    {self_queue_piece, 16, 0x01},
    {self_queue_piece, 17, 0x38},
    {self_queue_piece, 18, 0x10},
    {self_queue_piece, 19, 0x57},
    {self_queue_piece, 20, 0xcd},
    {self_queue_piece, 31, 0xb6},
    {self_queue_piece, 32, 0x01},
    {self_queue_piece, 33, 0x38},
    {self_queue_piece, 90, 0x01},
    {self_queue_piece, 91, 0x10},
    {self_queue_piece, 94, 0x64},
    {self_queue_prior, 0, 0x10},
    {self_queue_prior, 1, 0xa5},
    {self_queue_prior, 2, 0xc7},
    {self_queue_prior, 18, 0x10},
    {self_queue_prior, 19, 0x57},
    {self_queue_prior, 20, 0xcd},
    {self_queue_piece, 0, 0x10},
    {self_queue_piece, 1, 0xa5},
    {self_queue_piece, 2, 0xc7},
    {self_queue_piece, 4, 0x04},
    {self_queue_piece, 10, 0xff},
    {self_queue_piece, 11, 0xff},
    {self_queue_piece, 12, 0xff},
    {self_queue_piece, 13, 0xff},
    {self_queue_piece, 15, 0xb1},
    {self_queue_piece, 16, 0x01},
    {self_queue_piece, 17, 0x38},
    {self_queue_piece, 18, 0x10},
    {self_queue_piece, 19, 0x57},
    {self_queue_piece, 20, 0xcd},
    {self_queue_piece, 31, 0xb6},
    {self_queue_piece, 32, 0x01},
    {self_queue_piece, 33, 0x38},
    {self_queue_piece, 90, 0x01},
    {self_queue_piece, 91, 0x10},
    {self_queue_piece, 94, 0x64},
    {self_queue_prior, 103, 0xb6},
    {self_queue_prior, 104, 0x01},
    {self_queue_prior, 105, 0x38},
    {self_queue_unit, 97, 0xb6},
    {self_queue_piece, 0, 0x10},
    {self_queue_piece, 1, 0xa5},
    {self_queue_piece, 2, 0xc7},
    {self_queue_piece, 4, 0x04},
    {self_queue_piece, 10, 0xff},
    {self_queue_piece, 11, 0xff},
    {self_queue_piece, 12, 0xff},
    {self_queue_piece, 13, 0xff},
    {self_queue_piece, 15, 0xb1},
    {self_queue_piece, 16, 0x01},
    {self_queue_piece, 17, 0x38},
    {self_queue_piece, 18, 0x10},
    {self_queue_piece, 19, 0x57},
    {self_queue_piece, 20, 0xcd},
    {self_queue_piece, 31, 0xb6},
    {self_queue_piece, 32, 0x01},
    {self_queue_piece, 33, 0x38},
    {self_queue_piece, 90, 0x01},
    {self_queue_piece, 94, 0x64},
    {self_queue_piece, 103, 0xc1},
    {self_queue_piece, 104, 0x01},
    {self_queue_piece, 105, 0x38},
};
enum SelfQueueCalled : uint8_t { self_queue_calls_fill, self_queue_calls_name, self_queue_calls_text_lookup, self_queue_calls_post, self_queue_calls_finish, self_queue_calls_release, self_queue_calls_signal, self_queue_calls_rand_draw, self_queue_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelfQueueCall {
    SelfQueueCalled called{};
    uint8_t argument_count{};
    SelfQueueRef arguments[4]{};
    SelfQueueRef result{};
};
inline constexpr SelfQueueCall self_queue_calls[] = {
    {self_queue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_queue_calls_allocate, 1, {{-1, 114}}, {self_queue_piece, 0}},
    {self_queue_calls_signal, 2, {{self_queue_unit, 0}, {-1, 3}}, {-1, 0}},
    {self_queue_calls_release, 1, {{self_queue_prior, 0}}, {-1, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_text_lookup, 1, {{-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_post, 4, {{self_queue_text, 0}, {-1, 1}, {-1, 0}, {self_queue_game, 9473}}, {-1, 0}},
    {self_queue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_queue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_queue_calls_allocate, 1, {{-1, 114}}, {self_queue_piece, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_text_lookup, 1, {{-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_post, 4, {{self_queue_text, 0}, {-1, 1}, {-1, 0}, {self_queue_game, 9473}}, {-1, 0}},
    {self_queue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {self_queue_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_rand_draw, 0, {}, {-1, 0}},
    {self_queue_calls_allocate, 1, {{-1, 114}}, {self_queue_piece, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_name, 2, {{-2, 0}, {-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_text_lookup, 1, {{-3, 0}}, {self_queue_text, 0}},
    {self_queue_calls_post, 4, {{self_queue_text, 0}, {-1, 1}, {-1, 0}, {self_queue_game, 9473}}, {-1, 0}},
    {self_queue_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases ztxkhmnzrv.
// Reference cases, generated: set xmwwnhmgvx, 4 cases. Do not edit by hand.
enum TypedQueueBuffer : int8_t { typed_queue_game, typed_queue_unit, typed_queue_scripts, typed_queue_piece, typed_queue_player };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TypedQueueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TypedQueueCase {
    TypedQueueRef owner{};
    uint32_t type_word{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    TypedQueueRef game_begin{};
    TypedQueueRef game_end{};
    TypedQueueRef game_first{};
    TypedQueueRef game_last{};
    uint32_t unit_flags{};
    TypedQueueRef unit_node{};
    TypedQueueRef unit_flagged{};
    TypedQueueRef unit_seat{};
    TypedQueueRef unit_carrier{};
    TypedQueueRef unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    TypedQueueRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    TypedQueueRef match{};
    TypedQueueRef table{};
    /// Index into typed_queue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into typed_queue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TypedQueueCase typed_queue_cases[] = {
    {{typed_queue_unit, 0}, 256u, 1u, 99, -17, 0u, 100u, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {typed_queue_player, 0}, {-1, 0}, {-1, 0}, 5u, 0u, 0u, {-1, 0}, 1u, 1u, {typed_queue_game, 0}, {typed_queue_scripts, 0}, 0, 0, 0, 0},
    {{typed_queue_unit, 0}, 4612u, 1u, 99, -17, 0u, 100u, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {typed_queue_player, 0}, {-1, 0}, {-1, 0}, 5u, 0u, 0u, {-1, 0}, 1u, 1u, {typed_queue_game, 0}, {typed_queue_scripts, 0}, 0, 23, 0, 1},
    {{typed_queue_unit, 0}, 4u, 1u, 99, -17, 0u, 100u, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {typed_queue_player, 0}, {-1, 0}, {-1, 0}, 5u, 0u, 0u, {-1, 0}, 0u, 1u, {typed_queue_game, 0}, {typed_queue_scripts, 0}, 23, 17, 1, 2},
    {{typed_queue_unit, 0}, 4u, 1u, 99, -17, 0u, 100u, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, {typed_queue_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {typed_queue_player, 0}, {-1, 0}, {-1, 0}, 131072u, 0u, 0u, {-1, 0}, 1u, 1u, {typed_queue_game, 0}, {typed_queue_scripts, 0}, 40, 23, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TypedQueueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TypedQueueChange typed_queue_changes[] = {
    {typed_queue_unit, 97, 0xb4},
    {typed_queue_unit, 98, 0x01},
    {typed_queue_unit, 99, 0x38},
    {typed_queue_piece, 0, 0x10},
    {typed_queue_piece, 1, 0xa5},
    {typed_queue_piece, 2, 0xc7},
    {typed_queue_piece, 4, 0x04},
    {typed_queue_piece, 10, 0xff},
    {typed_queue_piece, 11, 0xff},
    {typed_queue_piece, 12, 0xff},
    {typed_queue_piece, 13, 0xff},
    {typed_queue_piece, 15, 0xb1},
    {typed_queue_piece, 16, 0x01},
    {typed_queue_piece, 17, 0x38},
    {typed_queue_piece, 18, 0x10},
    {typed_queue_piece, 19, 0x57},
    {typed_queue_piece, 20, 0xcd},
    {typed_queue_piece, 31, 0xb4},
    {typed_queue_piece, 32, 0x01},
    {typed_queue_piece, 33, 0x38},
    {typed_queue_piece, 90, 0x05},
    {typed_queue_piece, 91, 0x20},
    {typed_queue_piece, 94, 0x64},
    {typed_queue_piece, 0, 0x10},
    {typed_queue_piece, 1, 0xa5},
    {typed_queue_piece, 2, 0xc7},
    {typed_queue_piece, 4, 0x04},
    {typed_queue_piece, 10, 0xff},
    {typed_queue_piece, 11, 0xff},
    {typed_queue_piece, 12, 0xff},
    {typed_queue_piece, 13, 0xff},
    {typed_queue_piece, 18, 0x10},
    {typed_queue_piece, 19, 0x57},
    {typed_queue_piece, 20, 0xcd},
    {typed_queue_piece, 31, 0xb4},
    {typed_queue_piece, 32, 0x01},
    {typed_queue_piece, 33, 0x38},
    {typed_queue_piece, 90, 0x05},
    {typed_queue_piece, 91, 0x20},
    {typed_queue_piece, 94, 0x64},
    {typed_queue_unit, 101, 0xb4},
    {typed_queue_unit, 102, 0x01},
    {typed_queue_unit, 103, 0x38},
    {typed_queue_piece, 0, 0x10},
    {typed_queue_piece, 1, 0xa5},
    {typed_queue_piece, 2, 0xc7},
    {typed_queue_piece, 4, 0x04},
    {typed_queue_piece, 10, 0xff},
    {typed_queue_piece, 11, 0xff},
    {typed_queue_piece, 12, 0xff},
    {typed_queue_piece, 13, 0xff},
    {typed_queue_piece, 15, 0xb1},
    {typed_queue_piece, 16, 0x01},
    {typed_queue_piece, 17, 0x38},
    {typed_queue_piece, 18, 0x10},
    {typed_queue_piece, 19, 0x57},
    {typed_queue_piece, 20, 0xcd},
    {typed_queue_piece, 31, 0xb4},
    {typed_queue_piece, 32, 0x01},
    {typed_queue_piece, 33, 0x38},
    {typed_queue_piece, 91, 0x20},
    {typed_queue_piece, 92, 0x02},
    {typed_queue_piece, 94, 0x64},
};
enum TypedQueueCalled : uint8_t { typed_queue_calls_allocate, typed_queue_calls_release, typed_queue_calls_signal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TypedQueueCall {
    TypedQueueCalled called{};
    uint8_t argument_count{};
    TypedQueueRef arguments[1]{};
    TypedQueueRef result{};
};
inline constexpr TypedQueueCall typed_queue_calls[] = {
    {typed_queue_calls_allocate, 1, {{-1, 114}}, {typed_queue_piece, 0}},
    {typed_queue_calls_allocate, 1, {{-1, 114}}, {typed_queue_piece, 0}},
    {typed_queue_calls_release, 1, {{typed_queue_piece, 0}}, {-1, 0}},
    {typed_queue_calls_allocate, 1, {{-1, 114}}, {typed_queue_piece, 0}},
};
// End of reference cases xmwwnhmgvx.
// Reference cases, generated: set ypnxkvptxj, 1 case. Do not edit by hand.
enum FailedCarrierBuffer : int8_t { failed_carrier_game, failed_carrier_unit, failed_carrier_scripts, failed_carrier_piece, failed_carrier_player };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FailedCarrierRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FailedCarrierCase {
    FailedCarrierRef owner{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    FailedCarrierRef game_begin{};
    FailedCarrierRef game_end{};
    FailedCarrierRef game_first{};
    FailedCarrierRef game_last{};
    uint32_t unit_flags{};
    FailedCarrierRef unit_node{};
    FailedCarrierRef unit_flagged{};
    FailedCarrierRef unit_seat{};
    FailedCarrierRef unit_carrier{};
    FailedCarrierRef unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    FailedCarrierRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    FailedCarrierRef match{};
    FailedCarrierRef table{};
    /// Index into failed_carrier_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into failed_carrier_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FailedCarrierCase failed_carrier_cases[] = {
    {{failed_carrier_unit, 0}, 1u, 99, -17, 0u, 100u, {failed_carrier_unit, 0}, {failed_carrier_unit, 0}, {failed_carrier_unit, 0}, {failed_carrier_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {failed_carrier_player, 0}, {failed_carrier_unit, 0}, {-1, 0}, 5u, 0u, 0u, {-1, 0}, 1u, 1u, {failed_carrier_game, 0}, {failed_carrier_scripts, 0}, 0, 14, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FailedCarrierChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FailedCarrierChange failed_carrier_changes[] = {
    {failed_carrier_piece, 0, 0x10},
    {failed_carrier_piece, 1, 0xa5},
    {failed_carrier_piece, 2, 0xc7},
    {failed_carrier_piece, 10, 0xff},
    {failed_carrier_piece, 11, 0xff},
    {failed_carrier_piece, 12, 0xff},
    {failed_carrier_piece, 13, 0xff},
    {failed_carrier_piece, 18, 0x10},
    {failed_carrier_piece, 19, 0x57},
    {failed_carrier_piece, 20, 0xcd},
    {failed_carrier_piece, 31, 0xb4},
    {failed_carrier_piece, 32, 0x01},
    {failed_carrier_piece, 33, 0x38},
    {failed_carrier_piece, 94, 0x64},
};
enum FailedCarrierCalled : uint8_t { failed_carrier_calls_allocate, failed_carrier_calls_release, failed_carrier_calls_signal, failed_carrier_calls_missing };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FailedCarrierCall {
    FailedCarrierCalled called{};
    uint8_t argument_count{};
    FailedCarrierRef arguments[2]{};
    FailedCarrierRef result{};
};
inline constexpr FailedCarrierCall failed_carrier_calls[] = {
    {failed_carrier_calls_allocate, 1, {{-1, 114}}, {failed_carrier_piece, 0}},
    {failed_carrier_calls_missing, 2, {{-2, 0}, {-3, 0}}, {-1, 3141556}},
    {failed_carrier_calls_release, 1, {{failed_carrier_piece, 0}}, {-1, 0}},
};
// End of reference cases ypnxkvptxj.
// Reference cases, generated: set nhtzmsztkz, 3 cases. Do not edit by hand.
enum IdleMissionBuffer : int8_t { idle_mission_game, idle_mission_unit, idle_mission_scripts, idle_mission_piece, idle_mission_player, idle_mission_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IdleMissionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IdleMissionCase {
    IdleMissionRef owner{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    IdleMissionRef game_begin{};
    IdleMissionRef game_end{};
    IdleMissionRef game_first{};
    IdleMissionRef game_last{};
    uint32_t unit_flags{};
    IdleMissionRef unit_node{};
    IdleMissionRef unit_flagged{};
    IdleMissionRef unit_seat{};
    IdleMissionRef unit_carrier{};
    IdleMissionRef unit_definition{};
    uint32_t scripts_marks{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    IdleMissionRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t defn_mission{};
    IdleMissionRef match{};
    IdleMissionRef table{};
    /// Index into idle_mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into idle_mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IdleMissionCase idle_mission_cases[] = {
    {{idle_mission_unit, 0}, 1u, 99, -17, 0u, 100u, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {idle_mission_player, 0}, {-1, 0}, {idle_mission_defn, 0}, 0u, 0u, 0u, {-1, 0}, 1u, 1u, 0u, {idle_mission_game, 0}, {idle_mission_scripts, 0}, 0, 0, 0, 0},
    {{idle_mission_unit, 0}, 1u, 99, -17, 0u, 100u, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {idle_mission_player, 0}, {-1, 0}, {idle_mission_defn, 0}, 0u, 0u, 0u, {-1, 0}, 1u, 1u, 1u, {idle_mission_game, 0}, {idle_mission_scripts, 0}, 0, 22, 0, 1},
    {{idle_mission_unit, 0}, 1u, 99, -17, 0u, 100u, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, {idle_mission_unit, 0}, 16777232u, {-1, 0}, {-1, 0}, {idle_mission_player, 0}, {-1, 0}, {idle_mission_defn, 0}, 0u, 0u, 0u, {-1, 0}, 1u, 1u, 9u, {idle_mission_game, 0}, {idle_mission_scripts, 0}, 22, 22, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IdleMissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr IdleMissionChange idle_mission_changes[] = {
    {idle_mission_unit, 97, 0xb4},
    {idle_mission_unit, 98, 0x01},
    {idle_mission_unit, 99, 0x38},
    {idle_mission_piece, 0, 0x10},
    {idle_mission_piece, 1, 0xa5},
    {idle_mission_piece, 2, 0xc7},
    {idle_mission_piece, 4, 0x01},
    {idle_mission_piece, 10, 0xff},
    {idle_mission_piece, 11, 0xff},
    {idle_mission_piece, 12, 0xff},
    {idle_mission_piece, 13, 0xff},
    {idle_mission_piece, 15, 0xb1},
    {idle_mission_piece, 16, 0x01},
    {idle_mission_piece, 17, 0x38},
    {idle_mission_piece, 18, 0x10},
    {idle_mission_piece, 19, 0x57},
    {idle_mission_piece, 20, 0xcd},
    {idle_mission_piece, 31, 0xb4},
    {idle_mission_piece, 32, 0x01},
    {idle_mission_piece, 33, 0x38},
    {idle_mission_piece, 91, 0x20},
    {idle_mission_piece, 94, 0x64},
    {idle_mission_unit, 97, 0xb4},
    {idle_mission_unit, 98, 0x01},
    {idle_mission_unit, 99, 0x38},
    {idle_mission_piece, 0, 0x10},
    {idle_mission_piece, 1, 0xa5},
    {idle_mission_piece, 2, 0xc7},
    {idle_mission_piece, 4, 0x09},
    {idle_mission_piece, 10, 0xff},
    {idle_mission_piece, 11, 0xff},
    {idle_mission_piece, 12, 0xff},
    {idle_mission_piece, 13, 0xff},
    {idle_mission_piece, 15, 0xb1},
    {idle_mission_piece, 16, 0x01},
    {idle_mission_piece, 17, 0x38},
    {idle_mission_piece, 18, 0x10},
    {idle_mission_piece, 19, 0x57},
    {idle_mission_piece, 20, 0xcd},
    {idle_mission_piece, 31, 0xb4},
    {idle_mission_piece, 32, 0x01},
    {idle_mission_piece, 33, 0x38},
    {idle_mission_piece, 91, 0x20},
    {idle_mission_piece, 94, 0x64},
};
enum IdleMissionCalled : uint8_t { idle_mission_calls_allocate, idle_mission_calls_signal, idle_mission_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IdleMissionCall {
    IdleMissionCalled called{};
    uint8_t argument_count{};
    IdleMissionRef arguments[1]{};
    IdleMissionRef result{};
};
inline constexpr IdleMissionCall idle_mission_calls[] = {
    {idle_mission_calls_allocate, 1, {{-1, 114}}, {idle_mission_piece, 0}},
    {idle_mission_calls_allocate, 1, {{-1, 114}}, {idle_mission_piece, 0}},
};
// End of reference cases nhtzmsztkz.
// Reference cases, generated: set qgmxrwxtrz, 1 case. Do not edit by hand.
enum FullSelectionBuffer : int8_t { full_selection_game, full_selection_unit, full_selection_scripts, full_selection_list, full_selection_text, full_selection_piece, full_selection_player };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FullSelectionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FullSelectionCase {
    uint32_t ignored{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_y{};
    uint32_t game_keys{};
    uint32_t game_tick{};
    FullSelectionRef game_begin{};
    FullSelectionRef game_end{};
    FullSelectionRef game_first{};
    FullSelectionRef game_last{};
    uint32_t unit_flags{};
    FullSelectionRef unit_node{};
    FullSelectionRef unit_flagged{};
    FullSelectionRef unit_seat{};
    FullSelectionRef unit_carrier{};
    FullSelectionRef unit_definition{};
    uint32_t scripts_marks{};
    FullSelectionRef list_entry[500]{};
    uint8_t piece_kind{};
    uint32_t piece_marks{};
    FullSelectionRef piece_bound{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    FullSelectionRef match{};
    FullSelectionRef table{};
    /// Index into full_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into full_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FullSelectionCase full_selection_cases[] = {
    {123u, 1u, 99, -17, 0u, 100u, {full_selection_unit, 0}, {full_selection_unit, 0}, {full_selection_unit, 0}, {full_selection_unit, 0}, 16777232u, {full_selection_piece, 0}, {-1, 0}, {full_selection_player, 0}, {-1, 0}, {-1, 0}, 0u, {{full_selection_unit, 155688}, {full_selection_unit, 155376}, {full_selection_unit, 155064}, {full_selection_unit, 154752}, {full_selection_unit, 154440}, {full_selection_unit, 154128}, {full_selection_unit, 153816}, {full_selection_unit, 153504}, {full_selection_unit, 153192}, {full_selection_unit, 152880}, {full_selection_unit, 152568}, {full_selection_unit, 152256}, {full_selection_unit, 151944}, {full_selection_unit, 151632}, {full_selection_unit, 151320}, {full_selection_unit, 151008}, {full_selection_unit, 150696}, {full_selection_unit, 150384}, {full_selection_unit, 150072}, {full_selection_unit, 149760}, {full_selection_unit, 149448}, {full_selection_unit, 149136}, {full_selection_unit, 148824}, {full_selection_unit, 148512}, {full_selection_unit, 148200}, {full_selection_unit, 147888}, {full_selection_unit, 147576}, {full_selection_unit, 147264}, {full_selection_unit, 146952}, {full_selection_unit, 146640}, {full_selection_unit, 146328}, {full_selection_unit, 146016}, {full_selection_unit, 145704}, {full_selection_unit, 145392}, {full_selection_unit, 145080}, {full_selection_unit, 144768}, {full_selection_unit, 144456}, {full_selection_unit, 144144}, {full_selection_unit, 143832}, {full_selection_unit, 143520}, {full_selection_unit, 143208}, {full_selection_unit, 142896}, {full_selection_unit, 142584}, {full_selection_unit, 142272}, {full_selection_unit, 141960}, {full_selection_unit, 141648}, {full_selection_unit, 141336}, {full_selection_unit, 141024}, {full_selection_unit, 140712}, {full_selection_unit, 140400}, {full_selection_unit, 140088}, {full_selection_unit, 139776}, {full_selection_unit, 139464}, {full_selection_unit, 139152}, {full_selection_unit, 138840}, {full_selection_unit, 138528}, {full_selection_unit, 138216}, {full_selection_unit, 137904}, {full_selection_unit, 137592}, {full_selection_unit, 137280}, {full_selection_unit, 136968}, {full_selection_unit, 136656}, {full_selection_unit, 136344}, {full_selection_unit, 136032}, {full_selection_unit, 135720}, {full_selection_unit, 135408}, {full_selection_unit, 135096}, {full_selection_unit, 134784}, {full_selection_unit, 134472}, {full_selection_unit, 134160}, {full_selection_unit, 133848}, {full_selection_unit, 133536}, {full_selection_unit, 133224}, {full_selection_unit, 132912}, {full_selection_unit, 132600}, {full_selection_unit, 132288}, {full_selection_unit, 131976}, {full_selection_unit, 131664}, {full_selection_unit, 131352}, {full_selection_unit, 131040}, {full_selection_unit, 130728}, {full_selection_unit, 130416}, {full_selection_unit, 130104}, {full_selection_unit, 129792}, {full_selection_unit, 129480}, {full_selection_unit, 129168}, {full_selection_unit, 128856}, {full_selection_unit, 128544}, {full_selection_unit, 128232}, {full_selection_unit, 127920}, {full_selection_unit, 127608}, {full_selection_unit, 127296}, {full_selection_unit, 126984}, {full_selection_unit, 126672}, {full_selection_unit, 126360}, {full_selection_unit, 126048}, {full_selection_unit, 125736}, {full_selection_unit, 125424}, {full_selection_unit, 125112}, {full_selection_unit, 124800}, {full_selection_unit, 124488}, {full_selection_unit, 124176}, {full_selection_unit, 123864}, {full_selection_unit, 123552}, {full_selection_unit, 123240}, {full_selection_unit, 122928}, {full_selection_unit, 122616}, {full_selection_unit, 122304}, {full_selection_unit, 121992}, {full_selection_unit, 121680}, {full_selection_unit, 121368}, {full_selection_unit, 121056}, {full_selection_unit, 120744}, {full_selection_unit, 120432}, {full_selection_unit, 120120}, {full_selection_unit, 119808}, {full_selection_unit, 119496}, {full_selection_unit, 119184}, {full_selection_unit, 118872}, {full_selection_unit, 118560}, {full_selection_unit, 118248}, {full_selection_unit, 117936}, {full_selection_unit, 117624}, {full_selection_unit, 117312}, {full_selection_unit, 117000}, {full_selection_unit, 116688}, {full_selection_unit, 116376}, {full_selection_unit, 116064}, {full_selection_unit, 115752}, {full_selection_unit, 115440}, {full_selection_unit, 115128}, {full_selection_unit, 114816}, {full_selection_unit, 114504}, {full_selection_unit, 114192}, {full_selection_unit, 113880}, {full_selection_unit, 113568}, {full_selection_unit, 113256}, {full_selection_unit, 112944}, {full_selection_unit, 112632}, {full_selection_unit, 112320}, {full_selection_unit, 112008}, {full_selection_unit, 111696}, {full_selection_unit, 111384}, {full_selection_unit, 111072}, {full_selection_unit, 110760}, {full_selection_unit, 110448}, {full_selection_unit, 110136}, {full_selection_unit, 109824}, {full_selection_unit, 109512}, {full_selection_unit, 109200}, {full_selection_unit, 108888}, {full_selection_unit, 108576}, {full_selection_unit, 108264}, {full_selection_unit, 107952}, {full_selection_unit, 107640}, {full_selection_unit, 107328}, {full_selection_unit, 107016}, {full_selection_unit, 106704}, {full_selection_unit, 106392}, {full_selection_unit, 106080}, {full_selection_unit, 105768}, {full_selection_unit, 105456}, {full_selection_unit, 105144}, {full_selection_unit, 104832}, {full_selection_unit, 104520}, {full_selection_unit, 104208}, {full_selection_unit, 103896}, {full_selection_unit, 103584}, {full_selection_unit, 103272}, {full_selection_unit, 102960}, {full_selection_unit, 102648}, {full_selection_unit, 102336}, {full_selection_unit, 102024}, {full_selection_unit, 101712}, {full_selection_unit, 101400}, {full_selection_unit, 101088}, {full_selection_unit, 100776}, {full_selection_unit, 100464}, {full_selection_unit, 100152}, {full_selection_unit, 99840}, {full_selection_unit, 99528}, {full_selection_unit, 99216}, {full_selection_unit, 98904}, {full_selection_unit, 98592}, {full_selection_unit, 98280}, {full_selection_unit, 97968}, {full_selection_unit, 97656}, {full_selection_unit, 97344}, {full_selection_unit, 97032}, {full_selection_unit, 96720}, {full_selection_unit, 96408}, {full_selection_unit, 96096}, {full_selection_unit, 95784}, {full_selection_unit, 95472}, {full_selection_unit, 95160}, {full_selection_unit, 94848}, {full_selection_unit, 94536}, {full_selection_unit, 94224}, {full_selection_unit, 93912}, {full_selection_unit, 93600}, {full_selection_unit, 93288}, {full_selection_unit, 92976}, {full_selection_unit, 92664}, {full_selection_unit, 92352}, {full_selection_unit, 92040}, {full_selection_unit, 91728}, {full_selection_unit, 91416}, {full_selection_unit, 91104}, {full_selection_unit, 90792}, {full_selection_unit, 90480}, {full_selection_unit, 90168}, {full_selection_unit, 89856}, {full_selection_unit, 89544}, {full_selection_unit, 89232}, {full_selection_unit, 88920}, {full_selection_unit, 88608}, {full_selection_unit, 88296}, {full_selection_unit, 87984}, {full_selection_unit, 87672}, {full_selection_unit, 87360}, {full_selection_unit, 87048}, {full_selection_unit, 86736}, {full_selection_unit, 86424}, {full_selection_unit, 86112}, {full_selection_unit, 85800}, {full_selection_unit, 85488}, {full_selection_unit, 85176}, {full_selection_unit, 84864}, {full_selection_unit, 84552}, {full_selection_unit, 84240}, {full_selection_unit, 83928}, {full_selection_unit, 83616}, {full_selection_unit, 83304}, {full_selection_unit, 82992}, {full_selection_unit, 82680}, {full_selection_unit, 82368}, {full_selection_unit, 82056}, {full_selection_unit, 81744}, {full_selection_unit, 81432}, {full_selection_unit, 81120}, {full_selection_unit, 80808}, {full_selection_unit, 80496}, {full_selection_unit, 80184}, {full_selection_unit, 79872}, {full_selection_unit, 79560}, {full_selection_unit, 79248}, {full_selection_unit, 78936}, {full_selection_unit, 78624}, {full_selection_unit, 78312}, {full_selection_unit, 78000}, {full_selection_unit, 77688}, {full_selection_unit, 77376}, {full_selection_unit, 77064}, {full_selection_unit, 76752}, {full_selection_unit, 76440}, {full_selection_unit, 76128}, {full_selection_unit, 75816}, {full_selection_unit, 75504}, {full_selection_unit, 75192}, {full_selection_unit, 74880}, {full_selection_unit, 74568}, {full_selection_unit, 74256}, {full_selection_unit, 73944}, {full_selection_unit, 73632}, {full_selection_unit, 73320}, {full_selection_unit, 73008}, {full_selection_unit, 72696}, {full_selection_unit, 72384}, {full_selection_unit, 72072}, {full_selection_unit, 71760}, {full_selection_unit, 71448}, {full_selection_unit, 71136}, {full_selection_unit, 70824}, {full_selection_unit, 70512}, {full_selection_unit, 70200}, {full_selection_unit, 69888}, {full_selection_unit, 69576}, {full_selection_unit, 69264}, {full_selection_unit, 68952}, {full_selection_unit, 68640}, {full_selection_unit, 68328}, {full_selection_unit, 68016}, {full_selection_unit, 67704}, {full_selection_unit, 67392}, {full_selection_unit, 67080}, {full_selection_unit, 66768}, {full_selection_unit, 66456}, {full_selection_unit, 66144}, {full_selection_unit, 65832}, {full_selection_unit, 65520}, {full_selection_unit, 65208}, {full_selection_unit, 64896}, {full_selection_unit, 64584}, {full_selection_unit, 64272}, {full_selection_unit, 63960}, {full_selection_unit, 63648}, {full_selection_unit, 63336}, {full_selection_unit, 63024}, {full_selection_unit, 62712}, {full_selection_unit, 62400}, {full_selection_unit, 62088}, {full_selection_unit, 61776}, {full_selection_unit, 61464}, {full_selection_unit, 61152}, {full_selection_unit, 60840}, {full_selection_unit, 60528}, {full_selection_unit, 60216}, {full_selection_unit, 59904}, {full_selection_unit, 59592}, {full_selection_unit, 59280}, {full_selection_unit, 58968}, {full_selection_unit, 58656}, {full_selection_unit, 58344}, {full_selection_unit, 58032}, {full_selection_unit, 57720}, {full_selection_unit, 57408}, {full_selection_unit, 57096}, {full_selection_unit, 56784}, {full_selection_unit, 56472}, {full_selection_unit, 56160}, {full_selection_unit, 55848}, {full_selection_unit, 55536}, {full_selection_unit, 55224}, {full_selection_unit, 54912}, {full_selection_unit, 54600}, {full_selection_unit, 54288}, {full_selection_unit, 53976}, {full_selection_unit, 53664}, {full_selection_unit, 53352}, {full_selection_unit, 53040}, {full_selection_unit, 52728}, {full_selection_unit, 52416}, {full_selection_unit, 52104}, {full_selection_unit, 51792}, {full_selection_unit, 51480}, {full_selection_unit, 51168}, {full_selection_unit, 50856}, {full_selection_unit, 50544}, {full_selection_unit, 50232}, {full_selection_unit, 49920}, {full_selection_unit, 49608}, {full_selection_unit, 49296}, {full_selection_unit, 48984}, {full_selection_unit, 48672}, {full_selection_unit, 48360}, {full_selection_unit, 48048}, {full_selection_unit, 47736}, {full_selection_unit, 47424}, {full_selection_unit, 47112}, {full_selection_unit, 46800}, {full_selection_unit, 46488}, {full_selection_unit, 46176}, {full_selection_unit, 45864}, {full_selection_unit, 45552}, {full_selection_unit, 45240}, {full_selection_unit, 44928}, {full_selection_unit, 44616}, {full_selection_unit, 44304}, {full_selection_unit, 43992}, {full_selection_unit, 43680}, {full_selection_unit, 43368}, {full_selection_unit, 43056}, {full_selection_unit, 42744}, {full_selection_unit, 42432}, {full_selection_unit, 42120}, {full_selection_unit, 41808}, {full_selection_unit, 41496}, {full_selection_unit, 41184}, {full_selection_unit, 40872}, {full_selection_unit, 40560}, {full_selection_unit, 40248}, {full_selection_unit, 39936}, {full_selection_unit, 39624}, {full_selection_unit, 39312}, {full_selection_unit, 39000}, {full_selection_unit, 38688}, {full_selection_unit, 38376}, {full_selection_unit, 38064}, {full_selection_unit, 37752}, {full_selection_unit, 37440}, {full_selection_unit, 37128}, {full_selection_unit, 36816}, {full_selection_unit, 36504}, {full_selection_unit, 36192}, {full_selection_unit, 35880}, {full_selection_unit, 35568}, {full_selection_unit, 35256}, {full_selection_unit, 34944}, {full_selection_unit, 34632}, {full_selection_unit, 34320}, {full_selection_unit, 34008}, {full_selection_unit, 33696}, {full_selection_unit, 33384}, {full_selection_unit, 33072}, {full_selection_unit, 32760}, {full_selection_unit, 32448}, {full_selection_unit, 32136}, {full_selection_unit, 31824}, {full_selection_unit, 31512}, {full_selection_unit, 31200}, {full_selection_unit, 30888}, {full_selection_unit, 30576}, {full_selection_unit, 30264}, {full_selection_unit, 29952}, {full_selection_unit, 29640}, {full_selection_unit, 29328}, {full_selection_unit, 29016}, {full_selection_unit, 28704}, {full_selection_unit, 28392}, {full_selection_unit, 28080}, {full_selection_unit, 27768}, {full_selection_unit, 27456}, {full_selection_unit, 27144}, {full_selection_unit, 26832}, {full_selection_unit, 26520}, {full_selection_unit, 26208}, {full_selection_unit, 25896}, {full_selection_unit, 25584}, {full_selection_unit, 25272}, {full_selection_unit, 24960}, {full_selection_unit, 24648}, {full_selection_unit, 24336}, {full_selection_unit, 24024}, {full_selection_unit, 23712}, {full_selection_unit, 23400}, {full_selection_unit, 23088}, {full_selection_unit, 22776}, {full_selection_unit, 22464}, {full_selection_unit, 22152}, {full_selection_unit, 21840}, {full_selection_unit, 21528}, {full_selection_unit, 21216}, {full_selection_unit, 20904}, {full_selection_unit, 20592}, {full_selection_unit, 20280}, {full_selection_unit, 19968}, {full_selection_unit, 19656}, {full_selection_unit, 19344}, {full_selection_unit, 19032}, {full_selection_unit, 18720}, {full_selection_unit, 18408}, {full_selection_unit, 18096}, {full_selection_unit, 17784}, {full_selection_unit, 17472}, {full_selection_unit, 17160}, {full_selection_unit, 16848}, {full_selection_unit, 16536}, {full_selection_unit, 16224}, {full_selection_unit, 15912}, {full_selection_unit, 15600}, {full_selection_unit, 15288}, {full_selection_unit, 14976}, {full_selection_unit, 14664}, {full_selection_unit, 14352}, {full_selection_unit, 14040}, {full_selection_unit, 13728}, {full_selection_unit, 13416}, {full_selection_unit, 13104}, {full_selection_unit, 12792}, {full_selection_unit, 12480}, {full_selection_unit, 12168}, {full_selection_unit, 11856}, {full_selection_unit, 11544}, {full_selection_unit, 11232}, {full_selection_unit, 10920}, {full_selection_unit, 10608}, {full_selection_unit, 10296}, {full_selection_unit, 9984}, {full_selection_unit, 9672}, {full_selection_unit, 9360}, {full_selection_unit, 9048}, {full_selection_unit, 8736}, {full_selection_unit, 8424}, {full_selection_unit, 8112}, {full_selection_unit, 7800}, {full_selection_unit, 7488}, {full_selection_unit, 7176}, {full_selection_unit, 6864}, {full_selection_unit, 6552}, {full_selection_unit, 6240}, {full_selection_unit, 5928}, {full_selection_unit, 5616}, {full_selection_unit, 5304}, {full_selection_unit, 4992}, {full_selection_unit, 4680}, {full_selection_unit, 4368}, {full_selection_unit, 4056}, {full_selection_unit, 3744}, {full_selection_unit, 3432}, {full_selection_unit, 3120}, {full_selection_unit, 2808}, {full_selection_unit, 2496}, {full_selection_unit, 2184}, {full_selection_unit, 1872}, {full_selection_unit, 1560}, {full_selection_unit, 1248}, {full_selection_unit, 936}, {full_selection_unit, 624}, {full_selection_unit, 312}, {full_selection_unit, 0}}, 4u, 0u, {full_selection_unit, 0}, 1u, 1u, {full_selection_game, 0}, {full_selection_scripts, 0}, 0, 9, 0, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FullSelectionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FullSelectionChange full_selection_changes[] = {
    {full_selection_unit, 97, 0x00},
    {full_selection_unit, 98, 0x00},
    {full_selection_unit, 99, 0x00},
    {full_selection_piece, 0, 0x10},
    {full_selection_piece, 1, 0xa5},
    {full_selection_piece, 2, 0xc7},
    {full_selection_piece, 18, 0x10},
    {full_selection_piece, 19, 0x57},
    {full_selection_piece, 20, 0xcd},
};
enum FullSelectionCalled : uint8_t { full_selection_calls_fill, full_selection_calls_name, full_selection_calls_issue, full_selection_calls_text_lookup, full_selection_calls_post, full_selection_calls_finish, full_selection_calls_release, full_selection_calls_signal };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FullSelectionCall {
    FullSelectionCalled called{};
    uint8_t argument_count{};
    FullSelectionRef arguments[2]{};
    FullSelectionRef result{};
};
inline constexpr FullSelectionCall full_selection_calls[] = {
    {full_selection_calls_fill, 1, {{-2, 0}}, {-1, 0}},
    {full_selection_calls_name, 2, {{-2, 0}, {-3, 0}}, {-1, 3141616}},
    {full_selection_calls_signal, 2, {{full_selection_unit, 0}, {-1, 3}}, {-1, 0}},
    {full_selection_calls_release, 1, {{full_selection_piece, 0}}, {-1, 0}},
    {full_selection_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases qgmxrwxtrz.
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
    for (const auto& row : piece_value_if_bit_cases) {
        check_head_case(row, orders::sim_piece_value_if_bit);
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
    for (const auto& row : queue_chosen_script_cases) {
        World world;
        world.unit.flags = row.unit_flags;
        world.unit.pos_x = row.unit_x;
        world.unit.pos_z = row.unit_z;
        world.extra.flags = row.other_flags;
        auto& piece = world.pieces[1];
        piece.mark_x = row.piece_mark_x;
        piece.mark_z = row.piece_mark_z;
        OA_CHECK(
            orders::sim_queue_chosen_script(world.unit, &world.extra, row.extra, world.env) ==
            row.result
        );
        OA_CHECK(world.unit.node_list == row.result && world.store.cursor == row.result);
        OA_CHECK(piece.mark_x == (row.result ? 0 : row.piece_mark_x));
        OA_CHECK(piece.mark_z == (row.result ? 0 : row.piece_mark_z));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = queue_chosen_script_changes[row.first_change + i];
            OA_CHECK(reinterpret_cast<const unsigned char*>(&piece)[change.offset] == change.value);
        }
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = queue_chosen_script_calls[row.first_call + i];
            if (call.called == queue_chosen_script_calls_choose) {
                OA_CHECK(world.chooses == 1);
                OA_CHECK(
                    call.arguments[2].buffer == row.owner.buffer &&
                    call.arguments[3].buffer == row.target.buffer
                );
            } else if (call.called == queue_chosen_script_calls_allocate) {
                OA_CHECK(world.used[1] == 1 && call.arguments[0].offset == sizeof(piece));
            } else if (call.called == queue_chosen_script_calls_construct) {
                check_constructor_call(piece, call);
                OA_CHECK(piece.target == 0x123457b0 && world.extra.callback_list == 1);
            } else {
                OA_CHECK(piece.self == 1 && piece.bound == 0x12345678);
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
    world.pieces[1].target = 0x55u;
    world.pieces[1].marks = k_gated;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0x55u);
    world.pieces[1].marks = 0x100u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0u);
    world.pieces[1].marks = k_gated | 0x100u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0x55u);
    world.pieces[1].marks = 1u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0u);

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
    World absent;
    OA_CHECK(orders::sim_queue_chosen_script(absent.unit, nullptr, 0, absent.env) == 0);
    OA_CHECK(absent.store.cursor == 0);

    World no_move;
    no_move.move_id = 0;
    OA_CHECK(orders::sim_queue_chosen_script(no_move.unit, &no_move.extra, 0, no_move.env) == 0);
    OA_CHECK(no_move.store.cursor == 0 && no_move.chooses == 2);

    World missed;
    missed.order_id = 0;
    OA_CHECK(orders::sim_queue_chosen_script(missed.unit, &missed.extra, 0u, missed.env) == 0u);
    OA_CHECK(missed.store.cursor == 0);
    OA_CHECK(missed.chooses == 1);

    World extra;
    OA_CHECK(orders::sim_queue_chosen_script(extra.unit, &extra.extra, 1u, extra.env) == 0u);
    OA_CHECK(extra.chooses == 1);
    OA_CHECK(extra.store.cursor == 0);

    World both;
    both.unit.flags = k_alive | k_move_both;
    OA_CHECK(orders::sim_queue_chosen_script(both.unit, &both.extra, 0u, both.env) == 0u);
    OA_CHECK(both.store.cursor == 0);

    World still;
    still.unit.flags = k_alive | k_move_maneuver;
    still.unit.motion = 0;
    OA_CHECK(orders::sim_queue_chosen_script(still.unit, &still.extra, 0u, still.env) == 0u);
    OA_CHECK(still.chooses == 1);

    World path_a;
    path_a.def->sight_distance = -2;
    path_a.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_a.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_a.unit, &path_a.extra, 0u, path_a.env) == 1u);
    OA_CHECK(path_a.chooses == 2);
    OA_CHECK(path_a.used[1] == 1 && path_a.used[2] == 1);
    OA_CHECK(path_a.pieces[1].kind == 3 && path_a.pieces[1].target == 0);
    OA_CHECK(path_a.pieces[1].pos_x == 0x12345678 && path_a.pieces[1].pos_y == 0);
    OA_CHECK(static_cast<uint32_t>(path_a.pieces[1].pos_z) == 0x9abcdef0u);
    OA_CHECK(path_a.pieces[1].limit == 0 && path_a.pieces[1].next == 0);
    OA_CHECK(path_a.pieces[2].kind == 9 && path_a.pieces[2].target == 0x123457b0);
    OA_CHECK(path_a.extra.callback_list == 2 && path_a.pieces[2].pos_x == 0);
    OA_CHECK(path_a.pieces[2].limit == -2);
    OA_CHECK(path_a.unit.node_list == 2 && path_a.pieces[2].next == 1);
    OA_CHECK(path_a.pieces[2].mark_x == 0x1234u);
    OA_CHECK(static_cast<uint16_t>(path_a.pieces[2].mark_z) == 0x9abcu);
    OA_CHECK(path_a.pieces[1].mark_x == 0u);

    World path_b;
    path_b.unit.flags = k_alive | k_move_maneuver;
    path_b.unit.motion = 1;
    path_b.def->maneuver_leash = 0xfffeu;
    path_b.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_b.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_b.unit, &path_b.extra, 0u, path_b.env) == 1u);
    OA_CHECK(path_b.pieces[2].limit == 65534);
    OA_CHECK(path_b.unit.node_list == 2 && path_b.pieces[2].next == 1);
    OA_CHECK(path_b.pieces[2].mark_x == 0x1234u);

    OA_CHECK(static_cast<uint16_t>(path_b.pieces[2].mark_z) == 0x9abcu);

    World path_c;
    path_c.pieces[1].mark_x = 0x7777;
    path_c.pieces[1].mark_z = static_cast<int16_t>(0x8888u);
    path_c.unit.flags = k_alive | k_move_script;
    path_c.no_def = true;
    path_c.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_c.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_c.unit, &path_c.extra, 0u, path_c.env) == 1u);
    OA_CHECK(path_c.chooses == 1);
    OA_CHECK(path_c.used[1] == 1 && path_c.store.cursor == 1);
    OA_CHECK(path_c.pieces[1].kind == 9 && path_c.pieces[1].target == 0x123457b0);
    OA_CHECK(path_c.extra.callback_list == 1 && path_c.pieces[1].limit == 0);
    OA_CHECK(path_c.unit.node_list == 1 && path_c.pieces[1].next == 0);
    OA_CHECK(path_c.pieces[1].mark_x == 0 && path_c.pieces[1].mark_z == 0);
    orders::sim_drop_order_pieces(path_c.unit, 1, path_c.env);
    OA_CHECK(path_c.signals == 1 && path_c.extra.callback_list == 0 && path_c.used[1] == 0);

    World refused;
    refused.unit.flags = k_alive | k_move_script;
    OA_CHECK(orders::sim_queue_chosen_script(refused.unit, &refused.extra, 1, refused.env) == 0);
    OA_CHECK(refused.store.cursor == 0);
    // A rejected target order must detach its callback and release the slot.
    refused.player.occupied = 0;
    OA_CHECK(orders::sim_queue_chosen_script(refused.unit, &refused.extra, 0, refused.env) == 1);
    OA_CHECK(refused.store.cursor == 1 && refused.used[1] == 0);
    OA_CHECK(refused.unit.node_list == 0 && refused.extra.callback_list == 0);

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

#ifndef _WIN32
template <class Call>
void expect_program_end(const char* expected, Call call) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            std::signal(SIGABRT, [](int) { _exit(128 + SIGABRT); });
            World world;
            call(world);
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 128 + SIGABRT);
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
    expect_program_end("not implemented: definition\n", [](World& w) {
        w.env.hooks.definition = nullptr;
        (void)orders::sim_queue_chosen_script(w.unit, &w.extra, 0, w.env);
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
#endif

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
#ifndef _WIN32
    check_ends();
#endif
    if (oa::test::failed_checks() == 0) {
        std::printf("sim-orders-26 ok\n");
    }
    return oa::test::check_exit_status();
}
