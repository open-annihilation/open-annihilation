// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints on the plot grid, cell grades, shore steps, aim points and spray.

#include "oa/kingdoms/sim/map/footprint.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/flyers.hpp"

#include "oa/sim/occupancy_shared/terrain.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace oa::kingdoms::sim::map {
namespace {

constexpr int32_t cell_shift = 20;
constexpr int32_t packed_shift = 16;
constexpr int32_t height_shift = 16;
constexpr int32_t grade_best = 7;
constexpr int32_t grade_gate = 3;
constexpr int32_t grade_recent = 2;
constexpr int32_t grade_edge_keep = 4;
constexpr int32_t grade_edge_low = 6;
constexpr int32_t shore_height_bias = 10;
constexpr uint32_t shore_heading_scale = 0xaaa;
constexpr uint32_t shore_step = OA_KINGDOMS_CELL;
constexpr int32_t aim_height_limit = 0x1ff0000;
constexpr int32_t sacred_area_seed = 10000;
constexpr int32_t passable_ring_limit = 0x40;
constexpr int32_t grid_bucket_shift = 3;
constexpr int32_t grid_bucket_pad = 1;
constexpr int32_t world_bucket_shift = 23;
constexpr int32_t sight_world_shift = 19;
constexpr int32_t sight_bucket_shift = 5;
constexpr uint32_t sight_bit_mask = 31;
constexpr int32_t los_cell_on = 1;

[[noreturn]] void missing(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void missing_phase(int32_t phase) noexcept {
    std::fprintf(stderr, "not implemented: spray phase %d\n", phase);
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] const KingdomsGame& match_of(const MapWorld& world) {
    if (world.game == nullptr) {
        missing("match");
    }
    return *world.game;
}

[[nodiscard]] std::span<const MapPlot> plot_span(const MapWorld& world) {
    const KingdomsGame& game = match_of(world);
    if (game.map_tiles_x < 0 || game.map_tiles_y < 0) {
        missing("plots");
    }
    const auto tiles =
        static_cast<std::size_t>(game.map_tiles_x) * static_cast<std::size_t>(game.map_tiles_y);
    if (tiles > 0 && world.plots == nullptr) {
        missing("plots");
    }
    return std::span<const MapPlot>(world.plots, tiles);
}

[[nodiscard]] uint32_t pack_cell(int32_t x, int32_t z) noexcept {
    return static_cast<uint32_t>(static_cast<uint16_t>(static_cast<int16_t>(x))) |
           (static_cast<uint32_t>(static_cast<uint16_t>(static_cast<int16_t>(z))) << packed_shift);
}

[[nodiscard]] int16_t low_half(uint32_t packed) noexcept {
    return static_cast<int16_t>(packed);
}

[[nodiscard]] int16_t high_half(uint32_t packed) noexcept {
    return static_cast<int16_t>(packed >> packed_shift);
}

[[nodiscard]] int32_t with_low_byte(int32_t value, int32_t low) noexcept {
    return (value & ~0xff) | (low & 0xff);
}

[[nodiscard]] uint8_t yard_bit_for(int32_t select) noexcept {
    const uint32_t negative = static_cast<uint32_t>(-select);
    return static_cast<uint8_t>((negative & 0xfeu) + yard_occupy_high);
}

[[nodiscard]] MapPlot* plot_at(const MapWorld& world, int32_t x, int32_t z) {
    const KingdomsGame& game = match_of(world);
    if (world.plots == nullptr)
        missing("plots");
    if (x < 0 || z < 0 || x >= game.map_tiles_x || z >= game.map_tiles_y)
        return nullptr;
    return world.plots + (static_cast<std::ptrdiff_t>(game.map_tiles_x) * z + x);
}

[[nodiscard]] MapPlot& plot_on_map(const MapWorld& world, int32_t x, int32_t z) {
    MapPlot* plot = plot_at(world, x, z);
    if (plot == nullptr)
        missing("plot");
    return *plot;
}

[[nodiscard]] KingdomsUnit* unit_from_ref(const MapWorld& world, uint32_t ref) noexcept {
    if (ref == 0 || world.units == nullptr || world.units_end < world.units)
        return nullptr;
    const uint32_t slot = ref - 1;
    const auto last = static_cast<uint32_t>(world.units_end - world.units);
    if (slot > last)
        return nullptr;
    return world.units + slot;
}

/// A grid link, a chain link and an aim unit word are the unit's slot. 0 is none.
[[nodiscard]] KingdomsUnit* unit_from_slot(const MapWorld& world, uint32_t slot) noexcept {
    if (slot == 0 || world.units == nullptr || world.units_end < world.units) {
        return nullptr;
    }
    const auto last = static_cast<uint32_t>(world.units_end - world.units);
    if (slot > last) {
        return nullptr;
    }
    return world.units + slot;
}

[[nodiscard]] KingdomsUnit& unit_required(const MapWorld& world, uint32_t slot, const char* name) {
    KingdomsUnit* unit = unit_from_slot(world, slot);
    if (unit == nullptr) {
        missing(name);
    }
    return *unit;
}

/// A plot id is the slot, and 0 means the cell is empty. The end is inclusive.
[[nodiscard]] KingdomsUnit* occupant_alive(const MapWorld& world, uint16_t slot) noexcept {
    if (slot == 0 || world.units == nullptr || world.units_end < world.units)
        return nullptr;
    const auto last = static_cast<uint32_t>(world.units_end - world.units);
    if (slot > last)
        return nullptr;
    KingdomsUnit* unit = world.units + slot;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return nullptr;
    return unit;
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const MapWorld& world, const KingdomsUnit& unit) {
    if (world.definitions == nullptr || unit.def >= static_cast<oa_ref32>(world.definition_count))
        missing("unit_definition");
    return world.definitions[unit.def];
}

[[nodiscard]] bool seat_yields(const KingdomsGame& game, const KingdomsUnit& unit) {
    if (unit.seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        missing("seat");
    const KingdomsPlayer& seat = game.players[unit.seat];
    return seat.occupied != 0 && seat.status == seat_status_yield;
}

[[nodiscard]] uint32_t* external_grid_word(const FootprintHooks& hooks, KingdomsUnit& unit) {
    if (!hooks.grid_link)
        return nullptr;
    uint32_t* word = hooks.grid_link(hooks.context, unit);
    if (word == nullptr)
        missing("grid_link");
    return word;
}

[[nodiscard]] const uint8_t* yard_of(const FootprintHooks& hooks, const KingdomsUnit& unit) {
    if (hooks.yard_bytes == nullptr)
        missing("yard");
    const uint8_t* yard = hooks.yard_bytes(hooks.context, unit);
    if (yard == nullptr)
        missing("yard");
    return yard;
}

[[nodiscard]] const MapPlot& anchor_of(const MapWorld& world, const MapPlot& plot) {
    const KingdomsGame& game = match_of(world);
    if (world.plots == nullptr)
        missing("plots");
    const int32_t step = static_cast<int32_t>(plot.back_z) * game.map_tiles_x + plot.back_x;
    const MapPlot* anchor = &plot - step;
    const auto count = static_cast<std::ptrdiff_t>(game.map_tiles_x) * game.map_tiles_y;
    if (anchor < world.plots || anchor >= world.plots + count)
        missing("feature_anchor");
    return *anchor;
}

[[nodiscard]] const KingdomsFeature* feature_at(const MapWorld& world, uint16_t index) {
    const KingdomsGame& game = match_of(world);
    if (index >= game.feature_def_count)
        return nullptr;
    if (world.features == nullptr)
        missing("feature_defs");
    return world.features + index;
}

[[nodiscard]] GridCell& grid_cell_of(const FootprintHooks& hooks, KingdomsUnit& unit) {
    if (hooks.unit_grid_cell == nullptr) {
        missing("unit_grid_cell");
    }
    GridCell* cell = hooks.unit_grid_cell(hooks.context, unit);
    if (cell == nullptr) {
        missing("unit_grid_cell");
    }
    return *cell;
}

[[nodiscard]] const MotionClock& motion_of(const MapWorld& world, oa_ref32 motion) {
    if (motion == 0 || world.motions == nullptr) {
        missing("motion");
    }
    const uint32_t index = motion - 1u;
    if (index >= static_cast<uint32_t>(world.motion_count)) {
        missing("motion");
    }
    return world.motions[index];
}

/// -1 rejects the cell, 1 starts the grade at one, 0 leaves the grade alone.
/// A continuation whose anchor is at or past the feature table ends the program.
[[nodiscard]] int32_t grade_feature(const MapWorld& world, const MapPlot& plot) {
    const KingdomsGame& game = match_of(world);
    const uint16_t word = plot.feature;
    if (word == feature_none) {
        return 0;
    }
    uint16_t index = word;
    if (word >= feature_index_limit) {
        if (word != feature_continuation) {
            return -1;
        }
        const uint16_t anchor = feature_index(game, plot);
        if (static_cast<int32_t>(anchor) >= game.feature_def_count) {
            missing("feature_defs");
        }
        index = anchor;
    } else if (static_cast<int32_t>(index) >= game.feature_def_count) {
        return -1;
    }
    if (world.features == nullptr) {
        missing("feature_defs");
    }
    const KingdomsFeature& feature = world.features[index];
    if ((feature.flags & OA_KINGDOMS_FEATURE_BLOCKING) == 0) {
        return 0;
    }
    if ((feature.flags & OA_KINGDOMS_FEATURE_DECAYS) != 0) {
        return 1;
    }
    return -1;
}

[[nodiscard]] bool feature_blocks(const MapWorld& world, const MapPlot& plot) {
    const uint16_t word = plot.feature;
    if (word == feature_none)
        return false;
    uint16_t index = word;
    if (word >= feature_index_limit) {
        if (word != feature_continuation)
            return true;
        const uint16_t anchor = anchor_of(world, plot).feature;
        if (anchor >= feature_index_limit)
            return false;
        if (anchor >= match_of(world).feature_def_count)
            missing("feature_defs");
        index = anchor;
    } else if (index >= match_of(world).feature_def_count)
        return true;
    const KingdomsFeature* feature = feature_at(world, index);
    return feature != nullptr && (feature->flags & OA_KINGDOMS_FEATURE_BLOCKING) != 0;
}

[[nodiscard]] bool feature_indestructible(const MapWorld& world, const MapPlot& plot) {
    const uint16_t word = plot.feature;
    if (word >= feature_index_limit) {
        if (word != feature_continuation)
            return false;
        const uint16_t anchor = anchor_of(world, plot).feature;
        if (anchor >= feature_index_limit)
            return false;
        const KingdomsFeature* feature = feature_at(world, anchor);
        return feature != nullptr && (feature->flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0;
    }
    const KingdomsFeature* feature = feature_at(world, word);
    return feature != nullptr && (feature->flags & OA_KINGDOMS_FEATURE_INDESTRUCTIBLE) != 0;
}

struct SacredHit {
    bool present{};
    int32_t area{};
};

[[nodiscard]] SacredHit sacred_hit(const MapWorld& world, const MapPlot& plot) {
    const uint16_t word = plot.feature;
    uint16_t index = word;
    if (word >= feature_index_limit) {
        if (word != feature_continuation)
            return {};
        const uint16_t anchor = anchor_of(world, plot).feature;
        if (anchor >= feature_index_limit)
            return {};
        index = anchor;
    }
    const KingdomsFeature* feature = feature_at(world, index);
    if (feature == nullptr || feature->sacred_site == 0.0f)
        return {};
    SacredHit hit;
    hit.present = true;
    hit.area =
        static_cast<int32_t>(feature->footprint_z) * static_cast<int32_t>(feature->footprint_x);
    return hit;
}

void claim_ground(MapPlot& plot, KingdomsUnit& self, const MapWorld& world) {
    if (plot.ground_unit != 0) {
        KingdomsUnit* other = occupant_alive(world, plot.ground_unit);
        if (other != nullptr) {
            if (!seat_yields(match_of(world), *other)) {
                other->flags |= unit_overlap_noticed;
                self.flags |= unit_footprint_pending;
                return;
            }
            other->flags |= unit_footprint_pending;
            self.flags |= unit_overlap_noticed;
        }
    }
    plot.ground_unit = self.slot_index;
}

void apply_gate_mark(MapPlot& plot, const KingdomsUnitDef& def, uint8_t yard) {
    if ((def.capability_flags & OA_KINGDOMS_CAP_GATE) != 0 &&
        (yard & yard_occupy) == yard_occupy_high)
        plot.marks = static_cast<uint16_t>(plot.marks | plot_mark_gate);
    else
        plot.marks = static_cast<uint16_t>(plot.marks & static_cast<uint16_t>(~plot_mark_gate));
}

[[nodiscard]] bool below_sea(int32_t height, uint8_t sea) noexcept {
    return height + shore_height_bias < static_cast<int32_t>(sea);
}

[[nodiscard]] uint8_t read_cell_height(const FootprintHooks& hooks, int16_t x, int16_t z) {
    if (hooks.cell_height == nullptr)
        missing("cell_height");
    return hooks.cell_height(hooks.context, x, z);
}

[[nodiscard]] KingdomsUnit* link_unit(const MapWorld& world, uint32_t ref) {
    if (ref == 0)
        return nullptr;
    KingdomsUnit* unit = unit_from_ref(world, ref);
    if (unit == nullptr)
        missing("unit_grid");
    return unit;
}

void visit_one(
    const MapWorld&,
    KingdomsUnit& unit,
    int32_t origin_x,
    int32_t origin_z,
    int32_t far_x,
    int32_t far_z,
    bool world_space,
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1,
    void (*visit)(void*, KingdomsUnit&),
    void* context
) {
    if (world_space) {
        if (x0 <= unit.pos_x && unit.pos_x <= x1 && z0 <= unit.pos_z && unit.pos_z <= z1)
            visit(context, unit);
        return;
    }
    const int32_t cell_x = unit.cell[0];
    const int32_t cell_z = unit.cell[1];
    if (origin_x < cell_x + unit.footprint_x && cell_x < far_x &&
        origin_z < cell_z + unit.footprint_z && cell_z < far_z)
        visit(context, unit);
}

void visit_chain(
    const MapWorld& world,
    uint32_t head,
    int32_t origin_x,
    int32_t origin_z,
    int32_t far_x,
    int32_t far_z,
    bool world_space,
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1,
    void (*visit)(void*, KingdomsUnit&),
    void* context
) {
    for (uint32_t link = head; link != 0;) {
        KingdomsUnit* unit = link_unit(world, link);
        if (unit == nullptr)
            break;
        visit_one(
            world,
            *unit,
            origin_x,
            origin_z,
            far_x,
            far_z,
            world_space,
            x0,
            z0,
            x1,
            z1,
            visit,
            context
        );
        for (uint32_t child = unit->chain; child != 0;) {
            KingdomsUnit* linked = link_unit(world, child);
            if (linked == nullptr)
                break;
            visit_one(
                world,
                *linked,
                origin_x,
                origin_z,
                far_x,
                far_z,
                world_space,
                x0,
                z0,
                x1,
                z1,
                visit,
                context
            );
            child = linked->chain_next;
        }
        link = unit->chain_next;
    }
}

struct StampVisit {
    const MapWorld* world{};
    const FootprintHooks* hooks{};
};

void stamp_visited(void* context, KingdomsUnit& unit) {
    const StampVisit* visit = static_cast<const StampVisit*>(context);
    map_stamp_footprint(unit, *visit->world, *visit->hooks);
}

[[nodiscard]] KingdomsUnit& linked_unit(const MapWorld& world, uint32_t slot) {
    KingdomsUnit* unit = unit_from_slot(world, slot);
    if (unit == nullptr) {
        missing("unit_grid");
    }
    return *unit;
}

template <class Inside>
void visit_world_chain(
    const MapWorld& world,
    uint32_t head,
    const Inside& inside,
    void (*visit)(void*, KingdomsUnit&),
    void* context
) {
    for (uint32_t link = head; link != 0;) {
        KingdomsUnit& unit = linked_unit(world, link);
        if (inside(unit)) {
            visit(context, unit);
        }
        for (uint32_t child = unit.chain; child != 0;) {
            KingdomsUnit& linked = linked_unit(world, child);
            if (inside(linked)) {
                visit(context, linked);
            }
            child = linked.chain_next;
        }
        link = unit.chain_next;
    }
}

[[nodiscard]] int32_t remember_grade(CellGradeWindow& window, int32_t x, int32_t z, int32_t grade) {
    map_store_window_grade(window, x, z, grade);
    return grade;
}

[[nodiscard]] int32_t window_slot(const CellGradeWindow& window, int32_t x, int32_t z) {
    const int32_t index = (z - window.origin_z) * grade_window_side - window.origin_x + x;
    if (index < 0 || index >= grade_window_cells)
        missing("cell_window");
    return index;
}

[[nodiscard]] int32_t add_coordinate(int32_t value, int32_t delta) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(value) + static_cast<uint32_t>(delta));
}

[[nodiscard]] int32_t move_accepted(
    const FootprintHooks& hooks,
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t cell,
    int32_t& accepted_height,
    const MapWorld& world
) {
    if (hooks.test_move_cells == nullptr) {
        missing("map_test_move_cells");
    }
    return hooks.test_move_cells(hooks.context, def, yard, 0, cell, 1, 0, accepted_height, world);
}

} // namespace

std::span<const std::string_view> footprint_not_implemented() noexcept {
    return {};
}

void map_clear_cell_window(CellGradeWindow& window, int32_t origin_x, int32_t origin_z) {
    for (int32_t index = 0; index < grade_window_cells; ++index)
        window.cells[index] = 0;
    window.origin_x = origin_x;
    window.origin_z = origin_z;
}

void map_store_window_grade(CellGradeWindow& window, int32_t x, int32_t z, int32_t grade) {
    window.cells[window_slot(window, x, z)] = grade + 1;
}

int32_t map_load_window_grade(const CellGradeWindow& window, int32_t x, int32_t z) {
    return window.cells[window_slot(window, x, z)];
}

int32_t map_walk_until_shore_change(
    const CellIndex& cell, int32_t heading, CellIndex& out_cell, const MapWorld& world
) {
    const KingdomsGame& game = match_of(world);
    const int32_t start_x = cell.x;
    const int32_t start_z = cell.z;
    if (static_cast<uint32_t>(start_x) >= static_cast<uint32_t>(game.map_tiles_x) ||
        static_cast<uint32_t>(start_z) >= static_cast<uint32_t>(game.map_tiles_y)) {
        return 0;
    }
    const bool shore =
        below_sea(map_cell_height_byte(game, plot_span(world), cell), game.sea_level);
    const uint32_t scaled = static_cast<uint32_t>(heading) * shore_heading_scale;
    const auto angle = static_cast<uint16_t>(scaled);
    const int32_t step_x =
        -oa::base::game_math::sine_scaled(angle, static_cast<int32_t>(shore_step));
    const int32_t step_z =
        -oa::base::game_math::cosine_scaled(angle, static_cast<int32_t>(shore_step));
    out_cell = cell;
    const uint32_t half_cell = shore_step / 2;
    uint32_t pos_x = (static_cast<uint32_t>(start_x) << cell_shift) + half_cell;
    uint32_t pos_z = (static_cast<uint32_t>(start_z) << cell_shift) + half_cell;
    while (static_cast<uint32_t>(static_cast<int32_t>(out_cell.x)) <
               static_cast<uint32_t>(game.map_tiles_x) &&
           static_cast<uint32_t>(static_cast<int32_t>(out_cell.z)) <
               static_cast<uint32_t>(game.map_tiles_y) &&
           below_sea(map_cell_height_byte(game, plot_span(world), out_cell), game.sea_level) ==
               shore) {
        pos_x += static_cast<uint32_t>(step_x);
        pos_z += static_cast<uint32_t>(step_z);
        out_cell.x = static_cast<int16_t>(static_cast<uint16_t>(pos_x >> cell_shift));
        out_cell.z = static_cast<int16_t>(static_cast<uint16_t>(pos_z >> cell_shift));
    }
    if (static_cast<uint32_t>(static_cast<int32_t>(out_cell.x)) <
            static_cast<uint32_t>(game.map_tiles_x) &&
        static_cast<uint32_t>(static_cast<int32_t>(out_cell.z)) <
            static_cast<uint32_t>(game.map_tiles_y))
        return 1;
    return 0;
}

int32_t map_resolve_aim_position(
    AimPosition& aim, CellPoint& out, const MapWorld& world, const FootprintHooks& hooks
) {
    const KingdomsGame& game = match_of(world);
    const bool carried = (aim.flags & aim_use_carried) != 0 && (aim.flags & aim_force_plain) == 0;
    if (carried) {
        if (aim.carried_unit == 0) {
            return 0;
        }
        KingdomsUnit& unit = unit_required(world, aim.carried_unit, "aim_unit");
        if (&grid_cell_of(hooks, unit) == world.off_map_cell) {
            return 0;
        }
        if (hooks.aim_piece_point == nullptr) {
            missing("aim_piece_point");
        }
        CellPoint piece{};
        hooks.aim_piece_point(hooks.context, piece, unit, aim.piece);
        aim.x = piece.x;
        aim.y = piece.y;
        aim.z = piece.z;
        if ((aim.flags & aim_add_heading) != 0) {
            uint16_t facing = unit.heading;
            if ((aim.flags & aim_add_bias) != 0) {
                facing = static_cast<uint16_t>(facing + aim.heading_bias);
            }
            aim.x = add_coordinate(aim.x, oa::base::game_math::sine_scaled(facing, aim.magnitude));
            aim.z =
                add_coordinate(aim.z, oa::base::game_math::cosine_scaled(facing, aim.magnitude));
        }
        aim.y = static_cast<int32_t>(
            static_cast<uint32_t>(aim.y) + (static_cast<uint32_t>(aim.rise) << height_shift)
        );
    } else if ((aim.flags & aim_keep_height) == 0) {
        KingdomsUnit& unit = unit_required(world, aim.plain_unit, "aim_unit");
        const KingdomsUnitDef& def = definition_of(world, unit);
        int32_t sum = 0;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_CRUISE_SIGNED) != 0) {
            sum = static_cast<int32_t>(def.cruise_alt) + static_cast<int32_t>(game.sea_level);
        } else {
            sum = static_cast<int32_t>(grid_cell_of(hooks, unit).area_high_height) +
                  static_cast<int32_t>(def.cruise_alt);
        }
        aim.y = sum << height_shift;
    }
    if (aim.y > aim_height_limit) {
        aim.y = aim_height_limit;
    }
    out = {aim.x, aim.y, aim.z};
    return 1;
}

