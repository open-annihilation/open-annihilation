// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Motion flags, one carried or ground step, and the movement-class grids.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/sim/air_flight_shared.hpp"
#include "oa/sim/movement_grid.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::movement {
namespace {

constexpr int32_t k_damp_shift = 16;
constexpr double k_half = 0.5;
constexpr double k_neg_half = -0.5;
constexpr double k_hundred = 100.0;
constexpr double k_percent_scale = 0.00152587890625;
constexpr double k_inv_65536 = 1.52587890625e-05;
constexpr int32_t k_class_walk = 32;
constexpr int32_t k_shore_count = 24;
constexpr int32_t k_slot_count = 24;
constexpr uint32_t k_near_lag = 10;
constexpr uint32_t k_far_lag = 0x96;
constexpr int32_t k_flyer_floor = 0x40000;
constexpr int32_t k_flyer_base = 0x10000;
constexpr int32_t k_grid_round = 7;
constexpr int32_t k_grid_shift = 3;
constexpr uint32_t k_position_written = 0x4000;
constexpr uint32_t k_road_bit = 0x800;
constexpr int k_road_shift = 11;
constexpr uint32_t k_drop_surface = 0xe7ff;
constexpr uint32_t k_band_clear = 0xfffffff3u;
constexpr uint32_t k_water_bit = 0x1000;
constexpr uint32_t k_blocked_bit = 4;
constexpr uint32_t k_mode_mask = 3;
constexpr uint32_t k_flag_keep = 0xe001;
constexpr int32_t k_open_depth = 10000;
constexpr int32_t k_closed_depth = -10000;
namespace flight = oa::sim::air_flight_shared;
constexpr uint32_t k_slope_open = 0xff;

[[noreturn]] void missing_record(const char* routine, const char* name) noexcept {
    std::fprintf(stderr, "%s: missing %s\n", routine, name);
    std::fflush(stderr);
    std::abort();
}

template <typename Function>
Function require_hook(Function function, const char* name) {
    if (function == nullptr) {
        not_implemented(name);
    }
    return function;
}

[[nodiscard]] int32_t mul_shift16(int32_t left, int32_t right) noexcept {
    const int64_t product = static_cast<int64_t>(left) * static_cast<int64_t>(right);
    return static_cast<int32_t>(product >> k_damp_shift);
}

[[nodiscard]] const KingdomsUnitDef* definition_of(const UnitLinks& links, const char* routine) {
    if (links.definition == nullptr) {
        missing_record(routine, "definition");
    }
    return links.definition;
}

[[nodiscard]] const KingdomsPlayer* seat_of(const UnitLinks& links, const char* routine) {
    if (links.seat == nullptr) {
        missing_record(routine, "seat");
    }
    return links.seat;
}

[[nodiscard]] const Motion*
named_motion(const KingdomsUnit& unit, const UnitLinks& links, const char* routine) {
    if (unit.motion == 0 || links.motion == nullptr) {
        missing_record(routine, "motion");
    }
    return links.motion;
}

[[nodiscard]] uint32_t window_slot(const UnitWindow& units, const KingdomsUnit& unit) noexcept {
    if (units.begin == nullptr || &unit < units.begin || &unit > units.end) {
        return 0;
    }
    return static_cast<uint32_t>(&unit - units.begin);
}

[[nodiscard]] int32_t length_of(int32_t first, int32_t second) noexcept {
    volatile double left = static_cast<double>(first);
    volatile double right = static_cast<double>(second);
    volatile double sum = left * left + right * right;
    volatile double root = std::sqrt(sum);
    return oa::base::game_math::truncate_low32(root);
}

[[nodiscard]] int32_t
three_way(uint16_t flags, int32_t plain, int32_t road, int32_t water) noexcept {
    if ((flags & k_road_bit) != 0) {
        return mul_shift16(road, plain);
    }
    if ((flags & k_water_bit) != 0) {
        return mul_shift16(water, plain);
    }
    return plain;
}

[[nodiscard]] int32_t clamp_percent(int32_t value, int32_t limit) noexcept {
    if (value < -limit) {
        return -limit;
    }
    if (value > limit) {
        return limit;
    }
    return value;
}

[[nodiscard]] int32_t percent_of(int32_t numerator, int32_t divisor, double half) noexcept {
    volatile double numer = static_cast<double>(numerator) * k_percent_scale;
    volatile double denom = static_cast<double>(divisor) * k_inv_65536;
    volatile double ratio = numer / denom;
    volatile double biased = ratio + half;
    return oa::base::game_math::truncate_low32(biased);
}

[[nodiscard]] uint32_t load_u32(const void* bytes) noexcept {
    uint32_t value = 0;
    std::memcpy(&value, bytes, sizeof value);
    return value;
}

void store_u32(void* bytes, uint32_t value) noexcept {
    std::memcpy(bytes, &value, sizeof value);
}

[[nodiscard]] int32_t
kept_word(const data::defs_movement::MovementClass& move_class, int index) noexcept {
    return static_cast<int32_t>(load_u32(move_class.kept + static_cast<std::size_t>(index) * 4u));
}

void store_kept_word(
    data::defs_movement::MovementClass& move_class, int index, int32_t value
) noexcept {
    store_u32(move_class.kept + static_cast<std::size_t>(index) * 4u, static_cast<uint32_t>(value));
}

void clear_triple(uint8_t* slot) noexcept {
    store_u32(slot, 0);
    store_u32(slot + 4, 0);
    store_u32(slot + 8, 0);
}

[[nodiscard]] int32_t grid_word_count(int32_t width, int32_t height) noexcept {
    const uint32_t groups =
        (static_cast<uint32_t>(height) + static_cast<uint32_t>(k_grid_round)) >> k_grid_shift;
    return static_cast<int32_t>(groups * static_cast<uint32_t>(width));
}

[[nodiscard]] uint32_t nibble_at(
    const data::defs_movement::MovementClass& move_class,
    const ClassGrid& grid,
    int32_t column,
    int32_t row,
    const char* routine
) {
    const int32_t group = row >> k_grid_shift;
    const uint32_t index =
        static_cast<uint32_t>(kept_word(move_class, 0)) * static_cast<uint32_t>(group) +
        static_cast<uint32_t>(column);
    const int32_t signed_index = static_cast<int32_t>(index);
    if (grid.cells.data() == nullptr || signed_index < 0 ||
        static_cast<std::size_t>(signed_index) >= grid.cells.size()) {
        missing_record(routine, "class_grid");
    }
    const uint32_t shift = (static_cast<uint32_t>(row) & 7u) * 4u;
    return (grid.cells[static_cast<std::size_t>(signed_index)] >> shift) & 7u;
}

void write_cost(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    int32_t column,
    int32_t row,
    uint32_t cost,
    const char* routine
) {
    // The caller has just read this cell. Reading it again cannot change the stored cost.
    (void)routine;
    map::map_store_packed_3bit(move_class, grid.cells.data(), column, row, cost);
}

[[nodiscard]] int32_t clamp_low(int32_t value) noexcept {
    return value < 0 ? 0 : value;
}

[[nodiscard]] int32_t clamp_high(int32_t value, uint32_t limit) noexcept {
    if (static_cast<uint32_t>(value) > limit) {
        return static_cast<int32_t>(limit);
    }
    return value;
}

[[nodiscard]] uint32_t packed_cell(const KingdomsUnit& unit) noexcept {
    return load_u32(unit.cell);
}

[[nodiscard]] uint32_t packed_footprint(const KingdomsUnit& unit) noexcept {
    return load_u32(&unit.footprint_x);
}

[[nodiscard]] void*
navigator_object(const Motion& motion, const LiveNavigator& live, const char* routine) {
    if (motion.navigator == 0 || live.object == nullptr) {
        missing_record(routine, "navigator");
    }
    return live.object;
}

void take_phase(KingdomsGame& game, const ClassMotionHooks& hooks, int32_t phase) {
    if (game.phase_timer.phase_marks == 0) {
        return;
    }
    require_hook(hooks.accumulate_phase, "accumulate_phase")(hooks.context, game, phase);
}

[[nodiscard]] int32_t scaled_rate(uint16_t rate, int32_t multiplier) noexcept {
    volatile double factor = static_cast<double>(multiplier);
    volatile double value = static_cast<double>(rate);
    volatile double product = factor * value;
    volatile double scaled = product * k_inv_65536;
    return oa::base::game_math::truncate_low32(scaled);
}

[[nodiscard]] int32_t
turn_divisor(uint16_t rate, uint16_t flags, const KingdomsUnitDef& def) noexcept {
    int32_t value = rate;
    if ((flags & k_road_bit) != 0) {
        value = scaled_rate(rate, def.road_multiplier);
    } else if ((flags & k_water_bit) != 0) {
        value = scaled_rate(rate, def.water_multiplier);
    }
    return value;
}

/// Reads and writes each packed coordinate by value.
struct MotionFields {
    /// Reads the centre in world coordinates.
    static flight::Vector position(const KingdomsUnit& unit) {
        return {unit.pos_x, unit.pos_y, unit.pos_z};
    }

