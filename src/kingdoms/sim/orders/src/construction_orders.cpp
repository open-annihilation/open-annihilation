// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"

#include "oa/kingdoms/sim/orders/order_text.hpp"

#include <algorithm>
#include <cmath>

#include <cstdint>
#include <cstring>
#include <limits>

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::wrap_sub;

namespace {

namespace game_math = oa::base::game_math;
constexpr game_math::SumOfSquares direct_squares{};
constexpr uint32_t health_changed = 0x800u;
constexpr uint8_t building_ready = 1;
constexpr uint32_t waiting_for_script = 4;
constexpr uint32_t help_or_repair = 8;

/// Construction stores the price as a float before capping it. Repair keeps
/// the unrounded product until the seat's balance is written.
template <typename Price>
double
charge_work(float amount, double change, const KingdomsUnitDef& type, KingdomsPlayerPool& pool) {
    const auto requested = static_cast<double>(type.build_rate) * type.build_cost * amount;
    pool.requested = static_cast<float>(pool.requested + requested);
    Price cost = static_cast<Price>(change * type.build_cost);
    if (cost > pool.level && cost > 0) {
        const double ratio = pool.level > 0 ? static_cast<double>(pool.level) / cost : 0;
        cost = static_cast<Price>(ratio * cost);
        change *= ratio;
    }
    pool.level = static_cast<float>(pool.level - cost);
    return change;
}

template <typename Pointer>
Pointer need(Pointer pointer, const char* name) {
    if (pointer == nullptr)
        not_implemented(name);
    return pointer;
}

uint32_t draw(ConstructionEnv& env, uint32_t bound) {
    return game_math::random_bounded(*need(env.random_state, "random state"), bound);
}

KingdomsGame& match_of(ConstructionEnv& env) {
    return *need(env.game, "match");
}

bool matches_zero(float value) {
    return !(value < 0.f) && !(value > 0.f);
}

int32_t reach_score(
    int32_t dx, int32_t dz, int16_t self_x, int16_t self_z, int16_t other_x, int16_t other_z
) {
    const uint32_t distance = game_math::distance(dx, dz, direct_squares);
    const auto high = static_cast<int16_t>(distance >> 16);
    const int32_t positive = game_math::truncate_low32(
        game_math::planar_length(other_x, other_z, direct_squares) * site_footprint_scale
    );
    const int32_t negative = game_math::truncate_low32(
        game_math::planar_length(self_x, self_z, direct_squares) * site_footprint_scale_negative
    );
    return negative - positive + high;
}

bool within_reach(
    const KingdomsUnit& unit,
    int32_t other_x,
    int32_t other_z,
    int16_t other_fx,
    int16_t other_fz,
    const KingdomsUnitDef& builder
) {
    const auto dx = static_cast<uint32_t>(unit.pos_x) - static_cast<uint32_t>(other_x);
    const auto dz = static_cast<uint32_t>(unit.pos_z) - static_cast<uint32_t>(other_z);
    const int32_t score = reach_score(
        static_cast<int32_t>(dx),
        static_cast<int32_t>(dz),
        unit.footprint_x,
        unit.footprint_z,
        other_fx,
        other_fz
    );
    return score <= static_cast<int32_t>(builder.build_distance);
}

float worker_amount(const KingdomsUnitDef& definition) {
    return static_cast<float>(static_cast<double>(definition.worker_time) * worker_scale);
}

uint16_t turn_step(const KingdomsUnitDef& definition, uint16_t mode) {
    const int32_t rate = static_cast<int32_t>(definition.turn_in_place_rate);
    int32_t factor = 0;
    if ((mode & site_motion_road) != 0)
        factor = definition.road_multiplier;
    else if ((mode & site_motion_water) != 0)
        factor = definition.water_multiplier;
    else
        return static_cast<uint16_t>(rate);
    const double product = static_cast<double>(rate) * factor;
    return static_cast<uint16_t>(game_math::truncate_low32(product / site_turn_divisor));
}

struct Cells {
    int16_t x{};
    int16_t z{};
};

Cells cells_of(int32_t pos_x, int32_t pos_z, int16_t footprint_x, int16_t footprint_z) {
    const auto axis = [](int32_t position, int16_t extent) {
        const uint32_t adjusted = static_cast<uint32_t>(position) -
                                  (static_cast<uint32_t>(extent) << site_footprint_shift) +
                                  cell_bias;
        return static_cast<int16_t>(static_cast<int32_t>(adjusted) >> site_cell_shift);
    };
    return {axis(pos_x, footprint_x), axis(pos_z, footprint_z)};
}

/// Center a footprint on the given cell.
int32_t snapped_axis(int16_t extent, int16_t cell) {
    return (static_cast<int32_t>(extent) + static_cast<int32_t>(cell) * 2) << site_footprint_shift;
}

/// Read the order's packed position by value.
map::CellPoint position_of(const KingdomsOrder& order) {
    return {order.pos_x, order.pos_y, order.pos_z};
}

uint32_t pack_words(int16_t low, int16_t high) {
    return static_cast<uint32_t>(static_cast<uint16_t>(low)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16);
}

KingdomsUnit* unit_at(ConstructionEnv& env, uint32_t slot) {
    if (slot == 0)
        return nullptr;
    return need(env.hooks.unit_at, "unit at")(env.hooks.context, slot);
}

const KingdomsUnitDef& definition_of(ConstructionEnv& env, const KingdomsUnit& unit) {
    const KingdomsUnitDef* definition =
        need(env.hooks.definition_of, "unit definition")(env.hooks.context, unit);
    return *need(definition, "unit definition");
}

const KingdomsUnitDef& definition_at(ConstructionEnv& env, int32_t index) {
    return need(env.unit_defs, "unit definitions")[index];
}

KingdomsPlayer& seat_of(ConstructionEnv& env, const KingdomsUnit& unit) {
    KingdomsPlayer* seat = need(env.hooks.seat_of, "unit seat")(env.hooks.context, unit);
    return *need(seat, "unit seat");
}

KingdomsPlayerPool& pool_of(ConstructionEnv& env, const KingdomsPlayer& seat) {
    KingdomsPlayerPool* pool = need(env.hooks.pool_of, "player pool")(env.hooks.context, seat);
    return *need(pool, "player pool");
}

const KingdomsSide& side_of(ConstructionEnv& env, const KingdomsUnitDef& definition) {
    const KingdomsSide* side = need(env.hooks.side_of, "unit side")(env.hooks.context, definition);
    return *need(side, "unit side");
}

uint16_t motion_word(ConstructionEnv& env, const KingdomsUnit& unit) {
    if (unit.motion == 0)
        not_implemented("motion");
    return need(env.hooks.motion_flags, "motion flags")(env.hooks.context, unit);
}

void set_activity(ConstructionEnv& env, KingdomsUnit& unit, uint32_t bits, uint32_t mode) {
    need(env.hooks.set_activity, "set activity")(env.hooks.context, unit, bits, mode);
}

void chatter(ConstructionEnv& env, KingdomsUnit& unit, const char* key) {
    need(env.hooks.unit_chatter, "unit chatter")(env.hooks.context, unit, key);
}

void run_script(ConstructionEnv& env, KingdomsUnit& unit, const char* name) {
    need(env.hooks.run_script, "run script")(env.hooks.context, unit, name);
}

uint8_t script_index(ConstructionEnv& env, const char* name) {
    return need(env.hooks.script_index, "script index")(env.hooks.context, name);
}

void retarget(ConstructionEnv& env, KingdomsOrder& order, uint8_t index) {
    need(env.hooks.retarget, "retarget")(env.hooks.context, order, index);
}

void queue_named(
    ConstructionEnv& env,
    const char* name,
    KingdomsUnit* subject,
    KingdomsUnit* builder,
    uint32_t delay
) {
    ScriptCall call{};
    call.name = name;
    call.index = script_index(env, name);
    call.one = script_queue_one;
    call.subject = subject;
    call.builder = builder;
    call.extra[1] = delay;
    need(env.hooks.queue_script, "queue script")(env.hooks.context, call);
}

void store_cell(ConstructionEnv& env, KingdomsOrder& order, uint32_t first, uint32_t second) {
    need(env.hooks.store_cell, "store cell")(env.hooks.context, order, first, second);
}

void clear_bound(ConstructionEnv& env, KingdomsOrder& order, int32_t value) {
    need(env.hooks.clear_bound, "clear bound")(env.hooks.context, order, value);
}

void sleep_order(ConstructionEnv& env, KingdomsOrder& order, int32_t ticks) {
    need(env.hooks.sleep_order, "sleep order")(env.hooks.context, order, ticks);
}

void clear_weapon(ConstructionEnv& env, KingdomsUnit& unit) {
    need(env.hooks.clear_weapon, "clear weapon")(env.hooks.context, unit, weapon_slot);
}

using BusyWork = oa::data::match_rules::OrdersWeaponsFreeWhileBusyStates;

/// Holds the weapons while the unit works, or lets them choose their own targets when
/// orders.weapons-free-while-busy names the work.
void hold_weapons(ConstructionEnv& env, KingdomsUnit& unit, BusyWork work) {
    if (env.rules.rules().orders.weapons_free_while_busy.states.contains(work))
        need(env.hooks.free_weapon, "free weapon")(env.hooks.context, unit, weapon_slot);
    else
        clear_weapon(env, unit);
}

void rebind(ConstructionEnv& env, KingdomsOrder& order, KingdomsUnit* placed) {
    need(env.hooks.rebind, "rebind")(env.hooks.context, order, placed);
}

void raise_quiet(KingdomsUnit& unit, const KingdomsGame& game, uint32_t addend) {
    const uint32_t sum = game.sim_tick + addend;
    const uint32_t previous = unit.callback_cleared;
    unit.callback_cleared = std::max(sum, previous);
}

void emit_effect(ConstructionEnv& env, uint32_t machine, int32_t first, int32_t second) {
    need(env.hooks.emit_effect, "emit effect")(env.hooks.context, machine, first, second);
}

void sparks(ConstructionEnv& env, const KingdomsUnit& builder, const KingdomsUnit& target) {
    emit_effect(env, builder.script_machine, 0, 0);
    emit_effect(env, target.script_machine, 1, 0);
}

int32_t stop_with_activity(ConstructionEnv& env, KingdomsUnit& unit, int32_t code) {
    set_activity(env, unit, activity_bits, 0);
    return code;
}

int32_t chat_and_stop(ConstructionEnv& env, KingdomsUnit& unit, const char* key, int32_t code) {
    chatter(env, unit, key);
    return stop_with_activity(env, unit, code);
}

bool alive_and_free(const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & unit_held) == 0;
}

