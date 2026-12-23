// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/combat/energy.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/model_basis.hpp"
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
using ModelBasis = core::ModelBasis;

using BuildEmitter = KingdomsEnergyEmitter;

/// Storage reserved by the effects owner for the unit's single construction effect.
struct BuildSlot {
    oa_ref32 reference{};
    oa_ref32 methods{};
    oa_ref32 head{};
    BuildEmitter emitter{};
    KingdomsEnergyNode links{};
};

/// Owns the live model. Its slot range starts at reference, with the pieces immediately
/// following the header. Private point arrays keep their own slots across piece swaps.
struct ModelState {
    oa_ref32 reference{};
    oa_ref32 cache_owner{}; ///< base of the object's picture links in a shared match cache
    KingdomsModelObject object{};
    std::vector<KingdomsModelPiece> pieces{};
    std::map<oa_ref32, std::unique_ptr<KingdomsPoint[]>> points{};

    /// Resolves one piece in the live model, including a root moved by script ordering.
    /// @param slot link in this model's piece array
    /// @return the named piece, throwing on a misaligned or out-of-range link
    [[nodiscard]] KingdomsModelPiece& piece(oa_ref32 slot);
};

/// The turns and shifts of a model's pieces at one moment, kept apart from the
/// model that is drawn. The points follow from them, so only those asked for
/// are worked out.
struct HeldPose {
    /// What a script has set on one piece.
    struct Piece {
        KingdomsPoint offset{};
        int16_t pitch{};
        int16_t heading{};
        int16_t bank{};
    };

    int16_t pitch{};
    int16_t heading{};
    int16_t bank{};
    std::vector<Piece> pieces{};         ///< in storage order; empty until a pose is held
    std::vector<KingdomsPoint> points{}; ///< the points asked for last
    oa_ref32 asked{};                    ///< whose they are; zero once the pose has changed
};

/// Operations on loaded geometry, live effects and transforms. A missing operation
/// stops the program when requested.
struct PieceHooks {
    void* context{};
    /// Resolves one nonzero geometry link, without changing the node.
    const KingdomsModelNode& (*node)(void*, oa_ref32){};
    /// Returns the node's original vertices, in loaded order.
    const KingdomsPoint* (*vertices)(void*, oa_ref32){};
    /// Optional override for the subtree count, including the sibling chain.
    uint32_t (*count)(void*, oa_ref32 root){};
    /// Optional override for creating private points and linking the pieces.
    oa_ref32 (*point_list)(void*, ModelState&, oa_ref32 root, oa_ref32 parent){};
    /// Optional override for the script name permutation.
    void (*order)(void*, std::span<KingdomsModelPiece>, std::span<const std::string_view>){};
    /// Optional override for the identity basis.
    void (*identity)(void*, ModelBasis&){};
    /// Optional override for composing a basis with its parent.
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
    /// Resolves a geometry name reference for the duration of the script binding.
    std::string_view (*name)(void*, oa_ref32){};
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

/// Counts the subtree and all siblings of the first geometry node.
/// @param root geometry link or zero
/// @param hooks lookup of validated nodes
/// @return number of live pieces required
[[nodiscard]] uint32_t render_count_model_pieces(oa_ref32 root, const PieceHooks& hooks);

/// Holds a unit's present pose. As when it is drawn, a turn of the unit smaller
/// than the drawing threshold keeps the turn held before.
/// @param[in,out] pose the pose held before, or an empty one
/// @param state the unit's model, whose pieces are read
/// @param unit owner of the model
void hold_pose(HeldPose& pose, const ModelState& state, const KingdomsUnit& unit);

/// Works out one piece's points in the held pose, as drawing the model then
/// would have left them.
/// @param[in,out] pose receives the points, which stay until the next call
/// @param state the same model, for the links between its pieces
/// @param vertices the point array the piece names
/// @param hooks lookup of loaded nodes and vertices
/// @return the points, or the model's own while no pose is held
[[nodiscard]] const KingdomsPoint*
held_points(HeldPose& pose, ModelState& state, oa_ref32 vertices, const PieceHooks& hooks);

/// Works out where one piece's origin lies in the held pose.
/// @param pose a pose that is held
/// @param state the same model, for the links between its pieces
/// @param index the piece, in storage order
/// @param hooks lookup of loaded nodes
/// @return the origin, relative to the unit
[[nodiscard]] KingdomsPoint
held_centre(const HeldPose& pose, ModelState& state, size_t index, const PieceHooks& hooks);

/// Copies each piece's original points and builds the initial links in tree order.
/// @param[in,out] state object and pieces reserved for this tree
/// @param root geometry node to bind
/// @param parent parent piece slot, or zero for the root
/// @param hooks lookup of loaded nodes and vertices
/// @return live slot of this node
/// @quirk Point arrays use one-based allocation slots, retained across script swaps.
[[nodiscard]] oa_ref32
render_point_list(ModelState& state, oa_ref32 root, oa_ref32 parent, const PieceHooks& hooks);

/// Allocates a cleared model and asks for a private point list for each piece.
/// @param reference first slot of the live model
/// @param root loaded geometry root
/// @param palette side palette slot
/// @param hooks geometry and point list operations
/// @return a new model requiring a transform and a layer refresh
[[nodiscard]] std::unique_ptr<ModelState> render_alloc_model_object_state(
    oa_ref32 reference, oa_ref32 root, oa_ref32 palette, const PieceHooks& hooks
);

/// Starts a feature, texture or shadow at frame zero, preserving the unused bytes.
/// @param[in,out] play packed cursor to start
/// @param sequence resolved frames and playback mode
/// @param link sequence reference in the owner's store
void start_picture_cursor(
    KingdomsFeatureCursor& play, const formats::gaf::Sequence* sequence, oa_ref32 link
) noexcept;

/// Attaches an empty construction list to a unit or feature model.
/// @param[out] object receives the emitter reference
/// @param[in,out] slot reserved storage, or null on allocation failure
/// @param unit owner of the construction effect
/// @param radius horizontal radius in fixed units
/// @param height vertical extent in fixed units
/// @param amount particle density
void bind_build_emitter(
    KingdomsModelObject& object,
    BuildSlot* slot,
    oa_ref32 unit,
    int32_t radius,
    int32_t height,
    int32_t amount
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

/// Applies a displacement in the parent's axes, then turns the local frame.
/// @param[out] basis composed axes and origin
/// @param pitch rotation about X in radians
/// @param heading rotation about Y in radians, with the model's sign already applied
/// @param bank rotation about Z in radians
/// @param x displacement along the parent's X axis
/// @param y displacement along the parent's Y axis
/// @param z displacement along the parent's Z axis
/// @param parent input frame, which may also be the destination
/// @quirk Heading is applied before pitch, then bank.
void render_affine_effect_matrix(
    ModelBasis& basis,
    float pitch,
    float heading,
    float bank,
    float x,
    float y,
    float z,
    const ModelBasis& parent
) noexcept;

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