    /// Stores the centre without changing the cell.
    static void set_position(KingdomsUnit& unit, flight::Vector point) {
        unit.pos_x = point[0];
        unit.pos_y = point[1];
        unit.pos_z = point[2];
    }

    /// Reads the displacement for this tick.
    static flight::Vector velocity(const Motion& motion) {
        return {motion.along, motion.cross, motion.lateral};
    }

    /// Stores the displacement in world axes.
    static void set_velocity(Motion& motion, flight::Vector value) {
        motion.along = value[0];
        motion.cross = value[1];
        motion.lateral = value[2];
    }

    /// Reads the width along each map axis.
    static flight::Cell footprint(const KingdomsUnit& unit) {
        return {unit.footprint_x, unit.footprint_z};
    }

    /// Records the tick of the last position or layer change.
    static void moved(Motion& motion, uint32_t tick) { motion.moved_tick = tick; }
};

struct GroundMap {
    KingdomsUnit& unit;
    const UnitLinks& links;
    const map::MapWorld& world;
    const map::FootprintHooks& footprint;
    static constexpr const char* routine = "sim_step_carried_or_ground";

    /// Tests moves for occupied local seats.
    bool local() const {
        const auto& seat = *seat_of(links, routine);
        return seat.occupied != 0 && (seat.status == 1 || seat.status == 2);
    }

    /// Checks the destination with only this unit allowed to overlap.
    bool can_occupy(flight::Cell cell, uint8_t mode) const {
        const auto& def = *definition_of(links, routine);
        const uint32_t packed = uint16_t(cell[0]) | (uint32_t(uint16_t(cell[1])) << 16);
        const uint8_t* yard = nullptr;
        if (def.bmcode == 0 && def.yard != 0)
            yard = require_hook(footprint.yard_bytes, "yard_bytes")(footprint.context, unit);
        int32_t height = 0;
        return map::map_test_move_cells(
                   def, yard, unit.slot_index, packed, mode, 0, height, world, footprint
               ) != 0;
    }

