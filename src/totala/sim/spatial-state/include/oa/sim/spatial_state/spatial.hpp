// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/core/feature_def.h"
#include "oa/base/game_math/wrap.hpp"
#include "oa/core/map_plot.h"
#include "oa/core/unit.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace oa::sim::spatial_state {
using UnitId = uint16_t;
inline constexpr UnitId no_unit = 0;
inline constexpr uint32_t terrain_occupancy_mask = OA_UNIT_FLAG_OCCUPANCY_MASK;
inline constexpr uint32_t masked_footprint_flag = OA_UNIT_FLAG_BUILDING;
inline constexpr uint32_t collision_other = OA_UNIT_FLAG_COLLISION_OTHER;
inline constexpr uint32_t collision_self = OA_UNIT_FLAG_COLLISION_SELF;

// Plot feature words (MapPlot.feature). Words from first_reserved_feature up
// carry no feature index of their own.
inline constexpr uint16_t no_feature = 0xffff;
inline constexpr uint16_t feature_continuation =
    0xfffe; // footprint cell; feature_back_x/feature_back_z lead back to the origin
inline constexpr uint16_t first_reserved_feature = 0xfffb;

// MapPlot.flags bit set under a placed building's claiming yard cell.
inline constexpr uint8_t plot_claimed = 0x02;

/// The spatial layer's own words of one map cell: the units standing on it.
///
/// The cell's heights, metal, feature word and claim mark are its canonical
/// MapPlot's (World::map_plots), which the accessors below read; nothing of
/// the MapPlot is repeated here, so a copy of a Plot is a whole copy of these
/// words and nothing else. The match copies the words to the MapPlot after
/// the players' tick (Match::project_plot_occupants), which is when the
/// feature tick and the saved image read them.
struct Plot {
    UnitId ground{}; // occupancy kind 1, MapPlot.ground_unit
    UnitId air{};    // occupancy kind 2, MapPlot.air_unit
};

/// Resolves a plot's feature word to a feature-table index.
///
/// A word below 0xfffb indexes the table when it is in range. A 0xfffe
/// continuation is followed back by the plot's footprint offset (back_x, back_z)
/// to the origin's word. Any other word is no feature.
///
/// @param word the plot's feature word (MapPlot.feature)
/// @param back_x columns back to the footprint origin
/// @param back_z rows back to the footprint origin
/// @param map_width map width in plots
/// @param plot_index row-major index of the plot the word came from
/// @param words every plot's feature word, row-major
/// @param table_count number of entries in the feature table
/// @return the feature index, or nullopt for no feature or an origin outside `words`
/// @quirk The index reached through a 0xfffe continuation is not checked against the table limit.
[[nodiscard]] inline std::optional<uint16_t> resolve_feature_index(
    uint16_t word,
    uint8_t back_x,
    uint8_t back_z,
    uint32_t map_width,
    std::size_t plot_index,
    std::span<const uint16_t> words,
    uint32_t table_count
) noexcept {
    if (word < first_reserved_feature) {
        if (word < table_count)
            return word;
        return std::nullopt;
    }
    if (word != feature_continuation)
        return std::nullopt;
    const auto back = static_cast<std::size_t>(back_z) * map_width + back_x;
    if (back > plot_index || plot_index - back >= words.size())
        return std::nullopt;
    const auto redirected = words[plot_index - back];
    if (redirected < first_reserved_feature)
        return redirected;
    return std::nullopt;
}

/// Converts a signed 16.16 X/Z position to its map cell.
///
/// The cell is each coordinate shifted down 20 bits. A cell outside the map has
/// no plot; a projectile over such a cell is retired by its caller.
///
/// @param x signed 16.16 world X
/// @param z signed 16.16 world Z
/// @param width map width in plots
/// @param height map height in plots
/// @param[out] cell_x cell column, written even when off the map
/// @param[out] cell_z cell row, written even when off the map
/// @return true when the cell lies on the map
[[nodiscard]] inline bool position_to_cell(
    int32_t x, int32_t z, int32_t width, int32_t height, int32_t& cell_x, int32_t& cell_z
) noexcept {
    cell_x = x >> 20;
    cell_z = z >> 20;
    return cell_x >= 0 && cell_x < width && cell_z >= 0 && cell_z < height;
}

