// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim one feature, reclaim inside a rectangle, stand by, wander, park,
// and guard a unit on the ground.
//
// The six symbols keep the older names. Standby_Mine, eight bytes inside the
// stand-by span, has no row of its own.

#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;

/// Added to a feature's energy before the sum is stored on the order.
constexpr double energy_bonus = 15.0;

/// Scale applied to a target footprint before a park step.
constexpr double footprint_scale = 16.0;

/// Scale applied to a target footprint before a flying approach.
constexpr double footprint_scale_negative = -16.0;

/// Ticks added to the simulation step when a reclaim holds.
constexpr uint32_t quiet_ticks = 0x12c;

/// Spray still running when a reclaim emits one burst.
constexpr int32_t spray_gate = 0xf;

/// Order pieces set while reclaiming.
constexpr uint32_t pieces_reclaim = 0x700;

/// Piece bit set while a unit stands by or waits.
constexpr uint32_t pieces_watch = 0x20;

/// Order pieces set for one park step.
constexpr uint32_t pieces_attack = 0x2708;

/// Order pieces set while a guard waits out of reach.
constexpr uint32_t pieces_seek = 0x718;

/// Order pieces set for the reclaim hold, before the sleep bit.
constexpr uint32_t pieces_hold = 2;

/// Bit the sleep step sets in the pieces word.
constexpr uint32_t pieces_asleep = 1u;

/// Activity bits cleared or restored around a reclaim.
constexpr uint32_t activity_mask = 8;

/// Command bit that ends a reclaim early.
constexpr uint32_t command_hold = 2;

/// Command bit that ends a reclaim in its approach.
constexpr uint32_t command_abort = 0x200;

/// Command bit that ends a park early.
constexpr uint32_t command_finish = 0x100;

/// Command bit that detaches the park target.
constexpr uint32_t command_unlink = 8;

/// Command bit that lets a guard help the credited unit.
constexpr uint32_t command_help = 0x10;

/// Command bits that reroll a wander's wait.
constexpr uint32_t command_roll = 0x700;

/// Unit flag tested beside the alive flag. The unit record does not name it.
constexpr uint32_t unit_order_bit = 0x1000;

/// Unit flag required before a park can finish. The unit record does not name it.
constexpr uint32_t unit_ready_bit = 0x20;

/// Plot mark that lets a reclaim store a feature's decompose time.
constexpr uint16_t plot_mark_decompose = 0x800;

/// Order mark set once a guard has stepped off its slot.
constexpr uint32_t mark_formation = 0x8000000u;

/// Order mark required on the target's current order before a guard assists.
constexpr uint32_t mark_assist = 0x80000u;

/// A scaled turn step below this does not face the guarded unit.
constexpr uint16_t turn_gate = 0x3e8;

/// Motion word bit that selects the road multiplier.
constexpr uint16_t motion_road = 0x800;

/// Motion word bit that selects the water multiplier.
constexpr uint16_t motion_water = 0x1000;

/// Move-order value that holds a wander at its anchor.
/// The mask is OA_KINGDOMS_UNIT_MOVE_ORDER. This is the value under that mask.
constexpr uint32_t move_ground = 0x10000;

/// Weapon slots walked by a guard.
constexpr int32_t weapon_slot_count = 3;

/// Shift that snaps a world coordinate to a map cell.
constexpr int32_t cell_shift = 20;

/// Shift from a cell-and-footprint sum to a world coordinate.
constexpr int32_t aim_shift = 19;

/// Shift from a height sum to a world coordinate.
constexpr int32_t height_shift = 16;

/// Shift from a footprint sum to the order's near and far counts.
constexpr int32_t footprint_shift = 4;

/// Cells added for the near count of a guard.
constexpr int32_t near_pad = 2;

/// Cells added for the far count of a guard.
constexpr int32_t far_pad = 5;

/// Extra word when a reclaim aims at its rectangle.
constexpr int32_t aim_reclaim = 4;

/// Extra word when a wander aims inside its leash.
constexpr int32_t aim_leash = 0x10;

/// Extra word when a wander aims a step.
constexpr int32_t aim_wander = 0x50;

/// Script code for a rectangle reclaim's follow-up order.
constexpr uint32_t choose_reclaim = 0xc;

/// Script code for a wander's follow-up order.
constexpr uint32_t choose_mine = 3;

/// Script code for a guard's follow-up order.
constexpr uint32_t choose_seek = 8;

/// First argument of a formation-span query.
constexpr int32_t span_mode = 1;

/// Second argument when standing off a formation.
constexpr int32_t span_step = 2;

/// Second argument when a guard checks its slot.
constexpr int32_t span_seek = 4;

/// Limit word of a formation-standby order.
constexpr int32_t limit_standby = -1;

/// Limit word of a ground-formation order.
constexpr int32_t limit_formation = -3;

/// Faces of one park die.
constexpr uint32_t dice_face = 4;

/// Faces of the wander's short reroll.
constexpr uint32_t roll_three = 3;

/// Faces of the wander's longer reroll, before adding one.
constexpr uint32_t roll_twenty = 0x14;

/// Faces of the wander's idle roll.
constexpr uint32_t roll_fifty = 0x32;

/// Faces of the wander's tail wait, before adding two.
constexpr uint32_t roll_thirty = 0x1e;

/// Faces of a guard's short wait, before adding fifteen.
constexpr uint32_t roll_sleep = 0xf;

/// Faces of the roll that clears a guard's formation mark.
constexpr uint32_t roll_ten = 0xa;

/// Faces of a stand-by wait, before adding seven.
constexpr uint32_t roll_seven = 7;