    /// Releases the previous footprint.
    void clear() const { map::map_clear_footprint_ids(unit, world, footprint); }

    /// Links the footprint and spatial grid together.
    void link() const { map::map_link_unit_plot(unit, world, footprint); }

    /// Reads the surface on the motion named by the unit.
    int32_t speed_limit() const {
        const auto flags = named_motion(unit, links, routine)->flags;
        const auto& def = *definition_of(links, routine);
        return three_way(flags, unit.speed_limit, def.road_multiplier, def.water_multiplier);
    }
};

} // namespace

void sim_damp_and_bank(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const int32_t delta[3]
) {
    constexpr double gravity_scale = 19.99877937137626;
    const int32_t vertical = oa::base::game_math::truncate_low32(game.gravity * gravity_scale);
    const auto& def = *definition_of(links, "sim_damp_and_bank");
    flight::Vector filtered{motion.damped_x, motion.damped_y, motion.damped_z};
    unit.bank = flight::attitude(
        unit, filtered, {delta[0], delta[1], delta[2]}, def.bank_scale, def.pitch_scale, vertical
    );
    motion.damped_x = filtered[0];
    motion.damped_y = filtered[1];
    motion.damped_z = filtered[2];
}

void sim_set_motion_mode(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    int32_t mode,
    const ClassMotionHooks& hooks
) {
    if ((motion.flags & k_mode_mask) == static_cast<uint32_t>(mode)) {
        return;
    }
    if (mode == 1) {
        motion.along = 0;
        motion.speed = 0;
        motion.cross = 0;
        motion.lateral = 0;
        const int32_t zero[3] = {};
        sim_damp_and_bank(motion, unit, game, links, zero);
        require_hook(hooks.send_activity, "send_activity")(hooks.context, unit, mode, 0);
    } else {
        require_hook(hooks.send_activity, "send_activity")(hooks.context, unit, 1, 1);
    }
    const uint16_t flags = motion.flags;
    const auto low = static_cast<uint16_t>(static_cast<uint8_t>(mode));
    motion.flags = static_cast<uint16_t>(((flags ^ low) & k_mode_mask) ^ flags);
}

void sim_step_flyer_velocity(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const script::calls::ScriptCallHooks& scripts
) {
    constexpr flight::FlightRules rules{flight::SteeringRounding::gain, 2};
    constexpr const char* routine = "sim_step_flyer_velocity";
    const auto aim = [&] {
        map::CellPoint goal{}, desired{};
        uint16_t heading{};
        void* object = navigator_object(motion, navigator, routine);
        require_hook(hooks.navigator_aim, "navigator_aim")(
            hooks.context, object, &goal, &desired, &heading
        );
        const auto& def = *definition_of(links, routine);
        const auto flags = named_motion(unit, links, routine)->flags;
        const auto scaled = [&](int32_t value) {
            return three_way(flags, value, def.road_multiplier, def.water_multiplier);
        };
        const int32_t limit = scaled(unit.speed_limit);
        const int32_t rate = scaled(def.acceleration);
        const int32_t acceleration = rate < limit ? rate : limit;
        const auto damping =
            oa::base::game_math::truncate_low32((double(acceleration) / limit) * flight::fixed_one);
        const bool outside = unit.held_altitude == game.altitude_limit;
        return flight::Steering{
            {goal.x, goal.y, goal.z},
            desired.x,
            desired.z,
            heading,
            acceleration,
            scaled(def.brake_rate),
            damping,
            outside
        };
    };
    const auto turn = [&](int16_t step) {
        script::calls::TurnStep state{};
        state.started_degrees = motion.started_degrees;
        script::calls::turn_direction(
            state, unit, *links.definition, links.motion->flags, step, 0, scripts
        );
        motion.turn = state.clamped_step;
        motion.started_degrees = state.started_degrees;
    };
    const auto bank = [&](const flight::Vector& change) {
        sim_damp_and_bank(motion, unit, game, links, change.data());
    };
    flight::step_velocity(unit, motion, rules, MotionFields{}, aim, turn, bank);
}