/// Returns the row-major plot index of an integer map cell.
///
/// A negative cell, or a cell at or past the map width or height, is no plot.
/// This does not shift a 16.16 position and does not follow a 0xfffe footprint
/// continuation.
///
/// @param cell_x cell column
/// @param cell_z cell row
/// @param plots the map's canonical plots, row-major
/// @param width map width in plots
/// @param height map height in plots
/// @return the plot index, or nullopt off the map or past the end of `plots`
[[nodiscard]] inline std::optional<std::size_t> plot_index_at(
    int32_t cell_x, int32_t cell_z, std::span<const MapPlot> plots, int32_t width, int32_t height
) noexcept {
    if (cell_x < 0 || cell_x >= width || cell_z < 0 || cell_z >= height)
        return std::nullopt;
    const auto index = static_cast<std::size_t>(cell_z) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(cell_x);
    if (index >= plots.size())
        return std::nullopt;
    return index;
}

/// Converts a signed plot slot back to its map cell.
///
/// The slot is the row-major index width * z + x that plot_index_at forms. x is
/// slot % width and z is slot / width, each truncated to a signed 16-bit word;
/// the division truncates toward zero. Feature removal packs this pair for the
/// movement-map refresh.
///
/// @param slot signed row-major plot index
/// @param width map width in plots
/// @return {x, z}, or nullopt for a zero width
[[nodiscard]] inline std::optional<std::array<int16_t, 2>>
plot_index_to_cell(int32_t slot, int32_t width) noexcept {
    if (width == 0)
        return std::nullopt;
    const auto narrow = [](int32_t value) noexcept {
        return static_cast<int16_t>(static_cast<uint16_t>(value));
    };
    return std::array<int16_t, 2>{narrow(slot % width), narrow(slot / width)};
}

/// Returns the plot index of the feature origin under a 16.16 position.
///
/// Uses the same signed 16.16 cell shift as position_to_cell. Word 0xfffe is a
/// footprint continuation, so the origin at (cell_x - back_x, cell_z - back_z) is
/// returned, back_x being the high byte of MapPlot.feature_record and back_z
/// its low byte; any other word stays on this cell. The walk is one step.
///
/// @param x signed 16.16 world X
/// @param z signed 16.16 world Z
/// @param plots the map's canonical plots, row-major
/// @param width map width in plots
/// @param height map height in plots
/// @return the origin's plot index, or nullopt when the cell or the origin is off the map
[[nodiscard]] inline std::optional<std::size_t> feature_origin_plot_at(
    int32_t x, int32_t z, std::span<const MapPlot> plots, int32_t width, int32_t height
) noexcept {
    const auto cell_x = x >> 20;
    const auto cell_z = z >> 20;
    if (cell_x < 0 || cell_x >= width || cell_z < 0 || cell_z >= height)
        return std::nullopt;
    const auto index = static_cast<std::size_t>(cell_z) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(cell_x);
    if (index >= plots.size())
        return std::nullopt;
    if (plots[index].feature != feature_continuation)
        return index;
    const uint16_t record = plots[index].feature_record;
    const auto origin_x = cell_x - static_cast<int32_t>(record >> 8);
    const auto origin_z = cell_z - static_cast<int32_t>(record & 0xffu);
    if (origin_x < 0 || origin_x >= width || origin_z < 0 || origin_z >= height)
        return std::nullopt;
    const auto origin = static_cast<std::size_t>(origin_z) * static_cast<std::size_t>(width) +
                        static_cast<std::size_t>(origin_x);
    if (origin >= plots.size())
        return std::nullopt;
    return origin;
}

/// Returns the mean of a plot's high and low heights under a 16.16 position.
///
/// The signed high words of X and Z are divided by 16 toward zero to give the
/// cell, which plot_index_at looks up. The plot's high and low heights are added
/// and shifted right once. This does not interpolate like the terrain height
/// sample and does not follow a 0xfffe footprint.
///
/// @param x signed 16.16 world X
/// @param z signed 16.16 world Z
/// @param plots the map's canonical plots, row-major
/// @param width map width in plots
/// @param height map height in plots
/// @return (low_height + high_height) >> 1, or -1 when there is no plot
[[nodiscard]] inline int32_t plot_mean_height_at(
    int32_t x, int32_t z, std::span<const MapPlot> plots, int32_t width, int32_t height
) noexcept {
    using oa::base::game_math::signed_high_word;
    const auto index =
        plot_index_at(signed_high_word(x) / 16, signed_high_word(z) / 16, plots, width, height);
    if (!index)
        return -1;
    return (static_cast<int32_t>(plots[*index].low_height) +
            static_cast<int32_t>(plots[*index].high_height)) >>
           1;
}

// Bucket.edges bits: the map edges a bucket lies on.
inline constexpr uint32_t bucket_edge_north = 0x01; // first row
inline constexpr uint32_t bucket_edge_south = 0x02; // last row
inline constexpr uint32_t bucket_edge_west = 0x04;  // first column
inline constexpr uint32_t bucket_edge_east = 0x08;  // last column
inline constexpr uint32_t bucket_off_map = 0x10;    // the off-map bucket
inline constexpr uint32_t off_map_bucket_edges = 0x1f;

