// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature anchors, their footprints and the animation records they own.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/vector_turns.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {

/// Supplies the model owner with fixed-point dimensions and a whole-unit range.
struct FeatureBounds {
    oa_ref32 unit{};
    int32_t radius{};
    int32_t height{};
    int32_t range{};
};

/// Connects map changes to movement, models and effects. An unset function
/// ends the program when an operation requires it.
struct FeatureObjectHooks {
    void* context{};
    /// Updates movement costs for the packed anchor and footprint.
    void (*stamp)(void*, uint32_t cell, uint32_t footprint){};
    /// Creates model state for the definition's model and palette.
    oa_ref32 (*create_model)(void*, oa_ref32 model, oa_ref32 palette){};
    /// Allocates and attaches bounds to the new model, or attaches a null
    /// reference when the allocation fails.
    void (*bind_bounds)(void*, oa_ref32 model_state, const FeatureBounds&){};
    /// Releases the model state of a removed feature.
    void (*release_model)(void*, oa_ref32 model_state){};
    /// Destroys the attached effect, freeing its storage when requested.
    void (*release_effect)(void*, oa_ref32 effect, int32_t free_memory){};
};

/// Holds the match's resolved arrays. The first site_count sites include
/// retired entries. The owner provides space for each new sacred site.
struct FeatureObjects {
    KingdomsGame& game;
    std::span<map::MapPlot> plots{};
    std::span<const KingdomsFeature> definitions{};
    std::span<FeatureAnimation> animations{};
    std::span<movement::PathShoreSample> sites{};
    std::size_t site_count{};
    FeatureObjectHooks hooks{};
    /// Whether a wreck left above dry ground falls to it (units.airborne-wrecks-fall).
    bool airborne_wrecks_fall{};
};

/// Finds the feature covering a world point, following one continuation.
/// Both optional outputs stay untouched on a miss.
///
/// @param game match supplying map dimensions
/// @param plots match terrain in row order
/// @param definitions match feature definitions
/// @param point world position in fixed-point units
/// @param[out] cell optional anchor column and row in the low and high words
/// @param[out] footprint optional width and depth in the low and high words
/// @return the feature index or map::feature_none
[[nodiscard]] uint16_t sim_feature_at_point(
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> definitions,
    const map::CellPoint& point,
    uint32_t* cell,
    uint32_t* footprint
);

/// Samples ground height beneath the footprint centre.
///
/// @param game match supplying map dimensions
/// @param plots match terrain in row order
/// @param cell packed anchor column and row
/// @param definition feature whose footprint gives the offset
/// @return the centre in fixed-point world units
[[nodiscard]] map::CellPoint sim_feature_centre(
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    uint32_t cell,
    const KingdomsFeature& definition
);

/// Moves the first free slot to the active list, clearing its timers, state
/// and references while retaining unused bytes.
///
/// @param[in,out] objects match lists and animation records
/// @return the slot or OA_KINGDOMS_FEATURE_ANIM_COUNT when full
[[nodiscard]] int32_t sim_take_feature_slot(FeatureObjects& objects);

/// Removes the feature covering a plot and retires all matching sacred sites.
///
/// @param[in,out] objects match storage and services
/// @param[in,out] plot anchor or continuation in the terrain array
/// @param force nonzero to remove even an indestructible feature
/// @return one on removal, zero for a protected or missing feature
[[nodiscard]] int32_t
net_test_feature_cell(FeatureObjects& objects, map::MapPlot* plot, uint32_t force);

/// Clears the footprint in row order and places a picture or model. An
/// obstruction or full animation pool leaves earlier removals in place.
///
/// @param[in,out] objects match storage and services
/// @param[in,out] plot anchor within the terrain array, or null off the map
/// @param index definition index, empty word or special cell marker
/// @param point model position, or null for the centre on the ground
/// @param angles model orientation, or null for zero angles
/// @param metal metal byte for the anchor
/// @return the animation for a placed model, otherwise null
FeatureAnimation* net_place_map_object(
    FeatureObjects& objects,
    map::MapPlot* plot,
    uint16_t index,
    const map::CellPoint* point,
    const core::battle::AxisAngles* angles,
    uint8_t metal
);

/// Places a dead unit's remains on the terrain and sets decay or sinking.
/// @param[in,out] objects match feature and animation tables
/// @param unit final cell, position, orientation and seat
/// @param definition wreck choices and anchor adjustment
/// @param level first wreck for values below two, then one link per level
/// @param effect nonzero requests an effect column
/// @param stone use the stone form in preference to frozen or normal
/// @param frozen use the frozen form in preference to normal
void sim_place_unit_remains(
    FeatureObjects& objects,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    int32_t level,
    int32_t effect,
    uint8_t stone,
    uint8_t frozen
);

} // namespace oa::kingdoms::sim::features