void sim_step_carried_or_ground(
    Motion& motion,
    KingdomsUnit& unit,
    const KingdomsGame& game,
    const UnitLinks& links,
    const ClassMotionHooks& hooks,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
) {
    if (unit.carrier != 0) {
        if (links.carrier == nullptr) {
            missing_record("sim_step_carried_or_ground", "carrier");
        }
        const KingdomsUnitDef* definition = definition_of(links, "sim_step_carried_or_ground");
        map::CellPoint piece{};
        const int32_t piece_index = unit.attach_piece;
        map::CellPoint* written = require_hook(hooks.piece_world_position, "piece_world_position")(
            hooks.context, &piece, *links.carrier, piece_index
        );
        if (written == nullptr) {
            missing_record("sim_step_carried_or_ground", "piece position");
        }
        int32_t place_x = written->x;
        int32_t place_y = written->y;
        int32_t place_z = written->z;
        if ((definition->trait_flags & OA_KINGDOMS_TRAIT_FLOATER) != 0) {
            const uint32_t line = definition->waterline;
            const uint32_t sea = game.sea_level;
            const auto water_y = static_cast<int32_t>(((line << 16) - line + sea) << 16);
            if (place_y <= water_y) {
                place_y = water_y;
            }
        }
        const uint32_t occupy = motion.flags & k_mode_mask;
        map::sim_move_unit_cell(unit, place_x, place_y, place_z, occupy, world, footprint);
        const float remaining = unit.build_remaining;
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & k_water_bit) == 0 &&
            !(remaining < 0.0f || remaining > 0.0f)) {
            PiecePose pose{};
            PiecePose* oriented = require_hook(hooks.piece_orientation, "piece_orientation")(
                hooks.context, &pose, *links.carrier, piece_index
            );
            if (oriented == nullptr) {
                missing_record("sim_step_carried_or_ground", "piece position");
            }
            unit.bank = static_cast<uint16_t>(oriented->bank_heading);
            unit.heading = static_cast<uint16_t>(oriented->bank_heading >> 16);
            unit.pitch = oriented->pitch;
        }
        if (links.carrier->motion != 0) {
            if (links.carrier_motion == nullptr) {
                missing_record("sim_step_carried_or_ground", "carrier motion");
            }
            motion.speed = links.carrier_motion->speed;
            motion.along = links.carrier_motion->along;
            motion.cross = links.carrier_motion->cross;
            motion.lateral = links.carrier_motion->lateral;
        } else {
            motion.speed = 0;
            motion.along = 0;
            motion.cross = 0;
            motion.lateral = 0;
        }
        unit.flags &= ~k_position_written;
        motion.flags = static_cast<uint16_t>(motion.flags & k_drop_surface);
        return;
    }
    constexpr flight::GroundRules rules{k_position_written, 8, 0x40000, 5};
    flight::integrate_unattached(
        unit, motion, game.sim_tick, rules, MotionFields{}, GroundMap{unit, links, world, footprint}
    );
}

void sim_set_move_rate(
    const Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const script::calls::ScriptCallHooks& scripts
) {
    const KingdomsUnitDef* definition = definition_of(links, "sim_set_move_rate");
    const bool flyer = (definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    int32_t band = 0;
    const bool stopped = motion.speed == 0 && motion.turn == 0;
    if ((motion.flags & k_blocked_bit) == 0 && unit.carrier == 0 && !stopped) {
        const int32_t measured = flyer ? length_of(motion.along, motion.lateral) : motion.speed;
        const uint16_t flags = named_motion(unit, links, "sim_set_move_rate")->flags;
        const int32_t first = three_way(
            flags,
            definition->move_rate_1,
            definition->road_multiplier,
            definition->water_multiplier
        );
        if (measured <= first) {
            band = 1;
        } else {
            const int32_t again = flyer ? length_of(motion.along, motion.lateral) : motion.speed;
            const int32_t second = three_way(
                flags,
                definition->move_rate_2,
                definition->road_multiplier,
                definition->water_multiplier
            );
            band = 2 + (again > second ? 1 : 0);
        }
    }
    const int32_t held = static_cast<int32_t>((unit.flags >> 2) & k_mode_mask);
    if (band == held) {
        return;
    }
    require_hook(scripts.start_named_script, "start_named_script")(
        scripts.context, unit.script, "MoveRate", 0, 1, 1, band, 0, 0, 0
    );
    unit.flags = (unit.flags & k_band_clear) | (static_cast<uint32_t>(band & 3) << 2);
}

int32_t sim_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if ((motion.flags & k_blocked_bit) != 0 || unit.carrier != 0) {
        return 0;
    }
    const int32_t length = length_of(motion.along, motion.lateral);
    const KingdomsUnitDef* definition = definition_of(links, "sim_speed_percent");
    const uint16_t flags = named_motion(unit, links, "sim_speed_percent")->flags;
    const int32_t limit = three_way(
        flags, unit.speed_limit, definition->road_multiplier, definition->water_multiplier
    );
    const int32_t raw = percent_of(length, limit, k_half);
    if (raw < 0) {
        return 0;
    }
    return clamp_percent(raw, static_cast<int32_t>(k_hundred));
}

int32_t
sim_signed_speed_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if ((motion.flags & k_blocked_bit) != 0 || unit.carrier != 0) {
        return 0;
    }
    const KingdomsUnitDef* definition = definition_of(links, "sim_signed_speed_percent");
    const uint16_t flags = named_motion(unit, links, "sim_signed_speed_percent")->flags;
    int32_t divisor = three_way(
        flags, unit.speed_limit, definition->road_multiplier, definition->water_multiplier
    );
    if ((definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) {
        const int32_t masked = divisor & ~3;
        if (masked < k_flyer_floor) {
            divisor = k_flyer_base + k_flyer_base;
        } else {
            const int32_t again = three_way(
                flags, unit.speed_limit, definition->road_multiplier, definition->water_multiplier
            );
            divisor = (again >> 2) + (again >> 2);
        }
    }
    const auto high = static_cast<int16_t>(static_cast<uint32_t>(motion.cross) >> 16);
    const double half = high < 0 ? k_neg_half : k_half;
    return clamp_percent(percent_of(motion.cross, divisor, half), static_cast<int32_t>(k_hundred));
}

int32_t
sim_turn_rate_percent(const Motion& motion, const KingdomsUnit& unit, const UnitLinks& links) {
    if (unit.carrier != 0) {
        return 0;
    }
    const KingdomsUnitDef* definition = definition_of(links, "sim_turn_rate_percent");
    const uint16_t flags = named_motion(unit, links, "sim_turn_rate_percent")->flags;
    const int32_t turn = turn_divisor(definition->turn_rate, flags, *definition);
    const int32_t standing = turn_divisor(definition->turn_in_place_rate, flags, *definition);
    const bool turn_wins = static_cast<uint16_t>(turn) > static_cast<uint16_t>(standing);
    const int32_t winner = turn_wins
                               ? turn_divisor(definition->turn_rate, flags, *definition)
                               : turn_divisor(definition->turn_in_place_rate, flags, *definition);
    const int32_t divisor = winner & 0xffff;
    const double half = motion.turn < 0 ? k_neg_half : k_half;
    volatile double numer = static_cast<double>(motion.turn) * k_hundred;
    volatile double denom = static_cast<double>(divisor);
    volatile double ratio = numer / denom;
    volatile double biased = ratio + half;
    return clamp_percent(
        oa::base::game_math::truncate_low32(biased), static_cast<int32_t>(k_hundred)
    );
}

