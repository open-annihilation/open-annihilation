// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/formats/objects3d.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::sim::model_runtime {

inline constexpr uint32_t kNoPiece = 0xffff'ffffU;

/// The changes one series of pose revisions counts before the instance takes
/// another series.
inline constexpr uint64_t pose_revisions_per_series = uint64_t{1} << 32;

/// The revision of an instance's piece poses, which tells a reader whether the
/// translations and rotations it read are still the instance's. The
/// simulation never reads it.
///
/// An instance make_instance makes starts on a series of revisions that no
/// other instance is given, and each change ModelHost or take_pose makes to a
/// piece's translation or rotation moves it on by one. A copy holds 0, as
/// does an instance made otherwise: untracked, never moved on, so a reader
/// takes its poses as unknown. A move hands the revision over and leaves 0
/// behind. A nonzero revision therefore names one instance's poses between
/// two changes. Writes through the mutable pieces() span are not counted.
class PoseRevision {
  public:

    PoseRevision() noexcept = default;

    /// Makes an untracked revision: a copy is not the instance it copies.
    PoseRevision(const PoseRevision&) noexcept {}

    /// Takes the revision over, leaving the source untracked.
    ///
    /// @param from the revision moved from
    PoseRevision(PoseRevision&& from) noexcept : value_(std::exchange(from.value_, 0)) {}

    /// Becomes untracked: the instance now holds a copy's poses.
    ///
    /// @return this revision
    PoseRevision& operator=(const PoseRevision&) noexcept {
        value_ = 0;
        return *this;
    }

    /// Takes the revision over, leaving the source untracked.
    ///
    /// @param from the revision moved from
    /// @return this revision
    PoseRevision& operator=(PoseRevision&& from) noexcept {
        if (this != &from)
            value_ = std::exchange(from.value_, 0);
        return *this;
    }

    ~PoseRevision() = default;

    /// Returns the revision.
    ///
    /// @return 0 when untracked; otherwise a value no other instance holds
    [[nodiscard]] uint64_t value() const noexcept { return value_; }

    /// Starts a series of revisions no other instance is given.
    void start() noexcept;

    /// Counts one change of a piece's translation or rotation. An untracked
    /// revision stays untracked; a series that runs out starts another.
    void note_change() noexcept {
        if (value_ == 0)
            return;
        if (++value_ % pose_revisions_per_series == 0)
            start();
    }

  private:

    uint64_t value_{};
};

// Angle words cover one full turn across the signed 16-bit range. Names
// describe the coordinate pair each word rotates in rotate_vector; they do not
// assign yaw/pitch/roll semantics the game does not establish.
struct RotationWords {
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

/// Rotates a vector through the three angle-word pairs in the game's order.
///
/// The xy pair turns first, then yz, then xz, each on the already rotated
/// values; results round to nearest as the game's rotation does, and keep
/// their low 32 bits.
///
/// @param value signed 16.16 vector to rotate
/// @param words angle words, 65536 per turn
/// @return the rotated vector
[[nodiscard]] oa::formats::objects3d::FixedVector3
rotate_vector(oa::formats::objects3d::FixedVector3 value, RotationWords words);

enum class PieceFlag : uint16_t {
    visible = 0x0001,
    cached = 0x0002,
    shaded = 0x0004,
};

struct PieceState {
    uint32_t object_index{};
    oa::formats::objects3d::FixedVector3 translation{};
    RotationWords rotation{};
    oa::formats::objects3d::FixedVector3 transformed_origin{};
    std::vector<oa::formats::objects3d::FixedVector3> transformed_vertices;
    uint16_t transform_marker{};
    uint16_t flags{};
    uint32_t next_sibling{kNoPiece};
    uint32_t first_child{kNoPiece};
    uint32_t parent{kNoPiece};
    /// The translation and rotation the instance's last rebuild_transforms
    /// worked this piece's transforms out from; only the instance writes them.
    oa::formats::objects3d::FixedVector3 built_translation{};
    RotationWords built_rotation{};
};

/// The raw inputs of one piece's transformed points, in 16.16 and angle words.
struct TransformPose {
    oa::formats::objects3d::FixedVector3 translation{};
    RotationWords rotation{};
};

/// A box in a model's space, inclusive at both corners.
struct PieceBox {
    oa::formats::objects3d::FixedVector3 low{};
    oa::formats::objects3d::FixedVector3 high{};
};

class Instance {
  public:

    /// Returns the model this instance was made from.
    [[nodiscard]] const oa::formats::objects3d::Model& model() const noexcept { return *model_; }

    /// Returns the handle through which this instance shares ownership of its model.
    ///
    /// @return the handle; null for a default-constructed instance
    [[nodiscard]] const std::shared_ptr<const oa::formats::objects3d::Model>&
    model_handle() const noexcept {
        return model_;
    }