bool feature_trait(const KingdomsUnitDef& definition) {
    return (definition.trait_flags & OA_KINGDOMS_TRAIT_FEATURE) != 0;
}

bool dropped_target(ConstructionEnv& env, const KingdomsUnit& target) {
    if (feature_trait(definition_of(env, target)))
        return false;
    return !alive_and_free(target);
}

uint32_t park_word(ConstructionEnv& env, const KingdomsUnitDef& definition) {
    uint32_t sum = draw(env, roll_park);
    sum += draw(env, roll_park);
    sum += draw(env, roll_park);
    const uint32_t trait = (definition.trait_flags >> static_cast<uint32_t>(park_trait_shift)) & 1u;
    sum += (trait << 2) | 1u;
    return sum << park_shift;
}

void keep_order(ConstructionEnv& env, KingdomsOrder& order) {
    rebind(env, order, nullptr);
    sleep_order(env, order, wait_step);
}

uint16_t heading_to(ConstructionEnv& env, const KingdomsUnit& unit, const map::CellPoint& to) {
    const map::CellPoint from{unit.pos_x, unit.pos_y, unit.pos_z};
    return need(env.hooks.heading_between, "heading between")(env.hooks.context, from, to);
}

/// Starts the builder's work script toward a point, without turning the unit.
void aim_work(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, const map::CellPoint& to
) {
    const uint16_t aimed = heading_to(env, unit, to);
    const auto delta = static_cast<uint32_t>(static_cast<uint16_t>(aimed - unit.heading));
    need(env.hooks.start_building, "start building")(env.hooks.context, unit, order, delta);
}

bool face_target(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, const map::CellPoint& to
) {
    aim_work(env, unit, order, to);
    const uint16_t step = turn_step(definition_of(env, unit), motion_word(env, unit));
    if (step == 0)
        return false;
    const uint16_t again = heading_to(env, unit, to);
    KingdomsOrder* made =
        need(env.hooks.allocate_order, "allocate order")(env.hooks.context, build_order_bytes);
    if (made != nullptr) {
        const uint8_t script = script_index(env, "FacingNoFormation");
        need(env.hooks.fill_order, "fill order")(env.hooks.context, *made, script, nullptr, again);
    }
    need(env.hooks.attach_order, "attach order")(env.hooks.context, unit, made);
    return true;
}

int32_t mark_step(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t pieces) {
    const auto result = sim_mark_unless_script_bit(unit, order, pieces);
    if (result != 1)
        return result;
    set_activity(env, unit, activity_bits, 1);
    return 1;
}

enum class PoolUse { field, factory };
constexpr double factory_pool_min = pool_min * (1.0 / 3.0);

bool poor_pool(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef* income_def,
    PoolUse use = PoolUse::field
) {
    const KingdomsPlayer& seat = seat_of(env, unit);
    if (seat.occupied == 0 || seat.status != seat_ready || seat.index >= seat_limit)
        return false;
    const KingdomsGame& game = match_of(env);
    if (game.players[seat.index].units_live == 0)
        return false;
    if ((unit.flags & unit_pool_gate) == 0)
        return false;
    if (income_def != nullptr &&
        std::isgreaterequal(static_cast<double>(income_def->mogrium_income), income_min))
        return false;
    const KingdomsPlayerPool& pool = pool_of(env, seat);
    const double ratio = pool.ratio;
    return use == PoolUse::factory ? ratio < factory_pool_min
                                   : !std::isgreaterequal(ratio, pool_min);
}