Motion& sim_init_motion(
    Motion& motion,
    KingdomsUnit& unit,
    const UnitLinks& links,
    const NavigatorOffer& offer,
    const UnitWindow& units,
    const NavigatorHooks& navigator_hooks
) {
    (void)navigator_hooks;
    motion.along = 0;
    motion.speed = 0;
    motion.turn = 0;
    motion.started_degrees = 0;
    motion.cross = 0;
    motion.stamp = 0;
    motion.due = 0;
    motion.lateral = 0;
    motion.damped_x = 0;
    motion.damped_y = 0;
    motion.damped_z = 0;
    motion.flags = static_cast<uint16_t>((motion.flags & k_flag_keep) | 1u);
    const KingdomsUnitDef* definition = definition_of(links, "sim_init_motion");
    motion.movement_class = definition->movement_class;
    const KingdomsPlayer* seat = seat_of(links, "sim_init_motion");
    const bool remote = seat->occupied != 0 && seat->status == 3;
    const bool flyer = (definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    if (flyer && remote) {
        if (offer.remote_flyer == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_remote_vtol(*offer.remote_flyer, &unit, units);
    } else if (flyer) {
        if (offer.local_flyer == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_local_vtol(*offer.local_flyer, &unit, units);
    } else if (remote) {
        if (offer.remote == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_remote_path(*offer.remote, &unit, units);
    } else {
        if (offer.path == nullptr) {
            motion.navigator = 0;
            return motion;
        }
        path_init_path_navigator(*offer.path, &unit, units);
    }
    motion.navigator = 1;
    return motion;
}

void sim_step_motion(
    Motion& motion,
    KingdomsUnit& unit,
    KingdomsGame& game,
    const UnitLinks& links,
    const LiveNavigator& navigator,
    const ClassMotionHooks& hooks,
    const GroundHooks& ground,
    const script::calls::ScriptCallHooks& scripts,
    const map::PlotAtHooks& plots,
    const map::MapWorld& world,
    const map::FootprintHooks& footprint
) {
    const int32_t road = map::map_footprint_cells_marked(unit, plots) & 1;
    motion.flags = static_cast<uint16_t>(
        (motion.flags & ~k_road_bit) | (static_cast<uint32_t>(road) << k_road_shift)
    );
    const auto sea = static_cast<int16_t>(game.sea_level);
    const auto height = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_y) >> 16);
    if (height < sea) {
        motion.flags = static_cast<uint16_t>(motion.flags | k_water_bit);
    } else {
        motion.flags = static_cast<uint16_t>(motion.flags & ~k_water_bit);
    }
    take_phase(game, hooks, 0x26);
    require_hook(hooks.navigator_step, "navigator_step")(
        hooks.context, navigator_object(motion, navigator, "sim_step_motion")
    );
    take_phase(game, hooks, 0x29);
    const uint32_t query = require_hook(hooks.navigator_query, "navigator_query")(
        hooks.context, navigator_object(motion, navigator, "sim_step_motion")
    );
    if (query != 0 && game.sim_tick >= motion.due) {
        take_phase(game, hooks, 0x29);
        require_hook(hooks.orders_when_due, "orders_when_due")(hooks.context, motion, unit);
        take_phase(game, hooks, 0x19);
    }
    take_phase(game, hooks, 0x29);
    const KingdomsUnitDef* definition = definition_of(links, "sim_step_motion");
    if ((definition->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) {
        sim_step_flyer_velocity(motion, unit, game, links, navigator, hooks, scripts);
        take_phase(game, hooks, 0x27);
    } else {
        auto* seat = const_cast<KingdomsPlayer*>(links.seat);
        auto* named = const_cast<Motion*>(links.motion);
        sim_steer_toward_goal(
            motion, unit, named, *definition, seat, navigator, navigator, ground, scripts
        );
        take_phase(game, hooks, 0x28);
    }
    sim_step_carried_or_ground(motion, unit, game, links, hooks, world, footprint);
    sim_set_move_rate(motion, unit, links, scripts);
    script::calls::update_sfx_occupy(unit, *definition, game.sea_level, scripts);
}

data::defs_movement::MovementClass&
sim_init_movement_class(data::defs_movement::MovementClass& move_class) {
    sim_clear_movement_class(move_class);
    move_class.min_water_depth = static_cast<int16_t>(k_closed_depth);
    move_class.bad_min_water_depth = static_cast<int16_t>(k_closed_depth);
    move_class.name = 0;
    move_class.footprint_x = 0;
    move_class.footprint_z = 0;
    store_kept_word(move_class, 0, 0);
    store_kept_word(move_class, 1, 0);
    store_kept_word(move_class, 2, 0);
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    move_class.noted_unit = 0;
    move_class.max_water_depth = static_cast<int16_t>(k_open_depth);
    move_class.bad_max_water_depth = static_cast<int16_t>(k_open_depth);
    move_class.max_slope = static_cast<uint8_t>(k_slope_open);
    move_class.bad_slope = static_cast<uint8_t>(k_slope_open);
    move_class.max_water_slope = static_cast<uint8_t>(k_slope_open);
    move_class.bad_water_slope = static_cast<uint8_t>(k_slope_open);
    return move_class;
}

void sim_free_movement_class(data::defs_movement::MovementClass& move_class) {
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        const int offset = 0x31c - slot * 0x10;
        clear_triple(move_class.carried + offset);
    }
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        const int offset = 0x19c - slot * 0x10;
        clear_triple(move_class.carried + offset);
    }
    clear_triple(move_class.carried + 0x18);
    clear_triple(move_class.carried + 0x8);
}

data::defs_movement::MovementClass*
sim_find_movement_class(data::defs_movement::MovementTable& table, const char* name) {
    const int slot = data::defs_movement::find(&table, name);
    if (slot < 0 || slot >= k_class_walk) {
        return nullptr;
    }
    return &table.classes[slot];
}

void sim_alloc_class_grid(
    data::defs_movement::MovementClass& move_class, int32_t width, int32_t height, ClassGrid& grid
) {
    store_kept_word(move_class, 0, width);
    store_kept_word(move_class, 1, height);
    const int32_t count = grid_word_count(width, height);
    if (count == 0) {
        store_kept_word(move_class, 2, 0);
    } else if (count < 0 || grid.cells.size() < static_cast<std::size_t>(count)) {
        missing_record("sim_alloc_class_grid", "class_grid");
    } else {
        store_kept_word(move_class, 2, 1);
    }
    move_class.near_tick = 0;
    move_class.far_tick = 0;
    move_class.noted_unit = 0;
}

std::size_t sim_class_grid_words(int32_t width, int32_t height) {
    const int32_t count = grid_word_count(width, height);
    if (width < 0 || height < 0 || count < 0)
        missing_record("sim_class_grid_words", "class_grid");
    return static_cast<std::size_t>(count);
}

std::size_t sim_class_grid_line_size(const data::defs_movement::MovementClass& move_class) {
    const int32_t width = kept_word(move_class, 0);
    const int32_t height = kept_word(move_class, 1);
    if (width < 0 || height < 0 || move_class.footprint_x < 0 || move_class.footprint_z < 0)
        missing_record("sim_class_grid_line_size", "dimensions");
    return oa::sim::movement_grid::line_size(
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height),
        static_cast<uint32_t>(move_class.footprint_x),
        static_cast<uint32_t>(move_class.footprint_z)
    );
}