int32_t map_step_water_spray(WaterDroplet& spray, const MapWorld& world) {
    const KingdomsGame& game = match_of(world);
    spray.x = add_coordinate(spray.x, spray.dx);
    spray.y = add_coordinate(spray.y, spray.dy);
    spray.z = add_coordinate(spray.z, spray.dz);
    const int32_t height = map_ground_height(game, plot_span(world), {spray.x, spray.y, spray.z});
    if (static_cast<int32_t>(game.sea_level) <= height)
        return with_low_byte(height, 0);
    spray.countdown -= 1;
    int32_t mixed = spray.countdown;
    if (spray.countdown == 0) {
        spray.countdown = spray.phase_delay;
        spray.phase += 1;
        if (spray.phase > spray_phase_limit - 1)
            return with_low_byte(spray.phase, 0);
        if (spray.phase < 0) {
            missing_phase(spray.phase);
        }
        mixed = static_cast<int32_t>(spray_phase_value[spray.phase]);
        spray.phase_value = spray_phase_value[spray.phase];
    }
    return with_low_byte(mixed, 1);
}

int32_t map_step_spray_list(
    SprayList& list,
    SprayNode* nodes,
    int32_t node_count,
    uint32_t& free_head,
    const MapWorld& world
) {
    if (nodes == nullptr || list.sentinel >= static_cast<uint32_t>(node_count)) {
        missing("spray");
    }
    uint32_t index = nodes[list.sentinel].next;
    while (index != list.sentinel) {
        if (index >= static_cast<uint32_t>(node_count)) {
            missing("spray");
        }
        SprayNode& spray = nodes[index];
        const uint32_t next = spray.next;
        if ((map_step_water_spray(spray.drop, world) & 0xff) == 0) {
            if (spray.prev >= static_cast<uint32_t>(node_count) ||
                next >= static_cast<uint32_t>(node_count)) {
                missing("spray");
            }
            nodes[spray.prev].next = next;
            nodes[next].prev = spray.prev;
            spray.next = free_head;
            free_head = index;
            list.count -= 1;
        }
        index = next;
    }
    return (list.count & static_cast<int32_t>(0xffffff00u)) | (list.count != 0 ? 1 : 0);
}