/// Faces of a heading draw.
constexpr uint32_t roll_heading = 0x10000;

/// Faces of the first wander radius. Drawn before roll_near.
constexpr uint32_t roll_far = 0x640;

/// Faces of the second wander radius. Drawn after roll_far.
constexpr uint32_t roll_near = 0x140;

/// Ticks added to a wander's tail wait and to a stand-by wait's draw.
constexpr int32_t sleep_added = 2;

/// Ticks added to a stand-by wait. The draw uses roll_seven.
constexpr int32_t sleep_step = 7;

/// Ticks added to a guard's short wait. The draw uses roll_sleep.
constexpr int32_t sleep_seek = 0xf;

/// A feature word at or above this is not an index.
constexpr uint16_t feature_word_limit = 0xfffa;

/// A feature word of this value steps back to the anchor cell.
constexpr uint16_t feature_word_back = 0xfffe;

/// A feature word of this value means the point has no feature.
constexpr uint16_t feature_word_none = 0xffff;

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

OrderQueueEnv& queue_of(ReclaimEnv& env) {
    if (env.queue == nullptr)
        list_full("order");
    return *env.queue;
}

/// Takes the first free order slot after the one handed out last. Slot 0 is never handed out.
/// A store with no free slot ends the program and names the list "order".
KingdomsOrder& take_order(OrderQueueEnv& env) {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity < 2) {
        list_full("order");
    }
    const uint32_t slots = store->capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            KingdomsOrder& order = store->orders[slot];
            order = KingdomsOrder{};
            return order;
        }
    }
    list_full("order");
}

/// Clears the slot `take_order` handed out. That slot is between 1 and
/// capacity - 1, and it is in use, so this write is the whole free.
void free_order(OrderQueueEnv& env, const KingdomsOrder& order) {
    const uint32_t slot = static_cast<uint32_t>(&order - env.orders->orders);
    env.orders->in_use[slot] = 0;
}

uint32_t draw(ReclaimEnv& env, uint32_t bound) {
    if (env.random_state == nullptr)
        not_implemented("random state");
    return game_math::random_bounded(*env.random_state, bound);
}