// One 8 by 8 plot block of the unit grid.
struct Bucket {
    uint8_t high_height{};      // highest plot high_height, at least sea level
    uint8_t area_high_height{}; // highest high_height of it and its eight neighbours
    uint32_t edges{};           // bucket_edge_* bits
    UnitId head{};              // first unit of the bucket's chain
};

// The spatial fields of one unit, projected from its canonical records.
struct Unit {
    UnitId id{};                        // Unit.id; zero is the empty plot/list sentinel
    std::array<uint32_t, 3> position{}; // Unit.position, signed 16.16 words
    std::array<int16_t, 2> cell{};      // Unit.cell_x, Unit.cell_z
    std::array<int16_t, 2> footprint{}; // Unit.footprint_x, Unit.footprint_z
    uint32_t flags{};                   // Unit.flags
    bool object_present{};              // the unit has a movement object (Unit.movement)
    bool owner_object_present{};        // the owner's Player.in_use is nonzero
    uint8_t owner_status{};             // the owner's Player.status
    bool yard_open{};                   // Unit.build_flags bit 2
    std::span<const uint8_t> yard_mask; // UnitDef.yard_map, footprint row-major
    bool spatial_link_locked{};         // Unit.attach_parent is set: the unit rides a parent
    bool bucket_linked{};               // Unit.spatial_bucket is set
    std::optional<std::size_t> bucket;  // the bucket Unit.spatial_bucket names; nullopt off the map
    // Unit.attach_next: the next unit of the bucket chain, or of the parent's
    // children.
    UnitId next_in_bucket{};
    UnitId first_attachment{}; // Unit.attach_first_child; children chain through next_in_bucket
    uint32_t object_tick{};    // the movement object's occupancy change tick
    uint8_t max_slope{};       // UnitDef.max_slope
    uint8_t max_water_slope{}; // UnitDef.max_water_slope
    int16_t max_water_depth{}; // UnitDef.max_water_depth
    int16_t min_water_depth{}; // UnitDef.min_water_depth
    int8_t bm_code{};          // UnitDef.bm_code
    // Kept by unit_entry while World::fill_unit is set: the World::fill_round
    // that last filled this entry, and the entry that round filled before it
    // (no_unit for the round's first).
    uint32_t filled_round{};
    UnitId previous_filled{};
};

/// The most plot writes World::written_occupants lists.
inline constexpr std::size_t written_occupant_capacity = 4096;

struct World {
    uint32_t terrain_width{}, terrain_height{}; // Game.map_width, Game.map_height
    // The spatial words of each plot, row-major. The world owns them.
    std::vector<Plot> plots;
    // The canonical plot of each entry of `plots`, row-major: its heights,
    // metal and feature word, which the plot accessors read, and the claim
    // mark (plot_claimed), which the yard walks write. The match's canonical
    // world owns them; this is a view of them.
    std::span<MapPlot> map_plots;
    // The FeatureDef table the feature words of `map_plots` index. The
    // match's canonical world owns it.
    std::span<const FeatureDef> feature_defs;
    // The index in `plots` of each plot whose ground or air word was written
    // since the list was last emptied, in the order written, the first
    // written_occupant_count of them; a plot written twice is listed twice.
    // Writes past written_occupant_capacity are not listed and set
    // written_occupants_lost instead. Whoever keeps another copy of the words
    // empties the list.
    std::array<uint32_t, written_occupant_capacity> written_occupants{};
    uint32_t written_occupant_count{};
    bool written_occupants_lost{};
    uint32_t bucket_width{}; // Game.bucket_width
    uint32_t bucket_height{};
    std::vector<Bucket> buckets;
    Bucket outside_bucket; // the off-map bucket
    std::span<Unit> units; // indexed by UnitId
    uint32_t tick{};       // Game.tick
    uint8_t sea_level{};   // Game.sea_level
    // units.lower-index-keeps-cell: of two units claiming a cell the lower id
    // has it; false keeps the first, unless a remote player owns it.
    bool lower_index_keeps_cell{};
    // When set, unit_entry hands each entry of `units` to fill_unit (with
    // fill_context) the first time it reaches the entry in a round, before the
    // entry is read or written, so the host can fill it from its own records.
    // Null reads the entries as they stand.
    void (*fill_unit)(void* context, Unit& unit){};
    void* fill_context{};
    uint32_t fill_round{}; // the current round of fill_unit calls
    // The entry the current round filled last; the round's entries chain back
    // through Unit.previous_filled.
    UnitId last_filled{};