void sim_set_class_flag(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t x,
    uint32_t z,
    uint32_t blocked
) {
    const uint32_t stride = static_cast<uint32_t>(kept_word(move_class, 0));
    const uint32_t index = (z >> k_grid_shift) * stride + x;
    if (index >= grid.cells.size())
        missing_record("sim_set_class_flag", "class_grid");
    const uint32_t bit = 8u << ((z & 7u) * 4u);
    grid.cells[index] &= ~bit;
    if (static_cast<uint8_t>(blocked) != 0)
        grid.cells[index] |= bit;
}

void sim_fill_class_grid(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    std::span<uint8_t> line
) {
    if (line.size() < sim_class_grid_line_size(move_class))
        missing_record("sim_fill_class_grid", "line");
    const int32_t width = kept_word(move_class, 0);
    const int32_t height = kept_word(move_class, 1);
    if (grid.cells.size() < sim_class_grid_words(width, height))
        missing_record("sim_fill_class_grid", "class_grid");
    const auto stride = static_cast<uint32_t>(width);
    oa::sim::movement_grid::rebuild(
        stride,
        static_cast<uint32_t>(height),
        static_cast<uint32_t>(move_class.footprint_x),
        static_cast<uint32_t>(move_class.footprint_z),
        6,
        4,
        line,
        [&](uint32_t x, uint32_t z) {
            return map_classify_plot_cell(
                move_class, game, plots, features, static_cast<int32_t>(z * stride + x)
            );
        },
        [&](uint32_t x, uint32_t z) {
            return static_cast<uint8_t>(nibble_at(
                move_class,
                grid,
                static_cast<int32_t>(x),
                static_cast<int32_t>(z),
                "sim_fill_class_grid"
            ));
        },
        [&](uint32_t x, uint32_t z, uint8_t value, bool final_pass) {
            map::map_store_packed_3bit(
                move_class,
                grid.cells.data(),
                static_cast<int32_t>(x),
                static_cast<int32_t>(z),
                value
            );
            if (final_pass)
                sim_set_class_flag(move_class, grid, x, z, value == 0 ? 1u : 0u);
        }
    );
}

