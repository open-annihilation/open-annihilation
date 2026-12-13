// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Movement grades, footprint clearance, grid-cell links and navigator goals.

#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::movement {
namespace {

using MoveClass = data::defs_movement::MovementClass;
using Plot = map::MapPlot;

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "missing: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) noexcept {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

[[nodiscard]] int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrap_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Absolute value. The most negative word stays the most negative word.
[[nodiscard]] int32_t abs_word(int32_t value) noexcept {
    const uint32_t bits = static_cast<uint32_t>(value);
    const uint32_t mask = static_cast<uint32_t>(value >> 31);
    return static_cast<int32_t>((bits ^ mask) - mask);
}

/// Cell of one axis. The footprint is widened, shifted by 19, removed from the
/// position, then 0x80000 is added and the result is shifted down by 20.
/// The low sixteen bits are kept.
[[nodiscard]] int16_t world_cell(int32_t position, int16_t footprint) noexcept {
    const int32_t span = static_cast<int32_t>(footprint) << 19;
    const uint32_t summed =
        static_cast<uint32_t>(position) - static_cast<uint32_t>(span) + 0x80000u;
    return static_cast<int16_t>(static_cast<int32_t>(summed) >> 20);
}

/// (footprint + 2 * cell) shifted by 19, with the cell widened from sixteen bits.
[[nodiscard]] int32_t adjusted_edge(int32_t position, int16_t footprint) noexcept {
    const int32_t cell = world_cell(position, footprint);
    const uint32_t sum = static_cast<uint32_t>(footprint) + static_cast<uint32_t>(cell) * 2u;
    return static_cast<int32_t>(sum << 19);
}

/// Floor of the square root.
///
/// The two squares are exact integers in the extended register, and their sum
/// is at most 2^63, which is exact there too. Chopping that root toward zero
/// is this floor: the rounding step cannot cross the next integer, because the
/// gap under an integer is smaller than 1 for every sum this large.
[[nodiscard]] uint64_t isqrt(uint64_t value) noexcept {
    uint64_t result = 0;
    uint64_t bit = 1ull << 62;
    while (bit > value) {
        bit >>= 2;
    }
    while (bit != 0) {
        const uint64_t trial = result + bit;
        if (value >= trial) {
            value -= trial;
            result = (result >> 1) + bit;
        } else {
            result >>= 1;
        }
        bit >>= 2;
    }
    return result;
}

[[nodiscard]] int32_t chop_distance(int32_t dx, int32_t dz) noexcept {
    const int64_t x = dx;
    const int64_t z = dz;
    const uint64_t sum = static_cast<uint64_t>(x * x) + static_cast<uint64_t>(z * z);
    return static_cast<int32_t>(isqrt(sum));
}

[[nodiscard]] const KingdomsGame& match_of(const MoveMap& map) noexcept {
    if (map.game == nullptr) {
        missing("match");
    }
    return *map.game;
}

[[nodiscard]] oa_ref32 slot_of(const UnitWindow& units, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || units.begin == nullptr || unit < units.begin || unit > units.end) {
        return 0;
    }
    return static_cast<oa_ref32>(unit - units.begin);
}

[[nodiscard]] oa_ref32 required_slot(const UnitWindow& units, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr) {
        return 0;
    }
    const oa_ref32 slot = slot_of(units, unit);
    if (slot == 0) {
        missing("navigator unit");
    }
    return slot;
}

[[nodiscard]] KingdomsUnit* unit_at(const UnitWindow& units, oa_ref32 slot) noexcept {
    if (slot == 0 || units.begin == nullptr || units.end < units.begin) {
        return nullptr;
    }
    const auto last = static_cast<uint32_t>(units.end - units.begin);
    if (slot > last) {
        return nullptr;
    }
    return units.begin + slot;
}

[[nodiscard]] KingdomsUnit& require_unit(const UnitWindow& units, oa_ref32 slot) noexcept {
    KingdomsUnit* unit = unit_at(units, slot);
    if (unit == nullptr) {
        missing("navigator unit");
    }
    return *unit;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const KingdomsUnit& unit, const MoveMap& map) noexcept {
    if (map.definitions == nullptr || unit.def == 0 ||
        unit.def >= static_cast<oa_ref32>(map.definition_count)) {
        missing("unit definition");
    }
    return map.definitions[unit.def];
}