    /// Returns the canonical plot at a row-major index, whose heights the
    /// shared placement tests read.
    ///
    /// @param index plot index; must be below map_plots.size()
    /// @return the plot
    [[nodiscard]] const MapPlot& terrain(std::size_t index) const noexcept {
        return map_plots[index];
    }
};

/// Returns whether a world's plot tables cover its map: one spatial plot and
/// one canonical plot for each cell.
///
/// @param world world to test
/// @return true when both tables hold terrain_width * terrain_height plots
[[nodiscard]] inline bool plots_cover_map(const World& world) noexcept {
    const auto cells = static_cast<uint64_t>(world.terrain_width) * world.terrain_height;
    return world.plots.size() == cells && world.map_plots.size() == cells;
}

/// Returns a plot's highest height, MapPlot.high_height.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the height
[[nodiscard]] inline uint8_t plot_high_height(const World& world, std::size_t index) noexcept {
    return world.map_plots[index].high_height;
}

/// Returns a plot's lowest height, MapPlot.low_height.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the height
[[nodiscard]] inline uint8_t plot_low_height(const World& world, std::size_t index) noexcept {
    return world.map_plots[index].low_height;
}

/// Tells whether a placed building's yard claims a plot: MapPlot.flags bit
/// plot_claimed.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return true for a claimed plot
[[nodiscard]] inline bool plot_claimed_by_yard(const World& world, std::size_t index) noexcept {
    return (world.map_plots[index].flags & plot_claimed) != 0;
}

/// Returns a plot's metal, MapPlot.metal.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the metal byte
[[nodiscard]] inline uint8_t plot_metal(const World& world, std::size_t index) noexcept {
    return world.map_plots[index].metal;
}

/// Returns a plot's feature word, MapPlot.feature.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the word: a FeatureDef index, or a word from first_reserved_feature up
[[nodiscard]] inline uint16_t plot_feature_word(const World& world, std::size_t index) noexcept {
    return world.map_plots[index].feature;
}

/// Returns the columns from a continuation plot back to its feature's
/// origin: the high byte of MapPlot.feature_record. Any other plot has none.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the columns, or 0 for a plot that is not a continuation
[[nodiscard]] inline uint8_t plot_feature_back_x(const World& world, std::size_t index) noexcept {
    const auto& plot = world.map_plots[index];
    return plot.feature == feature_continuation ? static_cast<uint8_t>(plot.feature_record >> 8)
                                                : uint8_t{0};
}

/// Returns the rows from a continuation plot back to its feature's origin:
/// the low byte of MapPlot.feature_record. Any other plot has none.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the rows, or 0 for a plot that is not a continuation
[[nodiscard]] inline uint8_t plot_feature_back_z(const World& world, std::size_t index) noexcept {
    const auto& plot = world.map_plots[index];
    return plot.feature == feature_continuation ? static_cast<uint8_t>(plot.feature_record & 0xffu)
                                                : uint8_t{0};
}

/// Returns the feature word of the origin of the footprint covering a plot.
///
/// A 0xfffe continuation reads the word of the plot its back offsets lead
/// to, or no_feature when that lies before the first plot; any other word
/// is the plot's own.
///
/// @param world world holding the canonical plots
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the origin's word
[[nodiscard]] inline uint16_t plot_origin_word(const World& world, std::size_t index) noexcept {
    const auto& plot = world.map_plots[index];
    if (plot.feature != feature_continuation)
        return plot.feature;
    const uint16_t record = plot.feature_record;
    const auto back = static_cast<std::size_t>(record & 0xffu) * world.terrain_width +
                      static_cast<std::size_t>(record >> 8);
    return back <= index ? world.map_plots[index - back].feature : no_feature;
}

/// Returns the FeatureDef a feature word names: a word below
/// first_reserved_feature that indexes the table.
///
/// @param world world holding the FeatureDef table
/// @param word feature word
/// @return the definition, or null for a reserved word or one past the table
[[nodiscard]] inline const FeatureDef* feature_def_of(const World& world, uint16_t word) noexcept {
    return word < first_reserved_feature && word < world.feature_defs.size()
               ? &world.feature_defs[word]
               : nullptr;
}

/// Returns the FeatureDef of the feature whose footprint covers a plot: the
/// definition of plot_origin_word.
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the definition, or null when no feature of the table covers the plot
[[nodiscard]] inline const FeatureDef*
plot_feature_def(const World& world, std::size_t index) noexcept {
    return feature_def_of(world, plot_origin_word(world, index));
}

