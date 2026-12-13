// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Piece queue, the step, and the self-destruct order.

#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace orders = oa::kingdoms::sim::orders;
using orders::OrderConstruct;
using orders::OrderPiece;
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
    KingdomsUnit unit{};
    KingdomsUnit extra{};
    OrderPiece pieces[8]{};
    uint8_t used[8]{};
    orders::OrderPieceStore store{};
    orders::OrderScript script{};
    OrderPieceEnv env{};
    uint32_t draw = 1;
    bool no_player = false;
    bool no_def = false;
    int fail_constructs = 0;

    int handler_calls = 0;
    int32_t handler_results[4]{7, 7, 7, 7};
    int handler_result_count = 1;
    int handler_result_index = 0;
    uint32_t last_mask = 0;
    uint8_t steps_seen[4]{};

    int constructs = 0;
    OrderConstruct built[4]{};
    int queues = 0;
    OrderPiece* queued[4]{};
    int unlinks = 0;
    int destroys = 0;
    uint32_t destroyed_marks[4]{};
    int moves = 0;
    int issues = 0;
    uint32_t issued_type = 0;
    uint32_t issued_parameter = 0;
    int32_t issued_amount = 0;
    int chooses = 0;
    uint32_t choose_kinds[4]{};
    uint32_t choose_commands[4]{};
    const int32_t* choose_positions[4]{};
    uint8_t order_id = 9;
    uint8_t move_id = 3;
    int name_lookups = 0;
    const char* last_name = nullptr;
    uint8_t name_id = 4;
    int selected_count = 0;
    KingdomsUnit* selected[4]{};
    int issued_orders = 0;
    int32_t* issued_mouse = nullptr;
    uint32_t issued_script = 0;
    const char* lookup_key = nullptr;
    const char* lookup_text = "posted-line";
    int posts = 0;
    const char* posted_text = nullptr;
    uint32_t posted_kind = 0;
    uint32_t posted_zero = 1;
    uint8_t posted_seat = 0;
    bool clear_alive = false;

    World() {
        store.pieces = pieces;
        store.used = used;
        store.capacity = 8;
        unit.flags = k_alive;
        game->sim_tick = 100;
        env.game = game.get();
        env.store = &store;
        env.draw_state = &draw;
        env.hooks.context = this;
        env.hooks.script_by_kind = &World::on_script;
        env.hooks.script_id_by_name = &World::on_name;
        env.hooks.run_handler = &World::on_handler;
        env.hooks.construct_piece = &World::on_construct;
        env.hooks.destroy_piece = &World::on_destroy;
        env.hooks.queue_piece = &World::on_queue;
        env.hooks.unlink_piece = &World::on_unlink;
        env.hooks.move_piece_to_tail = &World::on_move;
        env.hooks.issue_built = &World::on_issue;
        env.hooks.choose_script = &World::on_choose;
        env.hooks.definition = &World::on_definition;
        env.hooks.player_for_seat = &World::on_player;
        env.hooks.fill_selected = &World::on_fill;
        env.hooks.issue_build_or_move = &World::on_build_or_move;
        env.hooks.lookup_text = &World::on_lookup;
        env.hooks.post_text = &World::on_post;
    }

    void place(uint32_t slot, uint8_t kind, uint32_t next) {
        used[slot] = 1;
        pieces[slot].kind = kind;
        pieces[slot].next = next;
        pieces[slot].wake_tick = 0xffffffffu;
    }

    static World* self(void* context) { return static_cast<World*>(context); }

    static const orders::OrderScript* on_script(void* context, uint8_t) {
        return &self(context)->script;
    }

    static uint8_t on_name(void* context, const char* name) {
        World* world = self(context);
        world->last_name = name;
        world->name_lookups += 1;
        return world->name_id;
    }

    static int32_t on_handler(
        void* context, const orders::OrderScript&, uint32_t, OrderPiece& piece, uint32_t mask
    ) {
        World* world = self(context);
        const int call = world->handler_calls;
        if (call < 4) {
            world->steps_seen[call] = piece.step;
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

    static OrderPiece* on_construct(void* context, OrderPiece& piece, const OrderConstruct& words) {
        World* world = self(context);
        if (world->constructs < 4) {
            world->built[world->constructs] = words;
        }
        world->constructs += 1;
        if (world->fail_constructs > 0) {
            world->fail_constructs -= 1;
            piece.kind = 0;
            return &piece;
        }
        piece.kind = static_cast<uint8_t>(words.kind);
        return &piece;
    }

    static void on_destroy(void* context, OrderPiece& piece) {
        World* world = self(context);
        if (world->destroys < 4) {
            world->destroyed_marks[world->destroys] = piece.marks;
        }
        world->destroys += 1;
    }

    static void on_queue(void* context, KingdomsUnit& unit, OrderPiece& piece) {
        World* world = self(context);
        if (world->queues < 4) {
            world->queued[world->queues] = &piece;
        }
        world->queues += 1;
        const uint32_t slot = static_cast<uint32_t>(&piece - world->pieces);
        piece.next = unit.node_list;
        unit.node_list = slot;
    }

    static void splice(OrderPiece* pieces, uint32_t& head, uint32_t slot, uint32_t next) {
        uint32_t* link = &head;
        while (*link != 0u) {
            if (*link == slot) {
                *link = next;
                return;
            }
            link = &pieces[*link].next;
        }
    }

    static void on_unlink(void* context, KingdomsUnit& unit, OrderPiece& piece) {
        World* world = self(context);
        world->unlinks += 1;
        const uint32_t slot = static_cast<uint32_t>(&piece - world->pieces);
        splice(world->pieces, unit.node_list, slot, piece.next);
        splice(world->pieces, unit.flagged_node_list, slot, piece.next);
        world->used[slot] = 0;
    }

    static void on_move(void* context, KingdomsUnit&, OrderPiece&) { self(context)->moves += 1; }

    static void on_issue(
        void* context,
        uint32_t type_word,
        uint32_t,
        KingdomsUnit&,
        uint32_t,
        uint32_t,
        uint32_t parameter,
        int32_t amount,
        uint32_t,
        uint32_t,
        uint32_t,
        uint32_t
    ) {
        World* world = self(context);
        world->issues += 1;
        world->issued_type = type_word;
        world->issued_parameter = parameter;
        world->issued_amount = amount;
    }

    static uint8_t on_choose(
        void* context,
        uint32_t kind,
        KingdomsUnit&,
        uint32_t command,
        const int32_t* position,
        uint32_t trailing
    ) {
        World* world = self(context);
        OA_CHECK(trailing == 0u);
        if (world->chooses < 4) {
            world->choose_kinds[world->chooses] = kind;
            world->choose_commands[world->chooses] = command;
            world->choose_positions[world->chooses] = position;
        }
        world->chooses += 1;
        return kind == 2u ? world->move_id : world->order_id;
    }

    static const KingdomsUnitDef* on_definition(void* context, oa_ref32) {
        World* world = self(context);
        return world->no_def ? nullptr : world->def.get();
    }

    static const KingdomsPlayer* on_player(void* context, oa_ref32) {
        World* world = self(context);
        return world->no_player ? nullptr : &world->player;
    }

    static void on_fill(void* context, SelectedUnits& selected) {
        World* world = self(context);
        for (int index = 0; index < world->selected_count; ++index) {
            orders::selection_push(selected, world->selected[index]);
        }
    }

    static void on_build_or_move(
        void* context,
        int32_t* mouse,
        uint32_t zero_a,
        uint32_t script_id,
        uint32_t zero_b,
        uint32_t zero_c,
        uint32_t zero_d,
        uint32_t zero_e
    ) {
        World* world = self(context);
        world->issued_orders += 1;
        world->issued_mouse = mouse;
        world->issued_script = script_id;
        OA_CHECK(zero_a == 0u && zero_b == 0u && zero_c == 0u && zero_d == 0u && zero_e == 0u);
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

World* g_world = nullptr;

void check_layout() {
    OA_CHECK(sizeof(OrderPiece) == 0x72u);
    OA_CHECK(offsetof(OrderPiece, kind) == 0x4u);
    OA_CHECK(offsetof(OrderPiece, step) == 0x5u);
    OA_CHECK(offsetof(OrderPiece, gate) == 0x6u);
    OA_CHECK(offsetof(OrderPiece, wake_tick) == 0xau);
    OA_CHECK(offsetof(OrderPiece, handler_arg) == 0xeu);
    OA_CHECK(offsetof(OrderPiece, gated_value) == 0x16u);
    OA_CHECK(offsetof(OrderPiece, anchor_x) == 0x2eu);
    OA_CHECK(offsetof(OrderPiece, anchor_z) == 0x30u);
    OA_CHECK(offsetof(OrderPiece, parameter) == 0x4eu);
    OA_CHECK(offsetof(OrderPiece, amount) == 0x52u);
    OA_CHECK(offsetof(OrderPiece, marks) == 0x5au);
    OA_CHECK(offsetof(OrderPiece, next) == 0x66u);
    OA_CHECK(offsetof(OrderPiece, wake_marks) == 0x6au);
    OA_CHECK(sizeof(orders::OrderScript) == 0x19u);
    OA_CHECK(offsetof(orders::OrderScript, marks) == 0x11u);
}

void check_leaves() {
    OrderPiece piece{};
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
    world.pieces[1].gated_value = 0x55u;
    world.pieces[1].marks = k_gated;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0x55u);
    world.pieces[1].marks = 0x100u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0u);
    world.pieces[1].marks = k_gated | 0x100u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0x55u);
    world.pieces[1].marks = 1u;
    OA_CHECK(orders::sim_piece_value_if_bit(&world.unit, world.store) == 0u);

    piece.gate = 0x4u;
    orders::sim_sleep_piece(piece, 5u, *world.game);
    OA_CHECK(piece.gate == 0x5u);
    OA_CHECK(piece.wake_tick == 105u);
    world.game->sim_tick = 0xffffffffu;
    piece.gate = 0;
    orders::sim_sleep_piece(piece, 1u, *world.game);
    OA_CHECK(piece.gate == 1u);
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
    OrderPiece* found = orders::sim_find_piece(world.unit, 5u, world.env);
    OA_CHECK(found == &world.pieces[1]);
    OA_CHECK(orders::sim_find_piece(world.unit, 9u, world.env) == nullptr);

    world.script.marks = k_flagged_script;
    world.place(3, 5, 0);
    world.unit.flagged_node_list = 3;
    OA_CHECK(orders::sim_find_piece(world.unit, 5u, world.env) == &world.pieces[3]);
    world.script.marks = 1u;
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
    OA_CHECK(drop.destroys == 2);
    OA_CHECK(drop.destroyed_marks[0] == 0u);
    OA_CHECK(drop.destroyed_marks[1] == k_not_head);
    OA_CHECK(drop.unlinks == 0);

    World forced;
    forced.place(1, 1, 0);
    forced.pieces[1].marks = k_keep;
    forced.unit.node_list = 1;
    forced.place(4, 2, 0);
    forced.unit.flagged_node_list = 4;
    orders::sim_drop_order_pieces(forced.unit, 1u, forced.env);
    OA_CHECK(forced.destroys == 1);
    OA_CHECK(forced.unlinks == 1);
    OA_CHECK(forced.unit.flagged_node_list == 0u);
    OA_CHECK(forced.unit.node_list == 0u);
}