uint32_t allow_count(ConstructionEnv& env, const KingdomsUnit& unit, uint16_t type) {
    const uint32_t count =
        need(env.hooks.count_type, "count type")(env.hooks.context, unit.seat_byte, type);
    return need(env.hooks.allow_type, "allow type")(env.hooks.context, unit.seat_byte, type, count);
}

void place_at(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    PlaceCall call{};
    call.seat = unit.seat_byte;
    call.type = static_cast<uint16_t>(order.count);
    call.pos_x = order.pos_x;
    call.pos_y = order.pos_y;
    call.pos_z = order.pos_z;
    call.one_a = footprint_wide;
    call.one_b = footprint_wide;
    KingdomsUnit* placed = need(env.hooks.place_unit, "place unit")(env.hooks.context, call);
    rebind(env, order, placed);
}

int32_t failed_placement(ConstructionEnv& env, KingdomsUnit& unit, const KingdomsOrder& order) {
    if (allow_count(env, unit, static_cast<uint16_t>(order.count)) != 0)
        chatter(env, unit, "UNITCHATTER_NOMOREUNITS");
    return stop_with_activity(env, unit, 8);
}

int32_t build_blocked(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    const auto& kickout = env.rules.rules().orders.build_site_kickout;
    if (kickout.enabled && kickout.kickout) {
        const KingdomsUnitDef& built = definition_at(env, order.count);
        const Cells cells =
            cells_of(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z);
        need(env.hooks.clear_site, "clear site")(
            env.hooks.context, unit, built, pack_words(cells.x, cells.z)
        );
    }
    if (order.limit == limit_wait_at)
        chatter(env, unit, "UNITCHATTER_WAITFORTARGETTOCLEAR");
    else if (order.limit > (kickout.enabled ? kickout.retry_limit : limit_give_up)) {
        chatter(env, unit, "UNITCHATTER_TARGETBLOCKED");
        return 8;
    }
    order.limit += 1;
    sleep_order(env, order, wait_blocked);
    return 2;
}

int32_t build_state_0(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    run_script(env, unit, "MaybeBuilding");
    const KingdomsUnitDef& built = definition_at(env, order.count);
    const Cells cells = cells_of(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z);
    order.pos_x = snapped_axis(built.footprint_x, cells.x);
    order.pos_z = snapped_axis(built.footprint_z, cells.z);
    order.limit = 0;
    store_cell(
        env, order, pack_words(cells.x, cells.z), pack_words(built.footprint_x, built.footprint_z)
    );
    order.pieces = pieces_site;
    return 1;
}

int32_t build_state_1(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    KingdomsUnit* target
) {
    if (target != nullptr && alive_and_free(*target)) {
        if (matches_zero(target->build_remaining))
            return 5;
        retarget(env, order, script_index(env, "HelpBuild"));
        return 0;
    }
    const KingdomsUnitDef& builder = definition_of(env, unit);
    const KingdomsUnitDef& built = definition_at(env, order.count);
    if ((flags & command_reach) != 0 &&
        !within_reach(
            unit, order.pos_x, order.pos_z, built.footprint_x, built.footprint_z, builder
        )) {
        chatter(env, unit, "UNITCHATTER_CANNOTREACHCONSTRUCTION");
        return 8;
    }
    clear_bound(env, order, footprint_probe);
    const Cells cells = cells_of(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z);
    const uint32_t cell = pack_words(cells.x, cells.z);
    int32_t height{};
    const auto can_place = [&](bool allow_moving) {
        return map::map_test_move_cells(
                   built,
                   env.yard,
                   footprint_probe,
                   cell,
                   footprint_wide,
                   allow_moving,
                   height,
                   env.map_world,
                   env.footprint
               ) != 0;
    };
    if (!can_place(false)) {
        if (!can_place(true))
            order.limit = static_cast<int32_t>(static_cast<uint32_t>(order.limit) + limit_reject);
        return build_blocked(env, unit, order);
    }
    hold_weapons(env, unit, BusyWork::nanolathe);
    if (poor_pool(env, unit, &built))
        return 8;
    auto position = position_of(order);
    need(env.hooks.snap_position, "snap position")(env.hooks.context, built, position);
    order.pos_x = position.x;
    order.pos_y = position.y;
    order.pos_z = position.z;
    place_at(env, unit, order);
    KingdomsUnit* placed = unit_at(env, order.target);
    if (placed == nullptr)
        return failed_placement(env, unit, order);
    queue_named(env, "getbuilt", placed, &unit, 0);
    if (face_target(env, unit, order, {placed->pos_x, placed->pos_y, placed->pos_z}))
        order.state = 1;
    return 1;
}

int32_t build_state_3(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, KingdomsUnit& target
) {
    const float amount = worker_amount(definition_of(env, unit));
    const int32_t advanced =
        need(env.hooks.advance_build, "advance build")(env.hooks.context, unit, target, amount);
    if (advanced != 0)
        sparks(env, unit, target);
    raise_quiet(unit, match_of(env), quiet_build);
    if (matches_zero(target.build_remaining))
        return 1;
    sleep_order(env, order, wait_step);
    order.pieces |= pieces_working;
    return 2;
}

int32_t build_state_4(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    set_activity(env, unit, activity_bits, 0);
    if (order.extra != extra_keep)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    queue_named(env, "PARK", target, nullptr, park_word(env, definition_of(env, unit)));
    keep_order(env, order);
    return 0;
}

int32_t mobile_state_0(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, KingdomsUnit& target
) {
    if (unit.motion == 0)
        return 7;
    const int32_t reached =
        need(env.hooks.can_build_mobile, "can build mobile")(env.hooks.context, unit, target);
    if (reached == 0) {
        if (order.extra < extra_keep)
            return 8;
        retarget(env, order, script_index(env, "MobileBuild"));
        keep_order(env, order);
        return 0;
    }
    run_script(env, unit, "MaybeBuilding");
    const KingdomsUnitDef& definition = definition_of(env, target);
    store_cell(
        env,
        order,
        pack_words(target.cell[0], target.cell[1]),
        pack_words(definition.footprint_x, definition.footprint_z)
    );
    order.pieces = pieces_approach;
    return 1;
}

int32_t mobile_state_1(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    KingdomsUnit& target
) {
    const KingdomsUnitDef& other = definition_of(env, target);
    if ((flags & command_reach) != 0 && !within_reach(
                                            unit,
                                            target.pos_x,
                                            target.pos_z,
                                            other.footprint_x,
                                            other.footprint_z,
                                            definition_of(env, unit)
                                        )) {
        chatter(env, unit, "UNITCHATTER_CANNOTGETTHERE");
        return 8;
    }
    clear_bound(env, order, footprint_probe);
    if (matches_zero(target.build_remaining))
        return 5;
    hold_weapons(env, unit, BusyWork::help_build);
    if (face_target(env, unit, order, {target.pos_x, target.pos_y, target.pos_z}))
        order.state = 1;
    return 1;
}

