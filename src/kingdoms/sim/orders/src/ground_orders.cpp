// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standing, cloak, park, and ground move orders.

#include "oa/data/match_rules/patrol_work.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"

#include "oa/kingdoms/core/game.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include <cstdint>
#include <optional>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::high_word;
using oa::base::game_math::signed_high_word;
using oa::base::game_math::square_high;
using oa::base::game_math::wrap_neg;

namespace {

constexpr uint32_t order_held_bit = 0x1000u;
constexpr uint32_t selectable_bit = 0x20u;
constexpr uint32_t carried_hold_bit = 0x2000u;
constexpr uint32_t repeat_mark = 0x08000000u;
constexpr uint32_t move_order_one = 0x10000u;
constexpr uint32_t activity_bit = 1u;
constexpr uint32_t activity_destruct = 0x10u;
constexpr uint32_t piece_paralyze = 0x10000000u;
constexpr uint32_t pieces_aim = 0x700u;
constexpr uint32_t pieces_ready = 0x88u;
constexpr uint32_t pieces_wait = 0x18u;
constexpr uint32_t pieces_stop = 0x140068u;
constexpr uint32_t pieces_span = 0x2700u;
constexpr uint32_t fire_order_hold = 0x40000u;
constexpr uint32_t command_bit0 = 1u;
constexpr uint32_t command_bit1 = 2u;
constexpr uint32_t command_bit6 = 0x40u;
constexpr uint32_t command_bit7 = 0x80u;
constexpr uint32_t command_bit8 = 0x100u;
constexpr uint32_t command_visit = 0x700u;
constexpr uint32_t command_bit13 = 0x2000u;
constexpr uint32_t command_formation = 0x2700u;
constexpr uint32_t command_bit28 = 0x10000000u;
constexpr uint32_t command_stop = 0x40028u;
constexpr uint32_t occupy_mask = 3u;
constexpr uint32_t occupy_ground = 1u;
constexpr uint32_t occupy_water = 2u;
constexpr uint32_t limit_needs_water = 0x4000u;
constexpr uint32_t limit_rejects_water = 0x8000u;
constexpr uint32_t method_reach = 0x14u;
constexpr uint32_t method_stone = 0x1cu;
constexpr uint32_t method_freeze = 0x20u;
constexpr uint32_t countdown_tag = 0xf0000000u;
constexpr uint32_t countdown_low = 0x0fffffffu;
constexpr int32_t damage_self = 30000;
constexpr int32_t destruct_cap = 0x708;
constexpr int32_t destruct_step = 0x1e;
constexpr int32_t sleep_paralyze = 0x12c;
constexpr int32_t sleep_short = 0x1e;
constexpr int32_t sleep_attack = 0x5a;
constexpr int32_t leash_scale_magic = 0x66666667;
constexpr int32_t leash_third_magic = 0x55555556;
constexpr int32_t weapon_slots = 3;
constexpr int32_t best_score = 0x7fffffff;

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn require(Fn function, const char* name) noexcept {
    if (function == nullptr)
        missing(name);
    return function;
}

uint32_t draw(OrderEnv& env, uint32_t bound) noexcept {
    if (env.random_state == nullptr)
        missing("random_bounded");
    return oa::base::game_math::random_bounded(*env.random_state, bound);
}

uint32_t high_sum(int32_t x, int32_t y, int32_t z) noexcept {
    return square_high(x) + square_high(y) + square_high(z);
}

uint32_t truncated_root(int64_t sum) noexcept {
    using oa::base::game_math::Extended;
    using oa::base::game_math::Precision;
    const Extended root = oa::base::game_math::square_root(
        oa::base::game_math::to_extended(static_cast<double>(sum)), Precision::bits_64
    );
    if (root.significand == 0 || root.negative || root.exponent < 0)
        return 0;
    if (root.exponent > 63)
        return 0xffffffffu;
    return static_cast<uint32_t>(root.significand >> (63 - root.exponent));
}

int32_t planar_root(int32_t dx, int32_t dz) noexcept {
    const int64_t sum = static_cast<int64_t>(dx) * dx + static_cast<int64_t>(dz) * dz;
    return static_cast<int32_t>(truncated_root(sum));
}

int32_t scaled_leash(uint16_t leash) noexcept {
    const int32_t product = static_cast<int32_t>(leash) * 9;
    const int64_t wide = static_cast<int64_t>(product) * leash_scale_magic;
    const int32_t high = static_cast<int32_t>(wide >> 32);
    const int32_t shifted = high >> 2;
    return shifted + static_cast<int32_t>(static_cast<uint32_t>(shifted) >> 31);
}

int32_t leash_third(uint16_t leash) noexcept {
    const int64_t wide = static_cast<int64_t>(leash) * leash_third_magic;
    const int32_t high = static_cast<int32_t>(wide >> 32);
    return high + static_cast<int32_t>(static_cast<uint32_t>(high) >> 31);
}

bool zero_or_nan(float value) noexcept {
    return !(value > 0.f) && !(value < 0.f);
}

bool strictly_not_zero(float value) noexcept {
    return (value > 0.f) || (value < 0.f);
}

bool select_is_both(uint32_t unit_flags) noexcept {
    return (unit_flags & OA_KINGDOMS_UNIT_WEAPON_SELECT) == OA_KINGDOMS_UNIT_WEAPON_SELECT;
}

void set_marks(KingdomsOrder& order, int32_t x, int32_t z) noexcept {
    order.mark_x = high_word(static_cast<uint32_t>(x));
    order.mark_z = high_word(static_cast<uint32_t>(z));
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::abort();
}

KingdomsOrder& take_slot(OrderEnv& env) noexcept {
    return order_store_take(env.orders);
}

KingdomsOrder& make_order(OrderEnv& env, const OrderSpec& spec) noexcept {
    KingdomsOrder& made = take_slot(env);
    require(env.hooks.construct_order, "construct_order")(env.hooks.context, made, spec);
    return made;
}

void queue_new(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& made) noexcept {
    require(env.hooks.queue_order, "queue_order")(env.hooks.context, unit, made);
}

void reject_new(OrderEnv& env, KingdomsOrder& made) noexcept {
    require(env.hooks.destroy_order, "destroy_order")(env.hooks.context, made);
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr)
        list_full("order");
    const uint32_t slot = static_cast<uint32_t>(&made - store->orders);
    if (slot == 0 || slot >= store->capacity || store->in_use[slot] == 0)
        missing("order slot");
    store->in_use[slot] = 0;
}