void check_adjust() {
    World none;
    orders::sim_adjust_piece_count(none.unit, 0u, 1u, 5, none.env);
    orders::sim_adjust_piece_count(none.unit, 3u, 1u, 0, none.env);
    OA_CHECK(none.issues == 0);
    OA_CHECK(none.chooses == 0);

    World fresh;
    orders::sim_adjust_piece_count(fresh.unit, 0x0104u, 7u, 5, fresh.env);
    OA_CHECK(fresh.issues == 1);
    OA_CHECK(fresh.issued_type == 0x0104u);
    OA_CHECK(fresh.issued_parameter == 7u);
    OA_CHECK(fresh.issued_amount == 5);

    World add;
    add.place(1, 3, 2);
    add.place(2, 3, 0);
    add.pieces[1].parameter = 7;
    add.pieces[1].amount = 10;
    add.pieces[2].parameter = 7;
    add.pieces[2].amount = 20;
    add.unit.node_list = 1;
    orders::sim_adjust_piece_count(add.unit, 3u, 7u, 4, add.env);
    OA_CHECK(add.pieces[1].amount == 10);
    OA_CHECK(add.pieces[2].amount == 24);
    OA_CHECK(add.issues == 0);

    World capped;
    capped.place(1, 3, 0);
    capped.pieces[1].parameter = 7;
    capped.pieces[1].amount = k_cap;
    capped.unit.node_list = 1;
    orders::sim_adjust_piece_count(capped.unit, 3u, 9u, 5, capped.env);
    OA_CHECK(capped.pieces[1].amount == k_cap);
    OA_CHECK(capped.issues == 0);

    World clamp;
    clamp.place(1, 3, 0);
    clamp.pieces[1].parameter = 7;
    clamp.pieces[1].amount = k_cap - 1;
    clamp.unit.node_list = 1;
    orders::sim_adjust_piece_count(clamp.unit, 3u, 7u, 2, clamp.env);
    OA_CHECK(clamp.pieces[1].amount == k_cap);

    World differ;
    differ.place(1, 3, 0);
    differ.pieces[1].parameter = 1;
    differ.pieces[1].amount = 10;
    differ.unit.node_list = 1;
    orders::sim_adjust_piece_count(differ.unit, 3u, 2u, 4, differ.env);
    OA_CHECK(differ.pieces[1].amount == 10);
    OA_CHECK(differ.issues == 1);

    World wrapped;
    wrapped.place(1, 3, 0);
    wrapped.pieces[1].parameter = 1;
    wrapped.pieces[1].amount = k_cap - 1;
    wrapped.unit.node_list = 1;
    orders::sim_adjust_piece_count(wrapped.unit, 3u, 1u, 2147483647, wrapped.env);
    OA_CHECK(wrapped.pieces[1].amount == -2137483650);
    OA_CHECK(wrapped.issues == 0);

    World partial;
    partial.place(1, 3, 0);
    partial.pieces[1].parameter = 4;
    partial.pieces[1].amount = 50;
    partial.unit.node_list = 1;
    orders::sim_adjust_piece_count(partial.unit, 3u, 4u, -20, partial.env);
    OA_CHECK(partial.pieces[1].amount == 30);
    OA_CHECK(partial.unlinks == 0);

    World exhaust;
    exhaust.place(1, 3, 2);
    exhaust.place(2, 3, 0);
    exhaust.pieces[1].parameter = 4;
    exhaust.pieces[1].amount = 100;
    exhaust.pieces[2].parameter = 4;
    exhaust.pieces[2].amount = 20;
    exhaust.unit.node_list = 1;
    orders::sim_adjust_piece_count(exhaust.unit, 3u, 4u, -50, exhaust.env);
    OA_CHECK(exhaust.unlinks == 1);
    OA_CHECK(exhaust.unit.node_list == 1u);
    OA_CHECK(exhaust.pieces[1].amount == 70);

    World force;
    force.place(1, 3, 2);
    force.place(2, 3, 0);
    force.pieces[1].parameter = 4;
    force.pieces[1].amount = 10;
    force.pieces[2].parameter = 4;
    force.pieces[2].amount = 10;
    force.unit.node_list = 1;
    orders::sim_adjust_piece_count(force.unit, 3u, 4u, k_force, force.env);
    OA_CHECK(force.unlinks == 2);
    OA_CHECK(force.unit.node_list == 0u);

    World wipe;
    wipe.place(1, 3, 2);
    wipe.place(2, 3, 0);
    wipe.pieces[1].parameter = 4;
    wipe.pieces[1].amount = 5000000;
    wipe.pieces[2].parameter = 4;
    wipe.pieces[2].amount = 6000000;
    wipe.unit.node_list = 1;
    orders::sim_adjust_piece_count(wipe.unit, 3u, 4u, k_force, wipe.env);
    OA_CHECK(wipe.unlinks == 2);
    OA_CHECK(wipe.pieces[2].amount == 6000000);

    World near;
    near.place(1, 3, 2);
    near.place(2, 3, 0);
    near.pieces[1].parameter = 4;
    near.pieces[1].amount = 5000000;
    near.pieces[2].parameter = 4;
    near.pieces[2].amount = 6000000;
    near.unit.node_list = 1;
    orders::sim_adjust_piece_count(near.unit, 3u, 4u, k_force + 1, near.env);
    OA_CHECK(near.unlinks == 1);
    OA_CHECK(near.pieces[1].amount == 1000001);

    World negative;
    negative.place(1, 3, 0);
    negative.pieces[1].parameter = 4;
    negative.pieces[1].amount = -5;
    negative.unit.node_list = 1;
    orders::sim_adjust_piece_count(negative.unit, 3u, 4u, -3, negative.env);
    OA_CHECK(negative.unlinks == 1);

    World flagged;
    flagged.script.marks = k_flagged_script;
    flagged.place(1, 3, 0);
    flagged.pieces[1].parameter = 1;
    flagged.pieces[1].amount = 8;
    flagged.unit.node_list = 1;
    flagged.place(2, 3, 0);
    flagged.pieces[2].parameter = 1;
    flagged.pieces[2].amount = 1;
    flagged.unit.flagged_node_list = 2;
    orders::sim_adjust_piece_count(flagged.unit, 3u, 1u, 6, flagged.env);
    OA_CHECK(flagged.pieces[1].amount == 8);
    OA_CHECK(flagged.pieces[2].amount == 7);
}