int32_t mobile_state_4(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    set_activity(env, unit, activity_bits, 0);
    order.pieces |= pieces_mobile_done;
    if (order.extra < extra_keep)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    queue_named(env, "PARK", target, nullptr, park_word(env, definition_of(env, unit)));
    retarget(env, order, script_index(env, "MobileBuild"));
    keep_order(env, order);
    return 0;
}

const KingdomsFeature& feature_record(ConstructionEnv& env, uint16_t id) {
    return need(env.feature_defs, "feature definitions")[id];
}

const KingdomsFeature*
locate_feature(ConstructionEnv& env, KingdomsOrder& order, FeatureWords& over, FeatureWords& out) {
    const uint32_t id = need(env.hooks.locate_feature, "locate feature")(
        env.hooks.context, position_of(order), &over, &out
    );
    if (static_cast<uint16_t>(id) == 0xffffu)
        return nullptr;
    return &feature_record(env, static_cast<uint16_t>(id));
}

bool kind_byte(uint8_t kind) {
    return kind != 0;
}

bool classify_feature(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    const KingdomsUnitDef& builder = definition_of(env, unit);
    const auto plot = [&] {
        return map::map_plot_cell_at_world(match_of(env), env.plots, position_of(order));
    };
    const auto can_raise = [&] {
        const auto kind = need(env.hooks.resurrect_kind, "resurrect kind");
        return kind_byte(kind(env.hooks.context, plot())) &&
               (builder.capability_flags & OA_KINGDOMS_CAP_CAN_RESURRECT) != 0;
    };
    const auto can_animate = [&] {
        const auto kind = need(env.hooks.animate_kind, "animate kind");
        return kind_byte(kind(env.hooks.context, plot())) &&
               (builder.capability_flags & OA_KINGDOMS_CAP_CAN_ANIMATE) != 0;
    };
    if (order.state == 0) {
        if (can_raise()) {
            order.limit = 0;
            return true;
        }
        if (can_animate()) {
            order.limit = 1;
            return true;
        }
    } else if (order.limit == 0 ? can_raise() : can_animate()) {
        return true;
    }
    set_activity(env, unit, activity_bits, 0);
    return false;
}

int32_t feature_state_0(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    FeatureWords over,
    FeatureWords out
) {
    if (unit.motion == 0)
        return 7;
    if ((definition_of(env, unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        return 7;
    run_script(env, unit, "MaybeBuilding");
    store_cell(env, order, pack_words(over.x, over.z), pack_words(out.x, out.z));
    order.pieces = pieces_site;
    return 1;
}

/// Frees the weapons and picks a height on the feature to work at.
map::CellPoint feature_work_point(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    FeatureWords over,
    FeatureWords out,
    const KingdomsFeature& feature
) {
    clear_weapon(env, unit);
    map::CellPoint point{snapped_axis(out.x, over.x), 0, snapped_axis(out.z, over.z)};
    const uint32_t roll = draw(env, feature.height);
    const auto height = map::map_ground_height(match_of(env), env.plots, point);
    point.y = static_cast<int32_t>((static_cast<uint32_t>(height) + roll) << 16);
    return point;
}

int32_t feature_state_1(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    FeatureWords over,
    FeatureWords out,
    const KingdomsFeature& feature
) {
    if ((flags & command_reach) != 0)
        return 8;
    if (face_target(env, unit, order, feature_work_point(env, unit, over, out, feature)))
        order.state = 1;
    return 1;
}

int32_t
feature_time(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint16_t type) {
    const KingdomsUnitDef& built = definition_at(env, static_cast<int32_t>(type));
    double time = built.build_time;
    if (order.limit == 0)
        time *= resurrect_scale;
    const double worker = static_cast<double>(definition_of(env, unit).worker_time) * worker_scale;
    order.extra = game_math::truncate_low32((time / worker) * extra_scale);
    return 1;
}

int32_t feature_state_3(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, const KingdomsFeature& feature
) {
    uint16_t type;
    if (order.limit != 0)
        type = definition_of(env, unit).animate_type;
    else {
        char name[feature_name_scan];
        std::memcpy(name, feature.name, sizeof name);
        name[sizeof name - 1] = '\0';
        if (char* cut = std::strchr(name, feature_name_cut))
            *cut = '\0';
        type = need(env.hooks.definition_id, "definition id")(env.hooks.context, name);
    }
    order.count = static_cast<int32_t>(type);
    if (type == 0) {
        chatter(env, unit, "UNITCHATTER_RESURRECTFAILED");
        return stop_with_activity(env, unit, 8);
    }
    if (allow_count(env, unit, type) == 0)
        return stop_with_activity(env, unit, 8);
    return feature_time(env, unit, order, type);
}

features::FeatureAnimation* feature_animation(ConstructionEnv& env, const map::MapPlot& plot) {
    const auto index =
        static_cast<uint16_t>(plot.back_z | (static_cast<uint16_t>(plot.back_x) << 8));
    if (env.feature_anims == nullptr) {
        if (index != 0)
            not_implemented("feature animations");
        return nullptr;
    }
    return &env.feature_anims[index];
}

const map::MapPlot* animation_plot(ConstructionEnv& env, const KingdomsOrder& order) {
    const KingdomsGame& game = match_of(env);
    const auto* plot = map::map_plot_cell_follow_feature(game, env.plots, position_of(order));
    if (plot == nullptr || plot->feature >= map::feature_index_limit ||
        static_cast<int32_t>(plot->feature) >= game.feature_def_count ||
        (plot->marks & plot_mark_anim) == 0)
        return nullptr;
    return plot;
}

int32_t feature_state_4(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, const KingdomsFeature& feature
) {
    const KingdomsPlayerPool& pool = pool_of(env, seat_of(env, unit));
    const double spent = static_cast<double>(pool.ratio) * extra_scale;
    order.extra = wrap_sub(order.extra, game_math::truncate_low32(spent));
    if (order.extra <= 0)
        return 1;
    const map::MapPlot* plot = animation_plot(env, order);
    features::FeatureAnimation* anim = plot == nullptr ? nullptr : feature_animation(env, *plot);
    const uint32_t sparkle = side_of(env, definition_of(env, unit)).resurrect_sparkle;
    emit_effect(env, unit.script_machine, 0, static_cast<int32_t>(sparkle));
    if (anim != nullptr) {
        const uint32_t follow =
            need(env.hooks.anim_follow, "anim follow")(env.hooks.context, *anim);
        if (follow != 0)
            emit_effect(env, follow, 1, static_cast<int32_t>(sparkle));
    }
    raise_quiet(unit, match_of(env), quiet_build);
    order.pieces = pieces_raising;
    sleep_order(env, order, wait_step);
    if (anim != nullptr) {
        need(env.hooks.store_decompose, "store decompose")(
            env.hooks.context, *anim, feature.decompose_time
        );
    }
    return 2;
}

int32_t feature_state_5(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    if (poor_pool(env, unit, nullptr))
        return 8;
    place_at(env, unit, order);
    KingdomsUnit* spawned = unit_at(env, order.target);
    if (spawned == nullptr)
        return failed_placement(env, unit, order);
    const map::MapPlot* plot =
        map::map_plot_cell_follow_feature(match_of(env), env.plots, position_of(order));
    need(plot, "anchored plot");
    if (map::feature_index(match_of(env), *plot) >= map::feature_index_limit)
        return 8;
    features::FeatureAnimation* anim = feature_animation(env, *plot);
    if (anim != nullptr) {
        need(env.hooks.copy_anim_pose, "copy anim pose")(env.hooks.context, *anim, *spawned);
    }
    const map::MapPlot* marked =
        map::map_plot_cell_at_world(match_of(env), env.plots, position_of(order));
    need(env.hooks.mark_cell, "mark cell")(env.hooks.context, marked, footprint_probe);
    const KingdomsGame& game = match_of(env);
    if (need(env.hooks.mission_kind, "mission kind")(env.hooks.context, game.mission) ==
        mission_claim) {
        const auto index = static_cast<int32_t>(plot - env.plots.data());
        const int32_t tiles = game.map_tiles_x;
        FeatureCellNote note{};
        note.kind = feature_note_kind;
        note.code = feature_note_code;
        note.cell_x = static_cast<int16_t>(index % tiles);
        note.cell_z = static_cast<int16_t>(index / tiles);
        need(env.hooks.send_note, "send note")(
            env.hooks.context, seat_of(env, unit).directplay_id, note
        );
    }
    const KingdomsUnitDef& built = definition_of(env, *spawned);
    if (order.limit != 0) {
        spawned->health = static_cast<int16_t>(static_cast<uint16_t>(built.max_damage));
    } else {
        const auto word = static_cast<uint16_t>(built.max_damage / health_divisor);
        spawned->health = word == 0 ? health_floor : static_cast<int16_t>(word);
    }
    need(env.hooks.finish_spawn, "finish spawn")(
        env.hooks.context, unit, *spawned, footprint_probe
    );
    need(env.hooks.bind_effect, "bind effect")(env.hooks.context, *spawned, game.fx_purpledeath);
    return 1;
}

int32_t feature_state_6(ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order) {
    if (order.limit == 0) {
        KingdomsUnit* target = unit_at(env, order.target);
        const OrderChoiceHooks choice{
            .context = env.hooks.context,
            .script_index = env.hooks.script_index,
            .definition_of = env.hooks.definition_of,
            .seat_of = env.hooks.seat_of,
            .can_help_build = env.hooks.can_help_build,
            .can_repair = env.hooks.can_repair,
        };
        const uint8_t script = sim_choose_order_script(
            choice, match_of(env), {}, 0, help_or_repair, unit, target, nullptr, 0
        );
        if (script != 0) {
            KingdomsOrder* made = need(env.hooks.allocate_order, "allocate order")(
                env.hooks.context, build_order_bytes
            );
            if (made != nullptr) {
                need(env.hooks.fill_order, "fill order")(
                    env.hooks.context, *made, script, target, 0
                );
            }
            need(env.hooks.attach_order, "attach order")(env.hooks.context, unit, made);
        }
    }
    return stop_with_activity(env, unit, 5);
}

int32_t repair_distance(const KingdomsUnit& unit, const KingdomsOrder& order) {
    const auto unit_z =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16));
    const auto unit_x =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16));
    return static_cast<int32_t>(game_math::distance(
        unit_x - static_cast<int32_t>(order.mark_x),
        unit_z - static_cast<int32_t>(order.mark_z),
        direct_squares
    ));
}

