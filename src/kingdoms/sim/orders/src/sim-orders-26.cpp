// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The piece on a unit's order queue.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {

namespace {

constexpr const char* k_be_carried = "BECARRIED";
constexpr const char* k_self_destruct = "SELFDESTRUCT";
constexpr const char* k_self_destruct_engaged = "SELF DESTRUCT ENGAGED";

template <typename Call>
void need(Call call, const char* name) {
    if (call == nullptr) {
        not_implemented(name);
    }
}

[[nodiscard]] OrderPiece* piece_at(OrderPieceStore& store, uint32_t index) {
    if (index == 0) {
        return nullptr;
    }
    if (store.pieces == nullptr || index >= store.capacity) {
        end_list_full("order pieces");
    }
    return &store.pieces[index];
}

[[nodiscard]] const OrderPiece* piece_at(const OrderPieceStore& store, uint32_t index) {
    if (index == 0) {
        return nullptr;
    }
    if (store.pieces == nullptr || index >= store.capacity) {
        end_list_full("order pieces");
    }
    return &store.pieces[index];
}

[[nodiscard]] uint32_t slot_of(const OrderPieceStore& store, const OrderPiece& piece) {
    return static_cast<uint32_t>(&piece - store.pieces);
}

[[nodiscard]] uint32_t take_slot(OrderPieceStore& store) {
    if (store.pieces == nullptr || store.used == nullptr) {
        end_list_full("order pieces");
    }
    for (uint32_t slot = 1; slot < store.capacity; ++slot) {
        if (store.used[slot] == 0) {
            store.used[slot] = 1;
            return slot;
        }
    }
    end_list_full("order pieces");
}

void release_slot(OrderPieceStore& store, OrderPiece& piece) {
    const uint32_t slot = slot_of(store, piece);
    if (slot < store.capacity && store.used != nullptr) {
        store.used[slot] = 0;
    }
}

void destroy_piece(OrderPieceEnv& env, OrderPiece& piece) {
    need(env.hooks.destroy_piece, "destroy_piece");
    env.hooks.destroy_piece(env.hooks.context, piece);
    release_slot(*env.store, piece);
}

[[nodiscard]] const OrderScript& script_for(const OrderPieceHooks& hooks, uint8_t kind) {
    need(hooks.script_by_kind, "script_by_kind");
    const OrderScript* script = hooks.script_by_kind(hooks.context, kind);
    if (script == nullptr) {
        not_implemented("script_by_kind");
    }
    return *script;
}

[[nodiscard]] oa_ref32& piece_list(KingdomsUnit& unit, const OrderScript& script) {
    if ((script.marks & k_script_flagged_list) != 0) {
        return unit.flagged_node_list;
    }
    return unit.node_list;
}

[[nodiscard]] uint32_t sleep_delay(uint32_t* draw_state) {
    if (draw_state == nullptr) {
        not_implemented("draw_state");
    }
    const uint32_t draw = oa::base::game_math::random_bounded(*draw_state, k_sleep_span);
    return draw + k_sleep_add;
}

void unlink_piece(OrderPieceEnv& env, KingdomsUnit& unit, OrderPiece& piece) {
    need(env.hooks.unlink_piece, "unlink_piece");
    env.hooks.unlink_piece(env.hooks.context, unit, piece);
}

void move_to_tail(OrderPieceEnv& env, KingdomsUnit& unit, OrderPiece& piece) {
    need(env.hooks.move_piece_to_tail, "move_piece_to_tail");
    env.hooks.move_piece_to_tail(env.hooks.context, unit, piece);
}

[[nodiscard]] int32_t run_handler(
    const OrderPieceHooks& hooks, const OrderScript& script, OrderPiece& piece, uint32_t mask
) {
    need(hooks.run_handler, "run_handler");
    return hooks.run_handler(hooks.context, script, piece.handler_arg, piece, mask);
}

[[nodiscard]] OrderPiece& make_piece(OrderPieceEnv& env, const OrderConstruct& words) {
    const uint32_t slot = take_slot(*env.store);
    OrderPiece& storage = env.store->pieces[slot];
    need(env.hooks.construct_piece, "construct_piece");
    OrderPiece* built = env.hooks.construct_piece(env.hooks.context, storage, words);
    if (built == nullptr) {
        not_implemented("construct_piece");
    }
    return *built;
}

void queue_piece(OrderPieceEnv& env, KingdomsUnit& unit, OrderPiece& piece) {
    need(env.hooks.queue_piece, "queue_piece");
    env.hooks.queue_piece(env.hooks.context, unit, piece);
}

[[nodiscard]] OrderConstruct
make_words(uint32_t kind, uint32_t command_or_carrier, const int32_t* position, uint32_t distance) {
    OrderConstruct words{};
    words.kind = kind;
    words.command_or_carrier = command_or_carrier;
    words.position = position;
    words.distance = distance;
    return words;
}

void copy_position_words(OrderPiece& piece, const KingdomsUnit& unit) {
    piece.anchor_x = static_cast<uint16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
    piece.anchor_z = static_cast<uint16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
}

[[nodiscard]] const KingdomsUnitDef& definition_of(const OrderPieceHooks& hooks, oa_ref32 def) {
    need(hooks.definition, "definition");
    const KingdomsUnitDef* found = hooks.definition(hooks.context, def);
    if (found == nullptr) {
        not_implemented("definition");
    }
    return *found;
}

[[nodiscard]] uint8_t choose_script(
    const OrderPieceHooks& hooks,
    uint32_t kind,
    KingdomsUnit& unit,
    uint32_t command,
    const int32_t* position
) {
    need(hooks.choose_script, "choose_script");
    return hooks.choose_script(hooks.context, kind, unit, command, position, 0);
}

void issue_built(
    OrderPieceEnv& env, uint32_t type_word, KingdomsUnit& unit, uint32_t parameter, int32_t amount
) {
    need(env.hooks.issue_built, "issue_built");
    env.hooks.issue_built(
        env.hooks.context, type_word, 1, unit, 0, 0, parameter, amount, 0, 0, 0, 0
    );
}

[[nodiscard]] bool
queue_built(OrderPieceEnv& env, KingdomsUnit& unit, const OrderConstruct& words) {
    OrderPiece& piece = make_piece(env, words);
    if (piece.kind == 0) {
        destroy_piece(env, piece);
        return false;
    }
    queue_piece(env, unit, piece);
    return true;
}

[[nodiscard]] uint32_t queue_move_then_order(
    KingdomsUnit& unit, uint32_t command, uint8_t order_kind, bool sight, OrderPieceEnv& env
) {
    const uint8_t move_kind = choose_script(env.hooks, k_choose_move, unit, 0, &unit.pos_x);
    if (move_kind == 0) {
        return 0;
    }
    if (!queue_built(env, unit, make_words(move_kind, 0, &unit.pos_x, 0))) {
        return 0;
    }
    const KingdomsUnitDef& def = definition_of(env.hooks, unit.def);
    const uint32_t distance = sight
                                  ? static_cast<uint32_t>(static_cast<int32_t>(def.sight_distance))
                                  : static_cast<uint32_t>(def.maneuver_leash);
    OrderPiece& order = make_piece(env, make_words(order_kind, command, nullptr, distance));
    if (order.kind == 0) {
        destroy_piece(env, order);
        return 0;
    }
    copy_position_words(order, unit);
    queue_piece(env, unit, order);
    return 1;
}

/// Applies one primary-step result. Returns true when the step must stop.
[[nodiscard]] bool
apply_primary_result(KingdomsUnit& unit, OrderPiece& piece, int32_t result, OrderPieceEnv& env) {
    if (result == k_result_reset) {
        piece.step = 0;
        return false;
    }
    if (result == k_result_advance) {
        piece.step = static_cast<uint8_t>(piece.step + 1);
        return false;
    }
    if (result == k_result_again || result == k_result_repeat) {
        return false;
    }
    if (result == k_result_sleep) {
        sim_sleep_piece(piece, sleep_delay(env.draw_state), *env.game);
        return false;
    }
    if (result == k_result_shift) {
        move_to_tail(env, unit, piece);
        return false;
    }
    if (result == k_result_clear) {
        sim_drop_order_pieces(unit, 1, env);
        return true;
    }
    if (result == k_result_unlink || result == k_result_remove) {
        unlink_piece(env, unit, piece);
        return false;
    }
    if (result == k_result_follow) {
        piece.marks |= k_piece_follow;
        if (piece.next != 0) {
            unlink_piece(env, unit, piece);
            return false;
        }
        piece.step = 0;
        sim_sleep_piece(piece, sleep_delay(env.draw_state), *env.game);
        return false;
    }
    sim_drop_order_pieces(unit, 1, env);
    return true;
}

} // namespace