    /// Returns the piece states, COB-bound pieces first.
    [[nodiscard]] std::span<const PieceState> pieces() const noexcept { return pieces_; }

    /// Returns the piece states, COB-bound pieces first.
    [[nodiscard]] std::span<PieceState> pieces() noexcept { return pieces_; }

    /// Returns the index of the piece holding the model's root object.
    [[nodiscard]] uint32_t root_piece() const noexcept { return root_piece_; }

    /// Returns the owner association given to make_instance.
    [[nodiscard]] uintptr_t owner_token() const noexcept { return owner_token_; }

    /// Returns whether a piece moved or turned since the last rebuild_transforms.
    [[nodiscard]] bool transforms_dirty() const noexcept { return transforms_dirty_; }

    /// Returns the revision of the pieces' translations and rotations
    /// (PoseRevision): equal nonzero revisions read from this instance mean
    /// no piece moved or turned through ModelHost or take_pose between the reads.
    ///
    /// @return 0 for an untracked instance (a copy, or one not made by make_instance)
    [[nodiscard]] uint64_t pose_revision() const noexcept { return pose_revision_.value(); }

    /// Returns the piece a COB piece operand names, when the instance has it.
    ///
    /// COB piece operands index the reordered prefix make_instance produces.
    ///
    /// @param index COB piece index
    /// @return the piece state, or null for an index past the pieces
    [[nodiscard]] PieceState* find_piece(uint32_t index) noexcept;
    /// Returns the piece a COB piece operand names, when the instance has it.
    ///
    /// @param index COB piece index
    /// @return the piece state, or null for an index past the pieces
    [[nodiscard]] const PieceState* find_piece(uint32_t index) const noexcept;
    /// Returns the piece a COB piece operand names.
    ///
    /// COB piece operands index the reordered prefix make_instance produces.
    /// An index past the pieces gives a spare piece outside the model, cleared
    /// at each such call: what is written to it is drawn nowhere.
    ///
    /// @param index COB piece index
    /// @return the piece state
    [[nodiscard]] PieceState& piece_for_script_index(uint32_t index);
    /// Returns the piece a COB piece operand names.
    ///
    /// An index past the pieces gives a cleared piece outside the model.
    ///
    /// @param index COB piece index
    /// @return the piece state
    [[nodiscard]] const PieceState& piece_for_script_index(uint32_t index) const;

    /// Returns a piece's attachment point relative to the model origin.
    ///
    /// Adds each piece's local object offset and script translation, rotating the
    /// sum by each ancestor's angle words on the way up, the root's turned by
    /// root_rotation.
    ///
    /// A sum outside 32 bits keeps its low 32 bits, and a negated -2^31 stays
    /// -2^31.
    ///
    /// @param piece_index piece to locate; one past the pieces is at the origin
    /// @param root_rotation angle words added to the root piece's rotation
    /// @return signed 16.16 position; Z carries the game's final sign inversion
    [[nodiscard]] oa::formats::objects3d::FixedVector3
    attachment_position(uint32_t piece_index, RotationWords root_rotation = {}) const;

    /// Returns a box grown to hold one piece's vertices, transformed as
    /// rebuild_transforms transforms them, from the pieces' translations and
    /// rotations alone, without changing the instance.
    ///
    /// Coordinates wrap at 32 bits, as in attachment_position.
    ///
    /// @param piece_index piece whose vertices the box takes in; one past the
    ///        pieces leaves the box as it is
    /// @param root_rotation angle words added to the root piece's rotation
    /// @param box the box to grow
    /// @return the grown box
    /// @quirk A root-level sibling of the root piece adds its untransformed
    ///        vertices, as rebuild_transforms leaves them.
    [[nodiscard]] PieceBox
    piece_box(uint32_t piece_index, RotationWords root_rotation, PieceBox box) const;

    /// Rebuilds every piece's transformed vertices for the renderer.
    ///
    /// Resets every piece's vertices to the model's (X and Z negated) and transforms
    /// the pieces under the instance root through their ancestors, the root turned
    /// by root_rotation, then clears transforms_dirty.
    ///
    /// A piece is worked out again only when its transforms could differ from
    /// those the last rebuild left: when root_rotation, or the translation or
    /// rotation of the piece or of an ancestor, differs from what that rebuild
    /// worked from. Any other piece keeps its transforms, which the same
    /// arithmetic would give again; the transform markers are cleared either
    /// way. A copy of the instance keeps what its transforms were worked out
    /// from, so the copy rebuilds as the original would.
    ///
    /// Coordinates wrap at 32 bits, as in attachment_position.
    ///
    /// @param root_rotation angle words added to the root piece's rotation
    /// @quirk Root-level siblings of the root piece are reset but not transformed, as in 3.1c.
    void rebuild_transforms(RotationWords root_rotation = {});