void sleep_for(OrderEnv& env, KingdomsOrder& order, int32_t ticks) noexcept {
    require(env.hooks.sleep_order, "sleep_order")(env.hooks.context, order, ticks);
}

void replace_bound(OrderEnv& env, KingdomsOrder& order, int32_t value) noexcept {
    require(env.hooks.replace_bound, "replace_bound")(env.hooks.context, order, value);
}

void aim_at(OrderEnv& env, KingdomsOrder& order, int32_t bound) noexcept {
    // The packed order can begin between word boundaries.
    const int32_t position[]{order.pos_x, order.pos_y, order.pos_z};
    require(env.hooks.aim_order, "aim_order")(env.hooks.context, order, position, bound);
}

uint8_t named(OrderEnv& env, const char* name) noexcept {
    return require(env.hooks.named_kind, "named_kind")(env.hooks.context, name);
}

uint8_t piece(OrderEnv& env, KingdomsUnit& unit) noexcept {
    return require(env.hooks.piece_query, "piece_query")(env.hooks.context, unit);
}

void clear_target(OrderEnv& env, KingdomsUnit& unit, uint32_t slot) noexcept {
    require(env.hooks.clear_weapon_target, "clear_weapon_target")(env.hooks.context, unit, slot);
}

void clear_busy(OrderEnv& env, KingdomsUnit& unit, uint8_t which) noexcept {
    require(env.hooks.clear_weapon_busy, "clear_weapon_busy")(env.hooks.context, unit, which);
}

void send_activity(OrderEnv& env, KingdomsUnit& unit, uint8_t bits, uint32_t mode) noexcept {
    require(env.hooks.send_activity, "send_activity")(env.hooks.context, unit, bits, mode);
}

uint8_t choose(
    OrderEnv& env,
    uint32_t code,
    KingdomsUnit& unit,
    KingdomsUnit* other,
    const int32_t* position,
    uint32_t last
) noexcept {
    return require(env.hooks.choose_script, "choose_script")(
        env.hooks.context, code, unit, other, position, last
    );
}

void issue(OrderEnv& env, const IssuedOrder& call) noexcept {
    require(env.hooks.issue_order, "issue_order")(env.hooks.context, call);
}

NearbyUnitList gather(OrderEnv& env) noexcept {
    if (env.gathered == nullptr || env.gathered_capacity < 1)
        missing("gathered");
    return NearbyUnitList{env.gathered, 0, env.gathered_capacity};
}

KingdomsUnit* unit_of(OrderEnv& env, uint32_t ref) noexcept {
    if (ref == 0)
        return nullptr;
    auto* unit = require(env.hooks.unit_at, "unit_at")(env.hooks.context, ref);
    if (unit == nullptr)
        missing("unit_at");
    return unit;
}

KingdomsOrder* order_of(OrderEnv& env, uint32_t ref) noexcept {
    if (ref == 0)
        return nullptr;
    auto* order = require(env.hooks.order_at, "order_at")(env.hooks.context, ref);
    if (order == nullptr)
        missing("order_at");
    return order;
}

const KingdomsUnitDef& def_of(OrderEnv& env, const KingdomsUnit& unit) noexcept {
    const KingdomsUnitDef* definition =
        require(env.hooks.unit_definition, "unit_definition")(env.hooks.context, unit);
    if (definition == nullptr)
        missing("unit_definition");
    return *definition;
}

KingdomsPlayer& seat_of(OrderEnv& env, uint32_t seat) noexcept {
    if (seat == 0)
        missing("player_of");
    KingdomsPlayer* player = require(env.hooks.player_of, "player_of")(env.hooks.context, seat);
    if (player == nullptr)
        missing("player_of");
    return *player;
}

uint8_t seat_index(const KingdomsPlayer& seat) noexcept {
    if (seat.index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("seat index");
    return seat.index;
}

bool category_hit(OrderEnv& env, uint32_t stored, uint16_t type) noexcept {
    return category_contains(
        require(env.hooks.category_table, "category_table")(env.hooks.context, stored), type
    );
}

} // namespace

bool category_contains(CategoryTable table, uint16_t type) noexcept {
    if (table.words == nullptr)
        missing("category_table");
    const uint32_t index = static_cast<uint32_t>(type) >> 5;
    if (index >= table.count)
        missing("category_table");
    return (table.words[index] & (1u << (type & 31u))) != 0;
}

namespace {
uint32_t weapon_of(const KingdomsUnitDef& definition, uint32_t slot) noexcept {
    if (slot == 0)
        return definition.weapon_1;
    if (slot == 1)
        return definition.weapon_2;
    if (slot == 2)
        return definition.weapon_3;
    missing("weapon");
}

} // namespace

uint32_t bad_target_table(const KingdomsUnitDef& definition, uint32_t slot) noexcept {
    if (slot == 0)
        return definition.bad_target_primary;
    if (slot == 1)
        return definition.bad_target_secondary;
    if (slot == 2)
        return definition.bad_target_special;
    missing("weapon");
}

namespace {
void clear_three(OrderEnv& env, KingdomsUnit& unit) noexcept {
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(weapon_slots); ++slot)
        clear_target(env, unit, slot);
}

void clear_attached(OrderEnv& env, KingdomsUnit& unit) noexcept {
    for (uint32_t slot = 0; slot < static_cast<uint32_t>(weapon_slots); ++slot) {
        if ((unit.weapons[slot].flags & OA_KINGDOMS_SLOT_ATTACHED) != 0)
            clear_target(env, unit, slot);
    }
}

int32_t within(OrderEnv& env, KingdomsUnit& unit, int32_t mode, int32_t limit) noexcept {
    return require(env.hooks.within_span, "within_span")(env.hooks.context, unit, mode, limit);
}