int32_t retry_delay(ConstructionEnv& env) {
    return static_cast<int32_t>(draw(env, roll_repair)) + repair_added;
}

int32_t repair_state_2(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    KingdomsUnit& target
) {
    const bool within = within_reach(
        unit,
        target.pos_x,
        target.pos_z,
        target.footprint_x,
        target.footprint_z,
        definition_of(env, unit)
    );
    if ((target.flags & target_shift_mask) != 0) {
        order.extra = static_cast<int32_t>(static_cast<uint32_t>(order.extra) + repair_extra_step);
        if (order.extra > repair_extra_cap) {
            chatter(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL");
            return 8;
        }
        int32_t delay = wait_step;
        if (within) {
            order.extra =
                static_cast<int32_t>(static_cast<uint32_t>(order.extra) + repair_extra_more);
            delay = retry_delay(env);
        }
        sleep_order(env, order, delay);
        order.state = 1;
        return 4;
    }
    if ((flags & command_approach) != 0) {
        if (!within) {
            order.state = 1;
            return 4;
        }
        clear_bound(env, order, footprint_probe);
        hold_weapons(env, unit, BusyWork::repair);
        if (face_target(env, unit, order, {target.pos_x, target.pos_y, target.pos_z}))
            order.state = 2;
        return 1;
    }
    const Cells cells = cells_of(order.pos_x, order.pos_z, target.footprint_x, target.footprint_z);
    if (cells.x != target.cell[0] || cells.z != target.cell[1]) {
        order.state = 1;
        return 4;
    }
    order.pieces = pieces_approach;
    sleep_order(env, order, retry_delay(env));
    return 2;
}

int32_t repair_state_4(
    ConstructionEnv& env, KingdomsUnit& unit, KingdomsOrder& order, KingdomsUnit& target
) {
    const auto health = static_cast<uint32_t>(static_cast<int32_t>(target.health));
    if (health >= definition_of(env, target).max_damage)
        return 1;
    if ((target.flags & target_shift_mask) != 0) {
        need(env.hooks.clear_piece, "clear piece")(env.hooks.context, unit, order);
        order.extra = static_cast<int32_t>(static_cast<uint32_t>(order.extra) + repair_extra_off);
        order.state = 1;
        sleep_order(env, order, wait_step);
        return stop_with_activity(env, unit, 4);
    }
    raise_quiet(unit, match_of(env), quiet_repair);
    const float amount = worker_amount(definition_of(env, unit));
    const int32_t advanced = need(env.hooks.advance_repair, "advance repair")(
        env.hooks.context, unit, target, amount, repair_step_one
    );
    if (advanced != 0)
        sparks(env, unit, target);
    sleep_order(env, order, wait_step);
    order.pieces |= pieces_working;
    return 2;
}

/// Keeps going, or ends the order with this result, before a feature step runs.
constexpr int32_t feature_ready = 0;

/// Finds the feature under the order and checks that the builder may still raise it.
/// @return feature_ready, or the result that ends the order
int32_t check_feature(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    KingdomsOrder& order,
    FeatureWords& over,
    FeatureWords& out,
    const KingdomsFeature*& feature
) {
    feature = locate_feature(env, order, over, out);
    if (feature == nullptr)
        return chat_and_stop(env, unit, "UNITCHATTER_RESURRECTFAILED", 8);
    return classify_feature(env, unit, order) ? feature_ready : 8;
}

/// Steps of a flying builder's feature order.
enum FlyingFeature : uint8_t {
    flying_start,
    flying_approach,
    flying_aim,
    flying_mark,
    flying_choose,
    flying_circle,
    flying_wait,
    flying_raise,
    flying_place,
    flying_finish
};

/// Unit flags that keep a flying builder on its way to the next point of the circle.
constexpr uint32_t flying_under_way = 0xc;

/// One tick in this many a builder still under way turns to its next point.
constexpr uint32_t flying_wait_roll = 0x32;

/// Replaces the order's goal with a new flying one.
void fly_to(ConstructionEnv& env, KingdomsOrder& order, const StoredFlyingGoal& made) {
    need(env.hooks.attach_goal, "attach goal")(env.hooks.context, order, made.token);
}

StoredFlyingGoal
flying_goal(ConstructionEnv& env, const KingdomsOrder& order, const map::CellPoint& point) {
    return air_goal_at_point(*need(env.goals, "goal store"), order, point, env.goal_links);
}

} // namespace