[[nodiscard]] const MotionClock& motion_of(const KingdomsUnit& unit, const MoveMap& map) noexcept {
    if (map.motions == nullptr || unit.motion == 0 ||
        unit.motion > static_cast<oa_ref32>(map.motion_count)) {
        missing("motion");
    }
    return map.motions[unit.motion - 1];
}

[[nodiscard]] uint32_t feature_flags(const MoveMap& map, uint16_t index) noexcept {
    const KingdomsGame& game = match_of(map);
    if (map.features == nullptr || static_cast<int32_t>(index) >= game.feature_def_count) {
        missing("feature definition");
    }
    return map.features[index].flags;
}

[[nodiscard]] const Plot& plot_at(const MoveMap& map, int32_t index) noexcept {
    if (map.plots == nullptr || index < 0 || index >= map.plot_count) {
        missing("map plot");
    }
    return map.plots[index];
}

[[nodiscard]] int32_t anchor_index(const Plot& plot, int32_t index, int32_t tiles_x) noexcept {
    const int32_t step =
        static_cast<int32_t>(plot.back_z) * tiles_x + static_cast<int32_t>(plot.back_x);
    return index - step;
}

[[nodiscard]] int32_t navigator_word(const Navigator& navigator, int64_t offset) noexcept {
    if (offset < 0 || offset + 2 > static_cast<int64_t>(navigator_bytes)) {
        missing("navigator points");
    }
    int16_t word = 0;
    std::memcpy(&word, reinterpret_cast<const char*>(&navigator) + offset, sizeof word);
    return word;
}

[[nodiscard]] bool blocking_bit(uint32_t flags) noexcept {
    return ((flags >> 5) & 1u) != 0;
}