void check_queue_paths() {
    World missed;
    missed.order_id = 0;
    OA_CHECK(orders::sim_queue_chosen_script(missed.unit, 42u, 0u, missed.env) == 0u);
    OA_CHECK(missed.constructs == 0);
    OA_CHECK(missed.chooses == 1);
    OA_CHECK(missed.choose_kinds[0] == 8u);
    OA_CHECK(missed.choose_commands[0] == 42u);
    OA_CHECK(missed.choose_positions[0] == nullptr);

    World extra;
    OA_CHECK(orders::sim_queue_chosen_script(extra.unit, 42u, 1u, extra.env) == 0u);
    OA_CHECK(extra.chooses == 1);
    OA_CHECK(extra.constructs == 0);

    World both;
    both.unit.flags = k_alive | k_move_both;
    OA_CHECK(orders::sim_queue_chosen_script(both.unit, 42u, 0u, both.env) == 0u);
    OA_CHECK(both.constructs == 0);

    World still;
    still.unit.flags = k_alive | k_move_maneuver;
    still.unit.motion = 0;
    OA_CHECK(orders::sim_queue_chosen_script(still.unit, 42u, 0u, still.env) == 0u);
    OA_CHECK(still.chooses == 1);

    World path_a;
    path_a.def->sight_distance = -2;
    path_a.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_a.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_a.unit, 42u, 0u, path_a.env) == 1u);
    OA_CHECK(path_a.chooses == 2);
    OA_CHECK(path_a.choose_kinds[1] == 2u);
    OA_CHECK(path_a.choose_commands[1] == 0u);
    OA_CHECK(path_a.choose_positions[1] == &path_a.unit.pos_x);
    OA_CHECK(path_a.constructs == 2);
    OA_CHECK(path_a.built[0].kind == 3u);
    OA_CHECK(path_a.built[0].position == &path_a.unit.pos_x);
    OA_CHECK(path_a.built[0].command_or_carrier == 0u);
    OA_CHECK(path_a.built[0].distance == 0u);
    OA_CHECK(path_a.built[1].kind == 9u);
    OA_CHECK(path_a.built[1].command_or_carrier == 42u);
    OA_CHECK(path_a.built[1].position == nullptr);
    OA_CHECK(path_a.built[1].distance == 0xfffffffeu);
    OA_CHECK(path_a.queues == 2);
    OA_CHECK(path_a.queued[1]->anchor_x == 0x1234u);
    OA_CHECK(path_a.queued[1]->anchor_z == 0x9abcu);
    OA_CHECK(path_a.queued[0]->anchor_x == 0u);

    World path_b;
    path_b.unit.flags = k_alive | k_move_maneuver;
    path_b.unit.motion = 1;
    path_b.def->maneuver_leash = 0xfffeu;
    path_b.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_b.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_b.unit, 11u, 0u, path_b.env) == 1u);
    OA_CHECK(path_b.built[1].distance == 0x0000fffeu);
    OA_CHECK(path_b.queued[1]->anchor_x == 0x1234u);

    World path_c;
    path_c.unit.flags = k_alive | k_move_script;
    path_c.no_def = true;
    path_c.unit.pos_x = static_cast<int32_t>(0x12345678u);
    path_c.unit.pos_z = static_cast<int32_t>(0x9abcdef0u);
    OA_CHECK(orders::sim_queue_chosen_script(path_c.unit, 11u, 0u, path_c.env) == 1u);
    OA_CHECK(path_c.chooses == 1);
    OA_CHECK(path_c.constructs == 1);
    OA_CHECK(path_c.built[0].kind == 9u);
    OA_CHECK(path_c.built[0].command_or_carrier == 11u);
    OA_CHECK(path_c.built[0].distance == 0u);
    OA_CHECK(path_c.queued[0]->anchor_x == 0x1234u);
    OA_CHECK(path_c.queued[0]->anchor_z == 0x9abcu);

    World failed;
    failed.fail_constructs = 1;
    failed.no_def = true;
    OA_CHECK(orders::sim_queue_chosen_script(failed.unit, 1u, 0u, failed.env) == 0u);
    OA_CHECK(failed.constructs == 1);
    OA_CHECK(failed.destroys == 1);
    OA_CHECK(failed.queues == 0);

    World carried;
    OA_CHECK(carried.unit.carrier == 0u);
    orders::sim_queue_becarried(carried.unit, carried.env);
    OA_CHECK(carried.destroys == 0);
    carried.unit.carrier = 0x44u;
    carried.name_id = 6;
    orders::sim_queue_becarried(carried.unit, carried.env);
    OA_CHECK(std::strcmp(carried.last_name, "BECARRIED") == 0);
    OA_CHECK(carried.built[0].kind == 6u);
    OA_CHECK(carried.built[0].command_or_carrier == 0x44u);
    OA_CHECK(carried.queues == 1);

    World typed;
    orders::sim_queue_typed_piece(typed.unit, 0u, typed.env);
    OA_CHECK(typed.constructs == 0);
    orders::sim_queue_typed_piece(typed.unit, 4u, typed.env);
    OA_CHECK(typed.built[0].kind == 4u);
    OA_CHECK(typed.queued[0]->marks == k_typed);
    typed.fail_constructs = 1;
    orders::sim_queue_typed_piece(typed.unit, 4u, typed.env);
    OA_CHECK(typed.destroys == 1);
    OA_CHECK(typed.queues == 1);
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
    OA_CHECK(dies.destroys == 0);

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
    asleep.pieces[1].gate = 2;
    asleep.pieces[1].wake_tick = 0;
    asleep.game->sim_tick = 5;
    orders::sim_step_order(asleep.unit, asleep.env);
    OA_CHECK(asleep.handler_calls == 0);
    OA_CHECK(asleep.pieces[1].wake_tick == 0xffffffffu);
    OA_CHECK(asleep.pieces[1].wake_marks == 1u);
    OA_CHECK(asleep.pieces[1].gate == 2u);

    World dirty;
    dirty.place(1, 1, 0);
    dirty.unit.node_list = 1;
    dirty.pieces[1].gate = 1;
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
    OA_CHECK(limit.destroys == 1);

    World reset;
    reset.place(1, 1, 0);
    reset.pieces[1].step = 9;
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
    advanced.pieces[1].step = 4;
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
    OA_CHECK(slept.pieces[1].gate == 1u);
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
    OA_CHECK(again.moves == 0);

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
    OA_CHECK(shifted.moves == 1);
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
    OA_CHECK(cleared.moves == 0);
    OA_CHECK(cleared.destroys == 2);

    World removed;
    removed.place(1, 1, 2);
    removed.place(2, 1, 0);
    removed.unit.node_list = 1;
    removed.handler_results[0] = 8;
    removed.handler_results[1] = 7;
    removed.handler_result_count = 2;
    orders::sim_step_order(removed.unit, removed.env);
    OA_CHECK(removed.handler_calls == 2);
    OA_CHECK(removed.unlinks == 1);

    World unlinked;
    unlinked.place(1, 1, 2);
    unlinked.place(2, 1, 0);
    unlinked.unit.node_list = 1;
    unlinked.handler_results[0] = 5;
    unlinked.handler_results[1] = 7;
    unlinked.handler_result_count = 2;
    orders::sim_step_order(unlinked.unit, unlinked.env);
    OA_CHECK(unlinked.handler_calls == 2);
    OA_CHECK(unlinked.unlinks == 1);

    World followed;
    followed.place(1, 1, 0);
    followed.pieces[1].step = 4;
    followed.unit.node_list = 1;
    followed.handler_results[0] = 9;
    orders::sim_step_order(followed.unit, followed.env);
    OA_CHECK(followed.handler_calls == 1);
    OA_CHECK(followed.pieces[1].marks == k_follow);
    OA_CHECK(followed.pieces[1].step == 0);
    OA_CHECK(followed.pieces[1].gate == 1u);
    OA_CHECK(followed.unlinks == 0);
    OA_CHECK(followed.pieces[1].wake_tick == 122u);

    World past;
    past.place(1, 1, 2);
    past.place(2, 1, 0);
    past.unit.node_list = 1;
    past.handler_results[0] = 10;
    orders::sim_step_order(past.unit, past.env);
    OA_CHECK(past.handler_calls == 1);
    OA_CHECK(past.destroys == 2);

    World mission;
    mission.player.occupied = 1;
    mission.player.status = 1;
    mission.def->mission = 9;
    orders::sim_step_order(mission.unit, mission.env);
    OA_CHECK(mission.constructs == 1);
    OA_CHECK(mission.built[0].kind == 9u);
    OA_CHECK(mission.queued[0]->marks == k_typed);

    World allied;
    allied.player.occupied = 1;
    allied.player.status = 2;
    allied.def->mission = 3;
    orders::sim_step_order(allied.unit, allied.env);
    OA_CHECK(allied.constructs == 1);

    World quiet;
    quiet.player.occupied = 1;
    quiet.player.status = 3;
    quiet.def->mission = 9;
    orders::sim_step_order(quiet.unit, quiet.env);
    OA_CHECK(quiet.constructs == 0);
    quiet.player.status = 1;
    quiet.player.occupied = 0;
    orders::sim_step_order(quiet.unit, quiet.env);
    OA_CHECK(quiet.constructs == 0);
}