const int32_t*
point_of(OrderEnv& env, int32_t* out, KingdomsUnit& unit, int32_t flag, int32_t mode) noexcept {
    const int32_t* point =
        require(env.hooks.span_point, "span_point")(env.hooks.context, out, unit, flag, mode);
    if (point == nullptr)
        missing("span_point");
    return point;
}

int32_t hand_off(KingdomsOrder& order) noexcept {
    order.state = 1;
    return 4;
}

struct OpenResult {
    bool done{};
    int32_t code{};
};

int32_t
queue_formation(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, int32_t limit) noexcept {
    OrderSpec spec{};
    spec.kind = named(env, "Move_Ground_Formation");
    spec.extra = order.extra;
    spec.limit = limit;
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind != 0) {
        queue_new(env, unit, made);
        return 0;
    }
    reject_new(env, made);
    return 7;
}

OpenResult open_ground_span(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order) noexcept {
    if (within(env, unit, 1, 3) != 0) {
        int32_t out[3] = {};
        const int32_t* point = point_of(env, out, unit, 0, 1);
        const uint32_t span_sum =
            high_sum(order.pos_x - point[0], order.pos_y - point[1], order.pos_z - point[2]);
        const uint32_t unit_sum =
            high_sum(order.pos_x - unit.pos_x, order.pos_y - unit.pos_y, order.pos_z - unit.pos_z);
        if (static_cast<int32_t>(span_sum) > static_cast<int32_t>(unit_sum)) {
            if ((order.marks & repeat_mark) != 0 && draw(env, 4) == 0) {
                require(env.hooks.detach_unit, "detach_unit")(env.hooks.context, unit);
                require(env.hooks.drop_pieces, "drop_pieces")(env.hooks.context, unit, 0);
                return {true, 2};
            }
            order.marks |= repeat_mark;
        }
        return {true, queue_formation(env, unit, order, -2)};
    }
    if (within(env, unit, 0, 4) != 0)
        return {true, queue_formation(env, unit, order, 4)};
    if ((order.marks & repeat_mark) != 0 && draw(env, 10) == 0)
        order.marks &= ~repeat_mark;
    return {false, 0};
}

void engage_slot(OrderEnv& env, KingdomsUnit& unit, KingdomsUnit& target, uint32_t slot) noexcept {
    require(env.hooks.engage, "engage")(env.hooks.context, unit, target, slot);
}

bool weapon_kept(OrderEnv& env, KingdomsUnit&, KingdomsUnit& credit, uint32_t weapon) noexcept {
    auto method = require(env.hooks.weapon_method, "weapon_method");
    const KingdomsUnitDef& credit_def = def_of(env, credit);
    if (method(env.hooks.context, weapon, method_stone) != 0 &&
        (credit_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0)
        return false;
    if (method(env.hooks.context, weapon, method_freeze) != 0 &&
        (credit_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0)
        return false;
    if (method(env.hooks.context, weapon, method_reach) != 0 &&
        (credit.flags & occupy_mask) != occupy_ground)
        return false;
    const uint32_t limits =
        require(env.hooks.weapon_limit_bits, "weapon_limit_bits")(env.hooks.context, weapon);
    const uint32_t occupy = credit.flags & occupy_mask;
    if ((limits & limit_needs_water) != 0 && occupy != occupy_water)
        return false;
    if ((limits & limit_rejects_water) != 0 && occupy == occupy_water)
        return false;
    return require(env.hooks.weapon_accepts, "weapon_accepts")(env.hooks.context, weapon, credit) !=
           0;
}

int32_t queue_credit(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    KingdomsUnit& candidate
) noexcept {
    if (order.extra > 0 && (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_order_one) {
        const int32_t root = planar_root(
            signed_high_word(candidate.pos_x) - signed_high_word(order.pos_x),
            signed_high_word(candidate.pos_z) - signed_high_word(order.pos_z)
        );
        if (root >= static_cast<int32_t>(definition.maneuver_leash))
            return hand_off(order);
    }
    const uint8_t kind = choose(env, 3, unit, &candidate, nullptr, 0);
    if (kind == 0)
        return hand_off(order);
    replace_bound(env, order, 0);
    OrderSpec spec{};
    spec.kind = kind;
    spec.target = &candidate;
    spec.extra = 1;
    spec.limit = static_cast<int32_t>(definition.maneuver_leash);
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind == 0) {
        reject_new(env, made);
        return hand_off(order);
    }
    if (order.extra < 0) {
        set_marks(made, unit.pos_x, unit.pos_z);
        queue_new(env, unit, made);
        set_marks(order, unit.pos_x, unit.pos_z);
        order.state = 3;
        return 4;
    }
    set_marks(made, order.pos_x, order.pos_z);
    queue_new(env, unit, made);
    order.state = 0;
    return 4;
}

bool credit_accepted(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsUnit& credit
) noexcept {
    if ((credit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (credit.flags & order_held_bit) != 0)
        return false;
    if (!zero_or_nan(credit.build_remaining))
        return false;
    KingdomsPlayer& own = seat_of(env, unit.seat);
    KingdomsPlayer& other = seat_of(env, credit.seat);
    if (seat_counts_ally(own, seat_index(other)))
        return false;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) == 0)
        return false;
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & order_held_bit) != 0)
        return false;
    if ((unit.flags & selectable_bit) == 0 || !zero_or_nan(unit.build_remaining))
        return false;
    if (unit.occupy_follow != 0)
        return false;
    if (unit.carrier != 0) {
        KingdomsUnit* carrier = unit_of(env, unit.carrier);
        if ((carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) == 0)
            return false;
    }
    if (category_hit(env, definition.no_target, credit.type_index))
        return false;
    const uint32_t slot = piece(env, unit);
    if (category_hit(env, bad_target_table(definition, slot), credit.type_index))
        return false;
    const int32_t reached = require(env.hooks.reach_slot, "reach_slot")(
        env.hooks.context, unit, credit, piece(env, unit)
    );
    if (reached != 0) {
        const uint32_t armed = weapon_of(definition, piece(env, unit));
        if (armed == 0)
            return false;
        return weapon_kept(env, unit, credit, armed);
    }
    int32_t reach = scaled_leash(definition.maneuver_leash);
    uint32_t weapon = weapon_of(definition, piece(env, unit));
    if (weapon == 0)
        missing("weapon");
    if (require(env.hooks.weapon_method, "weapon_method")(
            env.hooks.context, weapon, method_reach
        ) == 0) {
        weapon = weapon_of(definition, piece(env, unit));
        if (weapon == 0)
            missing("weapon");
        reach += require(env.hooks.weapon_reach_addend, "weapon_reach_addend")(
            env.hooks.context, weapon
        );
    }
    const int32_t distance = sim_order_axis_reach(
        signed_high_word(credit.pos_x) - signed_high_word(unit.pos_x),
        signed_high_word(credit.pos_z) - signed_high_word(unit.pos_z)
    );
    if (distance >= reach)
        return false;
    const uint32_t checked = weapon_of(definition, piece(env, unit));
    if (checked == 0)
        return false;
    return weapon_kept(env, unit, credit, checked);
}