uint32_t sim_clear_piece_bit(uint32_t /*ignored*/, OrderPiece& piece) noexcept {
    uint32_t marks = piece.marks;
    if ((marks & k_piece_clear) != 0) {
        marks &= ~k_piece_clear;
        piece.marks = marks;
    }
    return marks;
}

uint32_t sim_current_piece_flags(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept {
    if (unit == nullptr) {
        return 0;
    }
    const OrderPiece* piece = piece_at(store, unit->node_list);
    if (piece == nullptr) {
        return 0;
    }
    return piece->marks;
}

uint32_t sim_piece_value_if_bit(const KingdomsUnit* unit, const OrderPieceStore& store) noexcept {
    const uint32_t marks = sim_current_piece_flags(unit, store);
    if ((static_cast<uint8_t>(marks) & k_piece_gated) == 0) {
        return 0;
    }
    return store.pieces[unit->node_list].gated_value;
}

void sim_sleep_piece(OrderPiece& piece, uint32_t delay, const KingdomsGame& game) noexcept {
    piece.gate |= k_gate_sleep;
    piece.wake_tick = game.sim_tick + delay;
}

uint32_t sim_order_code_passes(uint32_t code) noexcept {
    const uint8_t byte = static_cast<uint8_t>(code);
    if (byte == k_order_code_hold || byte == k_order_code_build || byte == k_order_code_stop) {
        return 0;
    }
    return 1;
}

OrderPiece* sim_find_piece(KingdomsUnit& unit, uint32_t type_word, const OrderPieceEnv& env) {
    const uint8_t kind = static_cast<uint8_t>(type_word);
    const OrderScript& script = script_for(env.hooks, kind);
    uint32_t index = piece_list(unit, script);
    while (index != 0) {
        OrderPiece* piece = piece_at(*env.store, index);
        if (piece->kind == kind) {
            return piece;
        }
        index = piece->next;
    }
    return nullptr;
}

void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env) {
    const uint32_t saved_head = unit.node_list;
    uint32_t* link = &unit.node_list;
    for (;;) {
        OrderPiece* piece = piece_at(*env.store, *link);
        if (piece == nullptr) {
            break;
        }
        if (flag == 0 && (static_cast<uint8_t>(piece->marks) & k_piece_keep) != 0) {
            link = &piece->next;
            continue;
        }
        *link = piece->next;
        if (slot_of(*env.store, *piece) != saved_head) {
            piece->marks |= k_piece_not_head;
        }
        destroy_piece(env, *piece);
    }
    if (flag == 0) {
        return;
    }
    while (unit.flagged_node_list != 0) {
        OrderPiece* flagged = piece_at(*env.store, unit.flagged_node_list);
        unlink_piece(env, unit, *flagged);
    }
}