int32_t map_sample_above_sea(const SeaProbe& probe, int32_t sample, const MapWorld& world) {
    const KingdomsGame& game = match_of(world);
    if (sample <= probe.limit) {
        const int32_t height = map_ground_height(game, plot_span(world), probe.point);
        if (height < static_cast<int32_t>(game.sea_level))
            return 0;
    }
    return 1;
}

void map_stamp_footprint(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks) {
    const uint32_t saved = unit.flags;
    if ((saved & unit_footprint_pending) == 0)
        return;
    unit.flags = saved & ~unit_footprint_pending;
    const KingdomsGame& game = match_of(world);
    const int32_t origin_x = unit.cell[0];
    const int32_t origin_z = unit.cell[1];
    const int32_t span_x = unit.footprint_x;
    const int32_t span_z = unit.footprint_z;
    MapPlot* row = &plot_on_map(world, origin_x, origin_z);
    if ((saved & OA_KINGDOMS_UNIT_STRUCTURE) != 0) {
        const KingdomsUnitDef& def = definition_of(world, unit);
        const uint8_t* yard = yard_of(hooks, unit);
        const uint8_t selected =
            yard_bit_for((unit.script_bits & script_bit_yard_low) != 0 ? 1 : 0);
        int32_t index = 0;
        for (int32_t z = 0; z < span_z; ++z) {
            MapPlot* plot = row;
            for (int32_t x = 0; x < span_x; ++x, ++plot, ++index) {
                const uint8_t cell = yard[index];
                if ((cell & selected) == 0) {
                    if (plot->ground_unit == unit.slot_index)
                        plot->ground_unit = 0;
                } else
                    claim_ground(*plot, unit, world);
                apply_gate_mark(*plot, def, cell);
            }
            row += game.map_tiles_x;
        }
        return;
    }
    if ((saved & occupy_mask) != occupy_ground)
        return;
    for (int32_t z = 0; z < span_z; ++z) {
        MapPlot* plot = row;
        for (int32_t x = 0; x < span_x; ++x, ++plot)
            claim_ground(*plot, unit, world);
        row += game.map_tiles_x;
    }
}