void credit_built_feature(KingdomsUnit& unit) noexcept {
    constexpr uint8_t feature_credit = 9;
    unit.credit_state = feature_credit;
    unit.flags |= unit_held;
}

void sim_finish_construction(
    KingdomsUnit* builder, KingdomsUnit* target, int32_t mode, ConstructionEnv& env
) {
    const bool live = builder && (builder->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
    if ((!mode && !live) || !target || !(target->flags & OA_KINGDOMS_UNIT_ALIVE))
        return;
    auto& calls = env.hooks;
    if (live) {
        const auto& type = definition_of(env, *builder);
        const uint32_t caps = type.capability_flags;
        const bool allowed =
            (type.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) &&
            (!(caps & OA_KINGDOMS_CAP_BUILDER_LIMITED) ||
             build_list_has_type(
                 type, need(calls.build_ids, "build menu")(calls.context, type), target->type_index
             ));
        if (!allowed && !(caps & (OA_KINGDOMS_CAP_CAN_RESURRECT | OA_KINGDOMS_CAP_CAN_ANIMATE)) &&
            builder != target)
            return;
    }
    target->build_remaining = 0;
    target->flags |= health_changed;
    const auto local = [&] {
        const auto& seat = seat_of(env, *target);
        return seat.occupied && (seat.status == 1 || seat.status == 2);
    };
    if (local() && !(target->flags & OA_KINGDOMS_UNIT_STRUCTURE) && target->carrier)
        need(calls.carry_link, "carry link")(calls.context, *target, nullptr, -1, 1, 1);
    if (definition_of(env, *target).trait_flags & OA_KINGDOMS_TRAIT_ACTIVATE_WHEN_BUILT)
        set_activity(env, *target, 1, 1);
    if (feature_trait(definition_of(env, *target)))
        credit_built_feature(*target);
    if (local() && !mode)
        need(calls.send_complete, "send build complete")(calls.context, *builder, *target);
}

namespace {

/// Sends a healing hit of whole points and keeps what is left of one, both from 1/65536.
void heal_by(
    KingdomsUnit& source, KingdomsUnit& target, int32_t points, const BuildTransitions& transitions
) {
    constexpr int32_t healing = 12;
    const auto total =
        static_cast<uint32_t>(points) + (static_cast<uint32_t>(target.health_extra) << 8);
    const auto whole = static_cast<int16_t>(static_cast<uint16_t>(total >> 16));
    need(transitions.damage, "healing hit")(transitions.context, source, target, whole, healing, 0);
    target.health_extra = static_cast<uint8_t>(total >> 8);
}

/// What one step heals once the hacks have had their say, in 1/65536 of a hit point.
int32_t ruled_heal(int32_t points, bool charged, const oa::data::match_rules::RepairRules& rules) {
    using oa::data::match_rules::RepairRateMode;
    constexpr int32_t one = 1 << 16;
    constexpr int64_t most = std::numeric_limits<int32_t>::max();
    if (points <= 0)
        return points;
    if (rules.rate.enabled && rules.rate.mode == RepairRateMode::clamp_max_1)
        points = std::min(points, one);
    if (rules.rate.enabled && rules.rate.mode == RepairRateMode::clamp_min_1)
        points = std::max(points, one);
    if (rules.speed.enabled && charged)
        points = static_cast<int32_t>(std::min(int64_t{points} * rules.speed.multiplier, most));
    return points;
}

} // namespace

void sim_restore_health(KingdomsUnit& unit, int32_t points, const BuildTransitions& transitions) {
    heal_by(unit, unit, points, transitions);
}

int32_t sim_apply_scaled_repair(
    KingdomsUnit& builder,
    KingdomsUnit& target,
    float amount,
    uint8_t charge,
    const KingdomsUnitDef& type,
    KingdomsPlayerPool* pool,
    const BuildTransitions& transitions,
    const oa::data::match_rules::RepairRules& rules
) {
    if (static_cast<uint32_t>(static_cast<int32_t>(target.health)) >= type.max_damage)
        return 0;
    double work = static_cast<double>(amount) * type.build_rate;
    if (charge) {
        auto& seat = *need(pool, "repair mana pool");
        const double change = static_cast<double>(seat.ratio) * amount * type.build_rate;
        work = charge_work<double>(amount, change, type, seat);
    }
    const auto scaled = game_math::truncate_low32(type.max_damage * work * 65536.0);
    heal_by(builder, target, ruled_heal(scaled, charge != 0, rules), transitions);
    return 1;
}

int32_t sim_advance_build_remaining(
    KingdomsUnit& builder,
    KingdomsUnit& target,
    float amount,
    const KingdomsUnitDef& type,
    KingdomsPlayerPool& pool,
    const BuildTransitions& transitions
) {
    if (matches_zero(target.build_remaining))
        return 0;
    constexpr uint32_t construction_requested = 0x10000000u;
    const bool forward = amount >= 0;
    if (forward)
        target.dirty_bits |= construction_requested;
    const double work =
        forward ? static_cast<double>(amount) * pool.ratio : -static_cast<double>(amount);
    if (!(work > 0))
        return 0;
    double change = work * type.build_rate;
    const auto update_health = [&](double remaining) {
        const auto value = oa::base::game_math::truncate_low32((1.0 - remaining) * type.max_damage);
        target.health = static_cast<int16_t>(static_cast<uint16_t>(value));
        target.flags |= health_changed;
    };
    if (amount > 0) {
        change = charge_work<float>(amount, change, type, pool);
        target.build_remaining = static_cast<float>(target.build_remaining - change);
        if (!(target.build_remaining > 0)) {
            target.build_remaining = 0;
            target.health = static_cast<int16_t>(static_cast<uint16_t>(type.max_damage));
            need(transitions.finish, "finish construction")(
                transitions.context, builder, target, 0
            );
        } else {
            update_health(target.build_remaining);
        }
        return 1;
    }
    const double remaining = target.build_remaining + change;
    target.build_remaining = static_cast<float>(remaining);
    if (remaining >= 1.0) {
        target.health = 0;
        need(transitions.damage, "reclaim damage")(
            transitions.context, target, target, 30000, 11, 0
        );
        return 0;
    }
    update_health(remaining);
    const auto cost = static_cast<float>(change * type.build_cost);
    pool.level += cost;
    pool.total += cost;
    pool.produced += cost;
    return 0;
}

int32_t
sim_mark_unless_script_bit(const KingdomsUnit& unit, KingdomsOrder& order, uint32_t pieces) {
    if ((unit.script_bits & building_ready) == 0) {
        order.pieces = pieces | waiting_for_script;
        return 2;
    }
    return 1;
}

int32_t
sim_order_build(KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, ConstructionEnv& env) {
    if (unit.motion == 0)
        return 7;
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    if ((flags & site_command_abort) != 0 ||
        (target == nullptr ? order.state > 1 : dropped_target(env, *target))) {
        if (order.extra < extra_keep) {
            chatter(env, unit, "UNITCHATTER_CONSTRUCTIONTERMINATED");
            return stop_with_activity(env, unit, 8);
        }
        keep_order(env, order);
        return 0;
    }
    switch (order.state) {
    case 0:
        return build_state_0(env, unit, order);
    case 1:
        return build_state_1(env, unit, order, flags, target);
    case 2:
        return mark_step(env, unit, order, pieces_mark_build);
    case 3:
        return build_state_3(env, unit, order, *target);
    case 4:
        return build_state_4(env, unit, order);
    default:
        return 7;
    }
}

namespace {
constexpr uint32_t factory_on = 1;
constexpr uint32_t factory_activities = factory_on | activity_bits;
constexpr uint32_t factory_timer = 2;
constexpr uint32_t factory_work_events = 0x4a;
constexpr uint8_t first_retry = 5;
constexpr uint8_t retry_placement = 25;
constexpr uint8_t placement_step = 2;
constexpr int32_t cancel_damage = 30000;
constexpr int32_t cancel_kind = 11;

/// Consume one entry of a finite production run.
void consume_build(KingdomsOrder& order) {
    if (order.extra < extra_keep)
        order.extra = wrap_sub(order.extra, 1);
}

/// Tells whether the player holds a factory's production (orders.factory-repeat).
bool factory_paused(const ConstructionEnv& env, const KingdomsUnit& unit) {
    return env.factories != nullptr && env.factories->paused(unit.slot_index);
}

/// Keeps a held factory waiting, with the unit it has started as it is.
int32_t hold_factory(ConstructionEnv& env, KingdomsOrder& order) {
    sleep_order(env, order, wait_step);
    order.pieces |= factory_timer;
    return 2;
}

/// Queues the unit a repeating factory has just finished once more, as a click on its button does:
/// the last order for units takes it when it is for the same unit, and a new order goes last
/// otherwise. An endless run takes none.
void repeat_build(
    const ConstructionEnv& env,
    KingdomsUnit& unit,
    const KingdomsOrder& order,
    const FactoryHooks& hooks
) {
    if (env.factories == nullptr || !env.factories->repeating(unit.slot_index) ||
        order.extra >= extra_keep)
        return;
    need(hooks.queue_again, "queue a unit again")(
        hooks.context, unit, order.kind, static_cast<uint32_t>(order.count)
    );
}

/// Place a unit at the building's current construction piece.
int32_t factory_place(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    ConstructionEnv& env,
    OrderQueueEnv& queue,
    const FactoryHooks& hooks
) {
    const auto piece = need(hooks.query_piece, "QueryBuildInfo")(hooks.context, unit);
    const auto pos = need(hooks.position, "piece position")(hooks.context, unit, piece);
    order.pos_x = pos.x;
    order.pos_y = pos.y;
    order.pos_z = pos.z;
    const auto& type = definition_at(env, order.count);
    const auto cells = cells_of(pos.x, pos.z, type.footprint_x, type.footprint_z);
    int32_t height{};
    if (!map::map_test_move_cells(
            type,
            env.yard,
            footprint_probe,
            pack_words(cells.x, cells.z),
            static_cast<int32_t>(unit.flags & occupy_mask),
            0,
            height,
            env.map_world,
            env.footprint
        )) {
        sleep_order(env, order, retry_delay(env));
        order.pieces |= factory_timer;
        return 2;
    }
    if (poor_pool(env, unit, &type, PoolUse::factory))
        return 8;
    place_at(env, unit, order);
    auto* placed = unit_at(env, order.target);
    if (!placed) {
        if (!allow_count(env, unit, static_cast<uint16_t>(order.count))) {
            set_activity(env, unit, factory_activities, 0);
            return 8;
        }
        chatter(env, unit, "UNITCHATTER_NOMOREUNITS");
        order.state = first_retry;
        order.pieces |= factory_timer;
        sleep_order(env, order, wait_step);
        return 4;
    }
    need(hooks.carry, "carry link")(hooks.context, *placed, &unit, piece, 1, 1);
    queue_named(env, "getbuilt", unit_at(env, order.target), &unit, 0);
    set_activity(env, unit, activity_bits, 1);
    start_building_script(unit, 0, 0, queue);
    return 1;
}
} // namespace

int32_t audio_chatter_for_construction(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t flags,
    ConstructionEnv& env,
    OrderQueueEnv& queue,
    const FactoryHooks& hooks
) {
    const auto target = [&] { return unit_at(env, order.target); };
    if (flags & command_cancel) {
        if (order.target) {
            need(hooks.complete, "finish construction")(hooks.context, unit, target(), 0);
            need(hooks.damage, "reclaim damage")(
                hooks.context,
                unit,
                *need(target(), "cancelled unit"),
                cancel_damage,
                cancel_kind,
                0
            );
        }
        set_activity(env, unit, factory_activities, 0);
        return 5;
    }
    if ((flags & site_command_abort) ||
        (order.target && !alive_and_free(*need(target(), "building target")))) {
        chatter(env, unit, "UNITCHATTER_CONSTRUCTIONSTOPPED");
        consume_build(order);
        rebind(env, order, nullptr);
        return 0;
    }
    if (unit.flags & OA_KINGDOMS_UNIT_ARMED)
        need(hooks.refresh_weapons, "building weapons")(hooks.context, unit);
    switch (order.state) {
    case 0:
        rebind(env, order, nullptr);
        if (!(unit.flags & OA_KINGDOMS_UNIT_STRUCTURE))
            return 7;
        if (order.extra < 1) {
            set_activity(env, unit, factory_on, 0);
            return 5;
        }
        if (factory_paused(env, unit))
            return hold_factory(env, order);
        set_activity(env, unit, factory_on, 1);
        return 1;
    case 1:
        return sim_mark_unless_script_bit(unit, order, factory_timer);
    case placement_step:
        if (factory_paused(env, unit))
            return hold_factory(env, order);
        return factory_place(unit, order, env, queue, hooks);
    case 3: {
        auto* subject = target();
        if (!subject)
            return 7;
        // Another builder may still finish the unit, and it then leaves as usual.
        if (factory_paused(env, unit) && !matches_zero(subject->build_remaining))
            return hold_factory(env, order);
        const float amount = worker_amount(definition_of(env, unit));
        if (need(env.hooks.advance_build, "advance build")(
                env.hooks.context, unit, *subject, amount
            )) {
            need(hooks.nano_piece, "QueryNanoPiece")(hooks.context, unit);
            emit_effect(env, need(target(), "building target")->script_machine, 1, 0);
        }
        if (matches_zero(need(target(), "building target")->build_remaining))
            return 1;
        sleep_order(env, order, wait_step);
        order.pieces |= factory_work_events;
        return 2;
    }
    case 4:
        set_activity(env, unit, activity_bits, 0);
        need(hooks.complete, "finish construction")(hooks.context, unit, target(), 0);
        rebind(env, order, nullptr);
        repeat_build(env, unit, order, hooks);
        consume_build(order);
        return 0;
    case retry_placement:
        order.state = placement_step;
        return 4;
    default:
        if (order.state > retry_placement)
            return 7;
        order.pieces |= factory_timer;
        sleep_order(env, order, retry_delay(env));
        return 1;
    }
}

int32_t sim_order_mobile_build(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, ConstructionEnv& env
) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    if (target == nullptr || (flags & site_command_abort) != 0 || dropped_target(env, *target)) {
        if (order.extra < extra_keep) {
            chatter(env, unit, "UNITCHATTER_CONSTRUCTIONTERMINATED");
            return stop_with_activity(env, unit, 8);
        }
        retarget(env, order, script_index(env, "MobileBuild"));
        keep_order(env, order);
        return 0;
    }
    switch (order.state) {
    case 0:
        return mobile_state_0(env, unit, order, *target);
    case 1:
        return mobile_state_1(env, unit, order, flags, *target);
    case 2:
        return mark_step(env, unit, order, pieces_mark_build);
    case 3:
        return build_state_3(env, unit, order, *target);
    case 4:
        return mobile_state_4(env, unit, order);
    default:
        return 7;
    }
}

