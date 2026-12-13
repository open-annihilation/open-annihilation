// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim, resurrect, mine, standby, and pickup-seek orders.

#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;
using game_math::Extended;
using game_math::Precision;

/// Bytes asked of the order allocator.
constexpr uint32_t order_record_bytes = 0x72;

/// Added to a feature's energy before the sum is stored on the order.
constexpr double energy_bonus = 15.0;

/// Divisor of a turn rate times a road or water multiplier.
constexpr double turn_divisor = 65536.0;

/// Scale applied to a target footprint before an attack step.
constexpr double footprint_scale = 16.0;

/// Scale applied to a target footprint before a flying approach.
constexpr double footprint_scale_negative = -16.0;

/// Ticks added to the simulation step when a resurrect holds.
constexpr uint32_t quiet_ticks = 0x12c;

/// Spray still running when a resurrect emits one burst.
constexpr int32_t spray_gate = 0xf;

/// Order pieces set while reclaiming or resurrecting.
constexpr uint32_t pieces_reclaim = 0x700;

/// Piece bit set while a unit steps off or waits.
constexpr uint32_t pieces_watch = 0x20;

/// Order pieces set for one special-attack step.
constexpr uint32_t pieces_attack = 0x2708;

/// Order pieces set while a pickup seek waits out of reach.
constexpr uint32_t pieces_seek = 0x718;

/// Order pieces set for the resurrect hold.
constexpr uint32_t pieces_hold = 2;

/// Activity bits cleared or restored around a resurrect.
constexpr uint32_t activity_mask = 8;

/// Command bit that ends a resurrect early.
constexpr uint32_t command_hold = 2;

/// Command bit that ends a resurrect in its approach.
constexpr uint32_t command_abort = 0x200;

/// Command bit that ends a special attack early.
constexpr uint32_t command_finish = 0x100;

/// Command bit that clears the attack area.
constexpr uint32_t command_unlink = 8;

/// Command bit that lets a seek help the credited unit.
constexpr uint32_t command_help = 0x10;

/// Command bits that reroll a mine's wait.
constexpr uint32_t command_roll = 0x700;

/// Unit flag tested beside the alive flag. The unit record does not name it.
constexpr uint32_t unit_order_bit = 0x1000;

/// Unit flag required before a special attack can finish. The unit record does not name it.
constexpr uint32_t unit_ready_bit = 0x20;

/// Unit flag mask that lets a seek walk its weapons. The unit record does not name it.
constexpr uint32_t unit_group_mask = 0xc0000;

/// Both top flag bits. A seek then uses every weapon slot.
constexpr uint32_t flag_pair = 0xc0000000u;

/// Dword bit on a weapon object that skips that slot. Combat owns the object.
constexpr uint32_t weapon_hold_bit = 0x20000;

/// Plot mark that lets a resurrect store a feature's decompose time.
constexpr uint16_t plot_mark_decompose = 0x800;

/// Order mark set once a seek has stepped off its slot.
constexpr uint32_t mark_formation = 0x8000000u;

/// Order mark required on the target's current order before a seek assists.
constexpr uint32_t mark_assist = 0x80000u;

/// A scaled turn step below this does not close on a pickup.
constexpr uint16_t turn_gate = 0x3e8;

/// Motion word bit that selects the road multiplier.
constexpr uint16_t motion_road = 0x800;

/// Motion word bit that selects the water multiplier.
constexpr uint16_t motion_water = 0x1000;

/// Mask of the unit's move-order field.
constexpr uint32_t move_mask = 0x30000;

/// Move-order value that holds a mine at its anchor.
constexpr uint32_t move_ground = 0x10000;

/// Weapon slots walked by a seek.
constexpr int32_t weapon_slot_count = 3;

/// Low bit of a weapon slot that means the weapon is attached.
constexpr uint16_t slot_live = 4;

/// Shift that snaps a world coordinate to a map cell.
constexpr int32_t cell_shift = 20;

/// Shift from a cell-and-footprint sum to a world coordinate.
constexpr int32_t aim_shift = 19;

/// Shift from a height sum to a world coordinate.
constexpr int32_t height_shift = 16;