    /// Rebuilds the same transforms, with checked integer rotation estimates.
    ///
    /// When checked_integer_rotation is true, an estimate may settle a
    /// coordinate only when it proves the same rounded integer as the ordinary
    /// extended products. Unsupported rounding settings keep those products.
    /// All pieces, markers and remembered poses follow rebuild_transforms.
    ///
    /// @param root_rotation angle words added to the root piece's rotation
    /// @param checked_integer_rotation permits proved integer estimates
    void rebuild_transforms(RotationWords root_rotation, bool checked_integer_rotation);

    /// Reuses another instance's completed transforms for the same model and pose.
    ///
    /// The source must have completed a rebuild under the same floating-point
    /// control, and its model and transformed buffers must remain unmodified
    /// since that rebuild. Both instances must keep the same object mapping,
    /// links, local translations and rotations, and the source's root rotation
    /// must equal root_rotation. The receiver keeps its model, pose, piece flags,
    /// owner association and spare piece. A successful reuse clears transform
    /// markers and records the receiver's current pose as built.
    ///
    /// Every condition and destination capacity is checked before any change.
    /// A refusal changes nothing, and neither outcome allocates storage.
    ///
    /// @param from completed instance whose transforms to reuse; must not be this one
    /// @param root_rotation angle words added to the root piece's rotation
    /// @return true when the completed transforms were reused
    [[nodiscard]] bool
    reuse_transforms(const Instance& from, RotationWords root_rotation = {}) noexcept;

    /// Returns whether a root change requires every rooted piece to be rebuilt.
    ///
    /// Local changes below an unchanged root keep the ordinary incremental
    /// rebuild, which can retain the other pieces' vertex buffers.
    ///
    /// @param root_rotation angle words added to the root piece's rotation
    /// @return true when the root inputs differ from the last completed rebuild
    [[nodiscard]] bool root_transforms_changed(RotationWords root_rotation) const noexcept;

    /// Reuses completed transforms whose final root XZ turn is zero.
    ///
    /// The source keeps an ordinary completed rebuild under the same floating-
    /// point control, with its combined root XZ word zero. Both instances have
    /// identical models, hierarchy and local
    /// inputs except for the root translation, root XZ word and the separate
    /// words whose sums give the same root XY and YZ turns. The receiver
    /// subtracts the source's root translation modulo 2^32, applies its own
    /// final XZ turn, then adds its root translation modulo 2^32. This is the
    /// same plane order and integer rounding as a full rebuild.
    ///
    /// Every source condition and destination capacity is checked before any
    /// change. A refusal changes nothing; neither outcome allocates storage.
    /// Successful reuse retains the receiver's raw pose and owner, clears
    /// transform markers and records the receiver's inputs as built. Pieces
    /// that an ordinary incremental rebuild retains remain in place.
    ///
    /// @param from completed instance with a zero combined root XZ turn
    /// @param root_rotation angle words added to the receiver's root rotation
    /// @return true when the completed prefix supplied the receiver's geometry
    [[nodiscard]] bool
    reuse_root_prefix_transforms(const Instance& from, RotationWords root_rotation) noexcept;

    /// Tells whether rebuild_transforms or one of the reuses has filled the
    /// transforms, so that each piece's built translation and rotation and
    /// built_root() say what the transformed vertices were worked out from.
    [[nodiscard]] bool transforms_built() const noexcept { return transforms_built_; }

    /// Returns the root rotation the transformed vertices were worked out
    /// with; meaningful once transforms_built().
    [[nodiscard]] RotationWords built_root() const noexcept { return built_root_; }

    /// Returns the revision of the instance's last completed geometry write.
    /// @return a monotonically advancing nonzero revision after a completed write
    [[nodiscard]] uint64_t materialization_revision() const noexcept {
        return materialization_revision_;
    }

    /// Rebuilds retained draw geometry without changing current script inputs.
    ///
    /// The supplied poses are temporary swap storage and keep their values.
    /// Current flags remain current. Built inputs describe the retained geometry;
    /// current inputs that differ from them leave the instance dirty.
    ///
    /// @param[in,out] poses one retained raw pose per piece, in piece order
    /// @param root_rotation retained angle words added to the root
    /// @param checked_integer_rotation permits proved integer rotation estimates
    /// @return true on completion; false leaves the instance unchanged
    [[nodiscard]] bool rebuild_retained_transforms(
        std::span<TransformPose> poses, RotationWords root_rotation, bool checked_integer_rotation
    ) noexcept;

    /// Returns the dynamically allocated piece and transformed-vertex storage.
    ///
    /// Counts vector capacities, including the spare piece's vertices. The
    /// instance itself and its shared immutable model are not included.
    ///
    /// @return owned dynamic bytes, saturated at the largest size_t value
    [[nodiscard]] size_t transform_storage_bytes() const noexcept;