int32_t sim_order_from_feature(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, ConstructionEnv& env
) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    if (order.state >= state_feature_last)
        return order.state == state_feature_last ? feature_state_6(env, unit, order) : 7;
    FeatureWords over{};
    FeatureWords out{};
    const KingdomsFeature* feature{};
    if (const auto ended = check_feature(env, unit, order, over, out, feature))
        return ended;
    switch (order.state) {
    case 0:
        return feature_state_0(env, unit, order, over, out);
    case 1:
        return feature_state_1(env, unit, order, flags, over, out, *feature);
    case 2:
        return mark_step(env, unit, order, pieces_mark_feature);
    case 3:
        return feature_state_3(env, unit, order, *feature);
    case 4:
        return feature_state_4(env, unit, order, *feature);
    case 5:
        return feature_state_5(env, unit, order);
    default:
        return 7;
    }
}

int32_t sim_order_vtol_resurrect(
    KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, ConstructionEnv& env
) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    if (order.state >= flying_finish)
        return order.state == flying_finish ? feature_state_6(env, unit, order) : 7;
    FeatureWords over{};
    FeatureWords out{};
    const KingdomsFeature* feature{};
    if (const auto ended = check_feature(env, unit, order, over, out, feature))
        return ended;
    const auto position = position_of(order);
    switch (order.state) {
    case flying_start:
        if (unit.motion == 0 ||
            (definition_of(env, unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) == 0)
            return 7;
        run_script(env, unit, "MaybeBuilding");
        need(env.hooks.begin_flight, "begin flight")(env.hooks.context, unit, order, 0, 0);
        return 1;
    case flying_approach: {
        const auto made = flying_goal(env, order, position);
        const uint32_t reach = definition_of(env, unit).build_distance * 2u;
        air_goal_set_arrival_radius(made.goal, static_cast<int16_t>(reach));
        fly_to(env, order, made);
        order.pieces = pieces_site;
        return 1;
    }
    case flying_aim:
        if ((flags & command_reach) != 0)
            return 8;
        aim_work(env, unit, order, feature_work_point(env, unit, over, out, *feature));
        return 1;
    case flying_mark:
        return mark_step(env, unit, order, pieces_mark_feature);
    case flying_choose:
        return feature_state_3(env, unit, order, *feature);
    case flying_circle: {
        const auto pass = air_circling_point(
            *need(env.random_state, "random state"),
            {unit.pos_x, unit.pos_y, unit.pos_z},
            position,
            definition_of(env, unit).build_distance
        );
        const auto made = flying_goal(env, order, pass.point);
        air_goal_set_bearing(made.goal, pass.bearing);
        fly_to(env, order, made);
        order.state = flying_raise;
        return 4;
    }
    case flying_wait:
        if ((unit.flags & flying_under_way) != 0 && draw(env, flying_wait_roll) != 0)
            return 1;
        order.state = flying_circle;
        return 4;
    case flying_raise:
        if (feature_state_4(env, unit, order, *feature) == 1)
            return 1;
        order.state = flying_wait;
        return 4;
    default:
        return feature_state_5(env, unit, order);
    }
}