/// Shift from a footprint sum to the order's near and far counts.
constexpr int32_t footprint_shift = 4;

/// Cells added for the near count of a pickup.
constexpr int32_t near_pad = 2;

/// Cells added for the far count of a pickup.
constexpr int32_t far_pad = 5;

/// Bound passed when a reclaim aims at its rectangle.
constexpr int32_t aim_reclaim = 4;

/// Bound passed when a mine aims inside its leash.
constexpr int32_t aim_leash = 0x10;

/// Bound passed when a mine aims a wander step.
constexpr int32_t aim_wander = 0x50;

/// Script code for a reclaim's follow-up order.
constexpr uint32_t choose_reclaim = 0xc;

/// Script code for a mine's follow-up order.
constexpr uint32_t choose_mine = 3;

/// Script code for a seek's follow-up order.
constexpr uint32_t choose_seek = 8;

/// First argument of a formation-span query.
constexpr int32_t span_mode = 1;

/// Second argument when stepping off a formation.
constexpr int32_t span_step = 2;

/// Second argument when a seek checks its slot.
constexpr int32_t span_seek = 4;

/// Limit word of a formation-standby order.
constexpr int32_t limit_standby = -1;

/// Limit word of a ground-formation order.
constexpr int32_t limit_formation = -3;

/// Faces of one attack die.
constexpr uint32_t dice_face = 4;

/// Faces of the mine's short reroll.
constexpr uint32_t roll_three = 3;

/// Faces of the mine's longer reroll, before adding one.
constexpr uint32_t roll_twenty = 0x14;

/// Faces of the mine's idle roll.
constexpr uint32_t roll_fifty = 0x32;

/// Faces of the mine's tail wait, before adding two.
constexpr uint32_t roll_thirty = 0x1e;

/// Faces of a seek's short wait, before adding fifteen.
constexpr uint32_t roll_sleep = 0xf;

/// Faces of the roll that clears a seek's formation mark.
constexpr uint32_t roll_ten = 0xa;

/// Faces of a step-off wait, before adding seven.
constexpr uint32_t roll_seven = 7;

/// Faces of a heading draw.
constexpr uint32_t roll_heading = 0x10000;

/// Faces of the first wander radius.
constexpr uint32_t roll_far = 0x640;

/// Faces of the second wander radius.
constexpr uint32_t roll_near = 0x140;

/// Ticks added to a mine's tail wait and to a step-off wait's draw.
constexpr int32_t sleep_added = 2;

/// Ticks added to a step-off wait. The draw uses roll_seven.
constexpr int32_t sleep_step = 7;

/// Ticks added to a seek's short wait. The draw uses roll_sleep.
constexpr int32_t sleep_seek = 0xf;

/// A feature word at or above this is not an index.
constexpr uint16_t feature_word_limit = 0xfffa;

/// A feature word of this value steps back to the anchor cell.
constexpr uint16_t feature_word_back = 0xfffe;

/// A feature word of this value means the point has no feature.
constexpr uint16_t feature_word_none = 0xffff;

int32_t trunc_extended(Extended value) {
    if (value.significand == 0 || value.exponent < 0 || value.exponent >= 63)
        return 0;
    const uint64_t magnitude = value.significand >> static_cast<uint32_t>(63 - value.exponent);
    const auto bits = static_cast<int64_t>(magnitude);
    const auto signed_bits = value.negative ? -bits : bits;
    return static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>(signed_bits)));
}

template <typename Function>
Function need(Function function, const char* name) {
    if (function == nullptr)
        not_implemented(name);
    return function;
}

uint32_t draw(ReclaimEnv& env, uint32_t bound) {
    if (env.random_state == nullptr)
        not_implemented("random state");
    return game_math::random_bounded(*env.random_state, bound);
}

int32_t half_toward_zero(int32_t value) {
    if (value < 0)
        value = static_cast<int32_t>(static_cast<uint32_t>(value) + 1u);
    return value >> 1;
}

int32_t half_sum_toward_zero(int32_t left, int32_t right) {
    const auto sum =
        static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
    return half_toward_zero(sum);
}

int32_t snap_cell(int32_t value) {
    const uint32_t mask = ~((1u << cell_shift) - 1u);
    return static_cast<int32_t>(static_cast<uint32_t>(value) & mask);
}

