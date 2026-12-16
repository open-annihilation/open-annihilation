// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The piece on a unit's order queue.

#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include "oa/base/game_math.hpp"
#include "oa/sim/order_scheduler.hpp"

#include <cstdint>
#include <cstring>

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

[[noreturn]] void invalid_store(const char* message) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
}

[[nodiscard]] KingdomsOrder* piece_at(const OrderPieceStore& store, uint32_t index) {
    if (index == 0)
        return nullptr;
    if (store.orders == nullptr)
        invalid_store("missing order piece array");
    if (index >= store.capacity || index >= order_piece_slots)
        invalid_store("order piece reference outside store");
    return &store.orders[index];
}

[[nodiscard]] uint32_t slot_of(const OrderPieceStore& store, const KingdomsOrder& piece) {
    return static_cast<uint32_t>(&piece - store.orders);
}

OrderQueueEnv& queue_of(const OrderPieceEnv& env) {
    need(env.queue, "order queue");
    const OrderStore* store = env.queue->orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr)
        invalid_store("missing order piece arrays");
    if (store->capacity > order_piece_slots)
        end_list_full("order pieces");
    return *env.queue;
}

void destroy_piece(const OrderPieceEnv& env, KingdomsOrder& piece) {
    auto& queue = queue_of(env);
    order_destroy(piece, queue);
    order_store_release(queue, piece);
}

[[nodiscard]] const ScriptKind& script_for(const OrderPieceHooks& hooks, uint8_t kind) {
    need(hooks.script_by_kind, "script_by_kind");
    const ScriptKind* script = hooks.script_by_kind(hooks.context, kind);
    if (script == nullptr) {
        not_implemented("script_by_kind");
    }
    return *script;
}

[[nodiscard]] oa_ref32 piece_list(const KingdomsUnit& unit, const ScriptKind& script) {
    if ((script.marks & k_script_flagged_list) != 0) {
        return unit.flagged_node_list;
    }
    return unit.node_list;
}

[[nodiscard]] KingdomsOrder& make_piece(
    OrderPieceEnv& env,
    uint8_t kind,
    KingdomsUnit* target,
    const int32_t* position,
    int32_t distance
) {
    auto& queue = queue_of(env);
    auto& piece = order_store_take(queue);
    return order_construct(piece, kind, target, position, 0, 0, distance, 0, 0, 0, 0, 0, 0, queue);
}

void copy_position_words(KingdomsOrder& piece, const KingdomsUnit& unit) {
    piece.mark_x = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
    piece.mark_z = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
}

[[nodiscard]] const KingdomsUnitDef& definition_of(const OrderPieceHooks& hooks, oa_ref32 def) {
    need(hooks.definition, "definition");
    const KingdomsUnitDef* found = hooks.definition(hooks.context, def);
    if (found == nullptr) {
        not_implemented("definition");
    }
    return *found;
}

void issue_built(
    OrderPieceEnv& env, uint8_t kind, KingdomsUnit& unit, uint32_t parameter, int32_t amount
) {
    order_issue_built(
        kind,
        1,
        unit,
        nullptr,
        nullptr,
        static_cast<int32_t>(parameter),
        amount,
        0,
        0,
        nullptr,
        nullptr,
        queue_of(env)
    );
}

[[nodiscard]] uint32_t queue_move_then_order(
    KingdomsUnit& unit, KingdomsUnit* target, uint8_t order_kind, bool sight, OrderPieceEnv& env
) {
    const OrderPoint position{unit.pos_x, unit.pos_y, unit.pos_z};
    const uint8_t move_kind = sim_choose_order_script(
        env.choice,
        *queue_of(env).game,
        env.view,
        env.assist_mode,
        k_move_command,
        unit,
        nullptr,
        &position,
        0
    );
    if (move_kind == 0) {
        return 0;
    }
    const int32_t coordinates[]{position.x, position.y, position.z};
    auto& move = make_piece(env, move_kind, nullptr, coordinates, 0);
    if (move.kind == 0) {
        destroy_piece(env, move);
        return 0;
    }
    order_queue_at_head(unit, &move, *env.queue);
    const KingdomsUnitDef& def = definition_of(env.hooks, unit.def);
    const int32_t distance =
        sight ? static_cast<int32_t>(def.sight_distance) : static_cast<int32_t>(def.maneuver_leash);
    KingdomsOrder& order = make_piece(env, order_kind, target, nullptr, distance);
    if (order.kind == 0) {
        destroy_piece(env, order);
        return 0;
    }
    copy_position_words(order, unit);
    order_queue_at_head(unit, &order, *env.queue);
    return 1;
}