int32_t
sim_order_repair(KingdomsUnit& unit, KingdomsOrder& order, uint32_t flags, ConstructionEnv& env) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    if (target == nullptr || !alive_and_free(*target))
        return chat_and_stop(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL", 5);
    if (order.limit != 0 && repair_distance(unit, order) >= order.limit)
        return stop_with_activity(env, unit, 5);
    if ((target->flags & occupy_mask) != occupy_ground)
        return chat_and_stop(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL", 5);
    switch (order.state) {
    case 0:
        if (unit.motion == 0)
            return 7;
        if (need(env.hooks.can_repair, "can repair")(env.hooks.context, unit, *target) == 0) {
            chatter(env, unit, "UNITCHATTER_REPAIRMISSIONFAILED");
            return 8;
        }
        run_script(env, unit, "MaybeBuilding");
        order.extra = 0;
        return 1;
    case 1:
        order.pos_x = target->pos_x;
        order.pos_y = target->pos_y;
        order.pos_z = target->pos_z;
        store_cell(
            env,
            order,
            pack_words(target->cell[0], target->cell[1]),
            pack_words(target->footprint_x, target->footprint_z)
        );
        order.pieces = pieces_approach;
        sleep_order(env, order, retry_delay(env));
        return 1;
    case 2:
        return repair_state_2(env, unit, order, flags, *target);
    case 3:
        return mark_step(env, unit, order, pieces_mark_build);
    case 4:
        return repair_state_4(env, unit, order, *target);
    case 5:
        return stop_with_activity(env, unit, 5);
    default:
        return 7;
    }
}

} // namespace oa::kingdoms::sim::orders