void check_queued_and_destruct() {
    World skip;
    skip.place(1, 1, 2);
    skip.place(2, 1, 0);
    skip.pieces[1].gate = 1;
    skip.pieces[1].wake_tick = 0xffffffffu;
    skip.unit.flagged_node_list = 1;
    skip.handler_results[0] = 6;
    orders::sim_step_queued_pieces(skip.unit, skip.env);
    OA_CHECK(skip.handler_calls == 1);
    OA_CHECK(skip.pieces[1].gate == 1u);
    OA_CHECK(skip.unlinks == 1);
    OA_CHECK(skip.unit.flagged_node_list == 1u);
    OA_CHECK(skip.pieces[1].next == 0u);

    World stop;
    stop.place(1, 1, 2);
    stop.place(2, 1, 3);
    stop.place(3, 1, 0);
    stop.pieces[1].gate = 1;
    stop.pieces[1].wake_tick = 0xffffffffu;
    stop.unit.flagged_node_list = 1;
    stop.handler_results[0] = 6;
    orders::sim_step_queued_pieces(stop.unit, stop.env);
    OA_CHECK(stop.handler_calls == 1);
    OA_CHECK(stop.unlinks == 1);
    OA_CHECK(stop.unit.flagged_node_list == 1u);
    OA_CHECK(stop.pieces[1].next == 3u);

    World continues;
    continues.place(1, 1, 2);
    continues.place(2, 1, 0);
    continues.unit.flagged_node_list = 1;
    continues.handler_results[0] = 8;
    continues.handler_results[1] = 6;
    continues.handler_result_count = 2;
    orders::sim_step_queued_pieces(continues.unit, continues.env);
    OA_CHECK(continues.handler_calls == 2);

    World stopped;
    stopped.place(1, 1, 2);
    stopped.place(2, 1, 0);
    stopped.unit.flagged_node_list = 1;
    stopped.handler_results[0] = 7;
    stopped.handler_results[1] = 6;
    stopped.handler_result_count = 2;
    orders::sim_step_queued_pieces(stopped.unit, stopped.env);
    OA_CHECK(stopped.handler_calls == 1);
    OA_CHECK(stopped.unlinks == 1);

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
    OA_CHECK(std::strcmp(hit.last_name, "SELFDESTRUCT") == 0);
    OA_CHECK(hit.unlinks == 1);
    OA_CHECK(hit.issued_orders == 0);
    OA_CHECK(one.count == 1u);

    World post;
    post.selected_count = 1;
    post.selected[0] = &post.unit;
    post.name_id = 8;
    post.game->local_seat = 4;
    post.game->mouse_x = 99;
    SelectedUnits units{post.selected, 4, 0};
    orders::sim_order_self_destruct(7u, units, post.env);
    OA_CHECK(post.issued_orders == 1);
    OA_CHECK(post.issued_mouse == &post.game->mouse_x);
    OA_CHECK(*post.issued_mouse == 99);
    OA_CHECK(post.issued_script == 8u);
    OA_CHECK(std::strcmp(post.lookup_key, "SELF DESTRUCT ENGAGED") == 0);
    OA_CHECK(post.posts == 1);
    OA_CHECK(post.posted_text == post.lookup_text);
    OA_CHECK(post.posted_kind == 1u);
    OA_CHECK(post.posted_zero == 0u);
    OA_CHECK(post.posted_seat == 4u);
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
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
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_full_store() {
    g_world->store.capacity = 1;
    orders::sim_queue_typed_piece(g_world->unit, 4u, g_world->env);
}

void call_unset_choose() {
    g_world->env.hooks.choose_script = nullptr;
    (void)orders::sim_queue_chosen_script(g_world->unit, 1u, 0u, g_world->env);
}

void call_unset_draw() {
    g_world->env.draw_state = nullptr;
    g_world->place(1, 1, 0);
    g_world->unit.node_list = 1;
    g_world->handler_results[0] = 3;
    orders::sim_step_order(g_world->unit, g_world->env);
}

void call_full_selection() {
    g_world->selected_count = 2;
    g_world->selected[0] = &g_world->unit;
    g_world->selected[1] = &g_world->extra;
    SelectedUnits selected{g_world->selected, 1, 0};
    orders::sim_order_self_destruct(0u, selected, g_world->env);
}

void check_ends() {
    World world;
    g_world = &world;
    expect_program_end("list full: order pieces\n", call_full_store);
    expect_program_end("not implemented: choose_script\n", call_unset_choose);
    expect_program_end("not implemented: draw_state\n", call_unset_draw);
    expect_program_end("list full: selected units\n", call_full_selection);
    g_world = nullptr;
}
#endif

} // namespace

int main() {
    check_layout();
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