void sim_adjust_piece_count(
    KingdomsUnit& unit, uint32_t type_word, uint32_t parameter, int32_t amount, OrderPieceEnv& env
) {
    const uint8_t kind = static_cast<uint8_t>(type_word);
    if (kind == 0 || amount == 0) {
        return;
    }
    if (amount > 0) {
        const OrderScript& script = script_for(env.hooks, kind);
        uint32_t index = piece_list(unit, script);
        OrderPiece* last = nullptr;
        while (index != 0) {
            OrderPiece* piece = piece_at(*env.store, index);
            if (piece->kind == kind) {
                last = piece;
            }
            index = piece->next;
        }
        if (last == nullptr) {
            issue_built(env, type_word, unit, parameter, amount);
            return;
        }
        if (last->amount >= k_amount_cap) {
            return;
        }
        if (last->parameter != parameter) {
            issue_built(env, type_word, unit, parameter, amount);
            return;
        }
        const int32_t sum = static_cast<int32_t>(
            static_cast<uint32_t>(last->amount) + static_cast<uint32_t>(amount)
        );
        last->amount = sum;
        if (sum > k_amount_cap) {
            last->amount = k_amount_cap;
        }
        return;
    }
    for (;;) {
        const OrderScript& script = script_for(env.hooks, kind);
        uint32_t index = piece_list(unit, script);
        OrderPiece* last = nullptr;
        while (index != 0) {
            OrderPiece* piece = piece_at(*env.store, index);
            if (piece->kind == kind && piece->parameter == parameter) {
                last = piece;
            }
            index = piece->next;
        }
        if (last == nullptr) {
            return;
        }
        const int32_t stored = last->amount;
        if (stored >= 0 && (amount <= k_amount_force || stored >= k_amount_cap)) {
            amount = k_amount_force;
            unlink_piece(env, unit, *last);
            continue;
        }
        if (stored >= 0) {
            const int32_t need = -amount;
            if (stored > need) {
                last->amount += amount;
                return;
            }
            amount += stored;
        }
        unlink_piece(env, unit, *last);
        if (amount < 0) {
            continue;
        }
        return;
    }
}