/// Tells whether a plot's feature stops movement.
///
/// An empty plot never does. A word below first_reserved_feature does when
/// it is past the table or its FeatureDef is blocking. A continuation does
/// when its origin's FeatureDef is blocking; one whose origin is reserved,
/// empty or past the table does not. Any other reserved word always does.
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return true when the plot blocks movement
[[nodiscard]] inline bool plot_feature_blocks(const World& world, std::size_t index) noexcept {
    const uint16_t word = world.map_plots[index].feature;
    if (word == no_feature)
        return false;
    if (word < first_reserved_feature) {
        const auto* def = feature_def_of(world, word);
        return def == nullptr || (def->flags & OA_FEATURE_FLAG_BLOCKING) != 0;
    }
    if (word != feature_continuation)
        return true;
    const auto* def = plot_feature_def(world, index);
    return def != nullptr && (def->flags & OA_FEATURE_FLAG_BLOCKING) != 0;
}

/// Returns the height of the feature covering a plot, FeatureDef.height.
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return the height as a byte, or 0 when no feature of the table covers the plot
[[nodiscard]] inline uint8_t plot_feature_height(const World& world, std::size_t index) noexcept {
    const auto* def = plot_feature_def(world, index);
    return def != nullptr ? static_cast<uint8_t>(def->height) : uint8_t{0};
}

/// Returns the footprint of the feature covering a plot,
/// FeatureDef.footprint_x and footprint_z.
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return {x, z}, or {1, 1} when no feature of the table covers the plot
[[nodiscard]] inline std::array<int16_t, 2>
plot_feature_footprint(const World& world, std::size_t index) noexcept {
    const auto* def = plot_feature_def(world, index);
    if (def == nullptr)
        return {1, 1};
    return {def->footprint_x, def->footprint_z};
}

/// Tells whether the feature covering a plot holds metal (FeatureDef.metal
/// is not zero).
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return true for a metal feature
[[nodiscard]] inline bool plot_metal_feature(const World& world, std::size_t index) noexcept {
    const auto* def = plot_feature_def(world, index);
    return def != nullptr && def->metal != 0.0F;
}

/// Tells whether the feature covering a plot is a geothermal vent
/// (OA_FEATURE_FLAG_GEOTHERMAL).
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return true for a geothermal feature
[[nodiscard]] inline bool plot_geo_feature(const World& world, std::size_t index) noexcept {
    const auto* def = plot_feature_def(world, index);
    return def != nullptr && (def->flags & OA_FEATURE_FLAG_GEOTHERMAL) != 0;
}

/// Tells whether the feature covering a plot is indestructible
/// (OA_FEATURE_FLAG_INDESTRUCTIBLE).
///
/// @param world world holding the canonical plots and the FeatureDef table
/// @param index row-major plot index; must be below world.map_plots.size()
/// @return true for an indestructible feature
[[nodiscard]] inline bool
plot_indestructible_feature(const World& world, std::size_t index) noexcept {
    const auto* def = plot_feature_def(world, index);
    return def != nullptr && (def->flags & OA_FEATURE_FLAG_INDESTRUCTIBLE) != 0;
}

enum class Error {
    none,
    malformed_world,
    invalid_unit_id,
    broken_bucket_chain,
    spatial_bucket_out_of_range,
    invalid_yard_mask
};

struct Host {
    virtual ~Host() = default;
    /// Recomputes the plot height ranges (high_height, low_height) over a cell rectangle.
    ///
    /// @param origin_minus_one first cell of the rectangle, one cell before the footprint origin on each axis
    /// @param footprint_plus_two rectangle size in cells, the footprint plus two on each axis
    virtual void refresh_plot_height_range(
        std::array<int16_t, 2> origin_minus_one, std::array<int16_t, 2> footprint_plus_two
    ) = 0;
    /// Refreshes the movement maps over a changed footprint.
    ///
    /// @param cell footprint origin cell
    /// @param footprint footprint size in cells
    virtual void
    notify_footprint_changed(std::array<int16_t, 2> cell, std::array<int16_t, 2> footprint) = 0;
    /// Refreshes the movement maps after an object-backed unit leaves its footprint.
    ///
    /// @param unit the unit that was removed; its object tick has already advanced
    /// @param old_tick the unit's object tick before removal
    virtual void notify_object_footprint_removed(Unit& unit, uint32_t old_tick) = 0;
};

/// Starts a round of World::fill_unit calls.
///
/// Every entry of the unit table counts as unfilled again except `filled`,
/// which the host has filled itself and which starts the round's list. When
/// the round number wraps, every entry's filled_round is cleared first.
///
/// @param[in,out] world world whose round starts
/// @param[in,out] filled entry of world.units the host has already filled
void begin_fill_round(World& world, Unit& filled) noexcept;