void map_visit_units_in_rect(
    uint32_t packed_origin,
    uint32_t packed_extent,
    const MapWorld& world,
    void (*visit)(void* context, KingdomsUnit& unit),
    void* context
) {
    if (visit == nullptr)
        missing("visit");
    const KingdomsGame& game = match_of(world);
    if (world.unit_grid == nullptr)
        missing("unit_grid");
    const int32_t origin_x = low_half(packed_origin);
    const int32_t origin_z = high_half(packed_origin);
    const int32_t far_x = origin_x + low_half(packed_extent);
    const int32_t far_z = origin_z + high_half(packed_extent);
    const int32_t x0 = (origin_x >> grid_bucket_shift) - grid_bucket_pad;
    const int32_t x1 = (far_x >> grid_bucket_shift) + grid_bucket_pad;
    const int32_t z0 = (origin_z >> grid_bucket_shift) - grid_bucket_pad;
    const int32_t z1 = (far_z >> grid_bucket_shift) + grid_bucket_pad;
    for (int32_t x = x0; x <= x1; ++x) {
        for (int32_t z = z0; z <= z1; ++z) {
            if (static_cast<uint32_t>(x) >= static_cast<uint32_t>(game.unit_grid_x) ||
                static_cast<uint32_t>(z) >= static_cast<uint32_t>(game.unit_grid_y))
                continue;
            const std::ptrdiff_t slot = static_cast<std::ptrdiff_t>(game.unit_grid_x) * z + x;
            visit_chain(
                world,
                world.unit_grid[slot].head,
                origin_x,
                origin_z,
                far_x,
                far_z,
                false,
                0,
                0,
                0,
                0,
                visit,
                context
            );
        }
    }
}

namespace {
template <class Inside>
void visit_world_buckets(
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1,
    const MapWorld& world,
    const Inside& inside,
    void (*visit)(void* context, KingdomsUnit& unit),
    void* context
) {
    if (visit == nullptr) {
        missing("visit");
    }
    const KingdomsGame& game = match_of(world);
    if (world.world_grid == nullptr) {
        missing("unit_grid");
    }
    const auto clamp = [](int32_t world_pos, int32_t size) {
        const int32_t bucket = world_pos >> world_bucket_shift;
        if (static_cast<uint32_t>(bucket) >= static_cast<uint32_t>(size))
            return bucket < 0 ? 0 : size - 1;
        return bucket;
    };
    const int32_t bx0 = clamp(x0, game.unit_grid_x);
    const int32_t bx1 = clamp(x1, game.unit_grid_x);
    const int32_t bz0 = clamp(z0, game.unit_grid_y);
    const int32_t bz1 = clamp(z1, game.unit_grid_y);
    for (int32_t z = bz0; z <= bz1; ++z) {
        for (int32_t x = bx0; x <= bx1; ++x) {
            const std::ptrdiff_t slot = static_cast<std::ptrdiff_t>(game.unit_grid_x) * z + x;
            visit_world_chain(world, world.world_grid[slot].head, inside, visit, context);
        }
    }
}

} // namespace

void map_visit_units_in_world_rect(
    int32_t x0,
    int32_t z0,
    int32_t x1,
    int32_t z1,
    const MapWorld& world,
    void (*visit)(void* context, KingdomsUnit& unit),
    void* context
) {
    visit_world_buckets(
        x0,
        z0,
        x1,
        z1,
        world,
        [=](const KingdomsUnit& unit) {
            return x0 <= unit.pos_x && unit.pos_x <= x1 && z0 <= unit.pos_z && unit.pos_z <= z1;
        },
        visit,
        context
    );
}

