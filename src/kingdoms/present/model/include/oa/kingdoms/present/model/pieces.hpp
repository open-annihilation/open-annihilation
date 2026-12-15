// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <array>
#include <map>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::model {

/// Three basis columns and an origin, each in X, Y, Z order.
using ModelBasis = std::array<float, 12>;

#pragma pack(push, 1)

/// One construction effect. Its list starts empty with both links pointing to the head.
struct BuildEmitter {
    oa_ref32 methods{};
    uint32_t reserved{};
    oa_ref32 head{};
    uint32_t count{};
    int32_t density{};
    oa_ref32 unit{};
    int32_t radius{};
    int32_t height{};
};

/// Links of the circular list owned by the construction effect.
struct EmitterLinks {
    oa_ref32 next{};
    oa_ref32 previous{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BuildEmitter, 32);
OA_ASSERT_OFFSET(BuildEmitter, methods, 0);
OA_ASSERT_OFFSET(BuildEmitter, reserved, 4);
OA_ASSERT_OFFSET(BuildEmitter, head, 8);
OA_ASSERT_OFFSET(BuildEmitter, count, 12);
OA_ASSERT_OFFSET(BuildEmitter, density, 16);
OA_ASSERT_OFFSET(BuildEmitter, unit, 20);
OA_ASSERT_OFFSET(BuildEmitter, radius, 24);
OA_ASSERT_OFFSET(BuildEmitter, height, 28);
OA_ASSERT_SIZE(EmitterLinks, 8);
OA_ASSERT_OFFSET(EmitterLinks, next, 0);
OA_ASSERT_OFFSET(EmitterLinks, previous, 4);

/// Storage reserved by the effects owner for the unit's single construction effect.
struct BuildSlot {
    oa_ref32 reference{};
    oa_ref32 methods{};
    oa_ref32 head{};
    BuildEmitter emitter{};
    EmitterLinks links{};
};

/// Owns the live model. Its slot range starts at reference, with the pieces immediately
/// following the header. Private point arrays keep their own slots across piece swaps.
struct ModelState {
    oa_ref32 reference{};
    KingdomsModelObject object{};
    std::vector<KingdomsModelPiece> pieces{};
    std::map<oa_ref32, std::unique_ptr<KingdomsPoint[]>> points{};
};

/// Operations on loaded geometry, live effects and transforms. A missing operation
/// stops the program when requested.
struct PieceHooks {
    void* context{};
    /// Resolves one nonzero geometry link, without changing the node.
    const KingdomsModelNode& (*node)(void*, oa_ref32){};
    /// Returns the node's original vertices, in loaded order.
    const KingdomsPoint* (*vertices)(void*, oa_ref32){};
    /// Counts all nodes from the given root, including its sibling chain.
    uint32_t (*count)(void*, oa_ref32 root){};
    /// Fills pieces and private point arrays, advances piece_count and returns the root slot.
    oa_ref32 (*point_list)(void*, ModelState&, oa_ref32 root, oa_ref32 parent){};
    /// Swaps complete pieces into script order using case-insensitive geometry names.
    void (*order)(void*, std::span<KingdomsModelPiece>, std::span<const std::string_view>){};
    /// Writes the identity basis into the supplied destination.
    void (*identity)(void*, ModelBasis&){};
    /// Writes the composed basis to the destination, leaving the parent unchanged.
    /// Angles are radians and displacements are in raw model units.
    void (*affine)(
        void*,
        ModelBasis&,
        float pitch,
        float heading,
        float bank,
        float x,
        float y,
        float z,
        const ModelBasis& parent
    ){};
    /// Destroys this emitter, freeing it when bit zero is set. Its returned slot is ignored.
    oa_ref32 (*drop_emitter)(void*, oa_ref32 emitter, uint8_t flags){};
};

/// Unit data and display settings used when binding a live model.
struct UnitModel {
    oa_ref32 reference{};
    const KingdomsUnit& unit;
    const KingdomsUnitDef& definition;
    std::span<const std::string_view> names{};
    const formats::gaf::Sequence* shadow{};
    bool adjust_detail{};
    int32_t detail{};
    int32_t maximum_detail{};
};

/// Allocates a cleared model and asks for a private point list for each piece.
/// @param reference first slot of the live model
/// @param root loaded geometry root
/// @param palette side palette slot
/// @param hooks geometry and point list operations
/// @return a new model requiring a transform and a layer refresh
[[nodiscard]] std::unique_ptr<ModelState> render_alloc_model_object_state(
    oa_ref32 reference, oa_ref32 root, oa_ref32 palette, const PieceHooks& hooks
);

/// Binds a unit, its optional shadow and construction effect, then rebuilds links in script order.
/// @param reference first slot of the live model
/// @param root loaded geometry root
/// @param owner unit, resolved definition, script and detail settings
/// @param[in,out] slot reserved construction effect, null if allocation failed
/// @param hooks geometry and script ordering operations
/// @return the live model with its new root
[[nodiscard]] std::unique_ptr<ModelState> render_build_unit_object_state(
    oa_ref32 reference,
    oa_ref32 root,
    const UnitModel& owner,
    BuildSlot* slot,
    const PieceHooks& hooks
);

/// Releases emitters, cached surfaces, private point arrays and finally the model.
/// @param[in,out] state live model consumed by this call
/// @param[in,out] cache picture cache or null when disabled
/// @param pictures renderer operations for surface release
/// @param hooks emitter destruction
void render_free_model_object_state(
    std::unique_ptr<ModelState>& state,
    sim::core::cache::ObjectCache* cache,
    const core::PictureHooks& pictures,
    const PieceHooks& hooks
);

/// Rebuilds the model when the unit has turned or a piece has moved.
/// @param[in,out] state model resolved from the unit's script_machine
/// @param unit live unit supplying the three angles
/// @param hooks geometry and matrix operations
void render_build_object_rotation(
    ModelState& state, const KingdomsUnit& unit, const PieceHooks& hooks
);

/// Relinks the last matching piece, then its siblings and children.
/// @param[in,out] state live model in script order
/// @param node geometry node to find
/// @param parent parent piece slot or zero at the root
/// @param hooks geometry lookup
/// @return the matching piece slot or zero on a miss
[[nodiscard]] oa_ref32
render_link_piece_tree(ModelState& state, oa_ref32 node, oa_ref32 parent, const PieceHooks& hooks);

/// Restores private points and clears centres for unstamped or forced pieces.
/// @param[in,out] state live model and private points
/// @param root first live piece slot
/// @param force whether all siblings and descendants need fresh points
/// @param hooks geometry and vertex lookup
/// @quirk A restored piece forces its children but leaves the sibling's incoming force unchanged.
void render_restore_piece_points(
    ModelState& state, oa_ref32 root, bool force, const PieceHooks& hooks
);

/// Updates the model and its root piece when the unit turns far enough.
/// @param[in,out] object cached angles and draw state
/// @param[in,out] root resolved root whose stamp is cleared on a turn
/// @param unit live angles in units of a 65536-step turn
/// @quirk A change of eight steps on any axis updates all three angles.
void render_store_object_angles(
    KingdomsModelObject& object, KingdomsModelPiece& root, const KingdomsUnit& unit
) noexcept;

/// Composes each piece's transform and moves only unstamped centres and points.
/// @param[in,out] state live model and private points
/// @param root first live piece slot
/// @param parent incoming basis shared by siblings
/// @param hooks geometry and matrix operations
void render_transform_piece(
    ModelState& state, oa_ref32 root, const ModelBasis& parent, const PieceHooks& hooks
);

/// Advances each piece's stamp, visiting children before siblings.
/// @param[in,out] state live model
/// @param root first live piece slot
/// @quirk A stamp wraps to zero after 65535, requesting a fresh transform.
void render_stamp_piece(ModelState& state, oa_ref32 root);

/// Lists the operations still to implement for live pieces and transforms.
/// @return the pending shared operations
[[nodiscard]] std::span<const std::string_view> pieces_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