void sim_sample_passability(
    const data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t cell,
    uint32_t footprint,
    ClassPassability& samples
) {
    const int32_t width = kept_word(move_class, 0);
    const int32_t height = kept_word(move_class, 1);
    const auto [west, north, east, south] = oa::sim::movement_grid::changed_bounds(
        cell,
        footprint,
        move_class.footprint_x,
        move_class.footprint_z,
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height)
    );
    if (west >= east || north >= south) {
        return;
    }
    const int32_t count = grid_word_count(width, height);
    if (count <= 0 || grid.cells.size() < static_cast<std::size_t>(count)) {
        missing_record("sim_sample_passability", "class_grid");
    }

    const auto& world = samples.world;
    const int32_t columns = east - west;
    const int32_t rows = south - north;
    constexpr int32_t window_side = 11;
    if (columns <= window_side && rows <= window_side && move_class.footprint_x < 6 &&
        move_class.footprint_z < 6) {
        std::array<int32_t, window_side * window_side> grades{};
        map_fill_grade_window(
            move_class, west, north, columns, rows, grades, samples.window, world
        );
        std::size_t cursor = 0;
        for (int32_t row = north; row < south; ++row) {
            for (int32_t column = west; column < east; ++column) {
                map::map_store_packed_3bit(
                    move_class,
                    grid.cells.data(),
                    column,
                    row,
                    static_cast<uint32_t>(grades[cursor++])
                );
            }
        }
        return;
    }
    if (world.game == nullptr || world.plots == nullptr) {
        missing_record("sim_sample_passability", "map plot");
    }
    MoveMap terrain{};
    terrain.game = world.game;
    terrain.plots = world.plots;
    terrain.plot_count = static_cast<int32_t>(
        static_cast<uint32_t>(world.game->map_tiles_x) *
        static_cast<uint32_t>(world.game->map_tiles_y)
    );
    terrain.features = world.features;
    terrain.units = {world.units, world.units_end};
    terrain.definitions = world.definitions;
    terrain.definition_count = world.definition_count;
    terrain.motions = world.motions;
    terrain.motion_count = world.motion_count;
    for (int32_t row = north; row < south; ++row) {
        for (int32_t column = west; column < east; ++column) {
            const auto grade = map_score_rect_edges(move_class, column, row, terrain);
            map::map_store_packed_3bit(
                move_class, grid.cells.data(), column, row, static_cast<uint32_t>(grade)
            );
        }
    }
}

void sim_stamp_class_grids(
    std::span<const data::defs_movement::MovementClass, data::defs_movement::move_class_count>
        classes,
    uint32_t cell,
    uint32_t footprint,
    ClassPassability& samples
) {
    for (std::size_t slot = 0; slot < classes.size(); ++slot) {
        if (classes[slot].name != 0) {
            sim_sample_passability(classes[slot], samples.grids[slot], cell, footprint, samples);
        }
    }
}

void sim_lower_class_rect(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    uint32_t origin,
    uint32_t extent,
    uint32_t clear_interior
) {
    const int32_t origin_x = static_cast<int16_t>(origin);
    const int32_t origin_z = static_cast<int16_t>(origin >> 16);
    const int32_t extent_x = static_cast<int16_t>(extent);
    const int32_t extent_z = static_cast<int16_t>(extent >> 16);
    const int32_t raw_start_x = origin_x - move_class.footprint_x;
    const int32_t raw_start_z = origin_z - move_class.footprint_z;
    const int32_t raw_end_x = origin_x + extent_x + 1;
    const int32_t raw_end_z = origin_z + extent_z + 1;
    if (raw_start_x >= raw_end_x || raw_start_z >= raw_end_z) {
        return;
    }
    const auto width = static_cast<uint32_t>(kept_word(move_class, 0));
    const auto height = static_cast<uint32_t>(kept_word(move_class, 1));
    const int32_t start_x = clamp_low(raw_start_x);
    const int32_t start_z = clamp_low(raw_start_z);
    const int32_t end_x = clamp_high(raw_end_x, width);
    const int32_t end_z = clamp_high(raw_end_z, height);
    const int32_t inner_start_x = clamp_low(raw_start_x + 1);
    const int32_t inner_start_z = clamp_low(raw_start_z + 1);
    const int32_t inner_end_x = clamp_high(raw_end_x - 1, width);
    const int32_t inner_end_z = clamp_high(raw_end_z - 1, height);
    for (int32_t x = start_x; x < end_x; ++x) {
        if (nibble_at(move_class, grid, x, start_z, "sim_lower_class_rect") > 4) {
            write_cost(move_class, grid, x, start_z, 4, "sim_lower_class_rect");
        }
        if (nibble_at(move_class, grid, x, end_z - 1, "sim_lower_class_rect") > 4) {
            write_cost(move_class, grid, x, end_z - 1, 4, "sim_lower_class_rect");
        }
    }
    for (int32_t z = start_z + 1; z < end_z - 1; ++z) {
        if (nibble_at(move_class, grid, start_x, z, "sim_lower_class_rect") > 4) {
            write_cost(move_class, grid, start_x, z, 4, "sim_lower_class_rect");
        }
        if (nibble_at(move_class, grid, end_x - 1, z, "sim_lower_class_rect") > 4) {
            write_cost(move_class, grid, end_x - 1, z, 4, "sim_lower_class_rect");
        }
    }
    const bool clear = static_cast<uint8_t>(clear_interior) != 0;
    for (int32_t z = inner_start_z; z < inner_end_z; ++z) {
        for (int32_t x = inner_start_x; x < inner_end_x; ++x) {
            const uint32_t nibble = nibble_at(move_class, grid, x, z, "sim_lower_class_rect");
            if (clear) {
                if (nibble != 0) {
                    write_cost(move_class, grid, x, z, 0, "sim_lower_class_rect");
                }
            } else if (nibble > 2) {
                write_cost(move_class, grid, x, z, 2, "sim_lower_class_rect");
            }
        }
    }
}

void sim_clear_sample_24(PathShoreSample& sample) {
    sample.live = 0;
    sample.tile.column = 0xffff;
    sample.tile.row = 0xffff;
    for (int32_t shore = 0; shore < k_shore_count; ++shore) {
        sample.shores[shore].column = 0xffff;
        sample.shores[shore].row = 0xffff;
    }
}