/// Returns an entry of the unit table, filled for the current round.
///
/// With World::fill_unit set, an entry the round has not reached yet is
/// added to the round's list and handed to fill_unit before it is returned.
/// The spatial operations reach every entry other than the one they are given
/// through this.
///
/// @param[in,out] world world holding the unit table
/// @param id unit ID; must be below the table size
/// @return the entry
[[nodiscard]] inline Unit& unit_entry(World& world, UnitId id) {
    auto& unit = world.units[id];
    if (world.fill_unit != nullptr && unit.filled_round != world.fill_round) {
        unit.filled_round = world.fill_round;
        unit.previous_filled = world.last_filled;
        world.last_filled = id;
        world.fill_unit(world.fill_context, unit);
    }
    return unit;
}

/// Writes a unit into one layer of a plot, and lists the plot in
/// World::written_occupants.
///
/// An empty layer takes the unit. When the layer holds another unit, the
/// occupant is marked collision_other and the new unit collision_self, and the
/// layer keeps the occupant. An occupant whose owner has status 3 instead takes
/// collision_self, the new unit collision_other, and the new unit replaces it.
/// Under World::lower_index_keeps_cell the ids decide instead of the owner: a
/// new unit with the lower id replaces the occupant, and any other does not.
///
/// @param[in,out] plot plot to write
/// @param air_layer true for the air layer (Plot.air), false for the ground layer (Plot.ground)
/// @param[in,out] unit unit taking the layer
/// @param[in,out] world world whose unit table holds the occupant
/// @return Error::invalid_unit_id for an occupant outside the unit table, otherwise Error::none
[[nodiscard]] Error occupy(Plot& plot, bool air_layer, Unit& unit, World& world);
/// Files a unit in a spatial bucket, unlinking it from the one it was in.
///
/// A unit already filed in the target is left alone. A unit riding a parent
/// (spatial_link_locked) is not relinked in any chain but still records the
/// target.
///
/// @param[in,out] unit unit to move
/// @param target bucket index, or nullopt for the off-map bucket
/// @param[in,out] world world holding the buckets and units
/// @return Error::spatial_bucket_out_of_range for a bucket index past the grid, Error::broken_bucket_chain when the old chain does not reach the unit, otherwise Error::none
[[nodiscard]] Error move_bucket(Unit& unit, std::optional<std::size_t> target, World& world);
/// Splices a unit out of a bucket's chain and clears its link.
///
/// The chain starts at Bucket.head and links through Unit.next_in_bucket.
///
/// @param[in,out] chain bucket whose chain holds the unit
/// @param[in,out] unit unit to remove
/// @param[in,out] world world whose unit table the chain indexes
/// @return Error::broken_bucket_chain when the chain ends or loops before reaching the unit, otherwise Error::none
[[nodiscard]]
Error bucket_unlink(Bucket& chain, Unit& unit, World& world);
/// Links a unit at the head of a bucket's chain.
///
/// @param[in,out] chain bucket to link into
/// @param[in,out] unit unit to link
void bucket_push_front(Bucket& chain, Unit& unit) noexcept;
/// Registers a unit in the spatial grid and writes its footprint to the plots.
///
/// Stamps an attached object with the world tick and files the unit in the
/// 128-world-unit bucket under its position, or the off-map bucket when its
/// footprint leaves the map (which ends the call). A masked-footprint unit
/// occupies the ground layer of each yard cell whose mask bit matches its yard
/// state (bit 2 open, bit 4 closed), marks mask bit 1 cells plot_claimed, then
/// asks the host to refresh plot heights and the movement maps. Otherwise
/// occupancy kind 1 writes the ground layer and kind 2 the air layer; kind 0
/// only files the unit.
///
/// @param[in,out] unit unit to register; must be world.units[unit.id]
/// @param[in,out] world world to register in
/// @param[in,out] host receives the map refresh requests of a masked footprint
/// @return Error::malformed_world, Error::invalid_unit_id, Error::spatial_bucket_out_of_range, Error::invalid_yard_mask or a bucket/occupy error; Error::none on success
[[nodiscard]] Error register_unit(Unit& unit, World& world, Host& host);
/// Checks whether a unit's yard can take a requested open/closed state.
///
/// Every yard cell active in the requested state must have no ground occupant
/// other than the unit itself.
///
/// @param unit unit whose yard mask is tested
/// @param value requested yard state as the script passed it; any nonzero value tests the open mask
/// @param world world holding the plots
/// @return false for a malformed world or mask, a cell on the top or left map edge, a footprint reaching the far map edge, or a foreign occupant; otherwise true
[[nodiscard]] bool can_change_yard(const Unit& unit, int32_t value, const World& world);
/// Rewrites a marked unit's plot occupancy for its current state.
///
/// Does nothing unless the unit carries collision_self, which it clears. A
/// masked-footprint unit occupies its yard cells active in the current state and
/// clears its own ID from the inactive ones; any other unit re-occupies its
/// ground or air layer over the footprint.
///
/// @param[in,out] unit unit to update; must be world.units[unit.id]
/// @param[in,out] world world holding the plots
/// @return Error::malformed_world for a malformed world or a footprint off the map, Error::invalid_unit_id, Error::invalid_yard_mask or an occupy error; Error::none otherwise
[[nodiscard]] Error update_occupancy(Unit& unit, World& world);
/// Tests whether a mobile unit's footprint may stand at a cell.
///
/// Covers units with a nonzero BM code. A footprint touching or past the far
/// map edge, or with a negative cell, passes only in mode 2. Modes other than 1
/// accept any on-map cell. Mode 1 also requires each footprint plot to be free of
/// blocking features and of ground occupants other than `ignored`, to lie within
/// the unit's water depths below sea level, and to have a height step within
/// max_slope, or within max_water_slope when the plot is under water.
///
/// @param unit unit whose footprint, water depths and slopes are used
/// @param ignored ground occupant that does not block, usually the unit itself
/// @param cell footprint origin cell
/// @param mode 1 walks the plots; 2 accepts any cell, on or off the map, and any
///        other value any on-map cell, without walking the plots
/// @param world world holding the plots
/// @return whether the unit fits, or nullopt for a unit with BM code 0, whose yard-map test lives elsewhere
[[nodiscard]] std::optional<bool> can_occupy(
    const Unit& unit, UnitId ignored, std::array<int16_t, 2> cell, int32_t mode, const World& world
);
/// Tests whether a transport may set a unit down at a world position.
///
/// The footprint is centred on the position. Each footprint cell must be free of
/// blocking features, plot_claimed cells and other ground or air occupants, lie
/// within the unit's water depths below sea level and have a height step within
/// max_slope.
///
/// @param unit unit being unloaded
/// @param world_x signed 16.16 world X of the footprint centre
/// @param world_z signed 16.16 world Z of the footprint centre
/// @param player_sees_cell whether the unloading player can see the cell; when false the plots are not walked
/// @param flies_not_amphibious the type can fly (OA_UNIT_DEF_FLAG_CAN_FLY) and is not amphibious
///        (OA_UNIT_DEF_FLAG_AMPHIBIOUS); raises the depth floor to sea level
/// @param world world holding the plots
/// @return true when the unit fits, false off the map or on any failed cell
/// @quirk A cell the player cannot see is accepted without walking its plots.
[[nodiscard]] bool can_unload_at(
    const Unit& unit,
    int32_t world_x,
    int32_t world_z,
    bool player_sees_cell,
    bool flies_not_amphibious,
    const World& world
);
/// Returns the height a building of this footprint and yard map stands at on a cell.
///
/// The height is the lowest low_height under its yard cells with bit 3 when any
/// has one, otherwise sea level less the waterline, as an 8-bit wrap. Yard bit 4
/// cells are walked but do not change the result; cells past the end of a short
/// yard map count as not level.
///
/// @param footprint_x footprint width in cells
/// @param footprint_z footprint depth in cells
/// @param yard_mask the type's yard map, row-major
/// @param waterline the type's waterline, subtracted from sea level
/// @param cell_x footprint origin column
/// @param cell_z footprint origin row
/// @param world world holding the plots and sea level
/// @return the build height, or 0 when either cell coordinate is not positive or the footprint reaches the far map edge
[[nodiscard]] uint8_t footprint_build_height(
    int16_t footprint_x,
    int16_t footprint_z,
    std::span<const uint8_t> yard_mask,
    int8_t waterline,
    int32_t cell_x,
    int32_t cell_z,
    const World& world
);
/// Tests whether two cell rectangles, each an origin and a size, overlap.
///
/// @param cell first rectangle's origin cell
/// @param size first rectangle's size in cells
/// @param other_cell second rectangle's origin cell
/// @param other_size second rectangle's size in cells
/// @return true when the rectangles share a cell
[[nodiscard]] bool rectangles_overlap(
    std::array<int16_t, 2> cell,
    std::array<int16_t, 2> size,
    std::array<int16_t, 2> other_cell,
    std::array<int16_t, 2> other_size
) noexcept;
/// Sizes the bucket grid to the map and records each bucket's heights and edges.
///
/// Buckets are 128 world units a side, rounded up. Each bucket's high_height is
/// the highest plot high_height in it, at least sea level; area_high_height
/// takes the highest of it and its eight neighbours. Map-edge buckets get their
/// bucket_edge_* bits and the off-map bucket takes every edge bit. The
/// half-resolution height pairs are built by build_altitude_cells.
///
/// @param[in,out] world world whose map size, plots and sea level are read and whose buckets are rebuilt
/// @quirk A map only one bucket wide or deep leaves every area_high_height zero.
void build_buckets(World& world);
/// Returns the bucket a unit is filed in.
///
/// A unit filed nowhere reads the bucket under its position, or the off-map
/// bucket past the map.
///
/// @param world world holding the buckets
/// @param unit unit to look up
/// @return the unit's bucket
[[nodiscard]] const Bucket& unit_bucket(const World& world, const Unit& unit) noexcept;
/// Visits every unit whose footprint overlaps a cell rectangle.
///
/// Walks the 8-cell buckets around the rectangle, one either side of its own,
/// and each unit in them together with the units it carries (first_attachment).
///
/// @param cell rectangle origin cell
/// @param footprint rectangle size in cells
/// @param[in,out] world world holding the buckets and units
/// @param visit callback for each overlapping unit; an error it returns stops the walk
/// @param context passed through to `visit`
/// @return the first error of a visit, Error::broken_bucket_chain for a broken chain, otherwise Error::none
/// @quirk A carried unit is visited whether or not its carrier overlapped.
[[nodiscard]] Error visit_overlapping_units(
    std::array<int16_t, 2> cell,
    std::array<int16_t, 2> footprint,
    World& world,
    Error (*visit)(Unit&, World&, void* context),
    void* context
);
/// Settles a unit's footprint for its current state, as a restored open yard needs.
///
/// Marks the unit collision_self, runs update_occupancy on it and every unit
/// overlapping it, then asks the host to refresh the movement maps.
///
/// @param[in,out] unit unit to settle; must be world.units[unit.id]
/// @param[in,out] world world holding the plots and units
/// @param[in,out] host receives the footprint refresh
/// @return Error::malformed_world, Error::invalid_unit_id or a walk/update error; Error::none on success
[[nodiscard]] Error refresh_footprint_occupancy(Unit& unit, World& world, Host& host);
/// Clears a unit's plot occupancy and wakes the units it collided with.
///
/// Unless the unit is filed in the off-map bucket, clears its own ID from the
/// ground or air layer over its footprint; a masked-footprint unit also clears
/// plot_claimed under its mask bit 1 cells and asks for a plot height refresh.
/// Clears collision_self; if collision_other was set, clears it and runs
/// update_occupancy on every overlapping unit. An object-backed unit then
/// advances its object tick and reports removal to the host; an objectless unit
/// requests a plain footprint refresh.
///
/// @param[in,out] unit unit to clear; must be world.units[unit.id]
/// @param[in,out] world world holding the plots and units
/// @param[in,out] host receives the map refresh requests
/// @return Error::malformed_world, Error::invalid_unit_id, Error::invalid_yard_mask or a walk error; Error::none on success
[[nodiscard]] Error remove_occupancy(Unit& unit, World& world, Host& host);
/// Takes a dying unit off the map.
///
/// Runs remove_occupancy, then, unless the unit rides a parent, unlinks it from
/// its bucket chain; either way it is left in no bucket (bucket_linked cleared).
///
/// @param[in,out] unit unit to remove
/// @param[in,out] world world holding the plots, buckets and units
/// @param[in,out] host receives the map refresh requests
/// @return the remove_occupancy error, Error::spatial_bucket_out_of_range or Error::broken_bucket_chain; Error::none on success
[[nodiscard]] Error remove_unit(Unit& unit, World& world, Host& host);
/// Opens or closes a unit's yard when no foreign unit blocks it.
///
/// Validates with can_change_yard, marks the unit collision_self, stores the
/// yard state (yard_open) and runs update_occupancy, then asks the host to
/// refresh the movement maps over the footprint.
///
/// @param[in,out] unit unit whose yard changes
/// @param value yard state as the script passed it; validation treats any nonzero value as open, the stored state keeps only bit 0
/// @param[in,out] world world holding the plots
/// @param[in,out] host receives the footprint refresh
/// @return true when the yard changed
/// @quirk An even nonzero value validates against the open mask but stores the closed state.
[[nodiscard]] bool change_yard(Unit& unit, int32_t value, World& world, Host& host);
} // namespace oa::sim::spatial_state
