// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/model.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/game_math/extended.hpp"
#include "oa/formats/objects3d/piece_tree.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::present::model {
using oa::base::game_math::wrap_sub;

namespace {
namespace packed = oa::kingdoms::sim::features::picture;

constexpr uint16_t cached_piece = 2;
constexpr int turn_threshold = 8;
constexpr float radians_per_step = 0x1.921fb6p-14f;
constexpr int32_t maximum_divisor = 6;
constexpr uint8_t reduced_density = 1;
constexpr int32_t density_divisor = 4;
constexpr uint8_t delete_emitter = 1;

using core::require_hook;

/// Converts an array position to a live piece slot, independent of its geometry link.
oa_ref32 piece_slot(const ModelState& state, size_t index) {
    return state.reference +
           static_cast<oa_ref32>(sizeof(KingdomsModelObject) + index * sizeof(KingdomsModelPiece));
}

/// Determines the construction radius from half-spans, rounding the diagonal to nearest even.
int32_t build_radius(const KingdomsUnitDef& definition, bool structure) {
    const auto x = wrap_sub(definition.extent_max_x, definition.extent_min_x) / 2;
    const auto z = wrap_sub(definition.extent_max_z, definition.extent_min_z) / 2;
    if (structure)
        return std::min(x, z);
    return static_cast<int32_t>(std::llrint(std::sqrt(double(x) * x + double(z) * z)));
}

/// Reduces detail only when more than one level remains.
int32_t density(const UnitModel& owner, int32_t radius) {
    auto amount = radius >> 16;
    if (owner.definition.bmcode == reduced_density)
        amount /= density_divisor;
    if (owner.adjust_detail &&
        static_cast<int32_t>(static_cast<uint32_t>(owner.detail) + 1u) < owner.maximum_detail) {
        const auto divisor =
            std::min(maximum_divisor, wrap_sub(owner.maximum_detail, owner.detail) / 2);
        amount = std::max(1, amount / divisor);
    }
    return amount;
}

/// Measures the shortest turn across the unsigned angle boundary.
int turn(int16_t old, uint16_t current) {
    return std::abs(static_cast<int16_t>(old - current));
}

/// Treats the stored angle as an unsigned fraction of a turn.
float radians(int16_t angle) {
    return static_cast<uint16_t>(angle) * radians_per_step;
}

/// Adds offsets before conversion to single precision.
float displacement(int32_t base, int32_t offset) {
    return static_cast<float>(
        static_cast<int32_t>(static_cast<uint32_t>(base) + static_cast<uint32_t>(offset))
    );
}

/// Applies one turn in the plane of two basis columns. The angle functions
/// round to single precision before the two products are accumulated.
void turn_columns(ModelBasis& basis, size_t a, size_t b, float radians) noexcept {
    if (radians == 0)
        return;
    const auto values = base::game_math::sine_cosine(radians);
    const double cosine = static_cast<float>(base::game_math::to_double(values.cosine));
    const double sine = static_cast<float>(base::game_math::to_double(values.sine));
    for (size_t i = 0; i < 3; ++i) {
        const double left = basis[a + i];
        const double right = basis[b + i];
        basis[a + i] = static_cast<float>(left * cosine + right * sine);
        basis[b + i] = static_cast<float>(right * cosine - left * sine);
    }
}

/// Uses the caller's basis operation when it needs to observe individual turns.
void compose(
    const PieceHooks& hooks,
    ModelBasis& basis,
    float pitch,
    float heading,
    float bank,
    float x,
    float y,
    float z,
    const ModelBasis& parent
) {
    if (hooks.affine)
        hooks.affine(hooks.context, basis, pitch, heading, bank, x, y, z, parent);
    else
        render_affine_effect_matrix(basis, pitch, heading, bank, x, y, z, parent);
}

/// Accumulates Z, Y, X and origin in double precision. X and Y pass through single
/// precision before rounding to nearest even. Z rounds directly.
KingdomsPoint transformed(KingdomsPoint point, const ModelBasis& basis) {
    const auto coordinate = [&](size_t axis) {
        return double(point.z) * basis[6 + axis] + double(point.y) * basis[3 + axis] +
               double(point.x) * basis[axis] + basis[9 + axis];
    };
    return {
        static_cast<int32_t>(std::llrint(static_cast<float>(coordinate(0)))),
        static_cast<int32_t>(std::llrint(static_cast<float>(coordinate(1)))),
        static_cast<int32_t>(std::llrint(coordinate(2)))
    };
}
} // namespace