void sleep_park(OrderEnv& env, KingdomsOrder& order) noexcept {
    order.pieces = pieces_span;
    sleep_for(env, order, static_cast<int32_t>(draw(env, 10)) + 5);
}

using oa::data::match_rules::PatrolWork;

/// The share of the pool, in percent, below which mana counts as low without
/// orders.patrol-reclaim-thresholds.
constexpr int32_t low_mana_percent = 20;

/// What a patrolling builder looks for: repairs and work to help with, unless
/// orders.con-patrol-guard-options asks for features to clear.
PatrolWork patrol_work_of(const OrderEnv& env, const KingdomsUnit& unit) noexcept {
    const auto& options = env.rules.rules().orders.con_patrol_guard_options;
    if (!options.enabled)
        return PatrolWork::assist_only;
    constexpr uint32_t move_order_shift = 16;
    return patrol_work(options, (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) >> move_order_shift);
}

/// Whether a seat's mana is below the share of its pool that counts as low.
bool mana_low(OrderEnv& env, const KingdomsPlayer& seat) noexcept {
    const auto* pool = require(env.hooks.pool_of, "pool_of")(env.hooks.context, seat);
    if (pool == nullptr)
        return false;
    const auto& rule = env.rules.rules().orders.patrol_reclaim_thresholds;
    const int32_t percent = rule.enabled ? rule.mana_percent : low_mana_percent;
    return static_cast<double>(pool->level) * 100.0 <
           static_cast<double>(pool->cap) * static_cast<double>(percent);
}

/// Sends a patrolling builder to clear the nearest feature in its sight.
///
/// @return true when it has an order to clear one
bool clear_in_sight(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder& order
) noexcept {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) == 0)
        return false;
    const int32_t radius = static_cast<int32_t>(definition.sight_distance) << 16;
    int32_t position[3]{};
    if (require(env.hooks.find_feature, "find_feature")(
            env.hooks.context, unit, radius, position
        ) == 0)
        return false;
    constexpr uint32_t clear_command = 12;
    const uint8_t kind = choose(env, clear_command, unit, nullptr, position, 0);
    if (kind == 0)
        return false;
    OrderSpec spec{};
    spec.kind = kind;
    spec.position = position;
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind == 0) {
        reject_new(env, made);
        return false;
    }
    set_marks(made, unit.pos_x, unit.pos_z);
    queue_new(env, unit, made);
    order.pieces = 0;
    order.state = 1;
    return true;
}

/// Sends a patrolling builder to repair or help one unit in its sight.
///
/// @return the order's result, or nothing when no such unit is in sight
std::optional<int32_t> help_in_sight(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder& order
) noexcept {
    KingdomsPlayer& seat = seat_of(env, unit.seat);
    NearbyUnitList walked = gather(env);
    const int32_t radius = static_cast<int32_t>(definition.sight_distance) << 16;
    const int32_t position[]{unit.pos_x, unit.pos_y, unit.pos_z};
    require(env.hooks.visit_area, "visit_area")(
        env.hooks.context, AreaKind::park, seat, unit, radius, position, walked
    );
    if (walked.count <= 0)
        return std::nullopt;
    const uint32_t index = draw(env, static_cast<uint32_t>(walked.count));
    if (walked.units == nullptr || index >= static_cast<uint32_t>(walked.count))
        missing("gathered");
    KingdomsUnit* picked = walked.units[index];
    if (picked == nullptr)
        missing("gathered");
    if (seat.occupied != 0 && seat.status == 2) {
        const bool keep = (picked->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                          (picked->flags & order_held_bit) == 0 &&
                          zero_or_nan(picked->build_remaining) &&
                          (picked->flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
        if (!keep)
            picked = &unit;
    }
    KingdomsPlayer& picked_seat = seat_of(env, picked->seat);
    if (!seat_counts_ally(seat, seat_index(picked_seat)))
        return std::nullopt;
    const uint8_t kind = choose(env, 8, unit, picked, nullptr, 0);
    if (kind == 0)
        return std::nullopt;
    OrderSpec spec{};
    spec.kind = kind;
    spec.target = picked;
    spec.limit = static_cast<int32_t>(definition.sight_distance);
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind == 0) {
        reject_new(env, made);
        return 8;
    }
    set_marks(made, unit.pos_x, unit.pos_z);
    queue_new(env, unit, made);
    order.pieces = 0;
    order.state = 1;
    return 3;
}

} // namespace

static_assert(sizeof(KingdomsUnit) == 0x138);
static_assert(sizeof(KingdomsOrder) == order_bytes);

