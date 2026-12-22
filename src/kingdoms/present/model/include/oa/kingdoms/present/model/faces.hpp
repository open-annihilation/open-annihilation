// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/data/defs_units.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::formats::objects3d {
struct Object;
struct Primitive;
} // namespace oa::formats::objects3d

namespace oa::kingdoms::present::model {

/// A model without a selection face keeps the first face in place.
inline constexpr int32_t no_selection_face = -1;
inline constexpr int32_t selection_slot = 0;
inline constexpr int32_t first_sorted_face = 1;

/// Finds the mean height of the indexed vertices of one source face.
/// @param piece decoded piece, before turning it into world coordinates
/// @param face one primitive of that piece
/// @return the signed 16.16 mean, truncated toward zero after a wrapping sum
[[nodiscard]] int32_t render_average_face_vertex(
    const formats::objects3d::Object& piece, const formats::objects3d::Primitive& face
) noexcept;

/// Moves the selection to slot zero and sorts slots one and up by mean height.
/// @param[in,out] node loaded piece whose selection moves with its face
/// @param[in,out] faces complete loaded records, initially in file order
/// @param source decoded piece with the corresponding vertices and corner lists
/// @param[in,out] order numbers that travel with the records, one for each; empty for none
void render_sort_piece_faces(
    KingdomsModelNode& node,
    std::span<KingdomsModelFace> faces,
    const formats::objects3d::Object& source,
    std::span<uint32_t> order = {}
);

/// Resolves a unit's definition and the validated geometry that it owns.
struct ModelPickHooks {
    /// Live unit definitions already have their model and height from placement.
    const KingdomsUnitDef* cached_definition{};
    void* context{};
    /// Resolves the unit's definition slot, including its owned object name. Null stops play.
    data::defs_units::LoadedUnit& (*definition)(void*, oa_ref32){};
    /// Releases the temporary cache and makes the definitions writable. Null stops play.
    void (*unlock)(void*){};
    /// Finds or loads the named model and returns its root slot. Null stops play.
    oa_ref32 (*open_model)(void*, const char*){};
    /// Returns the definition's just-cached root slot without changing it. Null stops play.
    oa_ref32 (*defs_load_unit_model)(void*, KingdomsUnitDef&){};
    /// Returns the greatest height of the root tree in 16.16 units. Null stops play.
    int32_t (*render_max_piece_extent)(void*, oa_ref32){};
    /// Resolves the cached root. Null stops play.
    const KingdomsModelNode& (*node)(void*, oa_ref32){};
    /// Resolves the node's face array. Null stops play.
    const KingdomsModelFace* (*faces)(void*, oa_ref32){};
    /// Reads one unsigned index by corner number, from 0 to 3. Null stops play.
    uint16_t (*index)(void*, oa_ref32, int32_t){};
    /// Resolves one oriented vertex by its index in the node. Null stops play.
    const KingdomsPoint& (*vertex)(void*, oa_ref32, uint16_t){};
};

/// Tests a world point against the unit's height and rotated selection quad.
///
/// @param unit unit supplying the position, heading and definition slot
/// @param point world position in signed 16.16 units
/// @param hooks definition cache and loaded geometry, with four valid corners on a selection face
/// @return 1 inside all four edges and within the inclusive height range, 0 otherwise
/// @quirk The height test precedes the first model load. The new height applies to later picks.
[[nodiscard]] int32_t render_pick_model_piece(
    const KingdomsUnit& unit, const KingdomsPoint& point, const ModelPickHooks& hooks
);

/// Lists the operations still to implement for face ordering and picking.
[[nodiscard]] std::span<const std::string_view> faces_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
