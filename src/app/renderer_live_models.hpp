// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The units and features the turned 3D view draws from their types' models
// on the graphics card (renderer_live_gpu::ModelDraws), as the scene's models
// pass lists them: each type's polygons, made into triangle corners once and
// kept on the card, and each frame's instances, their vertices as placed,
// the textures their teams draw and the triangles they show.

#include "renderer_live_gpu.hpp"
#include "root_prefix_geometry.hpp"
#include "body_lod_geometry.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <cstddef>
#include <cstdint>
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace oa::app::renderer_live_scene {

/// A texture a model type's polygons draw with: a palette colour, or the
/// frame present::model::primitive_texture gives a primitive drawing its
/// first frame or its running one. A frame finds it in the atlas once for
/// each team that draws the type.
struct CardSlot {
    /// The primitive whose frame it is; null for a colour.
    const present::model::PreparedPrimitive* primitive{};
    bool first_frame{}; ///< the primitive's first frame, not its running one
    uint8_t color{};    ///< the palette colour, for a colour
};

/// A polygon of a model type, as the models pass draws it: the piece and
/// object primitive it is, its first triangle corner among its type's, and
/// the textures it draws on its piece's first frame and its running one.
struct CardPolygon {
    uint32_t piece{};     ///< the instance's piece
    uint32_t primitive{}; ///< its index in the object's primitives
    uint32_t record{};    ///< its first triangle corner, counted from its type's first
    uint32_t corners{};   ///< its corners, three or more
    uint16_t first_slot{};
    uint16_t running_slot{};
    bool colored{};  ///< filled with a palette colour
    uint8_t color{}; ///< that colour
    /// Compact per-piece vertices of a coarse body triangle.
    std::array<uint16_t, 3> body_vertices{};
    bool body_lod{}; ///< body_vertices replace the source polygon corners
};

/// Consecutive type-local triangle corners with the same shadow eligibility.
struct CardCornerRun {
    uint32_t first{};
    uint32_t count{};

    /// Compares the first type-local corner and its count.
    /// @param other the other run
    /// @return true for identical corner ranges
    [[nodiscard]] bool operator==(const CardCornerRun& other) const = default;
};

/// A model type the card keeps: a model, with its pieces in an instance's
/// order, and the textures its primitives were prepared with.
struct CardType {
    /// The model, by its handle's ownership: another model made where a
    /// freed one was never passes for it.
    std::weak_ptr<const formats::objects3d::Model> model{};
    const present::model::PreparedModel* prepared{};
    /// None keeps the complete topology; a value names a coarse body variant.
    std::optional<body_lod::Quality> body_detail{};
    /// Original per-piece vertex indices packed in piece_vertices order. Empty
    /// for the complete topology, whose point ranges remain unchanged.
    std::vector<uint16_t> source_vertices{};
    /// Complete source point counts of coarse pieces, before compaction.
    std::vector<uint32_t> source_vertex_counts{};
    std::vector<uint32_t> objects{};        ///< each piece's object, in the instance's order
    std::vector<uint32_t> piece_vertices{}; ///< each piece's first vertex, then their count
    std::vector<CardPolygon> polygons{};    ///< in drawing order, piece by piece
    std::vector<uint32_t> piece_polygons{}; ///< each piece's first polygon, then their count
    std::vector<CardSlot> slots{};
    uint32_t first_record{}; ///< its first triangle corner in CardTypes::records
    uint32_t record_count{};
    /// Its first vertex in CardTypes::vertices, which hold its points in
    /// their order (piece_vertices): none of a type the card cannot draw.
    uint32_t first_vertex{};
    /// Per-piece ordinary shadow corners, excluding clear image-key polygons.
    /// Empty pieces retain an offset; adjacent runs never cross a piece boundary.
    std::vector<CardCornerRun> shadow_runs{};
    std::vector<uint32_t> piece_shadow_runs{};
    bool shadow_runs_ready{}; ///< all polygon ranges were validated before caching
    /// The card draws the model; one it cannot is kept, its pieces alone,
    /// so that a frame finds that at once.
    bool drawable{};
};

/// The exact ordinary piece selection of one immutable shadow index pattern.
struct ShadowIndexKey {
    uint64_t type_revision{};
    uint32_t type{};
    uint64_t selected_mask{};
    bool walls{};

    /// Compares the type, selected pieces and image-key wall rule.
    [[nodiscard]] bool operator==(const ShadowIndexKey&) const = default;
};

/// Ownership identity of one authoritative append lineage.
struct ShadowIndexOwner {};

/// Copying a registry starts a different append lineage; moving transfers it.
struct ShadowIndexAppendOwner {
    std::shared_ptr<const ShadowIndexOwner> value{};
    /// Starts without an append identity, allocated when first prepared.
    ShadowIndexAppendOwner() = default;

    /// A copied registry receives a new identity when next prepared.
    ShadowIndexAppendOwner(const ShadowIndexAppendOwner&) noexcept {}

    /// Replacing a registry relinquishes its previous append identity.
    ShadowIndexAppendOwner& operator=(const ShadowIndexAppendOwner& source) noexcept {
        if (this != &source)
            value.reset();
        return *this;
    }

    /// Moving transfers the single append identity with the registry.
    ShadowIndexAppendOwner(ShadowIndexAppendOwner&&) noexcept = default;
    /// Moving assignment transfers the registry's append authority.
    ShadowIndexAppendOwner& operator=(ShadowIndexAppendOwner&&) noexcept = default;
};

/// An immutable snapshot, retaining IDs and complete prefixes when patterns append.
/// A new type registry or reset receives a different revision and snapshot.
struct ShadowIndexPatterns {
    uint64_t revision{};
    uint64_t type_revision{};
    std::weak_ptr<const ShadowIndexOwner> append_owner{};
    std::vector<ShadowIndexKey> keys{};
    std::vector<renderer_live_gpu::ShadowIndexPattern> patterns{};
    std::vector<uint32_t> indices{};
};

/// One frame's compact shadow stream. Immutable snapshots also keep older
/// frame references valid while the following frame admits a new pattern.
struct ShadowIndexStream {
    bool enabled{};
    bool procedural{};
    std::shared_ptr<const ShadowIndexPatterns> patterns{};
    std::vector<uint32_t> indices{};
    std::vector<renderer_live_gpu::ShadowIndexRun> runs{};
    std::vector<renderer_live_gpu::ShadowIndexCast> casts{};
    std::size_t logical_indices{};
    std::array<ShadowIndexKey, renderer_live_gpu::shadow_template_pattern_limit> candidates{};
    uint32_t candidate_count{};
};

/// Compact stream state before a draw that can pause for missing materials.
struct ShadowIndexMark {
    std::size_t indices{}, runs{}, logical_indices{};
    uint32_t candidates{};
    renderer_live_gpu::ShadowIndexRun last_run{};
    std::size_t casts{};
};

/// The types find_card_types found for an instance: complete, low and
/// medium (-1 for none), under a revision of the types, for its prepared
/// model and model.
struct CardInstanceTypes {
    uint64_t revision{};
    const present::model::PreparedModel* prepared{};
    const formats::objects3d::Model* model{};
    std::array<int32_t, 3> types{-1, -1, -1};
};

/// The model types the card keeps, and their triangle corners, as
/// renderer_live_gpu::ModelDraws::corners holds them.
struct CardTypes {
    std::vector<CardType> types{};
    /// The types made from each model, by its address.
    std::unordered_map<const formats::objects3d::Model*, std::vector<uint32_t>> by_model{};
    std::vector<uint32_t> records{}; ///< two words a triangle corner, type after type
    /// Every drawable type's points as the card's piece transforms take
    /// them (present::gpu_world::card_type_vertices), type after type: four
    /// words a point, its piece and its x, y and z as loaded, x and z
    /// negated. Kept and changed as records are.
    std::vector<uint32_t> vertices{};
    /// Changes whenever records are made afresh: never the same in two
    /// scenes. Zero before any type is made.
    uint64_t revision{};
    /// The frame's model draws' types, by their place in the draw list,
    /// found before the scene's passes run (-1 for none), which the passes
    /// read and never change.
    std::vector<int32_t> draw_types{};
    /// Coarse variants found before workers start; -1 where unavailable.
    std::vector<int32_t> body_draw_types_low{};
    std::vector<int32_t> body_draw_types_medium{};
    /// Each instance's types as a frame found them, so that a later frame
    /// drawing the same instance of the same model need not compare its
    /// pieces with every type's again.
    std::unordered_map<const sim::model_runtime::Instance*, CardInstanceTypes> by_instance{};
    /// Published only between completed frames; worker passes retain a snapshot.
    std::shared_ptr<const ShadowIndexPatterns> shadow_patterns{};
    ShadowIndexAppendOwner shadow_pattern_owner{};
};

/// A type and team whose textures a frame has found: where they start in
/// ModelCards::textures and ModelCards::slot_states.
struct CardTable {
    uint32_t type{};
    uint8_t team{};
    uint32_t first{};
};

/// A frame's model draw on the card, for the pick: the unit it draws, where
/// it falls among the frame's vertices and the indices of its triangles.
struct CardUnit {
    uint16_t unit_id{};   ///< 0 for a feature or a unit the pick never takes
    std::size_t vertex{}; ///< the frame's vertex it is drawn before
    uint32_t instance{};  ///< its instance in ModelCards::instances
    uint32_t type{};      ///< its type in CardTypes::types
    /// Its first index in ModelCards::indices, and its indices, three a
    /// triangle; for one listed, zero and the corners card_unit_corners finds.
    uint32_t first_index{};
    uint32_t index_count{};
    /// The bounds of the corners it draws through the frame's camera, in
    /// its picture's pixels: those the pick takes from vertices drawn, or a
    /// listed draw's pieces' vertices. Left past right where it draws none.
    float left{1};
    float top{1};
    float right{};
    float bottom{};
    /// Whether the pick finds every point of its triangles within those
    /// bounds widened as renderer_live_camera::triangle_hit widens a
    /// triangle's; false where one is a sliver, which the pick tests
    /// wherever the pointer is.
    bool bounded{true};
    bool marker{}; ///< instance names ModelCards::markers rather than a model
    /// Drawn in its type's group (ModelCards::groups): the card culls its
    /// triangles facing away, and card_unit_corners finds its corners again.
    bool listed{};
    bool body_lod{};    ///< the emitted draw uses a coarse animated body type
    bool root_prefix{}; ///< the declared body-triangle picking policy uses an owned root recipe
    std::array<float, 2> displayed_anchor{}; ///< rounded displayed origin in picture pixels
};

/// The sizes of a frame's model draws as a draw began, which a draw that
/// stops for a material not yet packed goes back to.
struct CardMark {
    std::size_t instances{};
    std::size_t positions{};
    std::size_t piece_frames{};
    std::size_t indices{};
    std::size_t runs{};
    std::size_t units{};
    std::size_t casts{};
    std::size_t cast_indices{};
    std::size_t cast_runs{};
    uint32_t cast_depths{};
    std::size_t vertices{};
    std::size_t markers{};
    std::size_t marker_runs{};
    uint32_t marker_first_index{};
    std::array<float, 2> marker_uv{};
    ShadowIndexMark shadow_indices{};
    std::size_t root_prefix_points{}, root_prefix_poses{}, root_prefix_ranges{};
    std::size_t listings{};
    std::size_t piece_records{}, placements{}, placed_vertices{};
};

/// A model draw the card draws in its type's group: the frame's vertex it
/// is drawn before, its type in CardTypes::types and its instance.
struct CardListing {
    std::size_t vertex{};
    uint32_t type{};
    uint32_t instance{};
};

/// One immutable prefix gathered once in a complete or coarse type's point order.
struct CardRootPrefixRange {
    std::shared_ptr<const RootPrefixGeometry> geometry{};
    uint32_t type{};
    uint32_t first_point{}, point_count{};
};

/// A posed vertex range shared by instances of one type within a frame.
struct CardPose {
    uint32_t type{};
    uint32_t first_position{};
    uint32_t first_point{};
    uint32_t point_count{};
};

/// One bounded lookup slot; an earlier epoch is empty for the current frame.
struct CardPoseSlot {
    uint64_t digest{};
    uint32_t pose{};
    uint32_t epoch{};
};

/// The last shared pose found for a type, before a full vertex digest is needed.
struct CardPoseRecent {
    uint32_t pose{};
    uint32_t epoch{};
};

/// A frame's model draws on the card, as one scene pass lists them, and
/// then the frame, for render() and the pick.
struct ModelCards {
    std::vector<renderer_live_gpu::ModelInstance> instances{};
    std::vector<float> positions{};
    /// Unplaced raw points shared by recipe instances, in each retained type's point order.
    std::vector<formats::objects3d::FixedVector3> root_prefix_points{};
    /// One GPU descriptor and one owned CPU recipe for every one-based prefix reference.
    std::vector<renderer_live_gpu::RootPrefixPose> root_prefix_poses{};
    std::vector<RootPrefixRecipe> root_prefix_recipes{};
    std::vector<CardRootPrefixRange> root_prefix_ranges{};
    /// At most eight probes find one of 1,024 owner/type ranges; UINT32_MAX is a tombstone.
    std::vector<uint32_t> root_prefix_slots{};
    /// The pieces of the instances the card places (card_placement), eight
    /// words a piece, their parents' records counted from the first; the
    /// placements; and the vertices they place, in all.
    std::vector<uint32_t> piece_records{};
    std::vector<renderer_live_gpu::ModelPlacement> placements{};
    std::size_t placed_vertices{};
    /// The placements instances of a type with the same records share: at
    /// most eight probes of 2,048 slots find one, and a placement made where
    /// the probes find no empty slot is not shared. An earlier epoch's slot
    /// is empty.
    std::vector<CardPoseSlot> placement_slots{};
    uint32_t placement_epoch{};
    std::vector<uint32_t> piece_frames{};
    /// The textures of each type and team the frame draws, four atlas places
    /// a slot, in CardTable order.
    std::vector<float> textures{};
    /// Each slot's state: 0 not yet found, 1 drawn, 2 drawn nowhere (no frame).
    std::vector<uint8_t> slot_states{};
    std::vector<CardTable> tables{};
    std::vector<uint32_t> indices{};
    std::vector<renderer_live_gpu::ModelRun> runs{};
    /// The draws drawn in their types' groups, in the order the pass lists
    /// them, and the groups group_card_listings makes of them.
    std::vector<CardListing> listings{};
    std::vector<uint32_t> listed{};
    std::vector<renderer_live_gpu::ModelGroup> groups{};
    std::vector<CardUnit> units{};
    std::vector<renderer_live_gpu::MarkerInstance> markers{};
    std::vector<renderer_live_gpu::MarkerRun> marker_runs{};
    std::array<float, 2> marker_uv{};
    uint32_t marker_first_index{}; ///< shared six-corner fan in indices
    /// The vertices the frame's vertices would hold for the triangles drawn
    /// here, which the geometry budget counts as if they were.
    std::size_t vertices{};
    /// The units' shadows cast from their instances into the shadows' map
    /// (renderer_live_gpu::ShadowCast), their triangles and runs, and the
    /// depths given out so far, a picture and the silhouette it is taken out
    /// of sharing one.
    std::vector<renderer_live_gpu::ShadowCast> casts{};
    std::vector<uint32_t> cast_indices{};
    std::vector<renderer_live_gpu::ModelRun> cast_runs{};
    uint32_t cast_depths{};
    /// The shadows' map, and where the shadows lie among the frame's
    /// vertices, once the frame is built.
    renderer_live_gpu::ShadowMap shadow_map{};
    std::size_t shadow_vertex{};
    std::size_t shadow_ground{};
    /// The instance of the draw the pass is listing, once it has one; -1
    /// before.
    int64_t draw_instance{-1};
    CardMark mark{}; ///< the sizes as the pass's draw began
    /// Shared posed vertices, independent of each instance's world translation.
    /// At most 1,024 poses and 131,072 source points are remembered. A lookup
    /// examines at most eight slots; a full cache lists an unshared pose.
    std::vector<CardPose> poses{};
    std::vector<formats::objects3d::FixedVector3> pose_points{};
    std::vector<CardPoseSlot> pose_slots{};
    std::vector<CardPoseRecent> recent_poses{};
    uint32_t pose_epoch{};
    /// Disabled retains the original cast_indices/cast_runs representation.
    ShadowIndexStream shadow_indices{};
};

/// Returns the unchanged logical shadow budget for either representation.
/// @param cards the frame or worker's owned packets
/// @return shadow triangle corners, including template-backed corners
[[nodiscard]] inline std::size_t shadow_index_count(const ModelCards& cards) noexcept {
    return cards.shadow_indices.enabled ? cards.shadow_indices.logical_indices
                                        : cards.cast_indices.size();
}

/// Starts a cache snapshot for the current immutable type registry, if possible.
/// Allocation failure leaves ordinary dynamic shadows available.
/// @param[in,out] types the retained registry and optional shadow patterns
void prepare_shadow_index_patterns(CardTypes& types) noexcept;

/// Publishes a bounded set of new patterns after a successful frame. The
/// completed frame keeps its previous snapshot, so cold casts stay dynamic.
/// @param[in,out] types the immutable type registry and next-frame cache
/// @param candidates exact keys collected in ordinary drawing order
void admit_shadow_index_patterns(
    CardTypes& types, std::span<const ShadowIndexKey> candidates
) noexcept;

/// Finds an exact warm pattern in this frame's immutable snapshot.
/// @param stream the frame's compact packets and retained pattern snapshot
/// @param key current type and selected ordinary pieces
/// @return descriptor index plus one, or zero for a cold/unknown pattern
[[nodiscard]] uint32_t
shadow_index_pattern(const ShadowIndexStream& stream, ShadowIndexKey key) noexcept;

/// Remembers a cold key without allocating or exceeding the fixed candidate list.
/// @param[in,out] stream the frame or worker's compact packets
/// @param key exact ordinary selection to consider after a successful frame
void remember_shadow_index_key(ShadowIndexStream& stream, ShadowIndexKey key) noexcept;

/// Converts a pending whole run to its exact original packed dynamic words.
/// Allocation failure precedes changes to the run or its logical budget.
/// @param[in,out] stream this frame's owned packets
/// @param run the final pending run; earlier dynamic runs are already materialized
/// @return false for an invalid snapshot/range; true after exact expansion
[[nodiscard]] bool materialize_shadow_index_run(ShadowIndexStream& stream, std::size_t run);

/// A model draw's triangle corner, as the card draws it: its world place and
/// its atlas place.
struct CardCorner {
    float x{};
    float height{};
    float z{};
    float u{};
    float v{};
};

/// Returns a type for an instance's model and pieces, made and its corners
/// added to the records when there is none yet; none where the card cannot
/// draw the model: a vertex index past its object's vertices, or more
/// corners, vertices, pieces or textures than a type holds.
///
/// @param[in,out] types the types kept
/// @param instance the instance drawn
/// @param prepared the model's textures as prepared
/// @return the type's place in types.types, or -1
[[nodiscard]] int32_t card_type(
    CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared
);

/// Returns a complete or coarse type with the same material and piece identity.
/// @param[in,out] types the retained types and triangle corners
/// @param instance the instance drawn
/// @param prepared the model's prepared textures
/// @param detail none for complete geometry, otherwise a coarse body variant
/// @return the type's place in types.types, or -1 when unsupported
[[nodiscard]] int32_t card_type(
    CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared,
    std::optional<body_lod::Quality> detail
);

/// Checks whether an existing drawable type matches the model and piece order.
///
/// This never creates a type or changes its registry. The model's ownership,
/// prepared textures and piece objects must still match the retained type.
///
/// @param types the retained types, unchanged throughout a planning run
/// @param instance the model and current piece order
/// @param prepared the model's prepared textures
/// @return true when the exact retained type can be drawn on the card
[[nodiscard]] bool cached_card_type(
    const CardTypes& types,
    const sim::model_runtime::Instance& instance,
    const present::model::PreparedModel& prepared
) noexcept;

/// Prepares optional, bounded per-piece ordinary shadow corner ranges.
///
/// Every polygon, including clear image-key walls, must cover the next
/// contiguous type-local range. Unsupported data or allocation failure leaves
/// shadow_runs_ready false so the ordinary polygon path remains responsible.
///
/// @param[in,out] type the immutable drawable topology receiving derived ranges
void prepare_shadow_runs(CardType& type) noexcept;

/// The most triangle corners the types keep: past it, a frame forgets them
/// all before it draws (trim_card_types).
inline constexpr std::size_t card_records_kept = std::size_t{1} << 20;

/// Forgets every type, and the models they hold, once their triangle
/// corners pass card_records_kept: the frame about to draw makes those it
/// draws afresh, under a new revision.
///
/// @param[in,out] types the types kept
void trim_card_types(CardTypes& types);

/// Empties a frame's model draws, keeping their memory.
///
/// @param[out] cards the frame's model draws
void clear_cards(ModelCards& cards) noexcept;

/// Notes the sizes of a frame's model draws as a draw begins (ModelCards::mark).
///
/// @param[in,out] cards the frame's model draws
void mark_cards(ModelCards& cards) noexcept;

/// Takes a frame's model draws back to their sizes as the draw last marked
/// began. The textures found stay.
///
/// @param[in,out] cards the frame's model draws
void unmark_cards(ModelCards& cards) noexcept;

/// Lists a model's exact posed vertices once for matching instances in a frame.
///
/// A frame whose card places vertices (card_placement) lists here only a
/// draw's vertices taken while it was planned, or an instance's never built.
///
/// Returns model-relative x, height and negated z coordinates; an instance adds
/// its own world translation when the coordinates are read. Shown vertices
/// replace the corresponding pieces' transformed vertices. Invalid piece
/// sizes or exhausted vertex capacity leave the lists unchanged. The bounded
/// cache verifies source vertices exactly and never changes drawing order.
///
/// @param[in,out] cards the frame's model draws and retained lookup memory
/// @param type_index the type's place in the scene's kept types
/// @param type the kept type's piece and vertex ranges
/// @param pieces the instance's posed pieces
/// @param shown interpolated piece vertices, or an empty range
/// @return the first listed vertex, or -1 for invalid sizes or vertex capacity
[[nodiscard]] int64_t card_positions(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    std::span<const sim::model_runtime::PieceState> pieces,
    std::span<const std::vector<formats::objects3d::FixedVector3>> shown
);

/// Places an instance's vertices on the card: its pieces' records, from the
/// pose its transforms were last built from
/// (present::gpu_world::card_built_piece_records), and a placement of its
/// type's points through them, which lands each on its piece's transformed
/// vertex, with the box of those vertices. An instance of the same type
/// whose records are the same as one placed before in the frame shares its
/// placement. The model draws' readers on the processor take the vertices
/// from the instance's pose, or through the records after the frame
/// (card_corner).
///
/// @param[in,out] cards the frame's model draws and retained lookup memory
/// @param type_index the type's place in the scene's kept types
/// @param type the kept type, made for the instance's model and pieces
/// @param instance the instance, whose pieces' transformed vertices are
///     those the card places
/// @return the placement's index in cards.placements, or -1, adding
///     nothing, for an instance whose transforms were never built, sizes
///     that do not match the type's or vertex capacity
[[nodiscard]] int64_t card_placement(
    ModelCards& cards,
    uint32_t type_index,
    const CardType& type,
    const sim::model_runtime::Instance& instance
);

/// Retains a compact unplaced prefix range and one owned draw recipe.
/// @param[in,out] cards the frame or worker's owned card packets
/// @param type_index the retained complete or coarse type
/// @param type immutable point mapping of that type
/// @param recipe owned Q30 root geometry for this draw
/// @return zero-based descriptor index, or -1 when shape or bounded storage refuses it
[[nodiscard]] int64_t card_root_prefix(
    ModelCards& cards, uint32_t type_index, const CardType& type, const RootPrefixRecipe& recipe
);

/// Makes the groups of the draws listed so far (ModelCards::listings): at
/// each of the frame's vertices, one group a type, in the order each type is
/// first listed there, its instances in their order.
///
/// @param[in,out] cards the frame's model draws, their groups made again
/// @param vertex_base added to each listing's vertex
void group_card_listings(ModelCards& cards, std::size_t vertex_base);

/// Finds the triangle corners a draw drawn in its type's group draws, as
/// its indices would name them: those of the pieces it draws, but not of a
/// texture with no frame, nor of the image key where it draws its picture.
/// Triangles facing away are among them, as the card culls them.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @param unit the draw, listed
/// @param[out] corners its corners, three a triangle, counted from its type's first
void card_unit_corners(
    const CardTypes& types,
    const ModelCards& cards,
    const CardUnit& unit,
    std::vector<uint32_t>& corners
);

/// Returns a point of a frame's model instance as the card has it, before
/// the instance's origin is added: from the processor's floats, from its
/// root-prefix recipe, or, for one the card places, through the frame's
/// piece records with the model runtime's own turns, exactly where the card
/// places it.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @param instance the instance's place in cards.instances
/// @param point the point, among its type's
/// @return the point's x, height and z, z negated, over 65536
[[nodiscard]] std::array<float, 3> card_instance_point(
    const CardTypes& types, const ModelCards& cards, uint32_t instance, uint32_t point
);

/// Returns a triangle corner of a frame's model draw as the card draws it.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @param unit the draw
/// @param index one of its indices
/// @return the corner
[[nodiscard]] CardCorner card_corner(
    const CardTypes& types, const ModelCards& cards, const CardUnit& unit, uint32_t index
) noexcept;

/// Returns the frame's vertex a corner of a model draw gives the scene's
/// fragment stage: its place, the instance's brightness and a model's every
/// other attribute, as the card's models' vertex stage gives it.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @param unit the draw
/// @param index one of its indices
/// @return the vertex
[[nodiscard]] renderer_live_gpu::Vertex card_vertex(
    const CardTypes& types, const ModelCards& cards, const CardUnit& unit, uint32_t index
) noexcept;

/// Returns the frame's model draws as render() takes them.
///
/// @param types the types kept
/// @param cards the frame's model draws
/// @return the draws, borrowing both
[[nodiscard]] renderer_live_gpu::ModelDraws
card_draws(const CardTypes& types, const ModelCards& cards) noexcept;

} // namespace oa::app::renderer_live_scene