namespace scheduler = oa::sim::order_scheduler;

constexpr scheduler::Parameters settings{
    .timer_bit = k_gate_sleep,
    .wake_sent = k_wake_passed,
    .sleep_bias = k_sleep_add,
    .wait_bound = k_sleep_span,
    .retry_bound = k_sleep_span,
    .keep_mask = k_piece_keep,
    .secondary_mask = k_script_flagged_list,
    .detached_mask = k_piece_not_head,
    .retry_mask = k_piece_follow,
    .result_restart = k_result_reset,
    .result_advance = k_result_advance,
    .result_keep = k_result_again,
    .result_keep_too = k_result_repeat,
    .result_wait = k_result_sleep,
    .result_done = k_result_unlink,
    .result_drop = k_result_remove,
    .result_rotate = k_result_shift,
    .result_retry = k_result_follow,
    .result_stop = k_result_shift,
    .result_stop_too = k_result_clear,
    .handler_limit = k_step_limit,
    .skip_zero_kind = true,
    .guard_primary = true,
};

// A scheduler word may straddle an alignment boundary. Keep the address of its
// bytes, and copy a value in or out on each access.
struct Word {
    unsigned char* bytes{};

    operator uint32_t() const {
        uint32_t value;
        std::memcpy(&value, bytes, sizeof value);
        return value;
    }

    void operator=(uint32_t value) const { std::memcpy(bytes, &value, sizeof value); }

    void operator=(const Word& other) const { *this = uint32_t(other); }

    void operator|=(uint32_t bits) const { *this = *this | bits; }

    void operator&=(uint32_t bits) const { *this = *this & bits; }
};

template <class Record>
unsigned char* bytes_of(Record& record) {
    return reinterpret_cast<unsigned char*>(&record);
}

struct PieceTimer {
    using Order = KingdomsOrder;
    const KingdomsGame& game;

    const scheduler::Parameters& parameters() const { return settings; }

    uint32_t tick() const { return game.sim_tick; }

    Word wait(Order& order) const { return {bytes_of(order) + offsetof(Order, pieces)}; }

    Word wake(Order& order) const { return {bytes_of(order) + offsetof(Order, wake_tick)}; }
};

struct PieceLists {
    using Order = KingdomsOrder;
    using Link = Word;
    KingdomsUnit& unit;
    const OrderPieceEnv& env;
    Link first{bytes_of(unit) + offsetof(KingdomsUnit, node_list)};
    Link flagged{bytes_of(unit) + offsetof(KingdomsUnit, flagged_node_list)};

    const scheduler::Parameters& parameters() const { return settings; }

    Link& primary() { return first; }

    Link& secondary() { return flagged; }

    Order* at(uint32_t slot) const { return piece_at(*queue_of(env).orders, slot); }

    uint32_t of(const Order& order) const { return slot_of(*queue_of(env).orders, order); }

    uint32_t empty() const { return 0; }

    uint32_t next_of(const Order& order) const { return order.next; }

    uint8_t kind(const Order& order) const { return order.kind; }

    uint32_t list_for_kind(uint8_t kind) const {
        return piece_list(unit, script_for(env.hooks, kind));
    }

    // A splice needs the incoming and outgoing links at the same time.
    // A rotation also retains both links around the dispatched order while
    // walking to the tail. Keep those two addresses stable across that walk.
    // A partial clear holds the last kept link across any number of removals.
    Order* dispatched{};
    Link incoming{}, outgoing{}, retained{}, other{};