int32_t sim_try_vtol_land_if_can(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder&, uint32_t
) noexcept {
    clear_three(env, unit);
    if ((unit.flags & occupy_mask) != occupy_water ||
        (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
        return 5;
    OrderSpec spec{};
    spec.kind = named(env, "VTOL_LANDIFCAN");
    const int32_t position[]{unit.pos_x, unit.pos_y, unit.pos_z};
    spec.position = position;
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind != 0)
        queue_new(env, unit, made);
    else
        reject_new(env, made);
    return 5;
}

int32_t sim_order_be_carried(OrderEnv&, KingdomsUnit& unit, KingdomsOrder&, uint32_t) noexcept {
    unit.flags = (unit.flags & ~carried_hold_bit) | selectable_bit;
    return 5;
}

int32_t sim_order_make_selectable(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t
) noexcept {
    if (order.extra == 0) {
        if (order.state == 0) {
            sleep_for(env, order, order.count);
            return 1;
        }
        if (order.state == 1)
            return 5;
        return 7;
    }
    NearbyUnitList listed = gather(env);
    const WorldPoint point{unit.pos_x, unit.pos_y, unit.pos_z};
    sim_insert_sorted(
        static_cast<int32_t>(unit.seat_byte), point, order.extra, 0, listed, env.seats
    );
    if (listed.count > 0)
        return 5;
    if (order.count <= 0)
        return 5;
    const int32_t drawn = static_cast<int32_t>(draw(env, 7)) + 7;
    order.count -= drawn;
    sleep_for(env, order, drawn);
    return 2;
}

int32_t sim_order_wait_for_attack(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t
) noexcept {
    if (order.state == 0) {
        if ((definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) == 0)
            return 7;
        sleep_for(
            env, order, static_cast<int32_t>(draw(env, static_cast<uint32_t>(sleep_attack))) + 1
        );
        return 1;
    }
    if (order.state != 1)
        return 7;
    if (env.units_begin == nullptr || env.units_end == nullptr)
        missing("units");
    KingdomsUnit* winner = nullptr;
    int32_t best = best_score;
    for (KingdomsUnit* cursor = env.units_begin + 1; cursor <= env.units_end; ++cursor) {
        if ((cursor->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (cursor->flags & order_held_bit) != 0)
            continue;
        if (static_cast<int32_t>(cursor->type_index) != order.count || cursor->seat == unit.seat)
            continue;
        if (choose(env, 3, unit, cursor, nullptr, 0) == 0)
            continue;
        const int32_t dx = cursor->pos_x - unit.pos_x;
        const int32_t dz = cursor->pos_z - unit.pos_z;
        const uint32_t sum = square_high(dz) + square_high(dx);
        const int32_t half = static_cast<int32_t>(sum) / 2;
        const uint32_t roll = draw(env, static_cast<uint32_t>(half));
        const int32_t score = static_cast<int32_t>(sum - roll);
        if (score <= best) {
            winner = cursor;
            best = score;
        }
    }
    if (winner == nullptr)
        return 5;
    const uint8_t kind = choose(env, 3, unit, winner, nullptr, 0);
    if (kind == 0)
        return 5;
    OrderSpec spec{};
    spec.kind = kind;
    spec.target = winner;
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind != 0) {
        queue_new(env, unit, made);
        return 0;
    }
    reject_new(env, made);
    return 5;
}

int32_t sim_order_wait(OrderEnv&, KingdomsUnit&, KingdomsOrder& order, uint32_t) noexcept {
    if (order.target == 0)
        return 5;
    if (order.state == 0) {
        order.pieces = pieces_wait;
        return 1;
    }
    if (order.state == 1)
        return 5;
    return 7;
}

namespace {

/// Returns the steps a unit's definition counts before it goes off.
uint32_t countdown_steps(const KingdomsUnitDef& definition) noexcept {
    return (definition.capability_flags >> 21) & 7u;
}

} // namespace

int32_t
self_destruct_remaining(const KingdomsUnitDef& definition, const KingdomsOrder& order) noexcept {
    if (order.count != 0 || (definition.capability_flags & OA_KINGDOMS_CAP_SELF_DESTRUCT) == 0)
        return 0;
    const auto steps = static_cast<uint32_t>(order.extra);
    if ((steps & countdown_tag) == 0)
        return static_cast<int32_t>(countdown_steps(definition));
    return static_cast<int32_t>((steps & countdown_low) + 1);
}

int32_t sim_order_build_weapon_and_self_destruct(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if ((static_cast<uint32_t>(order.extra) & countdown_tag) == 0) {
        order.extra = static_cast<int32_t>(countdown_steps(definition) | countdown_tag);
    }
    const bool countdown =
        order.count == 0 && (definition.capability_flags & OA_KINGDOMS_CAP_SELF_DESTRUCT) != 0;
    if (!countdown || (command & command_bit1) == 0) {
        if (countdown) {
            const int32_t low = order.extra & static_cast<int32_t>(countdown_low);
            if (low == 0) {
                order.count = 1;
                sleep_for(env, order, static_cast<int32_t>(draw(env, 0xf)));
                order.pieces |= 2u;
                return 1;
            }
            order.extra = (low - 1) | static_cast<int32_t>(countdown_tag);
            if (low > 0) {
                sleep_for(env, order, sleep_short);
                order.pieces |= 2u;
                return 1;
            }
        }
        require(env.hooks.weapon_hit, "weapon_hit")(
            env.hooks.context, unit, unit, damage_self, 5, 0
        );
    }
    return 5;
}

void sim_refresh_building_weapons(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition
) noexcept {
    constexpr uint32_t first_change = 1u << 21;
    constexpr uint32_t changes = 0xe00000u;
    const auto restart = [&](uint8_t slot) {
        clear_busy(env, unit, slot);
        require(env.hooks.set_weapon_busy, "set_weapon_busy")(env.hooks.context, unit, slot);
    };
    if (unit.dirty_bits & changes) {
        if (draw(env, 3) == 0) {
            for (uint8_t slot = 0; slot < weapon_slots; ++slot) {
                if (unit.dirty_bits & (first_change << slot))
                    restart(slot);
            }
        }
        unit.dirty_bits &= ~changes;
    }
    const auto& hooks = env.hooks;
    for (uint8_t slot = 0; slot < weapon_slots; ++slot) {
        if (!unit.weapons[slot].weapon || !slot_selected(unit, definition, slot))
            continue;
        auto* target = require(hooks.current_target, "current_target")(hooks.context, unit, slot);
        if (target &&
            !require(hooks.reach_other, "reach_other")(hooks.context, unit, *target, slot) &&
            require(hooks.reach_slot, "reach_slot")(hooks.context, unit, *target, slot))
            continue;
        restart(slot);
    }
}

int32_t sim_order_guard_no_move(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order) noexcept {
    if (!(unit.flags & OA_KINGDOMS_UNIT_STRUCTURE))
        return 8;
    int32_t ticks = 150;
    if (unit.flags & OA_KINGDOMS_UNIT_ARMED) {
        require(env.hooks.refresh_weapon_slots, "refresh_weapon_slots")(env.hooks.context, unit);
        ticks = static_cast<int32_t>(draw(env, 15)) + 7;
    }
    sleep_for(env, order, ticks);
    order.state = 0;
    return 2;
}

int32_t sim_order_stop(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    KingdomsUnit* target = unit_of(env, order.target);
    if (target == nullptr || (command & command_stop) != 0 ||
        (target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (target->flags & order_held_bit) != 0)
        return 5;
    if (order.state == 0) {
        if ((unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) == 0)
            return 7;
        const uint32_t first = piece(env, unit);
        if (require(env.hooks.reach_other, "reach_other")(
                env.hooks.context, unit, *target, first
            ) != 0) {
            order.state = 2;
            return 4;
        }
        target = unit_of(env, order.target);
        const uint32_t second = piece(env, unit);
        if (require(env.hooks.reach_slot, "reach_slot")(env.hooks.context, unit, *target, second) !=
            0)
            return 1;
        order.state = 2;
        return 4;
    }
    if (order.state == 1) {
        clear_busy(env, unit, 3);
        target = unit_of(env, order.target);
        engage_slot(env, unit, *target, piece(env, unit));
        const bool fan = (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0 ||
                         select_is_both(unit.flags);
        if (fan) {
            for (uint32_t slot = 0; slot < static_cast<uint32_t>(weapon_slots); ++slot) {
                if (piece(env, unit) != slot && unit.weapons[slot].weapon != 0)
                    engage_slot(env, unit, *target, slot);
            }
        }
        order.pieces = pieces_stop;
        return 1;
    }
    if (order.state == 2) {
        if ((command & command_bit6) != 0) {
            sleep_for(env, order, 1);
            return 0;
        }
        if (order.next != 0)
            return 9;
        require(env.hooks.refresh_weapon_slots, "refresh_weapon_slots")(env.hooks.context, unit);
        order.state = 0;
        sleep_for(env, order, static_cast<int32_t>(draw(env, 0xf)) + 7);
        return 4;
    }
    return 7;
}

int32_t sim_order_self_destruct_fg(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t
) noexcept {
    if (order.count < 1) {
        send_activity(env, unit, static_cast<uint8_t>(activity_destruct), 0);
        return 5;
    }
    order.state = 0;
    if (order.count > destruct_cap)
        order.count = destruct_cap;
    clear_busy(env, unit, 3);
    clear_three(env, unit);
    replace_bound(env, order, 0);
    const int32_t first = order.count < destruct_step ? order.count : destruct_step;
    sleep_for(env, order, first);
    const int32_t second = order.count < destruct_step ? order.count : destruct_step;
    order.count -= second;
    send_activity(env, unit, static_cast<uint8_t>(activity_destruct), 1);
    return 1;
}

int32_t sim_order_paralyze(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if (strictly_not_zero(unit.build_remaining)) {
        if (order.state == 0) {
            clear_busy(env, unit, 3);
            sleep_for(env, order, sleep_paralyze);
            order.pieces |= piece_paralyze;
            return 1;
        }
        if (order.state == 1) {
            sleep_for(env, order, sleep_short);
            order.pieces |= piece_paralyze;
            return 1;
        }
        if (order.state != 2)
            return 7;
        if ((command & command_bit28) != 0) {
            sleep_for(env, order, sleep_short);
        } else if ((command & command_bit0) != 0) {
            sleep_for(env, order, 1);
            require(env.hooks.scale_build, "scale_build")(env.hooks.context, unit, 1);
        }
        order.pieces |= piece_paralyze;
        return 2;
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & order_held_bit) != 0 ||
        unit.motion == 0)
        return 5;
    KingdomsUnit* target = unit_of(env, order.target);
    if (target == nullptr || (target->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
        (target->flags & order_held_bit) != 0 || (target->flags & OA_KINGDOMS_UNIT_STRUCTURE) == 0)
        return 5;
    const uint8_t move_kind = named(env, "QMove");
    const uint8_t patrol_kind = named(env, "QPatrol");
    bool issued = false;
    for (KingdomsOrder* node = order_of(env, target->node_list); node != nullptr;
         node = order_of(env, node->next)) {
        int32_t remembered = 0;
        uint8_t kind = 0;
        const int32_t position[]{node->pos_x, node->pos_y, node->pos_z};
        if (node->kind == move_kind) {
            kind = choose(env, 2, unit, nullptr, position, 0);
            if (node->extra == -1)
                remembered = -1;
        } else if (node->kind == patrol_kind) {
            kind = choose(env, 9, unit, nullptr, position, 0);
        }
        if (kind != 0) {
            issue(env, IssuedOrder{kind, 1, &unit, nullptr, position, 0, remembered});
            issued = true;
        }
    }
    if ((target->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (target->flags & order_held_bit) == 0) {
        KingdomsPlayer& seat = seat_of(env, unit.seat);
        if (seat.occupied != 0 && seat.status == 1) {
            require(env.hooks.assign_squad, "assign_squad")(
                env.hooks.context, unit, static_cast<int32_t>(target->squad_index)
            );
        }
    }
    if (!issued) {
        const uint32_t first = draw(env, 6);
        const uint32_t second = draw(env, 3);
        const uint32_t fly = (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0 ? 6u : 3u;
        const uint32_t scaled = (first + second + fly) << 4;
        const uint8_t park_kind = named(env, "PARK");
        issue(
            env, IssuedOrder{park_kind, 1, &unit, target, nullptr, static_cast<int32_t>(scaled), 1}
        );
    }
    return 5;
}

int32_t
sim_order_get_built(OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t) noexcept {
    if (unit.carrier == 0)
        return 5;
    if (order.state == 0) {
        clear_busy(env, unit, 3);
        return 1;
    }
    if (order.state == 1) {
        sleep_for(env, order, 10);
        return 2;
    }
    return 7;
}

int32_t sim_order_attack_no_move(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder&, uint32_t
) noexcept {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_ON_OFF) != 0)
        send_activity(env, unit, static_cast<uint8_t>(activity_bit), 1);
    return 5;
}

int32_t sim_order_activate(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder&, uint32_t
) noexcept {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_ON_OFF) != 0)
        send_activity(env, unit, static_cast<uint8_t>(activity_bit), 0);
    return 5;
}

int32_t sim_order_deactivate(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder&, uint32_t
) noexcept {
    if (definition.cloak_cost > 0.f && (unit.flags & OA_KINGDOMS_UNIT_CLOAKED) == 0) {
        unit.flags |= OA_KINGDOMS_UNIT_CLOAKED;
        require(env.hooks.start_script, "start_script")(
            env.hooks.context, unit.script, "StartCloaking"
        );
    }
    return 5;
}

int32_t sim_order_cloak_on(
    OrderEnv& env, KingdomsUnit& unit, const KingdomsUnitDef& definition, KingdomsOrder&, uint32_t
) noexcept {
    if (definition.cloak_cost > 0.f && (unit.flags & OA_KINGDOMS_UNIT_CLOAKED) != 0) {
        unit.flags &= ~OA_KINGDOMS_UNIT_CLOAKED;
        require(env.hooks.start_script, "start_script")(
            env.hooks.context, unit.script, "StopCloaking"
        );
    }
    return 5;
}

int32_t
sim_order_cloak_off(OrderEnv&, KingdomsUnit& unit, KingdomsOrder& order, uint32_t) noexcept {
    const uint32_t bits = (static_cast<uint32_t>(order.count) & 3u) << 16;
    unit.flags = (unit.flags & ~OA_KINGDOMS_UNIT_MOVE_ORDER) | bits;
    return 5;
}

int32_t sim_order_standing_move_order(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t
) noexcept {
    const uint32_t bits = (static_cast<uint32_t>(order.count) & 3u) << 18;
    unit.flags = (unit.flags & ~OA_KINGDOMS_UNIT_FIRE_ORDER) | bits;
    if (order.count == 0 || order.count == 1)
        clear_attached(env, unit);
    return 5;
}

int32_t sim_order_standing_fire_order(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t
) noexcept {
    require(env.hooks.rewrite_fire_order, "rewrite_fire_order")(
        env.hooks.context, unit, order.count
    );
    const uint32_t fire = unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER;
    if (fire == 0 || fire == fire_order_hold)
        clear_attached(env, unit);
    return 5;
}

int32_t sim_order_attack_kamikaze(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t
) noexcept {
    KingdomsUnit* target = unit_of(env, order.target);
    const uint8_t kind = choose(env, 3, unit, target, nullptr, 0);
    require(env.hooks.apply_kind, "apply_kind")(env.hooks.context, order, kind);
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) == 0 || select_is_both(unit.flags))
        order.count = 2;
    else
        order.count = piece(env, unit);
    return 2;
}