void sim_visit_area(
    const CellPoint& point,
    int32_t radius,
    const MapWorld& world,
    void (*visit)(void*, KingdomsUnit&),
    void* context
) {
    const auto square = [](int32_t value) {
        return static_cast<uint32_t>((static_cast<int64_t>(value) * value) >> 32);
    };
    const auto difference = [](int32_t a, int32_t b) {
        return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
    };
    const auto limit = static_cast<int32_t>(square(radius));
    visit_world_buckets(
        difference(point.x, radius),
        difference(point.z, radius),
        add_coordinate(point.x, radius),
        add_coordinate(point.z, radius),
        world,
        [&](const KingdomsUnit& unit) {
            const auto x = square(difference(unit.pos_x, point.x));
            const auto z = square(difference(unit.pos_z, point.z));
            return static_cast<int32_t>(x + z) <= limit;
        },
        visit,
        context
    );
}

void map_visit_footprint_units(
    uint32_t packed_origin,
    uint32_t packed_extent,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    StampVisit visit{&world, &hooks};
    map_visit_units_in_rect(packed_origin, packed_extent, world, stamp_visited, &visit);
}

void map_clear_footprint_ids(
    KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks
) {
    const KingdomsGame& game = match_of(world);
    const auto* link = external_grid_word(hooks, unit);
    if ((link ? *link : unit.grid_cell) != static_cast<uint32_t>(game.altitude_limit)) {
        const int32_t origin_x = unit.cell[0];
        const int32_t origin_z = unit.cell[1];
        const int32_t span_x = unit.footprint_x;
        const int32_t span_z = unit.footprint_z;
        MapPlot* row = &plot_on_map(world, origin_x, origin_z);
        if ((unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) == 0) {
            if ((unit.flags & occupy_mask) == occupy_ground) {
                for (int32_t z = 0; z < span_z; ++z) {
                    MapPlot* plot = row;
                    for (int32_t x = 0; x < span_x; ++x, ++plot) {
                        if (plot->ground_unit == unit.slot_index)
                            plot->ground_unit = 0;
                    }
                    row += game.map_tiles_x;
                }
            }
        } else {
            const uint8_t* yard = yard_of(hooks, unit);
            int32_t index = 0;
            for (int32_t z = 0; z < span_z; ++z) {
                MapPlot* plot = row;
                for (int32_t x = 0; x < span_x; ++x, ++plot, ++index) {
                    if (plot->ground_unit == unit.slot_index)
                        plot->ground_unit = 0;
                    if ((yard[index] & yard_solid) != 0)
                        plot->marks = static_cast<uint16_t>(
                            plot->marks & static_cast<uint16_t>(~plot_mark_solid_and_gate)
                        );
                }
                row += game.map_tiles_x;
            }
            if (hooks.grow_footprint == nullptr)
                missing("grow_footprint");
            hooks.grow_footprint(
                hooks.context,
                pack_cell(origin_x - 1, origin_z - 1),
                pack_cell(span_x + 2, span_z + 2)
            );
        }
    }
    const uint32_t saved = unit.flags;
    unit.flags = saved & ~unit_footprint_pending;
    if ((saved & unit_overlap_noticed) != 0) {
        unit.flags = saved & ~(unit_footprint_pending | unit_overlap_noticed);
        const uint32_t origin = pack_cell(unit.cell[0], unit.cell[1]);
        const uint32_t extent = pack_cell(unit.footprint_x, unit.footprint_z);
        map_visit_footprint_units(origin, extent, world, hooks);
    }
    if (hooks.stamp_class_grids == nullptr)
        missing("stamp_class_grids");
    hooks.stamp_class_grids(hooks.context, unit);
}

movement::FlyerWorld MapWorld::flyer_world(std::size_t count) const noexcept {
    movement::FlyerWorld flyers{};
    if (plots)
        flyers.plots = {plots, count};
    flyers.units = {units, units_end};
    flyers.definitions = {definitions, definition_count};
    flyers.random_state = random_state;
    return flyers;
}