    Link& link(Order& order) {
        auto* bytes = bytes_of(order) + offsetof(Order, next);
        if (dispatched == &order) {
            outgoing.bytes = bytes;
            return outgoing;
        }
        if (dispatched != nullptr && order.next == of(*dispatched)) {
            incoming.bytes = bytes;
            return incoming;
        }
        Link& cursor = kept(order) ? retained : other;
        cursor.bytes = bytes;
        return cursor;
    }

    bool kept(const Order& order) const { return (order.marks & settings.keep_mask) != 0; }

    bool on_secondary(const Order& order) const {
        return (order.marks & settings.secondary_mask) != 0;
    }

    void mark_detached(Order& order) const { order.marks |= settings.detached_mask; }

    void destroy(Order& order) const { destroy_piece(env, order); }
};

struct PiecePass : PieceLists {
    PieceTimer timer;
    OrderPieceEnv& match;
    std::size_t budget{};

    std::size_t& step_budget() { return budget; }

    uint32_t tick() const { return timer.tick(); }

    Word wait(Order& order) const { return timer.wait(order); }

    Word wake(Order& order) const { return timer.wake(order); }

    Word raised(Order& order) const { return {bytes_of(order) + offsetof(Order, tail_a)}; }

    struct Phase {
        Order& order;

        void operator=(uint8_t state) const { order.state = state; }

        void operator++() const { ++order.state; }
    };

    Phase phase(Order& order) const { return {order}; }

    uint32_t unit_events() const { return unit.dirty_bits; }

    void clear_unit_events(uint32_t events) { unit.dirty_bits &= ~events; }

    void mark_retry(Order& order) const { order.marks |= settings.retry_mask; }

    // Kingdoms has neither weapon events nor an order-ended notification.
    void clear_weapon(uint32_t) {}

    void report(const Order&, bool) {}

    scheduler::Guard guard() const {
        return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & k_unit_orders_held) == 0
                   ? scheduler::Guard::proceed
                   : scheduler::Guard::stop;
    }

    uint32_t draw(uint32_t bound) {
        need(env.draw_state, "draw_state");
        return oa::base::game_math::random_bounded(*env.draw_state, bound);
    }

    uint32_t dispatch(Order& order, uint32_t events) {
        const ScriptKind& script = script_for(env.hooks, order.kind);
        need(env.hooks.run_handler, "run_handler");
        const int32_t result =
            env.hooks.run_handler(env.hooks.context, script, order.bound, order, events);
        dispatched = &order;
        return static_cast<uint32_t>(result);
    }

    scheduler::Fault on_idle() {
        need(env.hooks.player_for_seat, "player_for_seat");
        const KingdomsPlayer* player = env.hooks.player_for_seat(env.hooks.context, unit.seat);
        need(player, "player_for_seat");
        if (player->occupied != 0 &&
            (player->status == k_seat_status_active || player->status == k_seat_status_allied)) {
            const auto mission = definition_of(env.hooks, unit.def).mission;
            if (mission != 0)
                sim_queue_typed_piece(unit, mission, match);
        }
        return scheduler::Fault::none;
    }
};

void check_pass(scheduler::Fault result) {
    if (result != scheduler::Fault::none)
        invalid_store("invalid order list");
}

void post_order_text(const OrderPieceHooks& hooks, const char* key, uint16_t code, uint8_t sender) {
    need(hooks.lookup_text, "lookup_text");
    const char* text = hooks.lookup_text(hooks.context, key);
    need(hooks.post_text, "post_text");
    hooks.post_text(hooks.context, text, k_posted_line_kind, code, sender);
}

} // namespace