int32_t sim_order_standby_wander_and_move_ground_formation(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t
) noexcept {
    if (unit.carrier != 0)
        return 7;
    if (order.limit > 0) {
        if (within(env, unit, 0, order.limit) == 0)
            return 5;
    } else if (within(env, unit, 1, wrap_neg(order.limit)) == 0) {
        return 5;
    }
    if (order.state > 3)
        return 7;
    if (order.state == 0) {
        if (order.limit > 0)
            replace_bound(env, order, 0);
        return 1;
    }
    if (order.state == 1) {
        int32_t out[3] = {};
        const int32_t mode = order.limit <= 0 ? 1 : 0;
        const int32_t flag = static_cast<int32_t>((order.marks >> 26) & 1u);
        const int32_t* point = point_of(env, out, unit, flag, mode);
        order.pos_x = point[0];
        order.pos_y = point[1];
        order.pos_z = point[2];
        if (order.limit < 0)
            aim_at(env, order, 4);
        return 1;
    }
    if (order.state == 2) {
        sleep_for(env, order, static_cast<int32_t>(draw(env, 5)) + 5);
        return 1;
    }
    if (order.extra == 0 || (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0)
        return hand_off(order);
    KingdomsUnit* candidate =
        require(env.hooks.find_subject, "find_subject")(env.hooks.context, unit);
    if (candidate == nullptr)
        return hand_off(order);
    if (order.extra > 0 && (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_order_one) {
        const int32_t root = planar_root(
            signed_high_word(candidate->pos_x) - signed_high_word(order.pos_x),
            signed_high_word(candidate->pos_z) - signed_high_word(order.pos_z)
        );
        if (root >= static_cast<int32_t>(definition.maneuver_leash))
            return hand_off(order);
    }
    const uint8_t kind = choose(env, 3, unit, candidate, nullptr, 0);
    if (kind == 0)
        return hand_off(order);
    replace_bound(env, order, 0);
    OrderSpec spec{};
    spec.kind = kind;
    spec.target = candidate;
    spec.extra = 1;
    spec.limit = static_cast<int32_t>(definition.maneuver_leash);
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind == 0) {
        reject_new(env, made);
        return hand_off(order);
    }
    set_marks(made, order.pos_x, order.pos_z);
    queue_new(env, unit, made);
    order.state = 0;
    return 4;
}

int32_t sim_order_move_ground_formation_standby(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    const OpenResult opened = open_ground_span(env, unit, order);
    if (opened.done)
        return opened.code;
    if (order.state == 0) {
        if (unit.carrier != 0)
            return 7;
        aim_at(env, order, order.count + 4);
        return 1;
    }
    if (order.state == 1) {
        order.pieces = pieces_span;
        sleep_for(env, order, static_cast<int32_t>(draw(env, 5)) + 5);
        return 1;
    }
    if (order.state == 2) {
        if ((command & command_bit8) != 0)
            return 5;
        if ((command & command_formation) != 0) {
            order.count += static_cast<int32_t>(unit.footprint_x) << 5;
            return 0;
        }
        if (order.extra >= 0 &&
            (order.extra == 0 || (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0))
            return hand_off(order);
        KingdomsUnit* found =
            require(env.hooks.find_subject, "find_subject")(env.hooks.context, unit);
        KingdomsUnit* candidate = found;
        if (found == nullptr) {
            if (!unit.credit_unit)
                return hand_off(order);
            candidate =
                require(env.hooks.credit_at, "credit_at")(env.hooks.context, unit.credit_unit);
            if (candidate == nullptr || !credit_accepted(env, unit, definition, *candidate))
                return hand_off(order);
        }
        return queue_credit(env, unit, definition, order, *candidate);
    }
    if (order.state != 3)
        return 7;
    const int32_t unit_dx = signed_high_word(unit.pos_x) - signed_high_word(order.pos_x);
    const int32_t unit_dz = signed_high_word(unit.pos_z) - signed_high_word(order.pos_z);
    const int32_t mark_dx = static_cast<int32_t>(order.mark_x) - signed_high_word(order.pos_x);
    const int32_t mark_dz = static_cast<int32_t>(order.mark_z) - signed_high_word(order.pos_z);
    const int32_t mark_distance = planar_root(mark_dx, mark_dz);
    const int32_t second = planar_root(unit_dx, unit_dz);
    const int32_t threshold = mark_distance + leash_third(definition.maneuver_leash);
    if (second <= threshold) {
        order.state = 0;
        return 4;
    }
    const int32_t built[3] = {
        static_cast<int32_t>(order.mark_x) << 16,
        unit.pos_y,
        static_cast<int32_t>(order.mark_z) << 16,
    };
    const uint8_t kind = choose(env, 2, unit, nullptr, built, 0);
    if (kind == 0)
        return 7;
    OrderSpec spec{};
    spec.kind = kind;
    spec.position = built;
    spec.count = static_cast<int32_t>(definition.maneuver_leash >> 2);
    spec.extra = 1;
    KingdomsOrder& made = make_order(env, spec);
    if (made.kind == 0) {
        reject_new(env, made);
        return 7;
    }
    queue_new(env, unit, made);
    order.state = 0;
    return 4;
}

int32_t sim_order_move_ground(
    OrderEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept {
    if (unit.carrier == order.target)
        return 5;
    if (unit.carrier != 0 || order.target == 0)
        return 8;
    KingdomsUnit* target = unit_of(env, order.target);
    if (require(env.hooks.can_load, "can_load")(env.hooks.context, *target, unit) == 0)
        return 8;
    order.pos_x = target->pos_x;
    order.pos_y = target->pos_y;
    order.pos_z = target->pos_z;
    bool ground_pickup = false;
    bool matched = false;
    uint8_t ground = 0;
    uint8_t vtol = 0;
    for (KingdomsOrder* node = order_of(env, target->node_list); node != nullptr;
         node = order_of(env, node->next)) {
        ground = named(env, "Ground_Pickup");
        if (node->kind == ground) {
            ground_pickup = true;
            matched = true;
            break;
        }
        vtol = named(env, "VTOL_Pickup");
        if (node->kind == vtol) {
            ground_pickup = false;
            matched = true;
            break;
        }
    }
    if (!matched)
        return 8;
    if (order.state == 0) {
        if (ground_pickup) {
            const KingdomsUnitDef& target_def = def_of(env, *target);
            const int32_t bound = static_cast<int32_t>(target_def.transport_distance) - 0x10;
            aim_at(env, order, bound);
            order.pieces = pieces_aim;
        } else {
            replace_bound(env, order, 0);
        }
        order.pieces |= pieces_ready;
        sleep_for(env, order, sleep_short);
        return 1;
    }
    if (order.state == 1) {
        if ((command & command_bit7) != 0) {
            replace_bound(env, order, 0);
            order.count = 0;
            return 1;
        }
        if ((command & command_visit) != 0) {
            replace_bound(env, order, 0);
            order.pieces = pieces_ready;
            sleep_for(env, order, sleep_short);
            return 2;
        }
        order.state = 0;
        sleep_for(env, order, 5);
        return 4;
    }
    if (order.state == 2) {
        order.count += 1;
        if (order.count > 5)
            return 8;
        sleep_for(env, order, sleep_short);
        return 2;
    }
    return 7;
}

int32_t sim_order_park(
    OrderEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if (unit.motion == 0)
        return 7;
    const OpenResult opened = open_ground_span(env, unit, order);
    if (opened.done)
        return opened.code;
    if (order.state == 0) {
        require(env.hooks.prepare_park, "prepare_park")(env.hooks.context, unit, order);
        sleep_for(env, order, 1);
        return 1;
    }
    if (order.state == 1) {
        order.count = 0;
        return 1;
    }
    if (order.state == 2) {
        require(env.hooks.set_weapon_busy, "set_weapon_busy")(env.hooks.context, unit, 3);
        aim_at(env, order, order.count + 4);
        return 1;
    }
    if (order.state != 3)
        return 7;
    if ((command & command_visit) != 0) {
        order.state = 1;
        return 6;
    }
    if ((command & command_bit13) != 0) {
        order.count += static_cast<int32_t>(unit.footprint_x) << 5;
        order.state = 2;
        sleep_for(env, order, 1);
        return 4;
    }
    KingdomsUnit* subject =
        require(env.hooks.find_subject, "find_subject")(env.hooks.context, unit);
    if (subject != nullptr) {
        const int32_t position[]{unit.pos_x, unit.pos_y, unit.pos_z};
        const int32_t queued = require(env.hooks.queue_chosen, "queue_chosen")(
            env.hooks.context, unit, subject, 0, position, 1, 1
        );
        if (queued != 0) {
            order.pieces = 0;
            order.state = 1;
            return 3;
        }
    }
    const bool builder = (definition.capability_flags & OA_KINGDOMS_CAP_BUILDER) != 0 ||
                         (definition.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
    if (!builder) {
        sleep_park(env, order);
        return 2;
    }
    const PatrolWork work = patrol_work_of(env, unit);
    const KingdomsPlayer& seat = seat_of(env, unit.seat);
    const bool saving =
        env.rules.rules().orders.patrol_reclaim_thresholds.enabled && mana_low(env, seat);
    if (work != PatrolWork::reclaim_only && !saving) {
        if (const auto helped = help_in_sight(env, unit, definition, order))
            return *helped;
    }
    if (work != PatrolWork::assist_only && mana_low(env, seat) &&
        clear_in_sight(env, unit, definition, order))
        return 3;
    sleep_park(env, order);
    return 2;
}

} // namespace oa::kingdoms::sim::orders