void map_unlink_unit_plot(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks) {
    map_clear_footprint_ids(unit, world, hooks);
    if ((definition_of(world, unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0) {
        const KingdomsGame& game = match_of(world);
        const int32_t tiles = game.map_tiles_x * game.map_tiles_y;
        auto flyers = world.flyer_world(tiles > 0 ? static_cast<std::size_t>(tiles) : 0);
        oa::kingdoms::sim::movement::sim_step_flyers_first(unit, *world.game, false, flyers);
    }
    auto* link = external_grid_word(hooks, unit);
    if (unit.carrier == 0 && (link ? *link : unit.grid_cell) != 0) {
        if (hooks.unlink_grid_unit == nullptr)
            missing("unlink_grid_unit");
        hooks.unlink_grid_unit(hooks.context, unit);
    }
    if (link)
        *link = 0;
    else
        unit.grid_cell = 0;
}

void map_link_unit_plot(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks) {
    const KingdomsGame& game = match_of(world);
    if (unit.motion != 0) {
        if (hooks.note_motion_tick == nullptr)
            missing("note_motion_tick");
        hooks.note_motion_tick(hooks.context, unit.motion, game.sim_tick);
    }
    const int32_t origin_x = unit.cell[0];
    const int32_t origin_z = unit.cell[1];
    const int32_t span_x = unit.footprint_x;
    const int32_t span_z = unit.footprint_z;
    if (hooks.retarget_grid_link == nullptr)
        missing("retarget_grid_link");
    if (origin_x < 0 || origin_z < 0 || origin_x + span_x >= game.map_tiles_x ||
        origin_z + span_z >= game.map_tiles_y) {
        hooks.retarget_grid_link(hooks.context, unit, static_cast<uint32_t>(game.altitude_limit));
        return;
    }
    const int32_t bucket_x = unit.pos_x >> world_bucket_shift;
    const int32_t bucket_z = unit.pos_z >> world_bucket_shift;
    const int32_t grid_index = bucket_z * game.unit_grid_x + bucket_x;
    const auto cell_bytes = static_cast<int32_t>(sizeof(UnitGridCell));
    hooks.retarget_grid_link(hooks.context, unit, static_cast<uint32_t>(grid_index * cell_bytes));
    MapPlot* row = &plot_on_map(world, origin_x, origin_z);
    if ((unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0) {
        const KingdomsUnitDef& def = definition_of(world, unit);
        const uint8_t* yard = yard_of(hooks, unit);
        const uint8_t selected =
            yard_bit_for((unit.script_bits & script_bit_yard_low) != 0 ? 1 : 0);
        int32_t index = 0;
        for (int32_t z = 0; z < span_z; ++z) {
            MapPlot* plot = row;
            for (int32_t x = 0; x < span_x; ++x, ++plot, ++index) {
                const uint8_t cell = yard[index];
                if ((cell & selected) != 0)
                    claim_ground(*plot, unit, world);
                if ((cell & yard_solid) != 0) {
                    plot->marks = static_cast<uint16_t>(plot->marks | plot_mark_solid);
                    apply_gate_mark(*plot, def, cell);
                }
            }
            row += game.map_tiles_x;
        }
        if (hooks.grow_footprint == nullptr)
            missing("grow_footprint");
        hooks.grow_footprint(
            hooks.context, pack_cell(origin_x - 1, origin_z - 1), pack_cell(span_x + 2, span_z + 2)
        );
        if (hooks.refresh_window == nullptr)
            missing("refresh_window");
        hooks.refresh_window(
            hooks.context,
            pack_cell(unit.cell[0], unit.cell[1]),
            pack_cell(unit.footprint_x, unit.footprint_z)
        );
        return;
    }
    if ((unit.flags & occupy_mask) != occupy_ground)
        return;
    for (int32_t z = 0; z < span_z; ++z) {
        MapPlot* plot = row;
        for (int32_t x = 0; x < span_x; ++x, ++plot)
            claim_ground(*plot, unit, world);
        row += game.map_tiles_x;
    }
}

void map_refresh_plot_heights(uint32_t origin, uint32_t extent, const MapWorld& world) {
    namespace grid = oa::sim::occupancy_shared;
    const auto& game = match_of(world);
    const auto plots = plot_span(world);
    const int32_t x = low_half(origin);
    const int32_t z = high_half(origin);
    const auto bound = [](int32_t value) { return static_cast<uint32_t>(std::max(value, 0)); };
    grid::plot_extrema(
        plots,
        std::span{world.plots, plots.size()},
        static_cast<uint32_t>(game.map_tiles_x),
        static_cast<uint32_t>(game.map_tiles_y),
        grid::Boundary::preserve,
        {bound(x), bound(z), bound(x + low_half(extent)), bound(z + high_half(extent))}
    );
}

void map_refresh_footprint(KingdomsUnit& unit, const MapWorld& world, const FootprintHooks& hooks) {
    unit.flags |= unit_footprint_pending;
    const uint32_t origin = pack_cell(unit.cell[0], unit.cell[1]);
    const uint32_t extent = pack_cell(unit.footprint_x, unit.footprint_z);
    map_visit_footprint_units(origin, extent, world, hooks);
    if (hooks.refresh_window == nullptr)
        missing("refresh_window");
    hooks.refresh_window(hooks.context, origin, extent);
}

uint8_t map_footprint_base_height(
    const KingdomsUnitDef& def, const uint8_t* yard, uint32_t packed_cell, const MapWorld& world
) {
    const int32_t cell_x = low_half(packed_cell);
    const int32_t cell_z = high_half(packed_cell);
    const KingdomsGame& game = match_of(world);
    if (cell_x <= 0 || cell_z <= 0)
        return 0;
    const int32_t span_x = def.footprint_x;
    const int32_t span_z = def.footprint_z;
    if (cell_x + span_x >= game.map_tiles_x || cell_z + span_z >= game.map_tiles_y)
        return 0;
    uint8_t min_low = 0xff;
    uint8_t max_high = 0;
    if (yard == nullptr && span_x > 0 && span_z > 0)
        missing("yard");
    int32_t index = 0;
    MapPlot* row = &plot_on_map(world, cell_x, cell_z);
    if (span_z > 0) {
        for (int32_t z = 0; z < span_z; ++z) {
            MapPlot* plot = row;
            for (int32_t x = 0; x < span_x; ++x, ++plot, ++index) {
                const uint8_t cell = yard[index];
                if ((cell & yard_sample_height) != 0) {
                    if (plot->low_height < min_low)
                        min_low = plot->low_height;
                    if (max_high < plot->high_height)
                        max_high = plot->high_height;
                }
                if ((cell & yard_extra_height) != 0 && max_high < plot->high_height) {
                    // The extra corner is tracked and then unused.
                    static_cast<void>(plot->high_height);
                }
            }
            row += game.map_tiles_x;
        }
        if (min_low <= max_high)
            return min_low;
    }
    return static_cast<uint8_t>(game.sea_level - def.waterline);
}

int32_t map_footprint_clear_of_units(
    const KingdomsUnit& unit,
    int32_t select_tight,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    const int32_t cell_x = unit.cell[0];
    const int32_t cell_z = unit.cell[1];
    const KingdomsGame& game = match_of(world);
    if (cell_x <= 0 || cell_z <= 0)
        return 0;
    const int32_t end_x = cell_x + unit.footprint_x;
    const int32_t end_z = cell_z + unit.footprint_z;
    if (end_x >= game.map_tiles_x || end_z >= game.map_tiles_y)
        return 0;
    const uint8_t selected = yard_bit_for(select_tight != 0 ? 1 : 0);
    const uint8_t* yard = yard_of(hooks, unit);
    int32_t index = 0;
    for (int32_t z = cell_z; z < end_z; ++z) {
        for (int32_t x = cell_x; x < end_x; ++x, ++index) {
            if ((yard[index] & selected) == 0)
                continue;
            const MapPlot& plot = plot_on_map(world, x, z);
            if (plot.ground_unit == 0)
                continue;
            KingdomsUnit* other = occupant_alive(world, plot.ground_unit);
            if (other != nullptr && other != &unit)
                return 0;
        }
    }
    return 1;
}

int32_t map_test_yard_cells(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t packed_cell,
    uint16_t allowed_slot,
    const KingdomsPlayer* seat,
    const uint8_t* los_bytes,
    bool los_uses_bytes,
    int32_t allow_moving,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    accepted_height = 0;
    const int32_t cell_x = low_half(packed_cell);
    const int32_t cell_z = high_half(packed_cell);
    const KingdomsGame& game = match_of(world);
    if (cell_x < 1 || cell_z < 1)
        return 0;
    const int32_t span_x = def.footprint_x;
    const int32_t span_z = def.footprint_z;
    if (cell_x + span_x >= game.map_tiles_x || cell_z + span_z >= game.map_tiles_y)
        return 0;
    bool los_cell = true;
    if (seat != nullptr) {
        const int32_t x_steps = span_x + cell_x * 2;
        const int32_t z_steps = span_z + cell_z * 2;
        const uint32_t x_world = static_cast<uint32_t>(x_steps) << sight_world_shift;
        const uint32_t z_world = static_cast<uint32_t>(z_steps) << sight_world_shift;
        const uint8_t height =
            read_cell_height(hooks, static_cast<int16_t>(cell_x), static_cast<int16_t>(cell_z));
        const int32_t column = static_cast<int32_t>(
            static_cast<int16_t>(x_world >> height_shift) >> sight_bucket_shift
        );
        const int32_t height_half = static_cast<int32_t>(
            static_cast<int16_t>(static_cast<uint32_t>(height) << height_shift >> height_shift) >> 1
        );
        const int32_t row =
            (static_cast<int32_t>(static_cast<int16_t>(z_world >> height_shift)) - height_half) >>
            sight_bucket_shift;
        if (static_cast<uint32_t>(column) >= seat->los_pitch ||
            static_cast<uint32_t>(row) >= seat->los_rows)
            return 0;
        if (world.sight_words == nullptr)
            missing("sight_words");
        const uint32_t bit = 1u << (game.periodic_seat & sight_bit_mask);
        const uint32_t sight_index =
            static_cast<uint32_t>(row) * seat->los_pitch + static_cast<uint32_t>(column);
        if ((static_cast<uint32_t>(world.sight_words[sight_index]) & bit) == 0)
            return 0;
        if (los_uses_bytes) {
            los_cell = false;
            if (static_cast<uint32_t>(column) < seat->los_pitch &&
                static_cast<uint32_t>(row) < seat->los_rows) {
                if (los_bytes == nullptr)
                    missing("los_bytes");
                los_cell = los_bytes
                               [static_cast<uint32_t>(row) * seat->los_pitch +
                                static_cast<uint32_t>(column)] != 0;
            }
        } else if (
            static_cast<uint32_t>(column) >= seat->los_pitch ||
            static_cast<uint32_t>(row) >= seat->los_rows
        )
            los_cell = false;
        else
            los_cell = (static_cast<uint32_t>(world.sight_words[sight_index]) & bit) != 0;
    }
    uint8_t min_low = 0xff;
    uint8_t max_high = 0;
    uint8_t extra_high = 0;
    int32_t sacred_seen = 0;
    int32_t sacred_count = 0;
    int32_t sacred_area = sacred_area_seed;
    if (span_z > 0) {
        if (yard == nullptr && span_x > 0)
            missing("yard");
        int32_t index = 0;
        MapPlot* row = &plot_on_map(world, cell_x, cell_z);
        for (int32_t z = 0; z < span_z; ++z) {
            MapPlot* plot = row;
            for (int32_t x = 0; x < span_x; ++x, ++plot, ++index) {
                const uint8_t cell = yard[index];
                if ((cell & yard_sample_height) != 0) {
                    if (plot->low_height < min_low)
                        min_low = plot->low_height;
                    if (max_high < plot->high_height)
                        max_high = plot->high_height;
                }
                if ((cell & yard_extra_height) != 0 && extra_high < plot->high_height)
                    extra_high = plot->high_height;
                if ((cell & yard_solid) != 0 && (plot->marks & plot_mark_solid) != 0 && los_cell)
                    return 0;
                if ((cell & yard_occupy) != 0 && plot->ground_unit != 0) {
                    KingdomsUnit* other = occupant_alive(world, plot->ground_unit);
                    if (other != nullptr && other->slot_index != allowed_slot && los_cell) {
                        if (allow_moving == 0 || other->motion == 0)
                            return 0;
                    }
                }
                if ((cell & yard_blocking_feature) != 0 && feature_blocks(world, *plot))
                    return 0;
                if ((cell & yard_indestructible_feature) != 0 &&
                    feature_indestructible(world, *plot))
                    return 0;
                if ((cell & yard_sacred_site) != 0) {
                    sacred_seen = los_cell_on;
                    const SacredHit hit = sacred_hit(world, *plot);
                    if (hit.present) {
                        sacred_area = hit.area;
                        sacred_count += 1;
                    }
                }
            }
            row += game.map_tiles_x;
        }
        if (sacred_seen != 0 && sacred_count < sacred_area)
            return 0;
    }
    uint8_t base = 0;
    if (max_high >= min_low) {
        const int32_t rise = static_cast<int32_t>(max_high) - static_cast<int32_t>(min_low);
        if (rise > static_cast<int32_t>(def.max_slope))
            return 0;
        base = min_low;
    } else
        base = static_cast<uint8_t>(game.sea_level - def.waterline);
    if (extra_high > base)
        return 0;
    const int32_t sea = game.sea_level;
    if (static_cast<int32_t>(min_low) < sea - static_cast<int32_t>(def.max_water_depth))
        return 0;
    const uint8_t top = max_high > extra_high ? max_high : extra_high;
    if (static_cast<int32_t>(top) > sea - static_cast<int32_t>(def.min_water_depth))
        return 0;
    accepted_height = base;
    return 1;
}

int32_t map_test_move_cells(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint16_t allowed_slot,
    uint32_t packed_cell,
    int32_t mode,
    int32_t allow_moving,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    const int16_t cell_x = low_half(packed_cell);
    const int16_t cell_z = high_half(packed_cell);
    const KingdomsGame& game = match_of(world);
    const bool placed = cell_x >= 0 && static_cast<int32_t>(packed_cell) >= 0 &&
                        static_cast<int32_t>(def.footprint_x) + cell_x < game.map_tiles_x &&
                        static_cast<int32_t>(def.footprint_z) + cell_z < game.map_tiles_y;
    if (!placed)
        return mode == 2 ? 1 : 0;
    if (def.bmcode == 0)
        return map_test_yard_cells(
            def,
            yard,
            packed_cell,
            0,
            nullptr,
            nullptr,
            false,
            allow_moving,
            accepted_height,
            world,
            hooks
        );
    if (mode != 1)
        return 1;
    const int32_t span_x = def.footprint_x;
    const int32_t span_z = def.footprint_z;
    MapPlot* row = &plot_on_map(world, cell_x, cell_z);
    for (int32_t z = 0; z < span_z; ++z) {
        MapPlot* plot = row;
        for (int32_t x = 0; x < span_x; ++x, ++plot) {
            if (feature_blocks(world, *plot))
                return 0;
            if (plot->ground_unit != 0) {
                KingdomsUnit* other = occupant_alive(world, plot->ground_unit);
                if (other != nullptr && other->slot_index != allowed_slot) {
                    if (allow_moving == 0 || other->motion == 0)
                        return 0;
                }
            }
            const int32_t sea = game.sea_level;
            const int32_t low = plot->low_height;
            const int32_t high = plot->high_height;
            if (low < sea - static_cast<int32_t>(def.max_water_depth) ||
                high > sea - static_cast<int32_t>(def.min_water_depth))
                return 0;
            const uint32_t difference = static_cast<uint32_t>(high) - static_cast<uint32_t>(low);
            if (plot->low_height < game.sea_level) {
                if (static_cast<int32_t>(def.max_water_slope) < static_cast<int32_t>(difference))
                    return 0;
            } else if (static_cast<int32_t>(def.max_slope) < static_cast<int32_t>(difference))
                return 0;
        }
        row += game.map_tiles_x;
    }
    return 1;
}

int32_t map_grade_rect(
    const data::defs_movement::MovementClass& grader,
    int32_t origin_x,
    int32_t origin_z,
    int32_t width,
    int32_t height,
    CellGradeWindow& window,
    const MapWorld& world
) {
    const KingdomsGame& game = match_of(world);
    if (origin_x < 0 || origin_z < 0 || origin_x + width >= game.map_tiles_x ||
        origin_z + height >= game.map_tiles_y)
        return 0;
    int32_t best = grade_best;
    for (int32_t z = 0; z < height; ++z) {
        for (int32_t x = 0; x < width; ++x) {
            const MapPlot* plot = map_plot_cell(game, plot_span(world), origin_x + x, origin_z + z);
            if (plot == nullptr) {
                missing("plot");
            }
            const int32_t grade =
                map_grade_cell(grader, *plot, origin_x + x, origin_z + z, window, world);
            if (grade == 0) {
                return 0;
            }
            if (grade < best)
                best = grade;
        }
    }
    return best;
}

int32_t map_grade_rect_with_edges(
    const data::defs_movement::MovementClass& grader,
    int32_t origin_x,
    int32_t origin_z,
    CellGradeWindow& window,
    const MapWorld& world
) {
    const int32_t span_x = grader.footprint_x;
    const int32_t span_z = grader.footprint_z;
    const int32_t inner = map_grade_rect(grader, origin_x, origin_z, span_x, span_z, window, world);
    if (inner <= grade_edge_keep)
        return inner;
    if (map_grade_rect(grader, origin_x - 1, origin_z - 1, span_x + 1, 1, window, world) <
        grade_edge_low) {
        return grade_edge_keep;
    }
    if (map_grade_rect(grader, origin_x + span_x, origin_z - 1, 1, span_z + 1, window, world) <
        grade_edge_low) {
        return grade_edge_keep;
    }
    if (map_grade_rect(grader, origin_x, origin_z + span_z, span_x + 1, 1, window, world) <
        grade_edge_low) {
        return grade_edge_keep;
    }
    if (map_grade_rect(grader, origin_x - 1, origin_z, 1, span_z + 1, window, world) <
        grade_edge_low) {
        return grade_edge_keep;
    }
    return inner;
}

int32_t map_grade_cell(
    const data::defs_movement::MovementClass& grader,
    const MapPlot& plot,
    int32_t x,
    int32_t z,
    CellGradeWindow& window,
    const MapWorld& world
) {
    const int32_t stored = map_load_window_grade(window, x, z);
    if (stored != 0) {
        return stored - 1;
    }
    const int32_t feature = grade_feature(world, plot);
    if (feature < 0) {
        return remember_grade(window, x, z, 0);
    }
    int32_t grade = feature > 0 ? 1 : grade_best;
    const KingdomsGame& game = match_of(world);
    KingdomsUnit* other = occupant_alive(world, plot.ground_unit);
    if (other != nullptr) {
        const KingdomsUnitDef& def = definition_of(world, *other);
        const bool gate = (def.capability_flags & OA_KINGDOMS_CAP_GATE) != 0 &&
                          (plot.marks & plot_mark_gate) != 0;
        if (gate) {
            if (grade > grade_gate) {
                grade = grade_gate;
            }
        } else if (other->motion == 0) {
            return remember_grade(window, x, z, 0);
        } else if (static_cast<uint32_t>(other - world.units) + 1u != grader.noted_unit) {
            const uint32_t tick = motion_of(world, other->motion).stamp;
            if (tick < grader.far_tick) {
                return remember_grade(window, x, z, 0);
            }
            if (tick < grader.near_tick && grade > grade_recent) {
                grade = grade_recent;
            }
        }
    }
    const int32_t sea = game.sea_level;
    const int32_t low = plot.low_height;
    const int32_t high = plot.high_height;
    if (low < sea - static_cast<int32_t>(grader.max_water_depth) ||
        high > sea - static_cast<int32_t>(grader.min_water_depth)) {
        return remember_grade(window, x, z, 0);
    }
    const uint8_t slope = static_cast<uint8_t>(plot.high_height - plot.low_height);
    const bool underwater = plot.low_height < game.sea_level;
    const uint8_t soft = underwater ? grader.bad_water_slope : grader.bad_slope;
    const uint8_t hard = underwater ? grader.max_water_slope : grader.max_slope;
    const bool road = (plot.marks & plot_mark_road) != 0;
    if (slope <= soft || road) {
        if (slope > soft && slope > hard) {
            return remember_grade(window, x, z, 0);
        }
        if (grade > grade_edge_keep &&
            (low < sea - static_cast<int32_t>(grader.bad_max_water_depth) ||
             high > sea - static_cast<int32_t>(grader.bad_min_water_depth))) {
            grade = grade_edge_keep;
        }
    } else if (slope > hard)
        return remember_grade(window, x, z, 0);
    else if (grade > grade_edge_keep) {
        grade = grade_edge_keep;
    }
    if (!road && grade > grade_edge_low) {
        grade = grade_edge_low;
    }
    return remember_grade(window, x, z, grade);
}

uint32_t map_find_passable_cell(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    uint32_t packed_cell,
    int32_t& accepted_height,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    if (move_accepted(hooks, def, yard, packed_cell, accepted_height, world) != 0) {
        return packed_cell;
    }
    const int32_t origin_x = low_half(packed_cell);
    const int32_t origin_z = high_half(packed_cell);
    int32_t z_low = origin_z;
    int32_t z_high = origin_z;
    const KingdomsGame& game = match_of(world);
    for (int32_t radius = 1; radius < passable_ring_limit; ++radius) {
        int16_t z_cell = static_cast<int16_t>(origin_z - radius);
        while (static_cast<int32_t>(z_cell) <= origin_z + radius) {
            if (z_cell >= 0 && z_cell < game.map_tiles_y) {
                int32_t x0 = origin_x - radius;
                if (x0 < 0) {
                    x0 = 0;
                }
                int32_t x1 = origin_x + radius;
                if (x1 >= game.map_tiles_x) {
                    x1 = game.map_tiles_x - 1;
                }
                for (int32_t x = x0; static_cast<int16_t>(x) <= static_cast<int16_t>(x1); ++x) {
                    const uint32_t cell = pack_cell(x, z_cell);
                    if (move_accepted(hooks, def, yard, cell, accepted_height, world) != 0) {
                        return cell;
                    }
                }
            }
            z_cell = static_cast<int16_t>(z_cell + static_cast<int16_t>(radius * 2));
        }
        int16_t x_cell = static_cast<int16_t>(origin_x - radius);
        while (static_cast<int32_t>(x_cell) <= origin_x + radius) {
            if (x_cell >= 0 && x_cell < game.map_tiles_x) {
                const int32_t za = z_low < 0 ? 0 : z_low;
                const int32_t zb = z_high >= game.map_tiles_y ? game.map_tiles_y - 1 : z_high;
                for (int32_t z = za; static_cast<int16_t>(z) <= static_cast<int16_t>(zb); ++z) {
                    const uint32_t cell = pack_cell(x_cell, z);
                    if (move_accepted(hooks, def, yard, cell, accepted_height, world) != 0) {
                        return cell;
                    }
                }
            }
            const int32_t column_step = radius * 2;
            x_cell = static_cast<int16_t>(x_cell + static_cast<int16_t>(column_step));
        }
        z_low -= 1;
        z_high += 1;
    }
    return packed_cell;
}

bool map_find_build_cell(
    const SeatSearch& seat,
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    const KingdomsWeapon* spell,
    const CellPoint& origin,
    int32_t radius,
    uint32_t* cell,
    const MapWorld& world,
    const FootprintHooks& hooks
) {
    constexpr int attempts = 30;
    constexpr int32_t short_range = 1000;
    constexpr uint32_t half = OA_KINGDOMS_CELL / 2;
    const auto grid = def.min_water_depth < 0 ? seat.land_grid : seat.water_grid;
    if (!world.random_state || !grid.step_x || !grid.step_z)
        missing("build grid");
    const bool armed = !def.bmcode && (def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS);
    if (armed && !spell)
        missing("structure spell");
    const bool close = armed && spell->range < short_range && !def.build_list_a;
    const auto draw = [&](int32_t bound) {
        return oa::base::game_math::random_bounded(
            *world.random_state, static_cast<uint32_t>(bound)
        );
    };
    const auto axis =
        [&](int32_t centre, int32_t offset, int16_t size, int16_t step, int16_t phase) {
            const auto shifted = static_cast<uint32_t>(centre) - static_cast<uint32_t>(offset) +
                                 half - static_cast<uint32_t>(size) * half;
            const int32_t tile = static_cast<int32_t>(shifted) >> cell_shift;
            const int32_t jitter = static_cast<int32_t>(draw(step - size - grid.margin));
            return static_cast<int16_t>((tile / step) * step + phase + jitter);
        };
    for (int attempt = 0; attempt < attempts; ++attempt) {
        uint32_t distance{};
        if (close) {
            do {
                distance = draw(radius / 2);
                distance += draw(radius / 2);
                distance += draw(radius / 2);
            } while (static_cast<int32_t>(distance) > radius);
        } else {
            distance = draw(radius);
        }
        const auto direction = static_cast<uint16_t>(draw(1 << height_shift));
        const auto magnitude = static_cast<int32_t>(distance << height_shift);
        const auto x = axis(
            origin.x,
            oa::base::game_math::sine_scaled(direction, magnitude),
            def.footprint_x,
            grid.step_x,
            grid.phase_x
        );
        const auto z = axis(
            origin.z,
            oa::base::game_math::cosine_scaled(direction, magnitude),
            def.footprint_z,
            grid.step_z,
            grid.phase_z
        );
        const auto location = pack_cell(x, z);
        int32_t height{};
        if (!map_test_move_cells(def, yard, 0, location, 1, 0, height, world, hooks))
            continue;
        bool blocked = false;
        for (int32_t row = 0; row < def.footprint_z; ++row) {
            for (int32_t col = 0; col < def.footprint_x; ++col) {
                if (sacred_hit(world, plot_on_map(world, x + col, z + row)).present)
                    blocked = true;
            }
        }
        if (blocked)
            continue;
        if (cell)
            *cell = location;
        return true;
    }
    return false;
}

} // namespace oa::kingdoms::sim::map
