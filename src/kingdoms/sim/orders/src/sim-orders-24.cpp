// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.

#include "oa/kingdoms/sim/orders/construction_orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::orders {
namespace {

namespace game_math = oa::base::game_math;
using game_math::Extended;
using game_math::Precision;

static_assert(construction_orders_not_implemented.size() == 0);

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

uint32_t draw(ConstructionEnv& env, uint32_t bound) {
    if (env.random_state == nullptr)
        not_implemented("random state");
    return game_math::random_bounded(*env.random_state, bound);
}

KingdomsGame& match_of(ConstructionEnv& env) {
    if (env.game == nullptr)
        not_implemented("match");
    return *env.game;
}

bool matches_zero(float value) {
    return !(value < 0.f) && !(value > 0.f);
}

bool below_or_unordered(double value, double bound) {
    return !(value >= bound);
}

Extended square_of(int32_t value) {
    const Extended wide = game_math::to_extended(value);
    return game_math::multiply(wide, wide, Precision::bits_64);
}

int32_t chop_hypot(int32_t dx, int32_t dz) {
    const Extended sum = game_math::add(square_of(dx), square_of(dz), Precision::bits_64);
    return trunc_extended(game_math::square_root(sum, Precision::bits_64));
}

int32_t scaled_footprint(int16_t footprint_x, int16_t footprint_z, double scale) {
    const Extended sum = game_math::add(
        square_of(static_cast<int32_t>(footprint_x)),
        square_of(static_cast<int32_t>(footprint_z)),
        Precision::bits_64
    );
    const Extended root = game_math::square_root(sum, Precision::bits_64);
    const Extended scaled =
        game_math::multiply(root, game_math::to_extended(scale), Precision::bits_64);
    return trunc_extended(scaled);
}

int32_t reach_score(
    int32_t dx, int32_t dz, int16_t self_x, int16_t self_z, int16_t other_x, int16_t other_z
) {
    const int32_t distance = chop_hypot(dx, dz);
    const auto high =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(distance) >> 16));
    const int32_t positive = scaled_footprint(other_x, other_z, site_footprint_scale);
    const int32_t negative = scaled_footprint(self_x, self_z, site_footprint_scale_negative);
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
    const int32_t score = reach_score(
        unit.pos_x - other_x,
        unit.pos_z - other_z,
        unit.footprint_x,
        unit.footprint_z,
        other_fx,
        other_fz
    );
    return score <= static_cast<int32_t>(builder.build_distance);
}

float worker_amount(const KingdomsUnitDef& definition) {
    const Extended scaled = game_math::multiply(
        game_math::to_extended(static_cast<double>(definition.worker_time)),
        game_math::to_extended(worker_scale),
        Precision::bits_64
    );
    return static_cast<float>(game_math::to_double(scaled));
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
    const Extended product = game_math::multiply(
        game_math::to_extended(rate), game_math::to_extended(factor), Precision::bits_64
    );
    const Extended scaled = game_math::multiply(
        product, game_math::to_extended(1.0 / site_turn_divisor), Precision::bits_64
    );
    return static_cast<uint16_t>(trunc_extended(scaled));
}

struct Cells {
    int16_t x{};
    int16_t z{};
};

Cells cells_of(int32_t pos_x, int32_t pos_z, int16_t footprint_x, int16_t footprint_z) {
    const int32_t x =
        (pos_x - (static_cast<int32_t>(footprint_x) << site_footprint_shift) + cell_bias) >>
        site_cell_shift;
    const int32_t z =
        (pos_z - (static_cast<int32_t>(footprint_z) << site_footprint_shift) + cell_bias) >>
        site_cell_shift;
    return {static_cast<int16_t>(x), static_cast<int16_t>(z)};
}

void write_snapped(
    int32_t& pos_x, int32_t& pos_z, int16_t footprint_x, int16_t footprint_z, Cells cells
) {
    pos_x = (static_cast<int32_t>(footprint_x) + static_cast<int32_t>(cells.x) * 2)
            << site_footprint_shift;
    pos_z = (static_cast<int32_t>(footprint_z) + static_cast<int32_t>(cells.z) * 2)
            << site_footprint_shift;
}

uint32_t pack_words(int16_t low, int16_t high) {
    return static_cast<uint32_t>(static_cast<uint16_t>(low)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16);
}