void sim_send_local_unit_chat(
    const KingdomsGame& game,
    const KingdomsUnit& unit,
    const char* key,
    uint8_t chat_level,
    const OrderPieceHooks& hooks
) {
    constexpr uint8_t system_sender = 10;
    if (game.local_seat != unit.seat_byte || !chat_level || !(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
        return;
    post_order_text(hooks, key, unit.slot_index, system_sender);
}

uint32_t sim_clear_piece_bit(uint32_t /*ignored*/, KingdomsOrder& piece) noexcept {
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
    const KingdomsOrder* piece = piece_at(store, unit->node_list);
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
    return store.orders[unit->node_list].target;
}

void sim_sleep_piece(KingdomsOrder& piece, uint32_t delay, const KingdomsGame& game) noexcept {
    PieceTimer timer{game};
    scheduler::arm_timer(timer, piece, delay);
}

uint32_t sim_order_code_passes(uint32_t code) noexcept {
    const uint8_t byte = static_cast<uint8_t>(code);
    if (byte == k_order_code_hold || byte == k_order_code_build || byte == k_order_code_stop) {
        return 0;
    }
    return 1;
}

KingdomsOrder* sim_find_piece(KingdomsUnit& unit, uint32_t type_word, const OrderPieceEnv& env) {
    PieceLists lists{unit, env};
    return scheduler::find_order(lists, static_cast<uint8_t>(type_word));
}

void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env) {
    PieceLists lists{unit, env};
    check_pass(scheduler::clear_orders(lists, flag != 0));
}

void sim_adjust_piece_count(
    KingdomsUnit& unit, uint32_t type_word, uint32_t parameter, int32_t amount, OrderPieceEnv& env
) {
    const uint8_t kind = static_cast<uint8_t>(type_word);
    if (kind == 0 || amount == 0) {
        return;
    }
    if (amount > 0) {
        const ScriptKind& script = script_for(env.hooks, kind);
        uint32_t index = piece_list(unit, script);
        KingdomsOrder* last = nullptr;
        while (index != 0) {
            KingdomsOrder* piece = piece_at(*queue_of(env).orders, index);
            if (piece->kind == kind) {
                last = piece;
            }
            index = piece->next;
        }
        if (last == nullptr) {
            issue_built(env, kind, unit, parameter, amount);
            return;
        }
        if (last->extra >= k_amount_cap) {
            return;
        }
        if (static_cast<uint32_t>(last->count) != parameter) {
            issue_built(env, kind, unit, parameter, amount);
            return;
        }
        const int32_t sum = static_cast<int32_t>(
            static_cast<uint32_t>(last->extra) + static_cast<uint32_t>(amount)
        );
        last->extra = sum;
        if (sum > k_amount_cap) {
            last->extra = k_amount_cap;
        }
        return;
    }
    for (;;) {
        const ScriptKind& script = script_for(env.hooks, kind);
        uint32_t index = piece_list(unit, script);
        KingdomsOrder* last = nullptr;
        while (index != 0) {
            KingdomsOrder* piece = piece_at(*queue_of(env).orders, index);
            if (piece->kind == kind && static_cast<uint32_t>(piece->count) == parameter) {
                last = piece;
            }
            index = piece->next;
        }
        if (last == nullptr) {
            return;
        }
        const int32_t stored = last->extra;
        if (stored >= 0 && (amount <= k_amount_force || stored >= k_amount_cap)) {
            amount = k_amount_force;
            order_unlink_and_destroy(unit, *last, queue_of(env));
            continue;
        }
        if (stored >= 0) {
            const int32_t need = -amount;
            if (stored > need) {
                last->extra += amount;
                return;
            }
            amount += stored;
        }
        order_unlink_and_destroy(unit, *last, queue_of(env));
        if (amount < 0) {
            continue;
        }
        return;
    }
}

uint32_t sim_queue_chosen_script(
    KingdomsUnit& unit, KingdomsUnit* target, uint32_t extra, OrderPieceEnv& env
) {
    const uint8_t order_kind = sim_choose_order_script(
        env.choice,
        *queue_of(env).game,
        env.view,
        env.assist_mode,
        k_help_command,
        unit,
        target,
        nullptr,
        0
    );
    if (order_kind == 0) {
        return 0;
    }
    const uint32_t move = unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER;
    if (move == 0 && extra == 0) {
        return queue_move_then_order(unit, target, order_kind, true, env);
    }
    if (move == k_move_order_maneuver && extra == 0 && unit.motion != 0) {
        return queue_move_then_order(unit, target, order_kind, false, env);
    }
    if (move == k_move_order_script && extra == 0) {
        KingdomsOrder& piece = make_piece(env, order_kind, target, nullptr, 0);
        if (piece.kind == 0) {
            destroy_piece(env, piece);
            return 0;
        }
        order_queue_at_head(unit, &piece, *env.queue);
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
    need(env.hooks.unit_for_ref, "unit_for_ref");
    KingdomsUnit* carrier = env.hooks.unit_for_ref(env.hooks.context, unit.carrier);
    need(carrier, "unit_for_ref");
    KingdomsOrder& piece = make_piece(env, kind, carrier, nullptr, 0);
    if (piece.kind == 0) {
        destroy_piece(env, piece);
        return;
    }
    order_queue_at_head(unit, &piece, *env.queue);
}

void sim_queue_typed_piece(KingdomsUnit& unit, uint32_t type_word, OrderPieceEnv& env) {
    if (static_cast<uint8_t>(type_word) == 0) {
        return;
    }
    KingdomsOrder& piece = make_piece(env, static_cast<uint8_t>(type_word), nullptr, nullptr, 0);
    if (piece.kind == 0) {
        destroy_piece(env, piece);
        return;
    }
    piece.marks |= k_piece_typed;
    order_queue_at_head(unit, &piece, *env.queue);
}

void sim_step_order(KingdomsUnit& unit, OrderPieceEnv& env) {
    PiecePass pass{{unit, env}, {*queue_of(env).game}, env};
    check_pass(scheduler::primary_orders(pass));
}

void sim_step_queued_pieces(KingdomsUnit& unit, OrderPieceEnv& env) {
    PiecePass pass{{unit, env}, {*queue_of(env).game}, env};
    check_pass(scheduler::secondary_orders(pass));
}

void sim_order_self_destruct(uint32_t /*ignored*/, SelectedUnits& selected, OrderPieceEnv& env) {
    selected.count = 0;
    need(env.hooks.fill_selected, "fill_selected");
    env.hooks.fill_selected(env.hooks.context, &selected, [](void* output, KingdomsUnit* unit) {
        selection_push(*static_cast<SelectedUnits*>(output), unit);
    });
    if (selected.count == 0) {
        return;
    }
    need(env.hooks.script_id_by_name, "script_id_by_name");
    const uint8_t kind = env.hooks.script_id_by_name(env.hooks.context, k_self_destruct);
    bool found = false;
    for (uint32_t index = 0; index < selected.count; ++index) {
        KingdomsUnit* unit = selected.units[index];
        KingdomsOrder* piece = sim_find_piece(*unit, kind, env);
        if (piece == nullptr) {
            continue;
        }
        found = true;
        order_unlink_and_destroy(*unit, *piece, queue_of(env));
    }
    if (found) {
        return;
    }
    auto& game = *queue_of(env).game;
    need(env.issue_tables, "issue tables");
    need(env.issue_hooks, "issue hooks");
    need(env.collected, "collected units");
    need(env.local_units, "local units");
    need(env.draw_state, "draw_state");
    need(env.crt_seed, "crt seed");
    OrderGesture gesture{};
    const int32_t mouse[]{game.mouse_x, game.mouse_y};
    std::memcpy(gesture.before_flags, mouse, sizeof mouse);
    gesture.flags = game.mouse_keys;
    sim_issue_build_or_move(
        game,
        *env.issue_tables,
        gesture,
        0,
        kind,
        nullptr,
        0,
        0,
        0,
        *env.collected,
        *env.local_units,
        *env.draw_state,
        *env.crt_seed,
        *env.issue_hooks
    );
    post_order_text(env.hooks, k_self_destruct_engaged, 0, game.local_seat);
}

} // namespace oa::kingdoms::sim::orders