/// Resolves a link within the live model's slot range.
KingdomsModelPiece& ModelState::piece(oa_ref32 slot) {
    const auto distance = slot - piece_slot(*this, 0);
    if (distance % sizeof(KingdomsModelPiece) != 0)
        throw std::out_of_range("misaligned model piece link");
    return pieces.at(distance / sizeof(KingdomsModelPiece));
}

uint32_t render_count_model_pieces(oa_ref32 root, const PieceHooks& hooks) {
    namespace objects = formats::objects3d;
    return objects::count_piece_tree(
        root, 0, [&](oa_ref32 link) -> std::optional<objects::PieceLinks> {
            const auto& node =
                require_hook(hooks.node, "model node", not_implemented)(hooks.context, link);
            return objects::PieceLinks{node.child, node.sibling};
        }
    );
}

oa_ref32
render_point_list(ModelState& state, oa_ref32 root, oa_ref32 parent, const PieceHooks& hooks) {
    constexpr uint16_t polygon = 1;
    constexpr uint16_t initial_flags = 0x0c;
    constexpr int32_t minimum_corners = 3;
    const auto index = static_cast<size_t>(state.object.piece_count);
    auto& piece = state.pieces.at(index);
    const auto slot = piece_slot(state, index);
    piece.flags |= cached_piece;
    piece.model = root;
    piece.transform_stamp = 0;
    const auto& node = require_hook(hooks.node, "model node", not_implemented)(hooks.context, root);
    const auto count = static_cast<size_t>(node.vertex_count);
    const auto points = static_cast<oa_ref32>(index + 1);
    auto& storage = state.points[points];
    storage = std::make_unique<KingdomsPoint[]>(count);
    piece.vertices = points;
    if (count) {
        const auto* source = require_hook(hooks.vertices, "model vertices", not_implemented)(
            hooks.context, node.vertices
        );
        std::copy_n(source, count, storage.get());
    }
    if (node.vertex_count >= minimum_corners)
        piece.flags |= polygon;
    else
        piece.flags &= static_cast<uint16_t>(~polygon);
    piece.flags |= initial_flags;
    ++state.object.piece_count;
    piece.child = node.child ? render_point_list(state, node.child, slot, hooks) : 0;
    piece.sibling = node.sibling ? render_point_list(state, node.sibling, parent, hooks) : 0;
    piece.parent = parent;
    return slot;
}

std::unique_ptr<ModelState> render_alloc_model_object_state(
    oa_ref32 reference, oa_ref32 root, oa_ref32 palette, const PieceHooks& hooks
) {
    const auto count =
        hooks.count ? hooks.count(hooks.context, root) : render_count_model_pieces(root, hooks);
    auto state = std::make_unique<ModelState>();
    state->reference = reference;
    state->pieces.resize(count);
    auto& object = state->object;
    object.root_piece = hooks.point_list ? hooks.point_list(hooks.context, *state, root, 0)
                                         : render_point_list(*state, root, 0, hooks);
    object.transform_dirty = 1;
    object.refresh_layers = 1;
    object.build_emitter = 0;
    object.palette_slot = palette;
    return state;
}

void start_picture_cursor(
    KingdomsFeatureCursor& play, const formats::gaf::Sequence* sequence, oa_ref32 link
) noexcept {
    packed::bind(play, sequence, link);
}

void bind_build_emitter(
    KingdomsModelObject& object,
    BuildSlot* slot,
    oa_ref32 unit,
    int32_t radius,
    int32_t height,
    int32_t amount
) {
    if (slot) {
        slot->links = {slot->head, slot->head, {}};
        auto& emitter = slot->emitter;
        emitter.head = slot->head;
        emitter.live = 0;
        emitter.capacity = static_cast<uint32_t>(amount);
        emitter.owner = unit;
        emitter.methods = slot->methods;
        emitter.radius = radius;
        emitter.span = height;
    }
    object.build_emitter = slot ? slot->reference : 0;
}