void sim_clear_movement_class(data::defs_movement::MovementClass& move_class) {
    uint8_t* carried = move_class.carried;
    carried[4] = 0;
    store_u32(carried + 8, 0);
    store_u32(carried + 0xc, 0);
    store_u32(carried + 0x10, 0);
    carried[0x14] = 0;
    store_u32(carried + 0x18, 0);
    store_u32(carried + 0x1c, 0);
    store_u32(carried + 0x20, 0);
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        uint8_t* group = carried + 0x28 + slot * 0x10;
        group[0] = 0;
        store_u32(group + 4, 0);
        store_u32(group + 8, 0);
        store_u32(group + 0xc, 0);
    }
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        uint8_t* group = carried + 0x1a8 + slot * 0x10;
        group[0] = 0;
        store_u32(group + 4, 0);
        store_u32(group + 8, 0);
        store_u32(group + 0xc, 0);
    }
    store_u32(carried, 0);
}

void sim_free_movement_classes(data::defs_movement::MovementTable& table) {
    for (int32_t slot = 0; slot < k_class_walk; ++slot) {
        data::defs_movement::MovementClass& move_class = table.classes[slot];
        move_class.name = 0;
        ClassGrid empty{};
        sim_alloc_class_grid(move_class, 0, 0, empty);
    }
}

void sim_stamp_unit_on_class_grids(
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count> classes,
    KingdomsUnit& unit,
    Motion* motion,
    const KingdomsGame& game,
    const UnitWindow& units,
    ClassPassability& samples
) {
    if (unit.motion == 0) {
        sim_stamp_class_grids(classes, packed_cell(unit), packed_footprint(unit), samples);
        return;
    }
    if (motion == nullptr) {
        missing_record("sim_stamp_unit_on_class_grids", "motion");
    }
    const uint32_t previous = motion->stamp;
    motion->stamp = game.sim_tick;
    if ((unit.flags & k_mode_mask) != 1) {
        return;
    }
    const uint32_t self = window_slot(units, unit);
    for (int32_t slot = 0; slot < k_class_walk; ++slot) {
        data::defs_movement::MovementClass& move_class = classes[static_cast<std::size_t>(slot)];
        if (move_class.name == 0) {
            continue;
        }
        if (previous < move_class.near_tick && move_class.noted_unit != self) {
            sim_sample_passability(
                move_class,
                samples.grids[static_cast<std::size_t>(slot)],
                packed_cell(unit),
                packed_footprint(unit),
                samples
            );
        }
    }
}

void sim_advance_class_windows(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit& unit,
    Motion& motion,
    std::span<KingdomsUnit> units,
    std::span<Motion*> motions,
    const KingdomsGame& game,
    int32_t restamp_every,
    const UnitWindow& window,
    ClassPassability& samples
) {
    if (motions.size() != units.size()) {
        missing_record("sim_advance_class_windows", "motion");
    }
    const uint32_t old_near = move_class.near_tick;
    const uint32_t old_far = move_class.far_tick;
    const uint32_t tick = game.sim_tick;
    const uint32_t new_near = tick > k_near_lag ? tick - k_near_lag : 0;
    const uint32_t new_far = tick > k_far_lag ? tick - k_far_lag : 0;
    move_class.near_tick = new_near;
    move_class.far_tick = new_far;
    move_class.noted_unit = window_slot(window, unit);
    bool sample_cursor = true;
    if (restamp_every == 0) {
        if (unit.motion == 0) {
            missing_record("sim_advance_class_windows", "motion");
        }
        if (motion.stamp >= old_near) {
            sample_cursor = false;
        }
    }
    if (sample_cursor) {
        sim_sample_passability(
            move_class, grid, packed_cell(unit), packed_footprint(unit), samples
        );
    }
    if (restamp_every != 0) {
        for (std::size_t index = 1; index < units.size(); ++index) {
            KingdomsUnit& walked = units[index];
            if ((walked.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || walked.motion == 0) {
                continue;
            }
            if (motions[index] == nullptr) {
                missing_record("sim_advance_class_windows", "motion");
            }
            sim_sample_passability(
                move_class, grid, packed_cell(walked), packed_footprint(walked), samples
            );
        }
        return;
    }
    if (new_near == old_near) {
        return;
    }
    for (std::size_t index = 1; index < units.size(); ++index) {
        KingdomsUnit& walked = units[index];
        if (&walked == &unit || (walked.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
            walked.motion == 0 || (walked.flags & k_mode_mask) != 1) {
            continue;
        }
        if (motions[index] == nullptr) {
            missing_record("sim_advance_class_windows", "motion");
        }
        const uint32_t stamp = motions[index]->stamp;
        const bool left_near = stamp >= old_near && stamp < new_near;
        const bool left_far = stamp >= old_far && stamp < new_far;
        if (!left_near && !left_far) {
            continue;
        }
        const uint32_t clear = stamp < new_far ? 1u : 0u;
        sim_lower_class_rect(
            move_class, grid, packed_cell(walked), packed_footprint(walked), clear
        );
    }
}

void sim_restamp_stale_unit(
    data::defs_movement::MovementClass& move_class,
    ClassGrid& grid,
    KingdomsUnit* unit,
    Motion* motion
) {
    move_class.noted_unit = 0;
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return;
    }
    if (unit->motion == 0 || motion == nullptr) {
        missing_record("sim_restamp_stale_unit", "motion");
    }
    if (motion->stamp >= move_class.near_tick) {
        return;
    }
    const uint32_t clear = motion->stamp < move_class.far_tick ? 1u : 0u;
    sim_lower_class_rect(move_class, grid, packed_cell(*unit), packed_footprint(*unit), clear);
}

} // namespace oa::kingdoms::sim::movement
