// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/media/video/show.hpp"
#include "oa/kingdoms/present/model/model_cache.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/present/scene/frame.hpp"

namespace oa::kingdoms::present::model {

/// Attached units with this flag skip both rotation and drawing.
inline constexpr uint32_t hidden_attachment = 0x8000;

/// Non-owning access to the object, pieces and transformed points of a unit or a flying piece.
/// The cache stores byte distances from its header, including the bytes preceding the view.
class ModelView {
  public:

    KingdomsModelObject& object;

    /// Refers to a unit's model and its private point arrays.
    explicit ModelView(ModelState& state) : object(state.object), state_(&state) {}

    /// Refers to an object whose pieces and points reside in one bounded cache.
    ModelView(KingdomsModelObject& model, std::span<uint8_t> storage, oa_ref32 first)
        : object(model), storage_(storage), first_(first) {}

    /// Resolves a live piece by its slot.
    [[nodiscard]] KingdomsModelPiece& piece(oa_ref32 slot) const;
    /// Resolves a piece in storage order, independent of the script's link order.
    [[nodiscard]] KingdomsModelPiece& piece_at(size_t index) const;
    /// Resolves the private points required by a geometry node.
    [[nodiscard]] KingdomsPoint* vertices(oa_ref32 slot, size_t count) const;

  private:

    ModelState* state_{};
    std::span<uint8_t> storage_{};
    oa_ref32 first_{};
};

/// Rebuilds the live object's rotation and transformed points in their original storage.
void render_build_object_rotation(
    ModelView state, const KingdomsUnit& unit, const PieceHooks& hooks
);

/// Readies a loaded model for the frames that will name it: its faces in the
/// packed order, each with the primitive it was made from and what covers it.
/// @param[in,out] cache match storage, which keeps the model at one address
/// @param root its root byte slot, loaded with its textures bound and its source
void prepare_mesh_model(ModelCache& cache, oa_ref32 root);

/// Copies a model's pose into a recorded frame.
/// @param state live pieces and transformed points
/// @param geometry the model, prepared
/// @param[in,out] pieces the frame's pieces, to which the model's are added in storage order
/// @param[out] points an empty buffer the frame keeps for this model alone
void pose_mesh(
    const ModelView& state,
    const LoadedGeometry& geometry,
    std::vector<oa::present::scene::MeshPiece>& pieces,
    std::vector<oa::present::scene::FixedPoint>& points
);

/// A model and the geometry owner for its pieces.
struct SceneModel {
    ModelView state;
    PieceHooks geometry;
};

/// Projects the visible model pieces onto the two cached layers.
/// @param model transformed pieces with their geometry
/// @param[out] first bounds of pieces marked for the first layer
/// @param[out] second bounds of the remaining visible pieces
/// @param detail resolution divisor, ignored below two
/// @param shadow nonzero projects a shadow along both axes
void render_measure_model_layers(
    const SceneModel& model,
    core::PictureRect& first,
    core::PictureRect& second,
    int32_t detail,
    uint8_t shadow
);

/// The current display and the live unit, model and palette references of a match.
/// A missing operation stops the draw when it is first needed.
struct ModelScene {
    media::video::DisplayTables& display;
    void* context{};
    /// Resolves a nonzero attachment link in the match's unit pool.
    const KingdomsUnit& (*unit)(void*, oa_ref32){};
    /// Resolves the unit's model slot to its live state and geometry.
    SceneModel (*model)(void*, oa_ref32){};
    /// Resolves a model's palette reference to the side containing the tables.
    const KingdomsSide& (*side)(void*, oa_ref32){};
    /// Draws the cached layers of the model on the current display. The object cache
    /// can reset the model's draw count before returning. There is no result.
    void (*draw)(void*, ModelView){};
};

/// Draws a model with the owning side's shade, underwater and blending tables.
/// @param[in,out] scene match with the display tables restored on return
/// @param[in,out] model live object, counted after drawing
void render_draw_side_model(ModelScene& scene, ModelView model);

/// Poses a unit and its visible attachments before measurement or drawing.
/// @param[in,out] scene live piece transforms and unit links
/// @param unit head of the attachment chain
/// @return false for a carried unit, whose parent owns its pose
[[nodiscard]] bool prepare_unit_models(ModelScene& scene, const KingdomsUnit& unit);

/// Updates the rotations of a free unit and its visible attachments, then draws the parent.
/// @param[in,out] scene model records and renderer
/// @param unit head of the attachment chain
void render_draw_unit_models(ModelScene& scene, const KingdomsUnit& unit);

} // namespace oa::kingdoms::present::model