uint32_t
sim_queue_chosen_script(KingdomsUnit& unit, uint32_t command, uint32_t extra, OrderPieceEnv& env) {
    const uint8_t order_kind = choose_script(env.hooks, k_choose_order, unit, command, nullptr);
    if (order_kind == 0) {
        return 0;
    }
    const uint32_t move = unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER;
    if (move == 0 && extra == 0) {
        return queue_move_then_order(unit, command, order_kind, true, env);
    }
    if (move == k_move_order_maneuver && extra == 0 && unit.motion != 0) {
        return queue_move_then_order(unit, command, order_kind, false, env);
    }
    if (move == k_move_order_script && extra == 0) {
        OrderPiece& piece = make_piece(env, make_words(order_kind, command, nullptr, 0));
        if (piece.kind == 0) {
            destroy_piece(env, piece);
            return 0;
        }
        copy_position_words(piece, unit);
        queue_piece(env, unit, piece);
        return 1;
    }
    return 0;
}

void sim_queue_becarried(KingdomsUnit& unit, OrderPieceEnv& env) {
    if (unit.carrier == 0) {
        return;
    }
    sim_drop_order_pieces(unit, 0, env);
    need(env.hooks.script_id_by_name, "script_id_by_name");
    const uint8_t kind = env.hooks.script_id_by_name(env.hooks.context, k_be_carried);
    OrderPiece& piece = make_piece(env, make_words(kind, unit.carrier, nullptr, 0));
    if (piece.kind == 0) {
        destroy_piece(env, piece);
        return;
    }
    queue_piece(env, unit, piece);
}

void sim_queue_typed_piece(KingdomsUnit& unit, uint32_t type_word, OrderPieceEnv& env) {
    if (static_cast<uint8_t>(type_word) == 0) {
        return;
    }
    OrderPiece& piece = make_piece(env, make_words(type_word, 0, nullptr, 0));
    if (piece.kind == 0) {
        destroy_piece(env, piece);
        return;
    }
    piece.marks |= k_piece_typed;
    queue_piece(env, unit, piece);
}