uint32_t footprint_dword(const int16_t& footprint_x) {
    uint32_t packed = 0;
    std::memcpy(&packed, &footprint_x, sizeof packed);
    return packed;
}

uint32_t cell_dword(const KingdomsUnit& unit) {
    uint32_t packed = 0;
    std::memcpy(&packed, unit.cell, sizeof packed);
    return packed;
}

KingdomsUnit* unit_at(ConstructionEnv& env, uint32_t slot) {
    if (slot == 0)
        return nullptr;
    return need(env.hooks.unit_at, "unit at")(env.hooks.context, slot);
}

const KingdomsUnitDef& definition_of(ConstructionEnv& env, const KingdomsUnit& unit) {
    const KingdomsUnitDef* definition =
        need(env.hooks.definition_of, "unit definition")(env.hooks.context, unit);
    if (definition == nullptr)
        not_implemented("unit definition");
    return *definition;
}

const KingdomsUnitDef& definition_at(ConstructionEnv& env, int32_t index) {
    if (env.unit_defs == nullptr)
        not_implemented("unit definitions");
    return env.unit_defs[index];
}

KingdomsPlayer& seat_of(ConstructionEnv& env, const KingdomsUnit& unit) {
    KingdomsPlayer* seat = need(env.hooks.seat_of, "unit seat")(env.hooks.context, unit);
    if (seat == nullptr)
        not_implemented("unit seat");
    return *seat;
}

KingdomsPlayerPool& pool_of(ConstructionEnv& env, const KingdomsPlayer& seat) {
    KingdomsPlayerPool* pool = need(env.hooks.pool_of, "player pool")(env.hooks.context, seat);
    if (pool == nullptr)
        not_implemented("player pool");
    return *pool;
}