/// Feature pass of one cell. -1 rejects the rectangle. Otherwise the grade so far.
[[nodiscard]] int32_t apply_feature(
    int32_t score, const Plot& plot, int32_t index, const MoveMap& map, int32_t tiles_x
) noexcept {
    const uint16_t word = plot.feature;
    if (word == map::feature_none) {
        return score;
    }
    const KingdomsGame& game = match_of(map);
    bool blocking = false;
    bool second = false;
    if (word < map::feature_index_limit) {
        if (static_cast<int32_t>(word) >= game.feature_def_count) {
            second = true;
        } else {
            blocking = blocking_bit(feature_flags(map, word));
        }
    } else if (word == map::feature_continuation) {
        const int32_t anchor = anchor_index(plot, index, tiles_x);
        const uint16_t anchored = plot_at(map, anchor).feature;
        if (anchored >= map::feature_index_limit) {
            return score;
        }
        blocking = blocking_bit(feature_flags(map, anchored));
    } else {
        second = true;
    }
    if (!second && !blocking) {
        return score;
    }
    if (word < map::feature_index_limit) {
        if (static_cast<int32_t>(word) >= game.feature_def_count) {
            return -1;
        }
        const uint32_t flags = feature_flags(map, word);
        if ((flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0 ||
            (flags & OA_KINGDOMS_FEATURE_DECAYS) == 0) {
            return -1;
        }
        return 1;
    }
    if (word == map::feature_continuation) {
        const int32_t anchor = anchor_index(plot, index, tiles_x);
        const uint16_t anchored = plot_at(map, anchor).feature;
        if (anchored >= map::feature_index_limit ||
            static_cast<int32_t>(anchored) >= game.feature_def_count) {
            return -1;
        }
        const uint32_t flags = feature_flags(map, anchored);
        if ((flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0 ||
            (flags & OA_KINGDOMS_FEATURE_DECAYS) == 0) {
            return -1;
        }
        return 1;
    }
    return -1;
}

[[nodiscard]] int32_t apply_occupant(
    int32_t score, const Plot& plot, const MoveClass& move_class, const MoveMap& map
) noexcept {
    KingdomsUnit* unit = unit_at(map.units, plot.ground_unit);
    if (unit == nullptr || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return score;
    }
    const KingdomsUnitDef& def = definition_of(*unit, map);
    if ((def.capability_flags & OA_KINGDOMS_CAP_GATE) != 0 &&
        (plot.marks & plot_mark_gate_open) != 0) {
        if (score > 3) {
            score = 3;
        }
        return score;
    }
    if (unit->motion == 0) {
        return -1;
    }
    if (slot_of(map.units, unit) == move_class.noted_unit) {
        return score;
    }
    const MotionClock& clock = motion_of(*unit, map);
    if (clock.stamp < move_class.far_tick) {
        return -1;
    }
    const int32_t below = clock.stamp < move_class.near_tick ? 1 : 0;
    const int32_t band = 2;
    if (below == band) {
        return -1;
    }
    if (below == 1 && score > band) {
        score = band;
    }
    return score;
}

[[nodiscard]] int32_t apply_terrain(
    int32_t score,
    const Plot& plot,
    const MoveClass& move_class,
    int32_t sea,
    uint8_t sea_byte,
    int32_t floor_limit,
    int32_t ceil_limit
) noexcept {
    const int32_t low = plot.low_height;
    if (low < floor_limit) {
        return -1;
    }
    const int32_t high = plot.high_height;
    if (high > ceil_limit) {
        return -1;
    }
    const uint8_t slope = static_cast<uint8_t>(plot.high_height - plot.low_height);
    const bool underwater = plot.low_height < sea_byte;
    const bool within_bad =
        underwater ? slope <= move_class.bad_water_slope : slope <= move_class.bad_slope;
    const uint8_t limit = underwater ? move_class.max_water_slope : move_class.max_slope;
    if (!within_bad && slope > limit) {
        return -1;
    }
    const bool road = (plot.marks & map::plot_mark_road) != 0;
    if (!within_bad && !road) {
        if (score > 4) {
            score = 4;
        }
    } else if (score > 4) {
        const int32_t bad_floor = sea - static_cast<int32_t>(move_class.bad_max_water_depth);
        const int32_t bad_ceil = sea - static_cast<int32_t>(move_class.bad_min_water_depth);
        if (low < bad_floor || high > bad_ceil) {
            score = 4;
        }
    }
    if (!road && score > 6) {
        score = 6;
    }
    return score;
}

[[nodiscard]] bool other_alive(const KingdomsUnit* other, const KingdomsUnit& self) noexcept {
    return other != nullptr && (other->flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && other != &self;
}

[[nodiscard]] bool feature_blocks_footprint(
    const Plot& plot, int32_t index, const MoveMap& map, int32_t tiles_x
) noexcept {
    const uint16_t word = plot.feature;
    if (word == map::feature_none) {
        return false;
    }
    const KingdomsGame& game = match_of(map);
    uint16_t index_word = word;
    if (word < map::feature_index_limit) {
        if (static_cast<int32_t>(word) >= game.feature_def_count) {
            return true;
        }
    } else if (word == map::feature_continuation) {
        const uint16_t anchored = plot_at(map, anchor_index(plot, index, tiles_x)).feature;
        if (anchored >= map::feature_index_limit) {
            return false;
        }
        index_word = anchored;
    } else {
        return true;
    }
    return blocking_bit(feature_flags(map, index_word));
}

} // namespace

uint32_t path_cell_from_world(
    int32_t x, int32_t unused_y, int32_t z, int16_t footprint_x, int16_t footprint_z
) noexcept {
    (void)unused_y;
    const auto cell_x = static_cast<uint16_t>(world_cell(x, footprint_x));
    const auto cell_z = static_cast<uint16_t>(world_cell(z, footprint_z));
    return static_cast<uint32_t>(cell_x) | (static_cast<uint32_t>(cell_z) << 16);
}

void util_add_vec3(int32_t dest[3], const int32_t src[3]) noexcept {
    dest[0] = wrap_add(dest[0], src[0]);
    const int32_t sum_y = wrap_add(dest[1], src[1]);
    const int32_t loaded_z = dest[2];
    dest[1] = sum_y;
    dest[2] = wrap_add(loaded_z, src[2]);
}

Navigator& path_init_navigator(
    Navigator& navigator, const KingdomsUnit* unit, const UnitWindow& units
) noexcept {
    navigator.kind = navigator_kind_base;
    navigator.unit = required_slot(units, unit);
    navigator.goal = 0;
    return navigator;
}

void path_set_goal(Navigator& navigator, oa_ref32 goal, const NavigatorHooks& hooks) noexcept {
    if (navigator.goal != 0) {
        need(hooks.mark_goal, "mark_goal")(hooks.context, navigator.goal, 0x400u);
        navigator.goal = goal;
        return;
    }
    navigator.goal = goal;
}

void path_bind_goal(
    Navigator& navigator,
    oa_ref32 goal,
    const UnitWindow& units,
    const KingdomsGame& game,
    const NavigatorHooks& hooks
) noexcept {
    if (goal == 0 && navigator.goal == 0) {
        return;
    }
    need(hooks.release_search, "release_search")(hooks.context, game.ai_search, &navigator);
    path_set_goal(navigator, goal, hooks);
    const int32_t old_bit = navigator.flags & 1;
    navigator.flags = static_cast<uint8_t>(navigator.flags & path_mark_clear_stored);
    if (navigator.goal == 0) {
        need(hooks.set_navigator_active, "set_navigator_active")(hooks.context, &navigator, 0);
    } else {
        need(hooks.set_navigator_active, "set_navigator_active")(hooks.context, &navigator, 1);
        NavigatorSample sample{};
        const int32_t wrote =
            need(hooks.sample_goal, "sample_goal")(hooks.context, navigator.goal, &sample);
        if (wrote != 0) {
            if (navigator.point_count >= 3) {
                const int64_t index = navigator.point_count;
                const int32_t point_x = navigator_word(navigator, index * 4 + 8) << 16;
                const int32_t point_z = navigator_word(navigator, index * 4 + 10) << 16;
                KingdomsUnit& unit = require_unit(units, navigator.unit);
                const int32_t first =
                    chop_distance(wrap_sub(unit.pos_x, sample.x), wrap_sub(unit.pos_z, sample.z));
                const int32_t second =
                    chop_distance(wrap_sub(point_x, sample.x), wrap_sub(point_z, sample.z));
                const int32_t twice = static_cast<int32_t>(static_cast<uint32_t>(second) << 1);
                if (twice < first) {
                    navigator.flags = static_cast<uint8_t>(navigator.flags | 1);
                }
            }
            int32_t rewrite = 0;
            if (old_bit == 0) {
                KingdomsUnit& unit = require_unit(units, navigator.unit);
                if (unit.node_list != 0) {
                    const uint32_t marks =
                        need(hooks.order_marks, "order_marks")(hooks.context, &unit);
                    if ((marks & 0x10000000u) != 0) {
                        rewrite = 1;
                    }
                }
            }
            if ((navigator.flags & 1) == 0) {
                bool rewrite_points = rewrite != 0;
                if (!rewrite_points) {
                    KingdomsUnit& unit = require_unit(units, navigator.unit);
                    if (unit.node_list != 0) {
                        const uint32_t marks =
                            need(hooks.order_marks, "order_marks")(hooks.context, &unit);
                        if ((marks & 0x10400000u) == 0) {
                            rewrite_points = true;
                        }
                    }
                }
                if (rewrite_points) {
                    KingdomsUnit& unit = require_unit(units, navigator.unit);
                    navigator.point_count = 2;
                    navigator.flags = static_cast<uint8_t>(navigator.flags | 1);
                    navigator.anchor_x = static_cast<int16_t>(unit.pos_x >> 16);
                    navigator.anchor_z = static_cast<int16_t>(unit.pos_z >> 16);
                    navigator.goal_cell_x =
                        static_cast<int16_t>(static_cast<uint32_t>(sample.x) >> 16);
                    navigator.goal_cell_z =
                        static_cast<int16_t>(static_cast<uint32_t>(sample.z) >> 16);
                }
            }
        }
    }
    const uint32_t limit = game.sim_tick - 6u;
    if (navigator.stamp <= limit) {
        navigator.stamp = 0;
    }
    navigator.flags = static_cast<uint8_t>(navigator.flags | 8);
}

void sim_visit_grid_cell(const GridCell* cell) noexcept {
    (void)cell;
}

void sim_unlink_grid_unit(GridCell& cell, KingdomsUnit& unit, const UnitWindow& units) noexcept {
    oa_ref32* previous = &cell.head;
    KingdomsUnit* node = unit_at(units, cell.head);
    while (node != &unit) {
        if (node == nullptr) {
            missing("grid link");
        }
        previous = &node->chain_next;
        node = unit_at(units, node->chain_next);
    }
    *previous = unit.chain_next;
    unit.chain_next = 0;
}

void sim_link_grid_head(GridCell& cell, KingdomsUnit& unit, const UnitWindow& units) noexcept {
    const oa_ref32 slot = required_slot(units, &unit);
    unit.chain_next = cell.head;
    cell.head = slot;
}

void sim_retarget_grid_link(
    KingdomsUnit& unit, GridCell* cell, GridCell*& linked, const UnitWindow& units
) noexcept {
    sim_visit_grid_cell(cell);
    if (cell != linked) {
        if (unit.carrier == 0) {
            if (linked != nullptr) {
                sim_unlink_grid_unit(*linked, unit, units);
            }
            if (cell == nullptr) {
                missing("grid cell");
            }
            sim_link_grid_head(*cell, unit, units);
        }
        linked = cell;
    }
    sim_visit_grid_cell(cell);
}

int32_t map_score_move_rect(
    const MoveClass& move_class,
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    const MoveMap& map
) noexcept {
    if (x < 0 || z < 0) {
        return 0;
    }
    const KingdomsGame& game = match_of(map);
    if (wrap_add(x, width) >= game.map_tiles_x || wrap_add(z, height) >= game.map_tiles_y) {
        return 0;
    }
    int32_t score = 7;
    if (height <= 0) {
        return score;
    }
    const int32_t tiles_x = game.map_tiles_x;
    const uint8_t sea_byte = game.sea_level;
    const int32_t sea = sea_byte;
    const int32_t floor_limit = sea - static_cast<int32_t>(move_class.max_water_depth);
    const int32_t ceil_limit = sea - static_cast<int32_t>(move_class.min_water_depth);
    int32_t index = z * tiles_x + x;
    for (int32_t row = 0; row < height; ++row) {
        if (width > 0) {
            for (int32_t column = 0; column < width; ++column) {
                const Plot& plot = plot_at(map, index);
                score = apply_feature(score, plot, index, map, tiles_x);
                if (score < 0) {
                    return 0;
                }
                score = apply_occupant(score, plot, move_class, map);
                if (score < 0) {
                    return 0;
                }
                score =
                    apply_terrain(score, plot, move_class, sea, sea_byte, floor_limit, ceil_limit);
                if (score < 0) {
                    return 0;
                }
                ++index;
            }
        }
        index += tiles_x - width;
    }
    return score;
}

int32_t map_score_rect_edges(
    const MoveClass& move_class, int32_t x, int32_t z, const MoveMap& map
) noexcept {
    const int32_t footprint_x = move_class.footprint_x;
    const int32_t footprint_z = move_class.footprint_z;
    const int32_t body = map_score_move_rect(move_class, x, z, footprint_x, footprint_z, map);
    if (static_cast<uint32_t>(body) <= 4u) {
        return body;
    }
    const int32_t west = wrap_add(x, -1);
    const int32_t north = wrap_add(z, -1);
    const int32_t edge_x = wrap_add(footprint_x, 1);
    const int32_t edge_z = wrap_add(footprint_z, 1);
    if (static_cast<uint32_t>(map_score_move_rect(move_class, west, north, edge_x, 1, map)) < 6u) {
        return 4;
    }
    if (static_cast<uint32_t>(
            map_score_move_rect(move_class, wrap_add(x, footprint_x), north, 1, edge_z, map)
        ) < 6u) {
        return 4;
    }
    if (static_cast<uint32_t>(
            map_score_move_rect(move_class, x, wrap_add(z, footprint_z), edge_x, 1, map)
        ) < 6u) {
        return 4;
    }
    const int32_t last = map_score_move_rect(move_class, west, z, 1, edge_z, map);
    if (static_cast<uint32_t>(last) < 6u) {
        return 4;
    }
    return body;
}

void map_fill_grade_window(
    const MoveClass& move_class,
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    int32_t* out,
    const GradeHooks& hooks
) noexcept {
    need(hooks.clear_grade_window, "clear_grade_window")(
        hooks.context, wrap_add(x, -1), wrap_add(z, -1)
    );
    if (height <= 0) {
        return;
    }
    for (int32_t row = 0; row < height; ++row) {
        if (width <= 0) {
            continue;
        }
        if (out == nullptr) {
            missing("grade window");
        }
        for (int32_t column = 0; column < width; ++column) {
            *out = need(hooks.grade_at, "grade_at")(
                hooks.context, &move_class, wrap_add(x, column), wrap_add(z, row)
            );
            ++out;
        }
    }
}

int32_t map_footprint_is_open(
    const KingdomsUnit& unit, const NavigatorSample& position, const MoveMap& map
) noexcept {
    const int16_t raw_x = world_cell(position.x, unit.footprint_x);
    const int16_t raw_z = world_cell(position.z, unit.footprint_z);
    if (raw_x < 0 || raw_z < 0) {
        return 0;
    }
    const KingdomsGame& game = match_of(map);
    const int32_t cell_x = raw_x;
    const int32_t cell_z = raw_z;
    const int32_t footprint_x = unit.footprint_x;
    const int32_t footprint_z = unit.footprint_z;
    if (wrap_add(cell_x, footprint_x) >= game.map_tiles_x ||
        wrap_add(cell_z, footprint_z) >= game.map_tiles_y) {
        return 0;
    }
    const int32_t fp_part = footprint_x >> 2;
    const int32_t along = (cell_z >> 1) + fp_part;
    const int32_t index = fp_part + along * (game.map_tiles_x >> 1) + (cell_x >> 1);
    if (map.sight == nullptr || index < 0 || index >= map.sight_count) {
        missing("sight word");
    }
    const uint32_t bit = 1u << (unit.seat_byte & 31);
    if ((bit & map.sight[index]) == 0) {
        return 1;
    }
    const KingdomsUnitDef& def = definition_of(unit, map);
    const int32_t sea = game.sea_level;
    int32_t floor_limit = sea - static_cast<int32_t>(def.max_water_depth);
    const int32_t ceil_limit = sea - static_cast<int32_t>(def.min_water_depth);
    const int32_t max_slope = def.max_slope;
    if (floor_limit < sea && (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0 &&
        (def.trait_flags & OA_KINGDOMS_TRAIT_AMPHIBIOUS) == 0) {
        floor_limit = sea;
    }
    if (footprint_z <= 0) {
        return 1;
    }
    const int32_t tiles_x = game.map_tiles_x;
    int32_t plot_index = cell_z * tiles_x + cell_x;
    for (int32_t row = 0; row < footprint_z; ++row) {
        if (footprint_x > 0) {
            for (int32_t column = 0; column < footprint_x; ++column) {
                const Plot& plot = plot_at(map, plot_index);
                if (feature_blocks_footprint(plot, plot_index, map, tiles_x)) {
                    return 0;
                }
                if ((plot.marks & plot_mark_blocked) != 0) {
                    return 0;
                }
                if (other_alive(unit_at(map.units, plot.ground_unit), unit)) {
                    return 0;
                }
                const uint16_t air = plot.air_unit;
                if (air != 0 && air != map::feature_none &&
                    other_alive(unit_at(map.units, air), unit)) {
                    return 0;
                }
                const int32_t low = plot.low_height;
                if (low < floor_limit) {
                    return 0;
                }
                const int32_t high = plot.high_height;
                if (high > ceil_limit) {
                    return 0;
                }
                if (high - low > max_slope) {
                    return 0;
                }
                ++plot_index;
            }
        }
        plot_index += tiles_x - footprint_x;
    }
    return 1;
}

Navigator& path_init_local_vtol(
    Navigator& navigator,
    const KingdomsUnit* unit,
    const UnitWindow& units,
    const NavigatorHooks& hooks
) noexcept {
    need(hooks.init_vtol_base, "init_vtol_base")(
        hooks.context, &navigator, required_slot(units, unit)
    );
    navigator.kind = navigator_kind_local_vtol;
    const uint8_t flag = navigator.points[navigator_local_flag];
    navigator.points[navigator_local_flag] = static_cast<uint8_t>((flag & 0xf9) | 1);
    return navigator;
}

void path_set_local_vtol_goal(
    Navigator& navigator, oa_ref32 goal, const NavigatorHooks& hooks
) noexcept {
    path_set_goal(navigator, goal, hooks);
    navigator.points[navigator_local_flag] =
        static_cast<uint8_t>(navigator.points[navigator_local_flag] | 1);
}

Navigator& path_init_remote_vtol(
    Navigator& navigator,
    const KingdomsUnit* unit,
    const UnitWindow& units,
    const NavigatorHooks& hooks
) noexcept {
    need(hooks.init_vtol_base, "init_vtol_base")(
        hooks.context, &navigator, required_slot(units, unit)
    );
    navigator.kind = navigator_kind_remote_vtol;
    return navigator;
}

Navigator&
path_read_remote_vtol(Navigator& navigator, void* stream, const NavigatorHooks& hooks) noexcept {
    need(hooks.init_vtol_base, "init_vtol_base")(hooks.context, &navigator, 0);
    navigator.kind = navigator_kind_remote_vtol;
    const int32_t kind = need(hooks.read_bits, "read_bits")(hooks.context, stream, 2);
    alignas(4) uint8_t temporary[0x38]{};
    if (kind == 1) {
        need(hooks.read_goal_a, "read_goal_a")(hooks.context, stream, temporary);
        need(hooks.init_goal_tail, "init_goal_tail")(hooks.context, temporary + 0x16);
        need(hooks.read_bits, "read_bits")(hooks.context, stream, 2);
        return navigator;
    }
    if (kind == 2) {
        need(hooks.read_goal_b, "read_goal_b")(hooks.context, stream, temporary + 8);
    }
    need(hooks.read_bits, "read_bits")(hooks.context, stream, 2);
    return navigator;
}

int32_t sim_footprints_overlap(
    const KingdomsUnit& unit_a, const KingdomsUnit& unit_b, int32_t unused
) noexcept {
    (void)unused;
    if ((unit_b.flags & 3u) == 2u) {
        return 0;
    }
    const int32_t edge_ax = adjusted_edge(unit_a.pos_x, unit_a.footprint_x);
    const int32_t edge_az = adjusted_edge(unit_a.pos_z, unit_a.footprint_z);
    const int32_t edge_bx = adjusted_edge(unit_b.pos_x, unit_b.footprint_x);
    const int32_t edge_bz = adjusted_edge(unit_b.pos_z, unit_b.footprint_z);
    const int32_t span_ax = static_cast<int32_t>(unit_a.footprint_x) << 19;
    const int32_t span_bx = static_cast<int32_t>(unit_b.footprint_x) << 19;
    const int32_t gap_x =
        wrap_sub(abs_word(wrap_sub(edge_ax, edge_bx)), wrap_add(span_ax, span_bx));
    if (gap_x >= 0x80000) {
        return 0;
    }
    const int32_t span_az = static_cast<int32_t>(unit_a.footprint_z) << 19;
    const int32_t span_bz = static_cast<int32_t>(unit_b.footprint_z) << 19;
    const int32_t gap_z =
        wrap_sub(abs_word(wrap_sub(edge_az, edge_bz)), wrap_add(span_az, span_bz));
    if (gap_z >= 0x80000) {
        return 0;
    }
    return 1;
}

} // namespace oa::kingdoms::sim::movement