int32_t wrapped_add(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

int32_t wrapped_sub(int32_t left, int32_t right) {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

int32_t shift_low(int32_t value, int32_t bits) {
    return static_cast<int32_t>(static_cast<uint32_t>(value) << static_cast<uint32_t>(bits));
}

int32_t half_toward_zero(int32_t value) {
    if (value < 0)
        value = static_cast<int32_t>(static_cast<uint32_t>(value) + 1u);
    return value >> 1;
}

int32_t half_sum_toward_zero(int32_t left, int32_t right) {
    return half_toward_zero(wrapped_add(left, right));
}

int32_t snap_cell(int32_t value) {
    const uint32_t mask = ~((1u << static_cast<uint32_t>(cell_shift)) - 1u);
    return static_cast<int32_t>(static_cast<uint32_t>(value) & mask);
}

int16_t high_word(int32_t value) {
    return static_cast<int16_t>(
        static_cast<uint32_t>(value) >> static_cast<uint32_t>(height_shift)
    );
}

/// Footprint root times `scale`, truncated. `scale` is 16.0 or -16.0.
int32_t scaled_footprint(const KingdomsUnitDef& definition, double scale) {
    const double root = game_math::planar_length(
        static_cast<int32_t>(definition.footprint_x), static_cast<int32_t>(definition.footprint_z)
    );
    return game_math::truncate_low32(root * scale);
}

/// Low word of the turn rate times a road or water factor, divided by 65536.
/// sim-move-04.cpp keeps this as the file-local scaled_rate, and sim-orders-24.cpp
/// keeps another copy, so neither can be called from here.
uint16_t turn_step(const KingdomsUnitDef& definition, uint16_t mode) {
    const int32_t rate = static_cast<int32_t>(definition.turn_in_place_rate);
    int32_t factor = 0;
    if ((mode & motion_road) != 0)
        factor = definition.road_multiplier;
    else if ((mode & motion_water) != 0)
        factor = definition.water_multiplier;
    else
        return static_cast<uint16_t>(rate);
    const int32_t scaled = game_math::truncate_low32(
        static_cast<double>(rate) * static_cast<double>(factor) * (1.0 / 65536.0)
    );
    return static_cast<uint16_t>(scaled);
}

KingdomsUnit* unit_from(ReclaimEnv& env, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    KingdomsUnit* unit = need(env.hooks.unit_at, "unit at")(env.hooks.context, ref);
    if (unit == nullptr)
        not_implemented("unit at");
    return unit;
}

const KingdomsUnitDef& definition_of(ReclaimEnv& env, const KingdomsUnit& unit) {
    const KingdomsUnitDef* definition =
        need(env.hooks.definition_of, "unit definition")(env.hooks.context, unit);
    if (definition == nullptr)
        not_implemented("unit definition");
    return *definition;
}

KingdomsOrder* order_from(ReclaimEnv& env, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    KingdomsOrder* order = need(env.hooks.order_at, "order at")(env.hooks.context, ref);
    if (order == nullptr)
        not_implemented("order at");
    return order;
}

const KingdomsFeature& feature_of(ReclaimEnv& env, uint32_t index) {
    if (env.features == nullptr || index >= env.feature_count)
        not_implemented("feature definition");
    return env.features[index];
}

features::FeatureAnimation& animation_of(ReclaimEnv& env, uint32_t index) {
    if (env.feature_anims == nullptr || index >= env.feature_anim_count)
        not_implemented("feature animation");
    return env.feature_anims[index];
}

bool category_bit(ReclaimEnv& env, uint32_t stored, uint16_t type) {
    const uint32_t* words =
        need(env.hooks.category_words, "category words")(env.hooks.context, stored);
    if (words == nullptr)
        not_implemented("category words");
    const uint32_t bit = 1u << (type & 0x1fu);
    return (words[type >> 5] & bit) != 0;
}

uint8_t kind_named(ReclaimEnv& env, const char* name) {
    OrderQueueEnv& queue = queue_of(env);
    return need(queue.hooks.kind_for_name, "kind_for_name")(queue.hooks.context, name);
}

/// The order is taken first. A name is looked up afterwards, then the order is built.
KingdomsOrder& make_named(
    ReclaimEnv& env,
    const char* name,
    KingdomsUnit* subject,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit
) {
    OrderQueueEnv& queue = queue_of(env);
    KingdomsOrder& made = take_order(queue);
    const uint8_t kind = kind_named(env, name);
    order_construct(made, kind, subject, position, count, extra, limit, 0, 0, 0, 0, 0, 0, queue);
    return made;
}

KingdomsOrder& make_known(
    ReclaimEnv& env,
    uint8_t kind,
    KingdomsUnit* subject,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit
) {
    OrderQueueEnv& queue = queue_of(env);
    KingdomsOrder& made = take_order(queue);
    order_construct(made, kind, subject, position, count, extra, limit, 0, 0, 0, 0, 0, 0, queue);
    return made;
}

void queue_order(ReclaimEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    order_queue_at_head(unit, &order, queue_of(env));
}

bool keep_order(ReclaimEnv& env, KingdomsOrder& order) {
    if (order.kind != 0)
        return true;
    OrderQueueEnv& queue = queue_of(env);
    order_destroy(order, queue);
    free_order(queue, order);
    return false;
}

void sleep_order(ReclaimEnv& env, KingdomsOrder& order, int32_t ticks) {
    if (env.queue == nullptr || env.queue->game == nullptr)
        not_implemented("sim tick");
    order.pieces |= pieces_asleep;
    order.wake_tick = env.queue->game->sim_tick + static_cast<uint32_t>(ticks);
}

/// Three words of an order, from its first, as the routines it calls take a point: an address
/// formed from the record's bytes, since the record is packed and the words are not aligned.
const int32_t* order_words(const KingdomsOrder& order, size_t offset) {
    return reinterpret_cast<const int32_t*>(
        reinterpret_cast<const unsigned char*>(&order) + offset
    );
}

const int32_t* order_point(const KingdomsOrder& order) {
    return order_words(order, offsetof(KingdomsOrder, pos_x));
}

bool can_reclaim(const KingdomsUnitDef& definition) {
    return (definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) != 0;
}

bool alive_unit(const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
}

bool order_bit(const KingdomsUnit& unit) {
    return (unit.flags & unit_order_bit) != 0;
}

void activity(ReclaimEnv& env, KingdomsUnit& unit, uint32_t enable) {
    if (env.queue == nullptr || env.queue->activity_hooks == nullptr)
        not_implemented("set activity");
    net_send_unit_activity(unit, activity_mask, enable, *env.queue->activity_hooks);
}

uint8_t choose_script(
    ReclaimEnv& env, uint32_t code, KingdomsUnit& unit, KingdomsUnit* other, const int32_t* position
) {
    if (env.queue == nullptr || env.queue->game == nullptr || env.queue->choice_hooks == nullptr ||
        env.queue->choice_view == nullptr)
        not_implemented("choose script");
    OrderPoint point{};
    const OrderPoint* at = nullptr;
    if (position != nullptr) {
        point = OrderPoint{position[0], position[1], position[2]};
        at = &point;
    }
    return sim_choose_order_script(
        *env.queue->choice_hooks,
        *env.queue->game,
        *env.queue->choice_view,
        env.queue->assist_mode,
        code,
        unit,
        other,
        at,
        0
    );
}

int32_t resurrect_fail(ReclaimEnv& env, KingdomsUnit& unit) {
    activity(env, unit, 0);
    return 8;
}

int32_t resurrect_hold(
    ReclaimEnv& env,
    KingdomsGame& game,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t decompose_time
) {
    order.pieces = pieces_hold;
    sleep_order(env, order, static_cast<int32_t>(pieces_hold));
    order.count += -2;
    if (order.count <= 0)
        return 1;
    const uint32_t until = game.sim_tick + quiet_ticks;
    if (until > unit.callback_cleared)
        unit.callback_cleared = until;
    if (order.count > spray_gate)
        need(env.hooks.emit_burst, "emit burst")(env.hooks.context, unit.script_machine, 0, 0);
    const map::MapPlot* plot =
        need(env.hooks.plot_at, "plot at")(env.hooks.context, order_point(order));
    if (plot == nullptr)
        return 2;
    uint16_t word = plot->feature;
    if (word >= feature_word_limit) {
        if (word != feature_word_back)
            return 2;
        const int32_t steps = static_cast<int32_t>(plot->back_z) * game.map_tiles_x +
                              static_cast<int32_t>(plot->back_x);
        plot -= steps;
        word = plot->feature;
        if (word >= feature_word_limit)
            return 2;
    }
    if (static_cast<int32_t>(word) >= game.feature_def_count)
        return 2;
    if ((plot->marks & plot_mark_decompose) == 0)
        return 2;
    const uint32_t anim_index =
        static_cast<uint32_t>(plot->back_z) | (static_cast<uint32_t>(plot->back_x) << 8);
    features::FeatureAnimation& anim = animation_of(env, anim_index);
    need(env.hooks.store_decompose_time, "store decompose time")(
        env.hooks.context, anim, decompose_time
    );
    return 2;
}

int32_t resurrect_approach(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    const KingdomsFeature& feature,
    int32_t* point
) {
    need(env.hooks.clear_weapon_busy, "clear weapon busy")(
        env.hooks.context, unit, static_cast<uint8_t>(weapon_slot_count)
    );
    const double energy = static_cast<double>(feature.energy) + energy_bonus;
    order.count = game_math::truncate_low32(energy);
    const uint32_t rolled = draw(env, feature.height);
    const int32_t ground = need(env.hooks.ground_height, "ground height")(env.hooks.context, point);
    point[1] = shift_low(wrapped_add(static_cast<int32_t>(rolled), ground), height_shift);
    const uint16_t facing =
        game_math::direction(wrapped_sub(unit.pos_x, point[0]), wrapped_sub(unit.pos_z, point[2]));
    const auto delta = static_cast<int32_t>(static_cast<uint16_t>(facing - unit.heading));
    sim_script_start_building(unit, order, static_cast<uint16_t>(delta), queue_of(env));
    if (unit.motion == 0)
        not_implemented("motion");
    const uint16_t mode =
        need(env.hooks.motion_word, "motion word")(env.hooks.context, unit.motion);
    if (turn_step(definition, mode) == 0)
        return 1;
    const uint16_t again =
        game_math::direction(wrapped_sub(unit.pos_x, point[0]), wrapped_sub(unit.pos_z, point[2]));
    KingdomsOrder& made = take_order(queue_of(env));
    const uint8_t kind = kind_named(env, "FacingNoFormation");
    int32_t count = static_cast<int32_t>(again);
    order_construct(made, kind, nullptr, nullptr, count, 0, 0, 0, 0, 0, 0, 0, 0, queue_of(env));
    queue_order(env, unit, made);
    order.state = 1;
    return 1;
}

void orbit_add(ReclaimEnv& env, int32_t& x, int32_t& z, int32_t magnitude) {
    const auto heading = static_cast<uint16_t>(draw(env, roll_heading));
    const int32_t sine = game_math::sine_scaled(heading, magnitude);
    const int32_t cosine = game_math::cosine_scaled(heading, magnitude);
    x = wrapped_sub(x, sine);
    z = wrapped_sub(z, cosine);
}

int32_t mine_tail(ReclaimEnv& env, KingdomsOrder& order) {
    order.pieces |= pieces_reclaim;
    const int32_t ticks = static_cast<int32_t>(draw(env, roll_thirty)) + sleep_added;
    sleep_order(env, order, ticks);
    return 1;
}

bool corner_used(int32_t x, int32_t y, int32_t z) {
    return x != 0 || y != 0 || z != 0;
}

int32_t clamped_x(const KingdomsOrder& order, int32_t pos) {
    if (order.span_a > pos)
        return order.span_a;
    if (order.span_d < pos)
        return order.span_d;
    return pos;
}

int32_t clamped_z(const KingdomsOrder& order, int32_t pos) {
    if (order.span_c > pos)
        return order.span_c;
    if (order.span_f < pos)
        return order.span_f;
    return pos;
}

int32_t seek_wait(ReclaimEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command) {
    if ((command & command_roll) != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        if (target != nullptr && target->motion == 0) {
            const int32_t ticks = static_cast<int32_t>(draw(env, roll_sleep)) + sleep_seek;
            sleep_order(env, order, ticks);
            return 1;
        }
    }
    if (unit.motion != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        const int32_t point[3] = {target->pos_x, target->pos_y, target->pos_z};
        order_attach_ring(
            order,
            point,
            static_cast<uint32_t>(order.extra),
            static_cast<uint32_t>(order.count),
            queue_of(env)
        );
    }
    const int32_t ticks = static_cast<int32_t>(draw(env, roll_sleep)) + sleep_seek;
    sleep_order(env, order, ticks);
    order.pieces |= pieces_seek;
    return 2;
}

bool assist_script(ReclaimEnv& env, uint8_t kind, const char* name) {
    return kind == kind_named(env, name);
}

void seek_weapons(ReclaimEnv& env, KingdomsUnit& unit, KingdomsUnit& credit) {
    const KingdomsUnitDef& definition = definition_of(env, unit);
    const bool filter = (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
    const uint32_t pair = unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
    const KingdomsWeaponSlot* weapon_at = unit.weapons;
    for (int32_t slot = 0; slot < weapon_slot_count; ++slot, ++weapon_at) {
        const KingdomsWeaponSlot& weapon = *weapon_at;
        if (weapon.weapon == 0 || (weapon.flags & OA_KINGDOMS_SLOT_ATTACHED) == 0)
            continue;
        if (env.weapons == nullptr || weapon.weapon >= env.weapon_count)
            not_implemented("weapon");
        if ((env.weapons[weapon.weapon].flags & OA_KINGDOMS_WEAPON_COMMAND_FIRE) != 0)
            continue;
        if (filter && pair < OA_KINGDOMS_UNIT_WEAPON_SELECT &&
            static_cast<uint32_t>(slot) != (unit.flags >> 30))
            continue;
        KingdomsUnit* aimed = need(env.hooks.weapon_unit, "weapon unit")(
            env.hooks.context, unit, static_cast<uint32_t>(slot)
        );
        bool note = true;
        if (aimed != nullptr && alive_unit(*aimed) && !order_bit(*aimed)) {
            const auto index = static_cast<uint32_t>(slot);
            const int32_t blocked = need(env.hooks.weapon_blocked, "weapon blocked")(
                env.hooks.context, unit, *aimed, index
            );
            if (blocked == 0) {
                const int32_t clear = need(env.hooks.weapon_clear, "weapon clear")(
                    env.hooks.context, unit, *aimed, index
                );
                if (clear != 0) {
                    uint32_t table = definition.bad_target_primary;
                    if (slot == 1)
                        table = definition.bad_target_secondary;
                    else if (slot == 2)
                        table = definition.bad_target_special;
                    note = category_bit(env, table, aimed->type_index);
                }
            }
        }
        if (note) {
            need(env.hooks.weapon_note, "weapon note")(
                env.hooks.context, unit, credit, static_cast<uint32_t>(slot)
            );
        }
    }
}

int32_t seek_follow(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    KingdomsUnit& target,
    uint8_t kind,
    const int32_t* position,
    bool clear_pieces
) {
    need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
    // The caller already rejected a zero kind, and the build keeps the kind it
    // was given. A failed allocation has no path: the store ends the program.
    KingdomsOrder& made = make_known(env, kind, &target, position, 0, 0, 0);
    queue_order(env, unit, made);
    if (clear_pieces)
        order.pieces = 0;
    return 3;
}

} // namespace

int32_t sim_order_resurrect(
    ReclaimEnv& env,
    KingdomsGame& game,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if ((command & command_hold) != 0) {
        activity(env, unit, 0);
        return 5;
    }
    if (order.target == 0 && order.pos_x == 0 && order.pos_z == 0 && order.pos_y == 0)
        return resurrect_fail(env, unit);
    uint32_t cell = 0;
    uint32_t footprint = 0;
    const uint16_t index = need(env.hooks.feature_at, "feature at")(
        env.hooks.context, order_point(order), &cell, &footprint
    );
    if (index == feature_word_none) {
        need(env.hooks.unit_chatter, "unit chatter")(
            env.hooks.context, unit, "UNITCHATTER_RECLAIMFAILED"
        );
        return resurrect_fail(env, unit);
    }
    const KingdomsFeature& feature = feature_of(env, index);
    const map::MapPlot* plot =
        need(env.hooks.plot_at, "plot at")(env.hooks.context, order_point(order));
    const uint8_t ready = need(env.hooks.feature_ready, "feature ready")(env.hooks.context, plot);
    if (ready == 0)
        return resurrect_fail(env, unit);
    if (order.state > 5)
        return 7;
    if (order.state == 0) {
        if (unit.motion == 0 || !can_reclaim(definition))
            return 7;
        need(env.hooks.start_script, "start script")(
            env.hooks.context, unit.script, "MaybeBuilding", 0, 1
        );
        order_attach_rect(order, cell, footprint, queue_of(env));
        order.pieces = pieces_reclaim;
        return 1;
    }
    if (order.state == 1) {
        if ((command & command_abort) != 0)
            return 8;
        int32_t point[3] = {};
        const auto cell_x = static_cast<int32_t>(static_cast<int16_t>(cell & 0xffffu));
        const auto cell_z = static_cast<int32_t>(static_cast<int16_t>(cell >> 16));
        const auto foot_x = static_cast<int32_t>(static_cast<int16_t>(footprint & 0xffffu));
        const auto foot_z = static_cast<int32_t>(static_cast<int16_t>(footprint >> 16));
        point[0] = shift_low(wrapped_add(foot_x, shift_low(cell_x, 1)), aim_shift);
        point[2] = shift_low(wrapped_add(foot_z, shift_low(cell_z, 1)), aim_shift);
        return resurrect_approach(env, unit, definition, order, feature, point);
    }
    if (order.state == 2) {
        const int32_t gated =
            need(env.hooks.gate_order, "gate order")(env.hooks.context, unit, order, pieces_hold);
        if (gated == 1)
            activity(env, unit, static_cast<uint32_t>(gated));
        return gated;
    }
    if (order.state == 3 || order.state == 4)
        return resurrect_hold(env, game, unit, order, feature.decompose_time);
    need(env.hooks.send_feature, "send feature")(env.hooks.context, unit, order_point(order));
    activity(env, unit, 0);
    return 5;
}

int32_t sim_order_reclaim(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    [[maybe_unused]] uint32_t command
) noexcept {
    if (order.target != 0)
        return 7;
    if (order.state == 0) {
        if (unit.motion == 0 || !can_reclaim(definition))
            return 7;
        if (!corner_used(order.span_a, order.span_c, order.span_b) ||
            !corner_used(order.span_d, order.span_f, order.span_e))
            return 7;
        if (order.span_a > order.span_d || order.span_c > order.span_f)
            return 7;
        order.pos_x = unit.pos_x;
        order.pos_y = unit.pos_y;
        order.pos_z = unit.pos_z;
        sleep_order(env, order, 1);
        return 1;
    }
    if (order.state == 1) {
        int32_t point[3] = {};
        point[1] = half_sum_toward_zero(order.span_e, order.span_b);
        point[0] = clamped_x(order, unit.pos_x);
        point[2] = clamped_z(order, unit.pos_z);
        order_attach_circle(order, point, static_cast<uint32_t>(aim_reclaim), queue_of(env));
        order.pieces = pieces_reclaim;
        return 1;
    }
    if (order.state != 2)
        return 7;
    int32_t found[3] = {};
    const int32_t hit = need(env.hooks.nearest_reclaim, "nearest reclaim")(
        env.hooks.context,
        unit,
        order_words(order, offsetof(KingdomsOrder, span_a)),
        order_words(order, offsetof(KingdomsOrder, span_d)),
        found
    );
    if (hit == 0)
        return 5;
    found[0] = snap_cell(found[0]);
    found[2] = snap_cell(found[2]);
    found[1] = 0;
    const map::MapPlot* here =
        need(env.hooks.plot_at, "plot at")(env.hooks.context, order_point(order));
    const map::MapPlot* there = need(env.hooks.plot_at, "plot at")(env.hooks.context, found);
    if (here == there)
        return 8;
    order.pos_x = found[0];
    order.pos_y = found[1];
    order.pos_z = found[2];
    const uint8_t kind = choose_script(env, choose_reclaim, unit, nullptr, order_point(order));
    if (kind == 0)
        return 8;
    KingdomsOrder& made = make_known(env, kind, nullptr, order_point(order), 0, 0, 0);
    queue_order(env, unit, made);
    order.state = 1;
    sleep_order(env, order, 1);
    return 2;
}

int32_t sim_step_off_formation(
    ReclaimEnv& env, KingdomsUnit& unit, KingdomsOrder& order, [[maybe_unused]] uint32_t command
) noexcept {
    const int32_t outside =
        need(env.hooks.within_span, "within span")(env.hooks.context, unit, span_mode, span_step);
    if (outside != 0) {
        KingdomsOrder& made = make_named(
            env, "Move_Ground_FormationStandby", nullptr, nullptr, 0, limit_standby, limit_standby
        );
        if (!keep_order(env, made))
            return 7;
        queue_order(env, unit, made);
        return 0;
    }
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        need(env.hooks.step_motion, "step motion")(env.hooks.context, unit.motion);
        need(env.hooks.set_weapon_busy, "set weapon busy")(
            env.hooks.context, unit, static_cast<uint8_t>(weapon_slot_count)
        );
        order.pieces |= pieces_watch;
        sleep_order(env, order, 1);
        return 1;
    }
    if (order.state != 1)
        return 7;
    KingdomsUnit* subject = unit_from(env, order_pick_nearby_builder(unit, queue_of(env)));
    if (subject != nullptr) {
        const int32_t position[3] = {unit.pos_x, unit.pos_y, unit.pos_z};
        const int32_t reached =
            sim_queue_chosen_order(unit, *subject, 0, position, 1, 0, queue_of(env));
        if (reached != 0)
            return 5;
    }
    order.pieces |= pieces_watch;
    const int32_t ticks = static_cast<int32_t>(draw(env, roll_seven)) + sleep_step;
    sleep_order(env, order, ticks);
    return 2;
}

int32_t sim_order_standby_mine(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        need(env.hooks.set_weapon_busy, "set weapon busy")(
            env.hooks.context, unit, static_cast<uint8_t>(weapon_slot_count)
        );
        order.pieces |= pieces_watch;
        sleep_order(env, order, 1);
        order.mark_x = high_word(unit.pos_x);
        order.mark_z = high_word(unit.pos_z);
        order.count = 0;
        order.extra = 0;
        return 1;
    }
    if (order.state == 2) {
        if ((command & command_roll) != 0) {
            order.count = 0;
            if (command == 0) {
                order.extra = 0;
            } else {
                const uint32_t roll = draw(env, roll_three);
                if (roll == 0)
                    order.extra = 0;
                else
                    order.extra = static_cast<int32_t>(draw(env, roll_twenty)) + 1;
            }
        } else {
            const uint32_t roll = draw(env, roll_fifty);
            if (roll == 0) {
                order.count = 0;
                order.extra = 0;
            }
        }
        sleep_order(env, order, 1);
        order.state = 1;
        return 4;
    }
    if (order.state != 1)
        return 7;
    need(env.hooks.step_motion, "step motion")(env.hooks.context, unit.motion);
    if ((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0)
        return mine_tail(env, order);
    KingdomsUnit* subject = unit_from(env, order_pick_nearby_builder(unit, queue_of(env)));
    bool follow = false;
    if (subject != nullptr) {
        if ((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) != move_ground) {
            follow = true;
        } else {
            const auto dx = wrapped_sub(
                static_cast<int32_t>(high_word(subject->pos_x)), static_cast<int32_t>(order.mark_x)
            );
            const auto dz = wrapped_sub(
                static_cast<int32_t>(high_word(subject->pos_z)), static_cast<int32_t>(order.mark_z)
            );
            const int32_t distance = static_cast<int32_t>(game_math::distance(dx, dz));
            if (distance < static_cast<int32_t>(definition.maneuver_leash))
                follow = true;
            else {
                order.count = 0;
                order.extra = 0;
            }
        }
    }
    if (follow) {
        const uint8_t kind = choose_script(env, choose_mine, unit, subject, nullptr);
        if (kind != 0) {
            need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
            const int32_t on_ground =
                static_cast<int32_t>((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_ground);
            const int32_t leash = (unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_ground
                                      ? static_cast<int32_t>(definition.maneuver_leash)
                                      : 0;
            KingdomsOrder& made = make_known(env, kind, subject, nullptr, 0, on_ground, leash);
            if (!keep_order(env, made))
                return 5;
            made.mark_x = order.mark_x;
            made.mark_z = order.mark_z;
            queue_order(env, unit, made);
            order.pieces = 0;
            order.state = 1;
            return 3;
        }
    }
    if (order.count != 0)
        return mine_tail(env, order);
    if (order.extra != 0) {
        order.extra -= 1;
        return mine_tail(env, order);
    }
    int32_t point[3] = {};
    if ((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == move_ground) {
        const int32_t magnitude =
            shift_low(static_cast<int32_t>(draw(env, definition.maneuver_leash)), height_shift);
        point[0] = shift_low(static_cast<int32_t>(order.mark_x), height_shift);
        point[2] = shift_low(static_cast<int32_t>(order.mark_z), height_shift);
        point[1] = unit.pos_y;
        orbit_add(env, point[0], point[2], magnitude);
        order_attach_circle(order, point, static_cast<uint32_t>(aim_leash), queue_of(env));
    } else {
        const uint32_t far = draw(env, roll_far);
        const uint32_t near = draw(env, roll_near);
        const int32_t magnitude = shift_low(static_cast<int32_t>(far + near), height_shift);
        point[0] = unit.pos_x;
        point[1] = unit.pos_y;
        point[2] = unit.pos_z;
        orbit_add(env, point[0], point[2], magnitude);
        order_attach_circle(order, point, static_cast<uint32_t>(aim_wander), queue_of(env));
    }
    order.count = 1;
    return mine_tail(env, order);
}

int32_t sim_order_attack_special(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if ((command & command_unlink) != 0) {
        need(env.hooks.detach_target, "detach target")(env.hooks.context, order, nullptr);
    } else if (order.target != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        if (!alive_unit(*target) || order_bit(*target))
            need(env.hooks.detach_target, "detach target")(env.hooks.context, order, nullptr);
    }
    if (order.state > 1)
        return 7;
    if (order.state == 1) {
        if ((command & command_finish) != 0)
            return 5;
        if (order.next != 0 && alive_unit(unit) && !order_bit(unit) &&
            (unit.flags & unit_ready_bit) != 0 &&
            !(unit.build_remaining < 0.f || unit.build_remaining > 0.f) &&
            unit.occupy_follow == 0) {
            KingdomsUnit* carrier = unit_from(env, unit.carrier);
            if (carrier == nullptr || (carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) != 0)
                return 5;
        }
        if (order.extra == 0) {
            const uint32_t sum = draw(env, dice_face) + draw(env, dice_face) + draw(env, dice_face);
            if (order.limit > static_cast<int32_t>(sum))
                return 8;
        }
        order.limit += 1;
        int32_t radius = wrapped_add(
            shift_low(static_cast<int32_t>(unit.footprint_x), footprint_shift), order.count
        );
        KingdomsUnit* target = unit_from(env, order.target);
        const KingdomsUnit* centre = &unit;
        if (target != nullptr && alive_unit(*target)) {
            const int32_t grown =
                half_toward_zero(scaled_footprint(definition_of(env, *target), footprint_scale));
            radius = wrapped_add(radius, grown);
            centre = target;
        }
        const int32_t point[3] = {centre->pos_x, centre->pos_y, centre->pos_z};
        order_attach_ring(
            order,
            point,
            static_cast<uint32_t>(wrapped_add(radius, wrapped_add(radius, radius))),
            static_cast<uint32_t>(radius),
            queue_of(env)
        );
        order.pieces = pieces_attack;
        return 2;
    }
    if (unit.motion == 0)
        return 7;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0) {
        order.limit = 0;
        return 1;
    }
    int32_t radius = wrapped_add(
        shift_low(static_cast<int32_t>(unit.footprint_x), footprint_shift), order.count
    );
    KingdomsUnit* target = unit_from(env, order.target);
    int32_t x = unit.pos_x;
    int32_t y = unit.pos_y;
    int32_t z = unit.pos_z;
    if (target != nullptr && alive_unit(*target)) {
        const int32_t grown = half_toward_zero(
            scaled_footprint(definition_of(env, *target), footprint_scale_negative)
        );
        radius = wrapped_sub(radius, grown);
        x = target->pos_x;
        y = target->pos_y;
        z = target->pos_z;
    }
    const int32_t magnitude = shift_low(radius, height_shift);
    orbit_add(env, x, z, magnitude);
    order.pos_x = x;
    order.pos_y = y;
    order.pos_z = z;
    const uint8_t kind = kind_named(env, "VTOL_MOVE");
    order_set_kind(order, kind, queue_of(env));
    return 0;
}

int32_t sim_order_move_seek_pickup(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept {
    if (order.target == 0)
        return 5;
    KingdomsUnit* target = unit_from(env, order.target);
    if (!alive_unit(*target) || order_bit(*target))
        return 5;
    if (unit.carrier != 0)
        return 7;
    if ((definition_of(env, *target).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        return 8;
    if (unit.motion != 0) {
        const int32_t outside = need(env.hooks.within_span, "within span")(
            env.hooks.context, unit, span_mode, span_seek
        );
        if (outside != 0) {
            if ((order.marks & mark_formation) != 0 && draw(env, dice_face) == 0) {
                need(env.hooks.rewrite_squad, "rewrite squad")(env.hooks.context, unit);
                OrderPieceEnv pieces{};
                pieces.queue = &queue_of(env);
                sim_drop_order_pieces(unit, 0, pieces);
                return 2;
            }
            order.marks |= mark_formation;
            KingdomsOrder& made =
                make_named(env, "Move_Ground_Formation", nullptr, nullptr, 0, 0, limit_formation);
            if (!keep_order(env, made))
                return 7;
            queue_order(env, unit, made);
            return 0;
        }
    }
    if ((order.marks & mark_formation) != 0 && draw(env, roll_ten) == 0)
        order.marks &= ~mark_formation;
    if (order.state == 2) {
        sleep_order(env, order, 1);
        order.state = 1;
        return 4;
    }
    if (order.state > 2)
        return 7;
    if (order.state == 0) {
        need(env.hooks.set_weapon_busy, "set weapon busy")(
            env.hooks.context, unit, static_cast<uint8_t>(weapon_slot_count)
        );
        const auto wider = static_cast<int32_t>(
            target->footprint_x > target->footprint_z ? target->footprint_x : target->footprint_z
        );
        const auto own = static_cast<int32_t>(unit.footprint_x);
        order.count = shift_low(wrapped_add(wrapped_add(wider, own), near_pad), footprint_shift);
        order.extra = shift_low(wrapped_add(wrapped_add(wider, own), far_pad), footprint_shift);
        return 1;
    }
    KingdomsUnit* credit = nullptr;
    if (target->credit_unit)
        credit = need(env.hooks.credit_at, "credit at")(env.hooks.context, target->credit_unit);
    if (credit != nullptr && alive_unit(*credit) && !order_bit(*credit)) {
        KingdomsPlayer* mine = need(env.hooks.player_of, "seat")(env.hooks.context, unit);
        KingdomsPlayer* theirs = need(env.hooks.player_of, "seat")(env.hooks.context, *credit);
        if (mine == nullptr || theirs == nullptr)
            not_implemented("seat");
        if (mine->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
            not_implemented("seat index");
        const bool allied = theirs->allied[mine->index] != 0;
        if (!allied && (command & command_help) != 0 &&
            !category_bit(env, definition.no_target, credit->type_index)) {
            const int32_t reached =
                sim_queue_chosen_order(unit, *credit, 1, nullptr, 0, 0, queue_of(env));
            if (reached != 0) {
                order.pieces = 0;
                return 3;
            }
            if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) != 0)
                seek_weapons(env, unit, *credit);
        }
    }
    if (unit.motion != 0) {
        const int32_t linked =
            need(env.hooks.order_link_a, "order link")(env.hooks.context, unit, target);
        const int32_t other =
            linked != 0
                ? linked
                : need(env.hooks.order_link_b, "order link")(env.hooks.context, unit, target);
        if (other != 0) {
            const uint8_t kind = choose_script(env, choose_seek, unit, target, nullptr);
            if (kind != 0)
                return seek_follow(env, unit, order, *target, kind, nullptr, true);
        }
    }
    KingdomsOrder* current = nullptr;
    if (unit.motion != 0)
        current = order_from(env, target->node_list);
    if (current != nullptr && current->kind != 0 && (current->marks & mark_assist) != 0) {
        KingdomsUnit* assisted = unit_from(env, current->target);
        if (assisted != &unit) {
            const uint8_t kind = current->kind;
            const bool named = assist_script(env, kind, "MobileBuild") ||
                               assist_script(env, kind, "BuildingBuild") ||
                               assist_script(env, kind, "HelpBuild");
            if (named) {
                const int32_t match =
                    need(env.hooks.order_link_b, "order link")(env.hooks.context, unit, assisted);
                if (match != 0) {
                    need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
                    const uint8_t help = kind_named(env, "HelpBuild");
                    if (help != 0) {
                        KingdomsOrder& made =
                            make_known(env, help, assisted, order_point(*current), 0, 0, 0);
                        if (made.kind != 0) {
                            queue_order(env, unit, made);
                            order.pieces = 0;
                            order.state = 1;
                            sleep_order(env, order, 1);
                            return 2;
                        }
                        OrderQueueEnv& queue = queue_of(env);
                        order_destroy(made, queue);
                        free_order(queue, made);
                    }
                }
            } else if (assist_script(env, kind, "RepairUnit")) {
                const int32_t match =
                    need(env.hooks.order_link_a, "order link")(env.hooks.context, unit, assisted);
                if (match != 0) {
                    need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
                    KingdomsOrder& made =
                        make_known(env, kind, assisted, order_point(*current), 0, 0, 0);
                    if (made.kind != 0) {
                        queue_order(env, unit, made);
                        order.pieces = 0;
                        order.state = 1;
                        sleep_order(env, order, 1);
                        return 2;
                    }
                    OrderQueueEnv& queue = queue_of(env);
                    order_destroy(made, queue);
                    free_order(queue, made);
                }
            }
        }
    }
    if (unit.motion != 0) {
        const uint16_t mode =
            need(env.hooks.motion_word, "motion word")(env.hooks.context, unit.motion);
        if (turn_step(definition, mode) >= turn_gate) {
            const int32_t dx = wrapped_sub(unit.pos_x, target->pos_x);
            const int32_t dy = wrapped_sub(unit.pos_y, target->pos_y);
            const int32_t dz = wrapped_sub(unit.pos_z, target->pos_z);
            const int32_t distance = game_math::truncated_length(dx, dy, dz);
            const auto high = static_cast<int32_t>(high_word(distance));
            if (high <= order.extra && high >= order.count) {
                const uint16_t facing = game_math::direction(
                    wrapped_sub(unit.pos_x, target->pos_x), wrapped_sub(unit.pos_z, target->pos_z)
                );
                KingdomsOrder& made = take_order(queue_of(env));
                const uint8_t kind = kind_named(env, "Facing");
                int32_t count = static_cast<int32_t>(facing);
                order_construct(
                    made, kind, nullptr, nullptr, count, 0, 0, 0, 0, 0, 0, 0, 0, queue_of(env)
                );
                queue_order(env, unit, made);
                order.state = 1;
                sleep_order(env, order, 1);
                return 2;
            }
        }
    }
    return seek_wait(env, unit, order, command);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::reclaim_orders_not_implemented.size() == 0);