int16_t high_word(int32_t value) {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> height_shift);
}

Extended square_of(int32_t value) {
    const Extended wide = game_math::to_extended(value);
    return game_math::multiply(wide, wide, Precision::bits_64);
}

int32_t trunc_root(int32_t x, int32_t y, int32_t z, bool third) {
    Extended sum = game_math::add(square_of(x), square_of(y), Precision::bits_64);
    if (third)
        sum = game_math::add(sum, square_of(z), Precision::bits_64);
    const Extended root = game_math::square_root(sum, Precision::bits_64);
    return trunc_extended(root);
}

int32_t scaled_footprint(const KingdomsUnitDef& definition, double scale) {
    const auto fx = static_cast<int32_t>(definition.footprint_x);
    const auto fz = static_cast<int32_t>(definition.footprint_z);
    const Extended sum = game_math::add(square_of(fx), square_of(fz), Precision::bits_64);
    const Extended root = game_math::square_root(sum, Precision::bits_64);
    const Extended scaled =
        game_math::multiply(root, game_math::to_extended(scale), Precision::bits_64);
    return trunc_extended(scaled);
}

uint16_t turn_step(const KingdomsUnitDef& definition, uint16_t mode) {
    const int32_t rate = static_cast<int32_t>(definition.turn_in_place_rate);
    int32_t factor = 0;
    if ((mode & motion_road) != 0)
        factor = definition.road_multiplier;
    else if ((mode & motion_water) != 0)
        factor = definition.water_multiplier;
    else
        return static_cast<uint16_t>(rate);
    const Extended product = game_math::multiply(
        game_math::to_extended(rate), game_math::to_extended(factor), Precision::bits_64
    );
    const Extended scaled = game_math::multiply(
        product, game_math::to_extended(1.0 / turn_divisor), Precision::bits_64
    );
    return static_cast<uint16_t>(trunc_extended(scaled));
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

UnitOrder* order_from(ReclaimEnv& env, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    UnitOrder* order = need(env.hooks.order_at, "order at")(env.hooks.context, ref);
    if (order == nullptr)
        not_implemented("order at");
    return order;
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
    return need(env.hooks.script_index, "script index")(env.hooks.context, name);
}

UnitOrder* make_order(ReclaimEnv& env, const OrderBuild& build) {
    UnitOrder* order =
        need(env.hooks.allocate_order, "allocate order")(env.hooks.context, order_record_bytes);
    if (order == nullptr)
        return nullptr;
    return need(env.hooks.construct_order, "construct order")(env.hooks.context, *order, build);
}

void queue_order(ReclaimEnv& env, KingdomsUnit& unit, UnitOrder* order) {
    need(env.hooks.queue_order, "queue order")(env.hooks.context, unit, order);
}

bool keep_order(ReclaimEnv& env, UnitOrder* order) {
    if (order == nullptr)
        not_implemented("null order");
    if (order->kind != 0)
        return true;
    need(env.hooks.destroy_order, "destroy order")(env.hooks.context, *order);
    need(env.hooks.release_order, "release order")(env.hooks.context, order);
    return false;
}

void sleep_order(ReclaimEnv& env, UnitOrder& order, int32_t ticks) {
    need(env.hooks.sleep_order, "sleep order")(env.hooks.context, order, ticks);
}

int32_t* order_point(UnitOrder& order) {
    return &order.pos_x;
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
    need(env.hooks.set_activity, "set activity")(
        env.hooks.context, unit, static_cast<uint8_t>(activity_mask), enable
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
    UnitOrder& order,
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
    features::FeatureAnimation* anim =
        need(env.hooks.feature_animation, "feature animation")(env.hooks.context, anim_index);
    if (anim == nullptr)
        return 2;
    need(env.hooks.store_decompose_time, "store decompose time")(
        env.hooks.context, *anim, decompose_time
    );
    return 2;
}

int32_t resurrect_approach(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    const KingdomsFeature& feature,
    int32_t* point
) {
    need(env.hooks.clear_weapon_busy, "clear weapon busy")(
        env.hooks.context, unit, weapon_slot_count
    );
    const double energy = static_cast<double>(feature.energy) + energy_bonus;
    order.count = game_math::truncate_low32(energy);
    const uint32_t rolled = draw(env, feature.height);
    const int32_t ground = need(env.hooks.ground_height, "ground height")(env.hooks.context, point);
    point[1] = static_cast<int32_t>(
        static_cast<uint32_t>(static_cast<int32_t>(rolled) + ground) << height_shift
    );
    const uint16_t facing = game_math::direction(unit.pos_x - point[0], unit.pos_z - point[2]);
    const auto delta = static_cast<int32_t>(static_cast<uint16_t>(facing - unit.heading));
    need(env.hooks.apply_heading, "apply heading")(env.hooks.context, unit, order, delta);
    if (unit.motion == 0)
        not_implemented("motion");
    const uint16_t mode =
        need(env.hooks.motion_word, "motion word")(env.hooks.context, unit.motion);
    if (turn_step(definition, mode) == 0)
        return 1;
    const uint16_t again = game_math::direction(unit.pos_x - point[0], unit.pos_z - point[2]);
    OrderBuild build{};
    build.kind = kind_named(env, "FacingNoFormation");
    build.count = static_cast<int32_t>(again);
    UnitOrder* made = make_order(env, build);
    queue_order(env, unit, made);
    order.state = 1;
    return 1;
}

void orbit_add(ReclaimEnv& env, int32_t& x, int32_t& z, int32_t magnitude) {
    const auto heading = static_cast<uint16_t>(draw(env, roll_heading));
    x += -game_math::sine_scaled(heading, magnitude);
    z += -game_math::cosine_scaled(heading, magnitude);
}

int32_t mine_tail(ReclaimEnv& env, UnitOrder& order) {
    order.pieces |= pieces_reclaim;
    const int32_t ticks = static_cast<int32_t>(draw(env, roll_thirty)) + sleep_added;
    sleep_order(env, order, ticks);
    return 1;
}

bool corner_used(int32_t x, int32_t y, int32_t z) {
    return x != 0 || y != 0 || z != 0;
}

int32_t clamped_x(const UnitOrder& order, int32_t pos) {
    if (order.span_a > pos)
        return order.span_a;
    if (order.span_d < pos)
        return order.span_d;
    return pos;
}

int32_t clamped_z(const UnitOrder& order, int32_t pos) {
    if (order.span_c > pos)
        return order.span_c;
    if (order.span_f < pos)
        return order.span_f;
    return pos;
}

int32_t seek_wait(ReclaimEnv& env, KingdomsUnit& unit, UnitOrder& order, uint32_t command) {
    if ((command & command_roll) != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        if (target != nullptr && target->motion == 0) {
            const int32_t ticks = static_cast<int32_t>(draw(env, roll_sleep)) + sleep_seek;
            sleep_order(env, order, ticks);
            return 1;
        }
    }
    if (unit.motion != 0) {
        need(env.hooks.place_order, "place order")(
            env.hooks.context, order, &unit_from(env, order.target)->pos_x, order.extra, order.count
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
    const uint32_t pair = unit.flags & flag_pair;
    const KingdomsWeaponSlot* weapon_at = unit.weapons;
    for (int32_t slot = 0; slot < weapon_slot_count; ++slot, ++weapon_at) {
        const KingdomsWeaponSlot& weapon = *weapon_at;
        if (weapon.weapon == 0 || (weapon.flags & slot_live) == 0)
            continue;
        const uint32_t held =
            need(env.hooks.weapon_hold, "weapon hold")(env.hooks.context, weapon.weapon);
        if ((held & weapon_hold_bit) != 0)
            continue;
        if (filter && pair < flag_pair && static_cast<uint32_t>(slot) != (unit.flags >> 30))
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
    UnitOrder& order,
    KingdomsUnit& target,
    uint8_t kind,
    const int32_t* position,
    bool clear_pieces
) {
    need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
    OrderBuild build{};
    build.kind = kind;
    build.subject = &target;
    build.position = position;
    UnitOrder* made = make_order(env, build);
    if (made == nullptr)
        not_implemented("null order");
    if (made->kind == 0) {
        need(env.hooks.destroy_order, "destroy order")(env.hooks.context, *made);
        need(env.hooks.release_order, "release order")(env.hooks.context, made);
        return 8;
    }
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
    UnitOrder& order,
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
    const KingdomsFeature* feature =
        need(env.hooks.feature_def, "feature definition")(env.hooks.context, index);
    if (feature == nullptr)
        not_implemented("feature definition");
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
            env.hooks.context, unit.script, "MaybeBuilding"
        );
        need(env.hooks.bind_feature, "bind feature")(env.hooks.context, order, cell, footprint);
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
        point[0] = (foot_x + cell_x * 2) << aim_shift;
        point[2] = (foot_z + cell_z * 2) << aim_shift;
        return resurrect_approach(env, unit, definition, order, *feature, point);
    }
    if (order.state == 2) {
        const int32_t gated =
            need(env.hooks.gate_order, "gate order")(env.hooks.context, unit, order, pieces_hold);
        if (gated == 1)
            activity(env, unit, static_cast<uint32_t>(gated));
        return gated;
    }
    if (order.state == 3 || order.state == 4)
        return resurrect_hold(env, game, unit, order, feature->decompose_time);
    need(env.hooks.send_feature, "send feature")(env.hooks.context, unit, order_point(order));
    activity(env, unit, 0);
    return 5;
}

int32_t sim_order_reclaim(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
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
        need(env.hooks.aim_order, "aim order")(env.hooks.context, order, point, aim_reclaim);
        order.pieces = pieces_reclaim;
        return 1;
    }
    if (order.state != 2)
        return 7;
    int32_t found[3] = {};
    const int32_t hit = need(env.hooks.nearest_reclaim, "nearest reclaim")(
        env.hooks.context, unit, &order.span_a, &order.span_d, found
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
    const uint8_t kind = need(env.hooks.choose_script, "choose script")(
        env.hooks.context, choose_reclaim, unit, nullptr, order_point(order), 0
    );
    if (kind == 0)
        return 8;
    OrderBuild build{};
    build.kind = kind;
    build.position = order_point(order);
    UnitOrder* made = make_order(env, build);
    queue_order(env, unit, made);
    order.state = 1;
    sleep_order(env, order, 1);
    return 2;
}

int32_t sim_step_off_formation(
    ReclaimEnv& env, KingdomsUnit& unit, UnitOrder& order, [[maybe_unused]] uint32_t command
) noexcept {
    const int32_t outside =
        need(env.hooks.within_span, "within span")(env.hooks.context, unit, span_mode, span_step);
    if (outside != 0) {
        OrderBuild build{};
        build.extra = limit_standby;
        build.limit = limit_standby;
        build.kind = kind_named(env, "Move_Ground_FormationStandby");
        UnitOrder* made = make_order(env, build);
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
            env.hooks.context, unit, weapon_slot_count
        );
        order.pieces |= pieces_watch;
        sleep_order(env, order, 1);
        return 1;
    }
    if (order.state != 1)
        return 7;
    KingdomsUnit* subject = need(env.hooks.find_subject, "find subject")(env.hooks.context, unit);
    if (subject != nullptr) {
        const int32_t reached = need(env.hooks.reach_subject, "reach subject")(
            env.hooks.context, unit, subject, 0, &unit.pos_x, 1, 0
        );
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
    UnitOrder& order,
    uint32_t command
) noexcept {
    if (order.state == 0) {
        if (unit.motion == 0)
            return 7;
        need(env.hooks.set_weapon_busy, "set weapon busy")(
            env.hooks.context, unit, weapon_slot_count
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
    if ((unit.flags & move_mask) == 0)
        return mine_tail(env, order);
    KingdomsUnit* subject = need(env.hooks.find_subject, "find subject")(env.hooks.context, unit);
    bool follow = false;
    if (subject != nullptr) {
        if ((unit.flags & move_mask) != move_ground) {
            follow = true;
        } else {
            const auto dx = static_cast<int32_t>(high_word(subject->pos_x)) -
                            static_cast<int32_t>(order.mark_x);
            const auto dz = static_cast<int32_t>(high_word(subject->pos_z)) -
                            static_cast<int32_t>(order.mark_z);
            const int32_t distance = trunc_root(dx, dz, 0, false);
            if (distance < static_cast<int32_t>(definition.maneuver_leash))
                follow = true;
            else {
                order.count = 0;
                order.extra = 0;
            }
        }
    }
    if (follow) {
        const uint8_t kind = need(env.hooks.choose_script, "choose script")(
            env.hooks.context, choose_mine, unit, subject, nullptr, 0
        );
        if (kind != 0) {
            need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
            OrderBuild build{};
            build.kind = kind;
            build.subject = subject;
            build.extra = static_cast<int32_t>((unit.flags & move_mask) == move_ground);
            build.limit = (unit.flags & move_mask) == move_ground
                              ? static_cast<int32_t>(definition.maneuver_leash)
                              : 0;
            UnitOrder* made = make_order(env, build);
            if (!keep_order(env, made))
                return 5;
            made->mark_x = order.mark_x;
            made->mark_z = order.mark_z;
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
    if ((unit.flags & move_mask) == move_ground) {
        const auto magnitude = static_cast<int32_t>(draw(env, definition.maneuver_leash))
                               << height_shift;
        point[0] = static_cast<int32_t>(order.mark_x) << height_shift;
        point[2] = static_cast<int32_t>(order.mark_z) << height_shift;
        point[1] = unit.pos_y;
        orbit_add(env, point[0], point[2], magnitude);
        need(env.hooks.aim_order, "aim order")(env.hooks.context, order, point, aim_leash);
    } else {
        const auto magnitude = static_cast<int32_t>(draw(env, roll_far) + draw(env, roll_near))
                               << height_shift;
        point[0] = unit.pos_x;
        point[1] = unit.pos_y;
        point[2] = unit.pos_z;
        orbit_add(env, point[0], point[2], magnitude);
        need(env.hooks.aim_order, "aim order")(env.hooks.context, order, point, aim_wander);
    }
    order.count = 1;
    return mine_tail(env, order);
}

int32_t sim_order_attack_special(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    uint32_t command
) noexcept {
    if ((command & command_unlink) != 0) {
        need(env.hooks.clear_area, "clear area")(
            env.hooks.context, reinterpret_cast<uint8_t*>(&order.callback_method), 0
        );
    } else if (order.target != 0) {
        KingdomsUnit* target = unit_from(env, order.target);
        if (!alive_unit(*target) || order_bit(*target))
            need(env.hooks.clear_area, "clear area")(
                env.hooks.context, reinterpret_cast<uint8_t*>(&order.callback_method), 0
            );
    }
    if (order.state > 1)
        return 7;
    if (order.state == 1) {
        if ((command & command_finish) != 0)
            return 5;
        if (order.next != 0 && alive_unit(unit) && !order_bit(unit) &&
            (unit.flags & unit_ready_bit) != 0 && unit.build_remaining == 0.f &&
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
        int32_t radius = (static_cast<int32_t>(unit.footprint_x) << footprint_shift) + order.count;
        KingdomsUnit* target = unit_from(env, order.target);
        const int32_t* point = &unit.pos_x;
        if (target != nullptr && alive_unit(*target)) {
            const int32_t grown =
                half_toward_zero(scaled_footprint(definition_of(env, *target), footprint_scale));
            radius += grown;
            point = &target->pos_x;
        }
        need(env.hooks.place_order, "place order")(
            env.hooks.context, order, point, radius * 3, radius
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
    int32_t radius = (static_cast<int32_t>(unit.footprint_x) << footprint_shift) + order.count;
    KingdomsUnit* target = unit_from(env, order.target);
    int32_t x = unit.pos_x;
    int32_t y = unit.pos_y;
    int32_t z = unit.pos_z;
    if (target != nullptr && alive_unit(*target)) {
        const int32_t grown = half_toward_zero(
            scaled_footprint(definition_of(env, *target), footprint_scale_negative)
        );
        radius -= grown;
        x = target->pos_x;
        y = target->pos_y;
        z = target->pos_z;
    }
    const auto magnitude = radius << height_shift;
    orbit_add(env, x, z, magnitude);
    order.pos_x = x;
    order.pos_y = y;
    order.pos_z = z;
    const uint8_t kind = kind_named(env, "VTOL_MOVE");
    need(env.hooks.bind_script, "bind script")(env.hooks.context, order, kind);
    return 0;
}

int32_t sim_order_move_seek_pickup(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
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
                need(env.hooks.delay_pair, "delay pair")(env.hooks.context, unit, 0);
                return 2;
            }
            order.marks |= mark_formation;
            OrderBuild build{};
            build.limit = limit_formation;
            build.kind = kind_named(env, "Move_Ground_Formation");
            UnitOrder* made = make_order(env, build);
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
            env.hooks.context, unit, weapon_slot_count
        );
        const auto wider = static_cast<int32_t>(
            target->footprint_x > target->footprint_z ? target->footprint_x : target->footprint_z
        );
        const auto own = static_cast<int32_t>(unit.footprint_x);
        order.count = (wider + own + near_pad) << footprint_shift;
        order.extra = (wider + own + far_pad) << footprint_shift;
        return 1;
    }
    KingdomsUnit* credit = unit_from(env, target->credit_unit);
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
            const int32_t reached = need(env.hooks.reach_subject, "reach subject")(
                env.hooks.context, unit, credit, 0, nullptr, 1, 0
            );
            if (reached != 0) {
                order.pieces = 0;
                return 3;
            }
            if ((unit.flags & unit_group_mask) != 0)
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
            const uint8_t kind = need(env.hooks.choose_script, "choose script")(
                env.hooks.context, choose_seek, unit, target, nullptr, 0
            );
            if (kind != 0) {
                const int32_t queued = seek_follow(env, unit, order, *target, kind, nullptr, true);
                if (queued == 3)
                    return 3;
                if (queued == 8)
                    return 8;
            }
        }
    }
    UnitOrder* current = nullptr;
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
                        OrderBuild build{};
                        build.kind = help;
                        build.subject = assisted;
                        build.position = order_point(*current);
                        UnitOrder* made = make_order(env, build);
                        if (made == nullptr)
                            not_implemented("null order");
                        if (made->kind != 0) {
                            queue_order(env, unit, made);
                            order.pieces = 0;
                            order.state = 1;
                            sleep_order(env, order, 1);
                            return 2;
                        }
                        need(env.hooks.destroy_order, "destroy order")(env.hooks.context, *made);
                        need(env.hooks.release_order, "release order")(env.hooks.context, made);
                    }
                }
            } else if (assist_script(env, kind, "RepairUnit")) {
                const int32_t match =
                    need(env.hooks.order_link_a, "order link")(env.hooks.context, unit, assisted);
                if (match != 0) {
                    need(env.hooks.prepare_follow, "prepare follow")(env.hooks.context, order, 0);
                    OrderBuild build{};
                    build.kind = kind;
                    build.subject = assisted;
                    build.position = order_point(*current);
                    UnitOrder* made = make_order(env, build);
                    if (made == nullptr)
                        not_implemented("null order");
                    if (made->kind != 0) {
                        queue_order(env, unit, made);
                        order.pieces = 0;
                        order.state = 1;
                        sleep_order(env, order, 1);
                        return 2;
                    }
                    need(env.hooks.destroy_order, "destroy order")(env.hooks.context, *made);
                    need(env.hooks.release_order, "release order")(env.hooks.context, made);
                }
            }
        }
    }
    if (unit.motion != 0) {
        const uint16_t mode =
            need(env.hooks.motion_word, "motion word")(env.hooks.context, unit.motion);
        if (turn_step(definition, mode) >= turn_gate) {
            const int32_t dx = unit.pos_x - target->pos_x;
            const int32_t dy = unit.pos_y - target->pos_y;
            const int32_t dz = unit.pos_z - target->pos_z;
            const int32_t distance = trunc_root(dx, dy, dz, true);
            const auto high = static_cast<int32_t>(high_word(distance));
            if (high <= order.extra && high >= order.count) {
                const uint16_t facing =
                    game_math::direction(unit.pos_x - target->pos_x, unit.pos_z - target->pos_z);
                OrderBuild build{};
                build.kind = kind_named(env, "Facing");
                build.count = static_cast<int32_t>(facing);
                UnitOrder* made = make_order(env, build);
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