const KingdomsSide& side_of(ConstructionEnv& env, const KingdomsUnitDef& definition) {
    const KingdomsSide* side = need(env.hooks.side_of, "unit side")(env.hooks.context, definition);
    if (side == nullptr)
        not_implemented("unit side");
    return *side;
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

void retarget(ConstructionEnv& env, BuildOrder& order, uint8_t index) {
    need(env.hooks.retarget, "retarget")(env.hooks.context, order, index);
}

void queue_named(
    ConstructionEnv& env, const char* name, KingdomsUnit* subject, const uintptr_t* extra, int count
) {
    ScriptCall call{};
    call.name = name;
    call.index = script_index(env, name);
    call.one = script_queue_one;
    call.subject = subject;
    call.extra_count = count;
    for (int index = 0; index < count; ++index)
        call.extra[index] = extra[index];
    need(env.hooks.queue_script, "queue script")(env.hooks.context, call);
}

void store_cell(ConstructionEnv& env, BuildOrder& order, uint32_t first, uint32_t second) {
    need(env.hooks.store_cell, "store cell")(env.hooks.context, order, first, second);
}

void clear_bound(ConstructionEnv& env, BuildOrder& order, int32_t value) {
    need(env.hooks.clear_bound, "clear bound")(env.hooks.context, order, value);
}

void sleep_order(ConstructionEnv& env, BuildOrder& order, int32_t ticks) {
    need(env.hooks.sleep_order, "sleep order")(env.hooks.context, order, ticks);
}

void clear_weapon(ConstructionEnv& env, KingdomsUnit& unit) {
    need(env.hooks.clear_weapon, "clear weapon")(env.hooks.context, unit, weapon_slot);
}

void rebind(ConstructionEnv& env, BuildOrder& order, KingdomsUnit* placed) {
    need(env.hooks.rebind, "rebind")(
        env.hooks.context, reinterpret_cast<uint8_t*>(&order.callback_method), placed
    );
}

void raise_quiet(KingdomsUnit& unit, const KingdomsGame& game, uint32_t addend) {
    const uint32_t sum = game.sim_tick + addend;
    if (sum > unit.callback_cleared)
        unit.callback_cleared = sum;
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

bool dropped_target(const KingdomsUnit* target, const KingdomsUnitDef& definition) {
    if (feature_trait(definition))
        return false;
    return !alive_and_free(*target);
}

uint32_t park_word(ConstructionEnv& env, const KingdomsUnitDef& definition) {
    uint32_t sum = draw(env, roll_park);
    sum += draw(env, roll_park);
    sum += draw(env, roll_park);
    const uint32_t trait = (definition.trait_flags >> static_cast<uint32_t>(park_trait_shift)) & 1u;
    sum += (trait << 2) | 1u;
    return sum << park_shift;
}

void keep_order(ConstructionEnv& env, BuildOrder& order) {
    rebind(env, order, nullptr);
    sleep_order(env, order, wait_step);
}

bool face_target(
    ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, int32_t to_x, int32_t to_z
) {
    auto heading = need(env.hooks.heading_between, "heading between");
    const uint16_t aimed = heading(env.hooks.context, unit.pos_x, unit.pos_z, to_x, to_z);
    const auto delta = static_cast<uint32_t>(static_cast<uint16_t>(aimed - unit.heading));
    need(env.hooks.start_building, "start building")(env.hooks.context, unit, order, delta);
    const uint16_t step = turn_step(definition_of(env, unit), motion_word(env, unit));
    if (step == 0)
        return false;
    const uint16_t again = heading(env.hooks.context, unit.pos_x, unit.pos_z, to_x, to_z);
    BuildOrder* made =
        need(env.hooks.allocate_order, "allocate order")(env.hooks.context, build_order_bytes);
    if (made != nullptr) {
        need(env.hooks.fill_facing, "fill facing")(
            env.hooks.context, *made, "FacingNoFormation", again, nullptr
        );
    }
    need(env.hooks.attach_order, "attach order")(env.hooks.context, unit, made);
    return true;
}

int32_t mark_step(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, uint32_t pieces) {
    const int32_t marked = need(env.hooks.mark_unless_script_bit, "mark unless script bit")(
        env.hooks.context, unit, order, pieces
    );
    if (marked == 1)
        set_activity(env, unit, activity_bits, static_cast<uint32_t>(marked));
    return marked;
}

bool poor_pool(ConstructionEnv& env, KingdomsUnit& unit, const KingdomsUnitDef* income_def) {
    const KingdomsPlayer& seat = seat_of(env, unit);
    if (seat.occupied == 0 || seat.status != seat_ready || seat.index >= seat_limit)
        return false;
    const KingdomsGame& game = match_of(env);
    if (game.players[seat.index].units_live == 0)
        return false;
    if ((unit.flags & unit_pool_gate) == 0)
        return false;
    if (income_def != nullptr &&
        !below_or_unordered(static_cast<double>(income_def->mogrium_income), income_min))
        return false;
    const KingdomsPlayerPool& pool = pool_of(env, seat);
    return below_or_unordered(static_cast<double>(pool.ratio), pool_min);
}

uint32_t allow_count(ConstructionEnv& env, const KingdomsUnit& unit, uint16_t type) {
    const uint32_t count =
        need(env.hooks.count_type, "count type")(env.hooks.context, unit.seat_byte, type);
    return need(env.hooks.allow_type, "allow type")(env.hooks.context, unit.seat_byte, type, count);
}

void place_at(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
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

int32_t fail_closed(ConstructionEnv& env, KingdomsUnit& unit, const char* key) {
    if (key != nullptr)
        chatter(env, unit, key);
    return stop_with_activity(env, unit, 8);
}

int32_t build_blocked(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    if (order.limit == limit_wait_at)
        chatter(env, unit, "UNITCHATTER_WAITFORTARGETTOCLEAR");
    else if (order.limit > limit_give_up) {
        chatter(env, unit, "UNITCHATTER_TARGETBLOCKED");
        return 8;
    }
    order.limit += 1;
    sleep_order(env, order, wait_blocked);
    return 2;
}

int32_t build_state_0(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    run_script(env, unit, "MaybeBuilding");
    const KingdomsUnitDef& built = definition_at(env, order.count);
    const Cells cells = cells_of(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z);
    write_snapped(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z, cells);
    order.limit = 0;
    store_cell(env, order, pack_words(cells.x, cells.z), footprint_dword(built.footprint_x));
    order.pieces = pieces_site;
    return 1;
}

int32_t build_state_1(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    BuildOrder& order,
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
    write_snapped(order.pos_x, order.pos_z, built.footprint_x, built.footprint_z, cells);
    const uint32_t cell = pack_words(cells.x, cells.z);
    const uint32_t narrow[] = {footprint_probe, cell};
    if (need(env.hooks.test_footprint, "test footprint")(env.hooks.context, unit, narrow, 3) == 0) {
        const uint32_t wide[] = {footprint_probe, cell, footprint_wide, footprint_wide};
        if (need(env.hooks.test_footprint, "test footprint")(env.hooks.context, unit, wide, 5) == 0)
            order.limit += limit_reject;
        return build_blocked(env, unit, order);
    }
    clear_weapon(env, unit);
    if (poor_pool(env, unit, &built))
        return 8;
    need(env.hooks.snap_position, "snap position")(env.hooks.context, built, &order.pos_x);
    place_at(env, unit, order);
    KingdomsUnit* placed = unit_at(env, order.target);
    if (placed == nullptr) {
        const char* key = nullptr;
        if (allow_count(env, unit, static_cast<uint16_t>(order.count)) != 0)
            key = "UNITCHATTER_NOMOREUNITS";
        return fail_closed(env, unit, key);
    }
    const uintptr_t extra[] = {
        reinterpret_cast<uintptr_t>(&unit),
        0,
        0,
        0,
        0,
        0,
        0,
        0,
    };
    queue_named(env, "getbuilt", placed, extra, 8);
    if (face_target(env, unit, order, placed->pos_x, placed->pos_z))
        order.state = 1;
    return 1;
}

int32_t
build_state_3(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, KingdomsUnit& target) {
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

int32_t build_state_4(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    set_activity(env, unit, activity_bits, 0);
    if (order.extra != extra_keep)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    const uintptr_t extra[] = {0, 0, park_word(env, definition_of(env, unit))};
    queue_named(env, "PARK", target, extra, 3);
    keep_order(env, order);
    return 0;
}

int32_t
mobile_state_0(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, KingdomsUnit& target) {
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
    store_cell(env, order, cell_dword(target), footprint_dword(definition.footprint_x));
    order.pieces = pieces_approach;
    return 1;
}

int32_t
mobile_state_1(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, uint32_t flags) {
    KingdomsUnit* target = unit_at(env, order.target);
    if (target == nullptr)
        not_implemented("unit at");
    const KingdomsUnitDef& other = definition_of(env, *target);
    if ((flags & command_reach) != 0 && !within_reach(
                                            unit,
                                            target->pos_x,
                                            target->pos_z,
                                            other.footprint_x,
                                            other.footprint_z,
                                            definition_of(env, unit)
                                        )) {
        chatter(env, unit, "UNITCHATTER_CANNOTGETTHERE");
        return 8;
    }
    clear_bound(env, order, footprint_probe);
    if (matches_zero(target->build_remaining))
        return 5;
    clear_weapon(env, unit);
    if (face_target(env, unit, order, target->pos_x, target->pos_z))
        order.state = 1;
    return 1;
}

int32_t mobile_state_4(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    set_activity(env, unit, activity_bits, 0);
    order.pieces |= pieces_mobile_done;
    if (order.extra < extra_keep)
        return 5;
    KingdomsUnit* target = unit_at(env, order.target);
    const uintptr_t extra[] = {0, park_word(env, definition_of(env, unit))};
    queue_named(env, "PARK", target, extra, 2);
    retarget(env, order, script_index(env, "MobileBuild"));
    keep_order(env, order);
    return 0;
}

const KingdomsFeature& feature_record(ConstructionEnv& env, uint32_t id) {
    if (env.feature_defs == nullptr)
        not_implemented("feature definitions");
    return env.feature_defs[id & 0xffffu];
}

bool locate_feature(
    ConstructionEnv& env,
    BuildOrder& order,
    FeatureWords& over,
    FeatureWords& out,
    const KingdomsFeature*& feature
) {
    const uint32_t id = need(env.hooks.locate_feature, "locate feature")(
        env.hooks.context, &order.pos_x, &over, &out
    );
    if (static_cast<uint16_t>(id) == 0xffffu)
        return false;
    feature = &feature_record(env, id);
    return true;
}

const map::MapPlot* plot_at(ConstructionEnv& env, const int32_t* position) {
    return need(env.hooks.plot_at, "plot at")(env.hooks.context, position);
}

bool kind_byte(uint8_t kind) {
    return kind != 0;
}

bool classify_feature(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    const KingdomsUnitDef& builder = definition_of(env, unit);
    if (order.state == 0) {
        const map::MapPlot* plot = plot_at(env, &order.pos_x);
        if (kind_byte(need(env.hooks.resurrect_kind, "resurrect kind")(env.hooks.context, plot)) &&
            (builder.capability_flags & OA_KINGDOMS_CAP_CAN_RESURRECT) != 0) {
            order.limit = 0;
            return true;
        }
        plot = plot_at(env, &order.pos_x);
        if (kind_byte(need(env.hooks.animate_kind, "animate kind")(env.hooks.context, plot)) &&
            (builder.capability_flags & OA_KINGDOMS_CAP_CAN_ANIMATE) != 0) {
            order.limit = 1;
            return true;
        }
        set_activity(env, unit, activity_bits, 0);
        return false;
    }
    const map::MapPlot* plot = plot_at(env, &order.pos_x);
    if (order.limit == 0) {
        const bool resurrect =
            kind_byte(need(env.hooks.resurrect_kind, "resurrect kind")(env.hooks.context, plot)) &&
            (builder.capability_flags & OA_KINGDOMS_CAP_CAN_RESURRECT) != 0;
        if (resurrect)
            return true;
        set_activity(env, unit, activity_bits, 0);
        return false;
    }
    const bool animate =
        kind_byte(need(env.hooks.animate_kind, "animate kind")(env.hooks.context, plot)) &&
        (builder.capability_flags & OA_KINGDOMS_CAP_CAN_ANIMATE) != 0;
    if (animate)
        return true;
    set_activity(env, unit, activity_bits, 0);
    return false;
}

int32_t feature_state_0(
    ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, FeatureWords over, FeatureWords out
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

int32_t feature_state_1(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    BuildOrder& order,
    uint32_t flags,
    FeatureWords over,
    FeatureWords out,
    const KingdomsFeature& feature
) {
    if ((flags & command_reach) != 0)
        return 8;
    clear_weapon(env, unit);
    const int32_t point_x = (static_cast<int32_t>(out.x) + static_cast<int32_t>(over.x) * 2)
                            << site_footprint_shift;
    const int32_t point_z = (static_cast<int32_t>(out.z) + static_cast<int32_t>(over.z) * 2)
                            << site_footprint_shift;
    (void)draw(env, feature.height);
    (void)need(env.hooks.ground_height, "ground height")(env.hooks.context, point_x, point_z);
    if (face_target(env, unit, order, point_x, point_z))
        order.state = 1;
    return 1;
}

int32_t feature_time(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, uint16_t type) {
    const KingdomsUnitDef& built = definition_at(env, static_cast<int32_t>(type));
    Extended time = game_math::to_extended(static_cast<double>(built.build_time));
    if (order.limit == 0) {
        time =
            game_math::multiply(time, game_math::to_extended(resurrect_scale), Precision::bits_64);
    }
    const Extended worker = game_math::multiply(
        game_math::to_extended(static_cast<double>(definition_of(env, unit).worker_time)),
        game_math::to_extended(worker_scale),
        Precision::bits_64
    );
    const Extended ratio = game_math::divide(time, worker, Precision::bits_64);
    const Extended scaled =
        game_math::multiply(ratio, game_math::to_extended(extra_scale), Precision::bits_64);
    order.extra = trunc_extended(scaled);
    return 1;
}

int32_t feature_state_3(
    ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, const KingdomsFeature& feature
) {
    uint16_t type = 0;
    if (order.limit != 0)
        type = definition_of(env, unit).animate_type;
    else {
        char name[feature_name_scan];
        std::memcpy(name, feature.name, sizeof name);
        for (int32_t index = 0; index < feature_name_scan; ++index) {
            if (name[index] == feature_name_cut) {
                name[index] = '\0';
                break;
            }
        }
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

const map::MapPlot* animation_plot(ConstructionEnv& env, const map::MapPlot* plot) {
    if (plot == nullptr)
        return nullptr;
    const map::MapPlot* stepped = plot;
    if (stepped->feature >= site_feature_word_limit) {
        if (stepped->feature != feature_word_anchor)
            return nullptr;
        const int32_t steps = static_cast<int32_t>(stepped->back_z) * match_of(env).map_tiles_x +
                              static_cast<int32_t>(stepped->back_x);
        stepped -= steps;
    }
    const KingdomsGame& game = match_of(env);
    if (stepped->feature >= site_feature_word_limit ||
        static_cast<int32_t>(stepped->feature) >= game.feature_def_count ||
        (stepped->marks & plot_mark_anim) == 0)
        return nullptr;
    return stepped;
}

int32_t feature_state_4(
    ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, const KingdomsFeature& feature
) {
    const KingdomsPlayerPool& pool = pool_of(env, seat_of(env, unit));
    const Extended spent = game_math::multiply(
        game_math::to_extended(static_cast<double>(pool.ratio)),
        game_math::to_extended(extra_scale),
        Precision::bits_64
    );
    order.extra -= trunc_extended(spent);
    if (order.extra <= 0)
        return 1;
    const map::MapPlot* plot = animation_plot(env, plot_at(env, &order.pos_x));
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

int32_t feature_state_5(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    if (poor_pool(env, unit, nullptr))
        return 8;
    place_at(env, unit, order);
    KingdomsUnit* spawned = unit_at(env, order.target);
    if (spawned == nullptr) {
        const char* key = nullptr;
        if (allow_count(env, unit, static_cast<uint16_t>(order.count)) != 0)
            key = "UNITCHATTER_NOMOREUNITS";
        return fail_closed(env, unit, key);
    }
    const map::MapPlot* plot =
        need(env.hooks.anchored_plot, "anchored plot")(env.hooks.context, &order.pos_x);
    if (plot == nullptr)
        not_implemented("anchored plot");
    if (map::feature_index(match_of(env), *plot) >= site_feature_word_limit)
        return 8;
    features::FeatureAnimation* anim = feature_animation(env, *plot);
    if (anim != nullptr) {
        need(env.hooks.copy_anim_pose, "copy anim pose")(env.hooks.context, *anim, *spawned);
    }
    const map::MapPlot* marked = plot_at(env, &order.pos_x);
    need(env.hooks.mark_cell, "mark cell")(env.hooks.context, marked, footprint_probe);
    const KingdomsGame& game = match_of(env);
    if (need(env.hooks.mission_kind, "mission kind")(env.hooks.context, game.mission) ==
        mission_claim) {
        if (env.plots == nullptr)
            not_implemented("plots");
        const auto index = static_cast<int32_t>(plot - env.plots);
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

int32_t feature_state_6(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order) {
    if (order.limit == 0) {
        KingdomsUnit* target = unit_at(env, order.target);
        if (target == nullptr)
            not_implemented("unit at");
        const uint8_t facing = need(env.hooks.resurrect_heading, "resurrect heading")(
            env.hooks.context, unit, *target
        );
        if (facing != 0) {
            BuildOrder* made = need(env.hooks.allocate_order, "allocate order")(
                env.hooks.context, build_order_bytes
            );
            if (made != nullptr) {
                need(env.hooks.fill_facing, "fill facing")(
                    env.hooks.context, *made, nullptr, facing, target
                );
            }
            need(env.hooks.attach_order, "attach order")(env.hooks.context, unit, made);
        }
    }
    return stop_with_activity(env, unit, 5);
}

int32_t repair_distance(const KingdomsUnit& unit, const BuildOrder& order) {
    const auto unit_z =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16));
    const auto unit_x =
        static_cast<int32_t>(static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16));
    return chop_hypot(
        unit_x - static_cast<int32_t>(order.mark_x), unit_z - static_cast<int32_t>(order.mark_z)
    );
}

int32_t repair_wait(ConstructionEnv& env) {
    return static_cast<int32_t>(draw(env, roll_repair)) + repair_added;
}

int32_t repair_state_2(
    ConstructionEnv& env,
    KingdomsUnit& unit,
    BuildOrder& order,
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
        order.extra += repair_extra_step;
        if (order.extra > repair_extra_cap) {
            chatter(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL");
            return 8;
        }
        int32_t delay = wait_step;
        if (within) {
            order.extra += repair_extra_more;
            delay = repair_wait(env);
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
        clear_weapon(env, unit);
        if (face_target(env, unit, order, target.pos_x, target.pos_z))
            order.state = 2;
        return 1;
    }
    const Cells cells = cells_of(order.pos_x, order.pos_z, target.footprint_x, target.footprint_z);
    if (cells.x != target.cell[0] || cells.z != target.cell[1]) {
        order.state = 1;
        return 4;
    }
    order.pieces = pieces_approach;
    sleep_order(env, order, repair_wait(env));
    return 2;
}

int32_t
repair_state_4(ConstructionEnv& env, KingdomsUnit& unit, BuildOrder& order, KingdomsUnit& target) {
    const auto health = static_cast<uint32_t>(static_cast<int32_t>(target.health));
    if (health >= definition_of(env, target).max_damage)
        return 1;
    if ((target.flags & target_shift_mask) != 0) {
        need(env.hooks.clear_piece, "clear piece")(env.hooks.context, unit, order);
        order.extra += repair_extra_off;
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

} // namespace

int32_t sim_forward_script_bit(
    KingdomsUnit& unit, BuildOrder& order, uint32_t pieces, ConstructionEnv& env
) {
    return need(env.hooks.mark_unless_script_bit, "mark unless script bit")(
        env.hooks.context, unit, order, pieces
    );
}

int32_t
sim_order_build(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env) {
    if (unit.motion == 0)
        return 7;
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    const bool late = order.state > 1;
    if ((flags & site_command_abort) != 0 || (late && target == nullptr) ||
        (target != nullptr && dropped_target(target, definition_of(env, *target)))) {
        if (order.extra < extra_keep) {
            chatter(env, unit, "UNITCHATTER_CONSTRUCTIONTERMINATED");
            return stop_with_activity(env, unit, 8);
        }
        keep_order(env, order);
        return 0;
    }
    if (order.state > state_build_last)
        return 7;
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
        not_implemented("build state");
    }
}

int32_t sim_order_mobile_build(
    KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env
) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    if (target == nullptr || (flags & site_command_abort) != 0 ||
        dropped_target(target, definition_of(env, *target))) {
        if (order.extra < extra_keep) {
            chatter(env, unit, "UNITCHATTER_CONSTRUCTIONTERMINATED");
            return stop_with_activity(env, unit, 8);
        }
        retarget(env, order, script_index(env, "MobileBuild"));
        keep_order(env, order);
        return 0;
    }
    if (order.state > state_build_last)
        return 7;
    switch (order.state) {
    case 0:
        return mobile_state_0(env, unit, order, *target);
    case 1:
        return mobile_state_1(env, unit, order, flags);
    case 2:
        return mark_step(env, unit, order, pieces_mark_build);
    case 3:
        return build_state_3(env, unit, order, *target);
    case 4:
        return mobile_state_4(env, unit, order);
    default:
        not_implemented("mobile build state");
    }
}

int32_t sim_order_from_feature(
    KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env
) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    if (order.state > state_feature_last)
        return 7;
    const KingdomsFeature* feature = nullptr;
    FeatureWords over{};
    FeatureWords out{};
    if (order.state < state_feature_last) {
        if (!locate_feature(env, order, over, out, feature))
            return chat_and_stop(env, unit, "UNITCHATTER_RESURRECTFAILED", 8);
        if (!classify_feature(env, unit, order))
            return 8;
    }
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
    case 6:
        return feature_state_6(env, unit, order);
    default:
        not_implemented("feature state");
    }
}

int32_t
sim_order_repair(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env) {
    if ((flags & command_cancel) != 0)
        return stop_with_activity(env, unit, 5);
    KingdomsUnit* target = unit_at(env, order.target);
    if (target == nullptr || !alive_and_free(*target))
        return chat_and_stop(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL", 5);
    if (order.limit != 0 && repair_distance(unit, order) >= order.limit)
        return stop_with_activity(env, unit, 5);
    if ((target->flags & occupy_mask) != occupy_ground)
        return chat_and_stop(env, unit, "UNITCHATTER_REPAIRSUNSUCCESSFULL", 5);
    if (order.state > state_repair_last)
        return 7;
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
        store_cell(env, order, cell_dword(*target), footprint_dword(target->footprint_x));
        order.pieces = pieces_approach;
        sleep_order(env, order, repair_wait(env));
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
        not_implemented("repair state");
    }
}

} // namespace oa::kingdoms::sim::orders