    /// Takes another instance's pose, as a copy of it would: its model, its
    /// pieces with their translations, rotations, flags and transform
    /// markers, and its owner association. Where both instances hold the same
    /// model's pieces in the same order and with the same links, this one
    /// keeps its own transforms and what they were worked out from, so that
    /// the next rebuild_transforms works out again only the pieces whose
    /// pose differs from them; otherwise it takes the other's transforms
    /// too. Either way the transforms are marked dirty and this instance's
    /// pose revision moves on.
    ///
    /// @param from the instance whose pose to take; must not be this one
    void take_pose(const Instance& from);

    /// Takes another instance's pose, as take_pose does, onto another model
    /// that the picture draws: one whose objects stand in the same order
    /// with the same links as `from`'s model's, with points and faces of its
    /// own. Pieces, translations, rotations, flags, transform markers and the
    /// owner association are `from`'s; the points are `drawn`'s, so this
    /// instance's transforms are worked out again from `drawn`'s points.
    /// Where this instance already holds `drawn` with `from`'s pieces, it
    /// keeps its own transforms as take_pose does.
    ///
    /// @param from the instance whose pose to take; must not be this one
    /// @param drawn the model to draw, with as many objects as `from`'s
    void take_drawn_pose(
        const Instance& from, const std::shared_ptr<const oa::formats::objects3d::Model>& drawn
    );

  private:

    /// Returns the words a piece turns its points by: its rotation, plus
    /// root_rotation at the top of the hierarchy.
    [[nodiscard]] RotationWords
    turning_words(uint32_t piece_index, RotationWords root_rotation) const;
    /// Tells whether a piece hangs under the instance root, which the
    /// transforms walk; a root-level sibling does not.
    [[nodiscard]] bool under_root(uint32_t piece_index) const;
    /// Tells whether a piece and its ancestors have the translations and
    /// rotations the last rebuild_transforms worked from.
    [[nodiscard]] bool posed_as_built(uint32_t piece_index) const;

    friend class ModelHost;
    /// Makes a model's instance; declared below.
    friend Instance make_instance(
        std::shared_ptr<const oa::formats::objects3d::Model> model,
        uintptr_t owner_token,
        std::span<const std::string_view> script_piece_names
    );
    std::shared_ptr<const oa::formats::objects3d::Model> model_;
    std::vector<PieceState> pieces_;
    PieceState spare_piece_{}; // what piece_for_script_index gives for an index past the pieces
    uint32_t root_piece_{kNoPiece};
    uintptr_t owner_token_{};
    PoseRevision pose_revision_{};
    bool transforms_dirty_{true};
    uint64_t materialization_revision_{}; ///< completed derived-geometry writes
    /// The transforms have been rebuilt, so that each piece's built
    /// translation and rotation and built_root_ say what they were worked
    /// out from.
    bool transforms_built_{};
    /// The root rotation the last rebuild_transforms turned the root by.
    RotationWords built_root_{};
};

/// Counts a model object, its first_child subtree and its next_sibling chain.
///
/// A missing link adds nothing. The instance is sized from the count at the
/// model root.
///
/// @param model the model
/// @param object_index object to start from; one past the objects counts 0
/// @return the number of objects reached
[[nodiscard]] uint32_t
count_linked_objects(const oa::formats::objects3d::Model& model, uint32_t object_index);

/// Says what keeps a model from being instanced.
///
/// A model is instanced when it holds objects whose links stay inside it,
/// name each parent before its children, and reach every object exactly
/// once from the root through child and sibling links, each child's parent
/// link naming the object it hangs from.
///
/// @param model the model
/// @return a static description of the first fault, or null when the model can be instanced
[[nodiscard]] const char*
model_hierarchy_error(const std::shared_ptr<const oa::formats::objects3d::Model>& model);

/// Makes a model's instance.
///
/// One piece state per object counted from the root, in the model's
/// depth-first (child-before-sibling) order, each cached and shaded, and visible
/// with three or more vertices. Given script piece names, the matching pieces
/// are then moved, case-insensitively, into COB order and the links rebuilt.
///
/// A model that model_hierarchy_error refuses gives an instance with no pieces
/// and no root piece, which keeps the model and the owner token. Either way
/// the instance starts a series of pose revisions of its own (PoseRevision).
///
/// @param model the model; null gives an instance whose model() must not be read
/// @param owner_token opaque owner association kept on the instance
/// @param script_piece_names COB piece names; names beyond the piece count are ignored
/// @return the instance
[[nodiscard]] Instance make_instance(
    std::shared_ptr<const oa::formats::objects3d::Model> model,
    uintptr_t owner_token = 0,
    std::span<const std::string_view> script_piece_names = {}
);

} // namespace oa::sim::model_runtime
