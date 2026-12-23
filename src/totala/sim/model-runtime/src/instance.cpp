// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/model_runtime/instance.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/objects3d/piece_tree.hpp"
#include "oa/sim/piece_query.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <limits>

namespace oa::sim::model_runtime {
namespace {

// The first revision of the next series PoseRevision::start hands out. Only
// readers of poses use the revisions; the simulation never reads them.
std::atomic<uint64_t> next_pose_series{pose_revisions_per_series};

} // namespace

void PoseRevision::start() noexcept {
    value_ = next_pose_series.fetch_add(pose_revisions_per_series, std::memory_order_relaxed);
}

oa::formats::objects3d::FixedVector3
rotate_vector(oa::formats::objects3d::FixedVector3 value, RotationWords words) {
    piece_query::Vec3 point{value.x, value.y, value.z};
    piece_query::turn_point(point, piece_query::Turns{words.xy, words.xz, words.yz});
    return {point.x, point.y, point.z};
}

uint32_t count_linked_objects(const oa::formats::objects3d::Model& model, uint32_t object_index) {
    namespace objects = oa::formats::objects3d;
    return objects::count_piece_tree(
        object_index, objects::kNoObject, [&](uint32_t slot) -> std::optional<objects::PieceLinks> {
            if (slot >= model.objects.size())
                return std::nullopt;
            const auto& object = model.objects[slot];
            return objects::PieceLinks{object.first_child, object.next_sibling};
        }
    );
}

const char*
model_hierarchy_error(const std::shared_ptr<const oa::formats::objects3d::Model>& model) {
    if (!model || model->objects.empty())
        return "3DO model is empty";

    // Public callers may construct Models without going through load_3do.
    const auto count = model->objects.size();
    auto valid_link = [count](uint32_t link) { return link == kNoPiece || link < count; };
    for (std::size_t i = 0; i < count; ++i) {
        const auto& object = model->objects[i];
        if (!valid_link(object.parent) || !valid_link(object.first_child) ||
            !valid_link(object.next_sibling))
            return "3DO model contains an out-of-range hierarchy link";
        if (object.parent != kNoPiece && object.parent >= i)
            return "3DO model hierarchy is not parent-before-child preorder";
    }

    struct Pending {
        uint32_t object{};
        uint32_t expected_parent{};
    };

    std::vector<Pending> pending{{0, kNoPiece}};
    std::vector<uint8_t> topology_seen(count);
    while (!pending.empty()) {
        const auto [current, expected_parent] = pending.back();
        pending.pop_back();
        if (topology_seen[current] != 0)
            return "3DO model hierarchy contains a cycle or duplicate link";
        topology_seen[current] = 1;
        const auto& object = model->objects[current];
        if (object.parent != expected_parent)
            return "3DO model parent link disagrees with child/sibling topology";
        if (object.next_sibling != kNoPiece)
            pending.push_back({object.next_sibling, expected_parent});
        if (object.first_child != kNoPiece)
            pending.push_back({object.first_child, current});
    }
    if (std::find(topology_seen.begin(), topology_seen.end(), 0) != topology_seen.end())
        return "3DO model contains an unreachable object";
    return nullptr;
}

Instance make_instance(
    std::shared_ptr<const oa::formats::objects3d::Model> model,
    uintptr_t owner_token,
    std::span<const std::string_view> script_piece_names
) {
    if (model_hierarchy_error(model) != nullptr) {
        Instance empty;
        empty.model_ = std::move(model);
        empty.owner_token_ = owner_token;
        empty.pose_revision_.start();
        return empty;
    }

    Instance instance;
    instance.model_ = std::move(model);
    instance.owner_token_ = owner_token;
    instance.pose_revision_.start();
    instance.pieces_.reserve(instance.model_->objects.size());
    for (uint32_t oi = 0; oi < instance.model_->objects.size(); ++oi) {
        const auto& object = instance.model_->objects[oi];
        PieceState piece;
        piece.object_index = oi;
        piece.flags =
            static_cast<uint16_t>(PieceFlag::cached) | static_cast<uint16_t>(PieceFlag::shaded);
        if (object.vertices.size() >= 3)
            piece.flags |= static_cast<uint16_t>(PieceFlag::visible);
        piece.transformed_vertices.reserve(object.vertices.size());
        for (const auto& vertex : object.vertices)
            piece.transformed_vertices.push_back(
                {piece_query::wrap_neg(vertex.x), vertex.y, piece_query::wrap_neg(vertex.z)}
            );
        instance.pieces_.push_back(std::move(piece));
    }

    oa::formats::objects3d::order_script_pieces(
        std::span{instance.pieces_},
        script_piece_names,
        [&](const auto& piece) -> std::string_view {
            return instance.model_->objects[piece.object_index].name;
        }
    );

    // Links are rebuilt after the reorder by matching model objects.
    std::vector<uint32_t> piece_for_object(instance.model_->objects.size(), kNoPiece);
    for (uint32_t pi = 0; pi < instance.pieces_.size(); ++pi)
        piece_for_object[instance.pieces_[pi].object_index] = pi;
    for (auto& piece : instance.pieces_) {
        const auto& object = instance.model_->objects[piece.object_index];
        if (object.parent != oa::formats::objects3d::kNoObject)
            piece.parent = piece_for_object[object.parent];
        if (object.first_child != oa::formats::objects3d::kNoObject)
            piece.first_child = piece_for_object[object.first_child];
        if (object.next_sibling != oa::formats::objects3d::kNoObject)
            piece.next_sibling = piece_for_object[object.next_sibling];
    }
    instance.root_piece_ = piece_for_object[0];
    return instance;
}

PieceState* Instance::find_piece(uint32_t index) noexcept {
    return index < pieces_.size() ? &pieces_[index] : nullptr;
}

const PieceState* Instance::find_piece(uint32_t index) const noexcept {
    return index < pieces_.size() ? &pieces_[index] : nullptr;
}

PieceState& Instance::piece_for_script_index(uint32_t index) {
    if (index < pieces_.size())
        return pieces_[index];
    spare_piece_ = {};
    return spare_piece_;
}

const PieceState& Instance::piece_for_script_index(uint32_t index) const {
    static const PieceState no_piece{};
    return index < pieces_.size() ? pieces_[index] : no_piece;
}

oa::formats::objects3d::FixedVector3
Instance::attachment_position(uint32_t piece_index, RotationWords root_rotation) const {
    if (piece_index >= pieces_.size())
        return {};

    // This model's object offsets are stored with X and Z opposite the sign
    // the walk adds. The flip is how the record is read.
    struct Table {
        const PieceState* pieces{};
        const oa::formats::objects3d::Object* objects{};
        int32_t count{};

        [[nodiscard]] int32_t piece_count() const { return count; }

        [[nodiscard]] int32_t parent_of(int32_t piece) const {
            const auto parent = pieces[piece].parent;
            return parent == kNoPiece ? -1 : static_cast<int32_t>(parent);
        }

        [[nodiscard]] const oa::formats::objects3d::Object& object(int32_t piece) const {
            return objects[pieces[piece].object_index];
        }

        [[nodiscard]] int32_t offset_x(int32_t piece) const {
            return piece_query::wrap_neg(object(piece).offset_from_parent.x);
        }

        [[nodiscard]] int32_t offset_y(int32_t piece) const {
            return object(piece).offset_from_parent.y;
        }

        [[nodiscard]] int32_t offset_z(int32_t piece) const {
            return piece_query::wrap_neg(object(piece).offset_from_parent.z);
        }

        [[nodiscard]] int32_t translation_x(int32_t piece) const {
            return pieces[piece].translation.x;
        }

        [[nodiscard]] int32_t translation_y(int32_t piece) const {
            return pieces[piece].translation.y;
        }

        [[nodiscard]] int32_t translation_z(int32_t piece) const {
            return pieces[piece].translation.z;
        }

        [[nodiscard]] int16_t turn_xy(int32_t piece) const { return pieces[piece].rotation.xy; }

        [[nodiscard]] int16_t turn_xz(int32_t piece) const { return pieces[piece].rotation.xz; }

        [[nodiscard]] int16_t turn_yz(int32_t piece) const { return pieces[piece].rotation.yz; }
    };

    const Table table{pieces_.data(), model_->objects.data(), static_cast<int32_t>(pieces_.size())};
    const auto point = piece_query::model_position(
        table,
        static_cast<int32_t>(piece_index),
        piece_query::Turns{root_rotation.xy, root_rotation.xz, root_rotation.yz}
    );
    return {point.x, point.y, point.z};
}

RotationWords Instance::turning_words(uint32_t piece_index, RotationWords root_rotation) const {
    auto rotation = pieces_[piece_index].rotation;
    if (pieces_[piece_index].parent == kNoPiece) {
        rotation.xy = static_cast<int16_t>(rotation.xy + root_rotation.xy);
        rotation.xz = static_cast<int16_t>(rotation.xz + root_rotation.xz);
        rotation.yz = static_cast<int16_t>(rotation.yz + root_rotation.yz);
    }
    return rotation;
}

bool Instance::under_root(uint32_t piece_index) const {
    auto top = piece_index;
    while (pieces_[top].parent != kNoPiece)
        top = pieces_[top].parent;
    return top == root_piece_;
}

namespace {
// This model's object offsets store X and Z opposite the sign the walk adds.
// The flip is how the record is read. The turn and the sums are shared.
void move_into_parent(
    oa::formats::objects3d::FixedVector3& point,
    RotationWords turn,
    const oa::formats::objects3d::Object& source,
    const PieceState& state
) {
    piece_query::Vec3 at{point.x, point.y, point.z};
    piece_query::place_in_parent(
        at,
        piece_query::Turns{turn.xy, turn.xz, turn.yz},
        piece_query::wrap_neg(source.offset_from_parent.x),
        source.offset_from_parent.y,
        piece_query::wrap_neg(source.offset_from_parent.z),
        state.translation.x,
        state.translation.y,
        state.translation.z
    );
    point.x = at.x;
    point.y = at.y;
    point.z = at.z;
}

void move_into_parent(
    oa::formats::objects3d::FixedVector3& point,
    const piece_query::PreparedTurns& turn,
    const oa::formats::objects3d::Object& source,
    const PieceState& state
) {
    piece_query::Vec3 at{point.x, point.y, point.z};
    piece_query::place_in_parent(
        at,
        turn,
        piece_query::wrap_neg(source.offset_from_parent.x),
        source.offset_from_parent.y,
        piece_query::wrap_neg(source.offset_from_parent.z),
        state.translation.x,
        state.translation.y,
        state.translation.z
    );
    point.x = at.x;
    point.y = at.y;
    point.z = at.z;
}

// The turns piece_box holds for a piece and its nearest ancestors; a deeper
// piece works out the turns of the levels past them for each vertex.
constexpr std::size_t kHeldTurns = 8;
} // namespace

PieceBox
Instance::piece_box(uint32_t piece_index, RotationWords root_rotation, PieceBox box) const {
    if (piece_index >= pieces_.size())
        return box;
    const bool transformed = under_root(piece_index);
    std::array<RotationWords, kHeldTurns> turns{};
    std::size_t held = 0;
    for (auto current = piece_index; transformed && current != kNoPiece && held < turns.size();
         current = pieces_[current].parent)
        turns[held++] = turning_words(current, root_rotation);
    for (const auto& vertex : model_->objects[pieces_[piece_index].object_index].vertices) {
        oa::formats::objects3d::FixedVector3 point{
            piece_query::wrap_neg(vertex.x), vertex.y, piece_query::wrap_neg(vertex.z)
        };
        std::size_t level = 0;
        for (auto current = piece_index; transformed && current != kNoPiece;
             current = pieces_[current].parent, ++level) {
            const auto& state = pieces_[current];
            move_into_parent(
                point,
                level < held ? turns[level] : turning_words(current, root_rotation),
                model_->objects[state.object_index],
                state
            );
        }
        piece_query::grow_box(
            box.low.x,
            box.low.y,
            box.low.z,
            box.high.x,
            box.high.y,
            box.high.z,
            point.x,
            point.y,
            point.z
        );
    }
    return box;
}

namespace {
bool same_words(RotationWords a, RotationWords b) noexcept {
    return a.xy == b.xy && a.xz == b.xz && a.yz == b.yz;
}

bool same_vector(
    const oa::formats::objects3d::FixedVector3& a, const oa::formats::objects3d::FixedVector3& b
) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
} // namespace

bool Instance::posed_as_built(uint32_t piece_index) const {
    for (auto current = piece_index; current != kNoPiece; current = pieces_[current].parent) {
        const auto& piece = pieces_[current];
        if (!same_vector(piece.translation, piece.built_translation) ||
            !same_words(piece.rotation, piece.built_rotation))
            return false;
    }
    return true;
}

void Instance::rebuild_transforms(RotationWords root_rotation) {
    rebuild_transforms(root_rotation, false);
}

void Instance::rebuild_transforms(RotationWords root_rotation, bool checked_integer_rotation) {
    // The transforms are a function of the root rotation and of the
    // translations and rotations from each piece up to the root alone, so a
    // piece whose inputs are those of the last rebuild keeps what it left. A
    // root-level sibling's reset vertices depend on none of them.
    const bool built = transforms_built_ && same_words(built_root_, root_rotation);
    for (uint32_t index = 0; index < pieces_.size(); ++index) {
        auto& piece = pieces_[index];
        piece.transform_marker = 0;
        if (built && (!under_root(index) || posed_as_built(index)))
            continue;
        const auto& object = model_->objects[piece.object_index];
        piece.transformed_vertices.clear();
        piece.transformed_vertices.reserve(object.vertices.size());
        for (const auto& vertex : object.vertices)
            piece.transformed_vertices.push_back(
                {piece_query::wrap_neg(vertex.x), vertex.y, piece_query::wrap_neg(vertex.z)}
            );
        piece.transformed_origin = {};
        // The transform walk starts at the instance root. Root-level siblings
        // are reset but are outside that traversal.
        if (!under_root(index))
            continue;
        for (auto current = index; current != kNoPiece; current = pieces_[current].parent) {
            const auto& state = pieces_[current];
            const auto& source = model_->objects[state.object_index];
            // Every point of the piece turns by the same words. The checked
            // path prepares those three turns once.
            const RotationWords turn = turning_words(current, root_rotation);
            if (checked_integer_rotation) {
                const auto prepared =
                    piece_query::prepare_turns(piece_query::Turns{turn.xy, turn.xz, turn.yz});
                move_into_parent(piece.transformed_origin, prepared, source, state);
                for (auto& vertex : piece.transformed_vertices)
                    move_into_parent(vertex, prepared, source, state);
            } else {
                move_into_parent(piece.transformed_origin, turn, source, state);
                for (auto& vertex : piece.transformed_vertices)
                    move_into_parent(vertex, turn, source, state);
            }
        }
    }
    for (auto& piece : pieces_) {
        piece.built_translation = piece.translation;
        piece.built_rotation = piece.rotation;
    }
    transforms_built_ = true;
    built_root_ = root_rotation;
    transforms_dirty_ = false;
    if (++materialization_revision_ == 0)
        ++materialization_revision_;
}

bool Instance::reuse_transforms(const Instance& from, RotationWords root_rotation) noexcept {
    if (this == &from || !model_ || model_ != from.model_ || root_piece_ != from.root_piece_ ||
        root_piece_ >= pieces_.size() || pieces_.size() != from.pieces_.size() ||
        pieces_.size() != model_->objects.size() || !from.transforms_built_ ||
        from.transforms_dirty_ || !same_words(from.built_root_, root_rotation) ||
        pieces_[root_piece_].object_index != 0)
        return false;
    const auto linked_object = [&](uint32_t piece, uint32_t object) {
        return object == kNoPiece
                   ? piece == kNoPiece
                   : piece < from.pieces_.size() && from.pieces_[piece].object_index == object;
    };
    for (size_t index = 0; index < pieces_.size(); ++index) {
        const auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        if (mine.object_index != theirs.object_index || mine.parent != theirs.parent ||
            mine.first_child != theirs.first_child || mine.next_sibling != theirs.next_sibling ||
            theirs.object_index >= model_->objects.size() ||
            !same_vector(theirs.translation, theirs.built_translation) ||
            !same_words(theirs.rotation, theirs.built_rotation) ||
            !same_vector(mine.translation, theirs.built_translation) ||
            !same_words(mine.rotation, theirs.built_rotation))
            return false;
        const auto& object = model_->objects[theirs.object_index];
        if (!linked_object(theirs.parent, object.parent) ||
            !linked_object(theirs.first_child, object.first_child) ||
            !linked_object(theirs.next_sibling, object.next_sibling) ||
            theirs.transformed_vertices.size() != object.vertices.size() ||
            mine.transformed_vertices.capacity() < theirs.transformed_vertices.size())
            return false;
    }
    for (size_t index = 0; index < pieces_.size(); ++index) {
        auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        mine.transformed_origin = theirs.transformed_origin;
        mine.transformed_vertices.resize(theirs.transformed_vertices.size());
        std::copy(
            theirs.transformed_vertices.begin(),
            theirs.transformed_vertices.end(),
            mine.transformed_vertices.begin()
        );
        mine.transform_marker = 0;
        mine.built_translation = mine.translation;
        mine.built_rotation = mine.rotation;
    }
    transforms_built_ = true;
    built_root_ = root_rotation;
    transforms_dirty_ = false;
    if (++materialization_revision_ == 0)
        ++materialization_revision_;
    return true;
}

bool Instance::root_transforms_changed(RotationWords root_rotation) const noexcept {
    if (root_piece_ >= pieces_.size())
        return false;
    const auto& root = pieces_[root_piece_];
    return !transforms_built_ || !same_words(built_root_, root_rotation) ||
           !same_vector(root.translation, root.built_translation) ||
           !same_words(root.rotation, root.built_rotation);
}

bool Instance::reuse_root_prefix_transforms(
    const Instance& from, RotationWords root_rotation
) noexcept {
    if (this == &from || !model_ || model_ != from.model_ || root_piece_ != from.root_piece_ ||
        root_piece_ >= pieces_.size() || pieces_.size() != from.pieces_.size() ||
        pieces_.size() != model_->objects.size() || !from.transforms_built_ ||
        from.transforms_dirty_ || pieces_[root_piece_].object_index != 0 ||
        pieces_[root_piece_].parent != kNoPiece)
        return false;
    const auto sum_word = [](int16_t a, int16_t b) {
        return static_cast<uint16_t>(static_cast<uint16_t>(a) + static_cast<uint16_t>(b));
    };
    const auto& source_root = from.pieces_[root_piece_];
    const auto& root = pieces_[root_piece_];
    if (sum_word(source_root.rotation.xz, from.built_root_.xz) != 0 ||
        sum_word(root.rotation.xy, root_rotation.xy) !=
            sum_word(source_root.rotation.xy, from.built_root_.xy) ||
        sum_word(root.rotation.yz, root_rotation.yz) !=
            sum_word(source_root.rotation.yz, from.built_root_.yz))
        return false;
    const auto linked_object = [&](uint32_t piece, uint32_t object) {
        return object == kNoPiece
                   ? piece == kNoPiece
                   : piece < from.pieces_.size() && from.pieces_[piece].object_index == object;
    };
    for (size_t index = 0; index < pieces_.size(); ++index) {
        const auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        if (mine.object_index != theirs.object_index || mine.parent != theirs.parent ||
            mine.first_child != theirs.first_child || mine.next_sibling != theirs.next_sibling ||
            theirs.object_index >= model_->objects.size() ||
            !same_vector(theirs.translation, theirs.built_translation) ||
            !same_words(theirs.rotation, theirs.built_rotation) ||
            (index != root_piece_ && (!same_vector(mine.translation, theirs.built_translation) ||
                                      !same_words(mine.rotation, theirs.built_rotation))))
            return false;
        const auto& object = model_->objects[theirs.object_index];
        if ((object.parent != kNoPiece && object.parent >= theirs.object_index) ||
            !linked_object(theirs.parent, object.parent) ||
            !linked_object(theirs.first_child, object.first_child) ||
            !linked_object(theirs.next_sibling, object.next_sibling) ||
            theirs.transformed_vertices.size() != object.vertices.size() ||
            mine.transformed_vertices.capacity() < theirs.transformed_vertices.size())
            return false;
    }
    const auto& root_object = model_->objects[root.object_index];
    const auto translation = [&](const PieceState& piece) {
        return oa::formats::objects3d::FixedVector3{
            piece_query::low32(
                static_cast<int64_t>(piece_query::wrap_neg(root_object.offset_from_parent.x)) +
                piece.translation.x
            ),
            piece_query::low32(
                static_cast<int64_t>(root_object.offset_from_parent.y) + piece.translation.y
            ),
            piece_query::low32(
                static_cast<int64_t>(piece_query::wrap_neg(root_object.offset_from_parent.z)) +
                piece.translation.z
            )
        };
    };
    const auto before = translation(source_root), after = translation(root);
    const auto turn = base::game_math::prepare_integer_rotation(
        std::bit_cast<int16_t>(sum_word(root.rotation.xz, root_rotation.xz))
    );
    const auto placed = [&](oa::formats::objects3d::FixedVector3 point) {
        point.x = piece_query::low32(static_cast<int64_t>(point.x) - before.x);
        point.y = piece_query::low32(static_cast<int64_t>(point.y) - before.y);
        point.z = piece_query::low32(static_cast<int64_t>(point.z) - before.z);
        piece_query::turn_pair(point.x, point.z, turn);
        point.x = piece_query::low32(static_cast<int64_t>(point.x) + after.x);
        point.y = piece_query::low32(static_cast<int64_t>(point.y) + after.y);
        point.z = piece_query::low32(static_cast<int64_t>(point.z) + after.z);
        return point;
    };
    const bool built = transforms_built_ && same_words(built_root_, root_rotation);
    for (uint32_t index = 0; index < pieces_.size(); ++index) {
        auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        mine.transform_marker = 0;
        const bool rooted = under_root(index);
        if (built && (!rooted || posed_as_built(index)))
            continue;
        mine.transformed_origin =
            rooted ? placed(theirs.transformed_origin) : theirs.transformed_origin;
        mine.transformed_vertices.resize(theirs.transformed_vertices.size());
        for (size_t vertex = 0; vertex < theirs.transformed_vertices.size(); ++vertex)
            mine.transformed_vertices[vertex] = rooted ? placed(theirs.transformed_vertices[vertex])
                                                       : theirs.transformed_vertices[vertex];
    }
    for (auto& piece : pieces_) {
        piece.built_translation = piece.translation;
        piece.built_rotation = piece.rotation;
    }
    transforms_built_ = true;
    built_root_ = root_rotation;
    transforms_dirty_ = false;
    if (++materialization_revision_ == 0)
        ++materialization_revision_;
    return true;
}

bool Instance::rebuild_retained_transforms(
    std::span<TransformPose> poses, RotationWords root_rotation, bool checked_integer_rotation
) noexcept {
    if (!model_ || poses.size() != pieces_.size())
        return false;
    // A retained recipe is admitted only after ordinary geometry exists.
    // Check every capacity before swapping inputs, so this write cannot allocate.
    for (const auto& piece : pieces_)
        if (piece.object_index >= model_->objects.size() ||
            piece.transformed_vertices.capacity() <
                model_->objects[piece.object_index].vertices.size())
            return false;
    const bool dirty = transforms_dirty_;
    for (size_t i = 0; i < poses.size(); ++i) {
        std::swap(pieces_[i].translation, poses[i].translation);
        std::swap(pieces_[i].rotation, poses[i].rotation);
    }
    rebuild_transforms(root_rotation, checked_integer_rotation);
    for (size_t i = 0; i < poses.size(); ++i) {
        std::swap(pieces_[i].translation, poses[i].translation);
        std::swap(pieces_[i].rotation, poses[i].rotation);
        if (!same_vector(pieces_[i].translation, pieces_[i].built_translation) ||
            !same_words(pieces_[i].rotation, pieces_[i].built_rotation))
            transforms_dirty_ = true;
    }
    transforms_dirty_ |= dirty;
    return true;
}

size_t Instance::transform_storage_bytes() const noexcept {
    constexpr size_t maximum = std::numeric_limits<size_t>::max();
    if (pieces_.capacity() > maximum / sizeof(PieceState))
        return maximum;
    size_t bytes = pieces_.capacity() * sizeof(PieceState);
    const auto append = [&](size_t vertices) {
        if (vertices > (maximum - bytes) / sizeof(oa::formats::objects3d::FixedVector3))
            return false;
        bytes += vertices * sizeof(oa::formats::objects3d::FixedVector3);
        return true;
    };
    for (const auto& piece : pieces_)
        if (!append(piece.transformed_vertices.capacity()))
            return maximum;
    return append(spare_piece_.transformed_vertices.capacity()) ? bytes : maximum;
}

void Instance::take_pose(const Instance& from) {
    bool same_pieces = model_ == from.model_ && root_piece_ == from.root_piece_ &&
                       pieces_.size() == from.pieces_.size();
    for (std::size_t index = 0; same_pieces && index < pieces_.size(); ++index) {
        const auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        same_pieces = mine.object_index == theirs.object_index && mine.parent == theirs.parent &&
                      mine.first_child == theirs.first_child &&
                      mine.next_sibling == theirs.next_sibling;
    }
    if (!same_pieces) {
        const uint64_t previous_revision = materialization_revision_;
        // The copy does not make this instance the other: it keeps its own
        // pose revision, which moves on.
        PoseRevision pose_revision = std::move(pose_revision_);
        *this = from;
        materialization_revision_ = previous_revision + 1;
        if (materialization_revision_ == 0)
            ++materialization_revision_;
        pose_revision_ = std::move(pose_revision);
        pose_revision_.note_change();
        transforms_dirty_ = true;
        return;
    }
    for (std::size_t index = 0; index < pieces_.size(); ++index) {
        auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        mine.translation = theirs.translation;
        mine.rotation = theirs.rotation;
        mine.transform_marker = theirs.transform_marker;
        mine.flags = theirs.flags;
    }
    spare_piece_ = from.spare_piece_;
    owner_token_ = from.owner_token_;
    pose_revision_.note_change();
    transforms_dirty_ = true;
}

void Instance::take_drawn_pose(
    const Instance& from, const std::shared_ptr<const oa::formats::objects3d::Model>& drawn
) {
    bool same_pieces =
        model_ == drawn && root_piece_ == from.root_piece_ && pieces_.size() == from.pieces_.size();
    for (std::size_t index = 0; same_pieces && index < pieces_.size(); ++index) {
        const auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        same_pieces = mine.object_index == theirs.object_index && mine.parent == theirs.parent &&
                      mine.first_child == theirs.first_child &&
                      mine.next_sibling == theirs.next_sibling;
    }
    if (!same_pieces) {
        const uint64_t previous_revision = materialization_revision_;
        PoseRevision pose_revision = std::move(pose_revision_);
        *this = from;
        model_ = drawn;
        // The points copied are the other model's: none is kept.
        for (auto& piece : pieces_)
            piece.transformed_vertices.clear();
        spare_piece_.transformed_vertices.clear();
        transforms_built_ = false;
        materialization_revision_ = previous_revision + 1;
        if (materialization_revision_ == 0)
            ++materialization_revision_;
        pose_revision_ = std::move(pose_revision);
        pose_revision_.note_change();
        transforms_dirty_ = true;
        return;
    }
    for (std::size_t index = 0; index < pieces_.size(); ++index) {
        auto& mine = pieces_[index];
        const auto& theirs = from.pieces_[index];
        mine.translation = theirs.translation;
        mine.rotation = theirs.rotation;
        mine.transform_marker = theirs.transform_marker;
        mine.flags = theirs.flags;
    }
    spare_piece_ = from.spare_piece_;
    spare_piece_.transformed_vertices.clear();
    owner_token_ = from.owner_token_;
    pose_revision_.note_change();
    transforms_dirty_ = true;
}

} // namespace oa::sim::model_runtime