void sim_step_order(KingdomsUnit& unit, OrderPieceEnv& env) {
    int32_t steps = 0;
    for (;;) {
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
            return;
        }
        if ((unit.flags & k_unit_orders_held) != 0) {
            return;
        }
        OrderPiece* piece = piece_at(*env.store, unit.node_list);
        if (piece == nullptr) {
            need(env.hooks.player_for_seat, "player_for_seat");
            const KingdomsPlayer* player = env.hooks.player_for_seat(env.hooks.context, unit.seat);
            if (player == nullptr) {
                not_implemented("player_for_seat");
            }
            if (player->occupied == 0) {
                return;
            }
            if (player->status != k_seat_status_active && player->status != k_seat_status_allied) {
                return;
            }
            const KingdomsUnitDef& def = definition_of(env.hooks, unit.def);
            if (def.mission == 0) {
                return;
            }
            sim_queue_typed_piece(unit, def.mission, env);
            return;
        }
        if (env.game->sim_tick >= piece->wake_tick) {
            piece->wake_tick = k_wake_passed;
            piece->wake_marks |= k_wake_reached;
        }
        const uint32_t gate = piece->gate;
        const uint32_t ready = (piece->wake_marks | unit.dirty_bits) & gate;
        if (gate != 0 && ready == 0) {
            return;
        }
        unit.dirty_bits &= ~ready;
        piece->wake_marks &= ~ready;
        ++steps;
        piece->gate = 0;
        if (steps > k_step_limit) {
            sim_drop_order_pieces(unit, 1, env);
            return;
        }
        const OrderScript& script = script_for(env.hooks, piece->kind);
        const int32_t result = run_handler(env.hooks, script, *piece, ready);
        if (apply_primary_result(unit, *piece, result, env)) {
            return;
        }
    }
}

void sim_step_queued_pieces(KingdomsUnit& unit, OrderPieceEnv& env) {
    OrderPiece* piece = piece_at(*env.store, unit.flagged_node_list);
    while (piece != nullptr) {
        if (piece->gate != 0 && env.game->sim_tick < piece->wake_tick) {
            piece = piece_at(*env.store, piece->next);
            continue;
        }
        piece->gate = 0;
        const OrderScript& script = script_for(env.hooks, piece->kind);
        const int32_t result = run_handler(env.hooks, script, *piece, 0);
        if (result == k_result_reset) {
            piece->step = 0;
        } else if (result == k_result_advance) {
            piece->step = static_cast<uint8_t>(piece->step + 1);
        } else if (result == k_result_sleep) {
            sim_sleep_piece(*piece, sleep_delay(env.draw_state), *env.game);
        } else if (result == k_result_shift || result == k_result_clear) {
            unlink_piece(env, unit, *piece);
            return;
        } else if (result != k_result_again && result != k_result_repeat) {
            unlink_piece(env, unit, *piece);
        }
        piece = piece_at(*env.store, unit.flagged_node_list);
    }
}

void sim_order_self_destruct(uint32_t /*ignored*/, SelectedUnits& selected, OrderPieceEnv& env) {
    selected.count = 0;
    need(env.hooks.fill_selected, "fill_selected");
    env.hooks.fill_selected(env.hooks.context, selected);
    if (selected.count > selected.capacity) {
        end_list_full("selected units");
    }
    if (selected.count == 0) {
        return;
    }
    need(env.hooks.script_id_by_name, "script_id_by_name");
    const uint8_t kind = env.hooks.script_id_by_name(env.hooks.context, k_self_destruct);
    bool found = false;
    for (uint32_t index = 0; index < selected.count; ++index) {
        KingdomsUnit* unit = selected.units[index];
        OrderPiece* piece = sim_find_piece(*unit, kind, env);
        if (piece == nullptr) {
            continue;
        }
        found = true;
        unlink_piece(env, *unit, *piece);
    }
    if (found) {
        return;
    }
    need(env.hooks.issue_build_or_move, "issue_build_or_move");
    env.hooks.issue_build_or_move(env.hooks.context, &env.game->mouse_x, 0, kind, 0, 0, 0, 0);
    need(env.hooks.lookup_text, "lookup_text");
    const char* text = env.hooks.lookup_text(env.hooks.context, k_self_destruct_engaged);
    need(env.hooks.post_text, "post_text");
    env.hooks.post_text(env.hooks.context, text, k_posted_line_kind, 0, env.game->local_seat);
}

} // namespace oa::kingdoms::sim::orders