std::unique_ptr<ModelState> render_build_unit_object_state(
    oa_ref32 reference,
    oa_ref32 root,
    const UnitModel& owner,
    BuildSlot* slot,
    const PieceHooks& hooks
) {
    const auto& definition = owner.definition;
    const oa_ref32 palette =
        definition.side + static_cast<oa_ref32>(offsetof(KingdomsSide, palette));
    auto state = render_alloc_model_object_state(reference, root, palette, hooks);
    auto& object = state->object;
    object.unit = owner.reference;
    const bool structure = (owner.unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
    if (!structure && !(definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) && definition.shadow) {
        start_picture_cursor(
            object.alternate_shadow,
            require_hook(owner.shadow, "alternate shadow", not_implemented),
            definition.shadow
        );
    }
    const auto radius = build_radius(definition, structure);
    const auto amount = density(owner, radius);
    const auto height = wrap_sub(definition.extent_or_model, definition.extent_min_y);
    bind_build_emitter(object, slot, owner.reference, radius, height, amount);
    if (!owner.names.empty()) {
        if (hooks.order) {
            hooks.order(hooks.context, state->pieces, owner.names);
        } else {
            formats::objects3d::order_script_pieces(
                std::span{state->pieces},
                owner.names,
                [&](const KingdomsModelPiece& piece) -> std::string_view {
                    const auto& node = require_hook(hooks.node, "model node", not_implemented)(
                        hooks.context, piece.model
                    );
                    return require_hook(hooks.name, "model name", not_implemented)(
                        hooks.context, node.name
                    );
                }
            );
        }
    }
    object.root_piece = render_link_piece_tree(*state, root, 0, hooks);
    return state;
}

void render_free_model_object_state(
    std::unique_ptr<ModelState>& state,
    sim::core::cache::ObjectCache* cache,
    const core::PictureHooks& pictures,
    const PieceHooks& hooks
) {
    auto& object = state->object;
    const auto drop = [&](oa_ref32 emitter) {
        if (emitter)
            require_hook(hooks.drop_emitter, "drop_emitter", not_implemented)(
                hooks.context, emitter, delete_emitter
            );
    };
    drop(object.build_emitter);
    drop(object.wake_emitter);
    drop(object.smoke_emitter);
    drop(object.spray_emitter);
    drop(object.damage_flame_emitter);

    const auto release = [&](KingdomsModelLayer layer, size_t position) {
        const auto slot = (state->cache_owner ? state->cache_owner : state->reference) +
                          static_cast<oa_ref32>(position + offsetof(KingdomsModelLayer, picture));
        core::render_release_surface(layer, cache, slot, pictures);
        return layer;
    };
    object.first_surface =
        release(object.first_surface, offsetof(KingdomsModelObject, first_surface));
    object.second_surface =
        release(object.second_surface, offsetof(KingdomsModelObject, second_surface));
    object.shadow = release(object.shadow, offsetof(KingdomsModelObject, shadow));
    object.build_shimmer =
        release(object.build_shimmer, offsetof(KingdomsModelObject, build_shimmer));
    for (int32_t i = 0; i < object.piece_count; ++i) {
        const oa_ref32 points = state->pieces.at(static_cast<size_t>(i)).vertices;
        state->points.erase(points);
    }
    state.reset();
}

void render_affine_effect_matrix(
    ModelBasis& basis,
    float pitch,
    float heading,
    float bank,
    float x,
    float y,
    float z,
    const ModelBasis& parent
) noexcept {
    basis = parent;
    constexpr size_t width = 3;
    constexpr size_t origin = 9;
    const float distances[]{x, y, z};
    for (size_t axis = 0; axis < width; ++axis) {
        const double distance = distances[axis];
        if (distance == 0)
            continue;
        for (size_t i = 0; i < width; ++i) {
            auto& coordinate = basis[origin + i];
            coordinate = static_cast<float>(distance * basis[axis * width + i] + coordinate);
        }
    }
    turn_columns(basis, 6, 0, heading);
    turn_columns(basis, 3, 6, pitch);
    turn_columns(basis, 0, 3, bank);
}

static void
render_restore_piece_points(ModelView state, oa_ref32 root, bool force, const PieceHooks& hooks);
static void render_transform_piece(
    ModelView state, oa_ref32 root, const ModelBasis& parent, const PieceHooks& hooks
);
static void render_stamp_piece(ModelView state, oa_ref32 root);

void render_build_object_rotation(
    ModelState& state, const KingdomsUnit& unit, const PieceHooks& hooks
) {
    render_build_object_rotation(ModelView{state}, unit, hooks);
}

void render_build_object_rotation(
    ModelView state, const KingdomsUnit& unit, const PieceHooks& hooks
) {
    auto& object = state.object;
    render_store_object_angles(object, state.piece(object.root_piece), unit);
    if (!object.transform_dirty)
        return;
    render_restore_piece_points(state, object.root_piece, false, hooks);
    ModelBasis identity{}, rotated{};
    if (hooks.identity)
        hooks.identity(hooks.context, identity);
    else
        core::render_write_identity_matrix(identity);
    compose(
        hooks,
        rotated,
        radians(object.pitch),
        -radians(object.heading),
        radians(object.bank),
        0,
        0,
        0,
        identity
    );
    render_transform_piece(state, object.root_piece, rotated, hooks);
    render_stamp_piece(state, object.root_piece);
    object.transform_dirty = 0;
}

oa_ref32
render_link_piece_tree(ModelState& state, oa_ref32 node, oa_ref32 parent, const PieceHooks& hooks) {
    for (auto i = state.object.piece_count; i > 0;) {
        const auto index = static_cast<size_t>(--i);
        auto& piece = state.pieces.at(index);
        if (piece.model != node)
            continue;
        const auto& model =
            require_hook(hooks.node, "model node", not_implemented)(hooks.context, node);
        const auto slot = piece_slot(state, index);
        piece.sibling =
            model.sibling ? render_link_piece_tree(state, model.sibling, parent, hooks) : 0;
        piece.child = model.child ? render_link_piece_tree(state, model.child, slot, hooks) : 0;
        piece.parent = parent;
        return slot;
    }
    return 0;
}

void render_restore_piece_points(
    ModelState& state, oa_ref32 root, bool force, const PieceHooks& hooks
) {
    render_restore_piece_points(ModelView{state}, root, force, hooks);
}

static void
render_restore_piece_points(ModelView state, oa_ref32 root, bool force, const PieceHooks& hooks) {
    do {
        auto& piece = state.piece(root);
        const bool restore = !piece.transform_stamp || force;
        if (restore) {
            const auto& node =
                require_hook(hooks.node, "model node", not_implemented)(hooks.context, piece.model);
            if (node.vertex_count > 0) {
                const auto* source =
                    require_hook(hooks.vertices, "model vertices", not_implemented)(
                        hooks.context, node.vertices
                    );
                const oa_ref32 slot = piece.vertices;
                std::memcpy(
                    state.vertices(slot, static_cast<size_t>(node.vertex_count)),
                    source,
                    static_cast<size_t>(node.vertex_count) * sizeof(KingdomsPoint)
                );
            }
            piece.centre = {};
            piece.transform_stamp = 0;
            if (piece.flags & cached_piece)
                state.object.draw_count = 0;
        }
        if (piece.child)
            render_restore_piece_points(state, piece.child, restore, hooks);
        root = piece.sibling;
    } while (root);
}

void render_store_object_angles(
    KingdomsModelObject& object, KingdomsModelPiece& root, const KingdomsUnit& unit
) noexcept {
    if (turn(object.pitch, unit.pitch) >= turn_threshold ||
        turn(object.heading, unit.heading) >= turn_threshold ||
        turn(object.bank, unit.bank) >= turn_threshold) {
        object.bank = static_cast<int16_t>(unit.bank);
        object.heading = static_cast<int16_t>(unit.heading);
        object.transform_dirty = 1;
        object.pitch = static_cast<int16_t>(unit.pitch);
        root.transform_stamp = 0;
        if (root.flags & cached_piece)
            object.draw_count = 0;
    }
}

void render_transform_piece(
    ModelState& state, oa_ref32 root, const ModelBasis& parent, const PieceHooks& hooks
) {
    render_transform_piece(ModelView{state}, root, parent, hooks);
}

static void render_transform_piece(
    ModelView state, oa_ref32 root, const ModelBasis& parent, const PieceHooks& hooks
) {
    auto& piece = state.piece(root);
    const auto& node =
        require_hook(hooks.node, "model node", not_implemented)(hooks.context, piece.model);
    ModelBasis composed{};
    compose(
        hooks,
        composed,
        radians(piece.pitch),
        -radians(piece.heading),
        radians(piece.bank),
        displacement(node.offset.x, piece.offset.x),
        displacement(node.offset.y, piece.offset.y),
        displacement(node.offset.z, piece.offset.z),
        parent
    );
    if (!piece.transform_stamp) {
        piece.centre = transformed(piece.centre, composed);
        if (node.vertex_count > 0) {
            const oa_ref32 slot = piece.vertices;
            auto* points = state.vertices(slot, static_cast<size_t>(node.vertex_count));
            for (auto i = node.vertex_count; i > 0;) {
                auto& point = points[--i];
                point = transformed(point, composed);
            }
        }
    }
    if (piece.sibling)
        render_transform_piece(state, piece.sibling, parent, hooks);
    if (piece.child)
        render_transform_piece(state, piece.child, composed, hooks);
}

void render_stamp_piece(ModelState& state, oa_ref32 root) {
    render_stamp_piece(ModelView{state}, root);
}

static void render_stamp_piece(ModelView state, oa_ref32 root) {
    do {
        auto& piece = state.piece(root);
        ++piece.transform_stamp;
        if (piece.child)
            render_stamp_piece(state, piece.child);
        root = piece.sibling;
    } while (root);
}

namespace {

/// Composes a held piece with everything it hangs from.
ModelBasis
held_basis(const HeldPose& pose, ModelState& state, size_t index, const PieceHooks& hooks) {
    const auto& piece = state.pieces.at(index);
    ModelBasis parent{};
    if (piece.parent) {
        const auto above = static_cast<size_t>(&state.piece(piece.parent) - state.pieces.data());
        parent = held_basis(pose, state, above, hooks);
    } else {
        ModelBasis identity{};
        if (hooks.identity)
            hooks.identity(hooks.context, identity);
        else
            core::render_write_identity_matrix(identity);
        compose(
            hooks,
            parent,
            radians(pose.pitch),
            -radians(pose.heading),
            radians(pose.bank),
            0,
            0,
            0,
            identity
        );
    }
    const auto& node =
        require_hook(hooks.node, "model node", not_implemented)(hooks.context, piece.model);
    const auto& held = pose.pieces.at(index);
    ModelBasis composed{};
    compose(
        hooks,
        composed,
        radians(held.pitch),
        -radians(held.heading),
        radians(held.bank),
        displacement(node.offset.x, held.offset.x),
        displacement(node.offset.y, held.offset.y),
        displacement(node.offset.z, held.offset.z),
        parent
    );
    return composed;
}

} // namespace

void hold_pose(HeldPose& pose, const ModelState& state, const KingdomsUnit& unit) {
    if (turn(pose.pitch, unit.pitch) >= turn_threshold ||
        turn(pose.heading, unit.heading) >= turn_threshold ||
        turn(pose.bank, unit.bank) >= turn_threshold) {
        pose.pitch = static_cast<int16_t>(unit.pitch);
        pose.heading = static_cast<int16_t>(unit.heading);
        pose.bank = static_cast<int16_t>(unit.bank);
    }
    pose.asked = 0;
    pose.pieces.resize(state.pieces.size());
    for (size_t i = 0; i < state.pieces.size(); ++i) {
        const auto& piece = state.pieces[i];
        pose.pieces[i] = {piece.offset, piece.pitch, piece.heading, piece.bank};
    }
}

const KingdomsPoint*
held_points(HeldPose& pose, ModelState& state, oa_ref32 vertices, const PieceHooks& hooks) {
    if (vertices && pose.asked == vertices)
        return pose.points.data();
    const auto piece = std::ranges::find(state.pieces, vertices, &KingdomsModelPiece::vertices);
    if (piece == state.pieces.end())
        not_implemented("held piece points");
    const auto& node =
        require_hook(hooks.node, "model node", not_implemented)(hooks.context, piece->model);
    const auto* source = require_hook(hooks.vertices, "model vertices", not_implemented)(
        hooks.context, node.vertices
    );
    if (pose.pieces.empty())
        return source;
    const auto basis =
        held_basis(pose, state, static_cast<size_t>(piece - state.pieces.begin()), hooks);
    pose.points.resize(static_cast<size_t>(std::max(node.vertex_count, 0)));
    for (size_t i = 0; i < pose.points.size(); ++i)
        pose.points[i] = transformed(source[i], basis);
    pose.asked = vertices;
    return pose.points.data();
}

KingdomsPoint
held_centre(const HeldPose& pose, ModelState& state, size_t index, const PieceHooks& hooks) {
    return transformed({}, held_basis(pose, state, index, hooks));
}

std::span<const std::string_view> pieces_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::model
