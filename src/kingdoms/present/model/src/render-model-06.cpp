// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/kingdoms/core/game.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::present::model {
namespace {

constexpr uint16_t cached_piece = 2;
constexpr int turn_threshold = 8;
constexpr float radians_per_step = 0x1.921fb6p-14f;
constexpr int32_t maximum_divisor = 6;
constexpr uint8_t reduced_density = 1;
constexpr int32_t density_divisor = 4;
constexpr uint8_t delete_emitter = 1;

/// Requires each operation at its first use.
template <class T>
T required(T operation, const char* name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

/// Converts an array position to a live piece slot, independent of its geometry link.
oa_ref32 piece_slot(const ModelState& state, size_t index) {
    return state.reference +
           static_cast<oa_ref32>(sizeof(KingdomsModelObject) + index * sizeof(KingdomsModelPiece));
}

/// Resolves a link within the live model's slot range.
KingdomsModelPiece& resolve(ModelState& state, oa_ref32 slot) {
    const auto distance = slot - piece_slot(state, 0);
    if (distance % sizeof(KingdomsModelPiece) != 0)
        throw std::out_of_range("misaligned model piece link");
    return state.pieces.at(distance / sizeof(KingdomsModelPiece));
}

/// Returns a signed extent with the model's 32-bit wrap.
int32_t extent(int32_t high, int32_t low) {
    return static_cast<int32_t>(static_cast<uint32_t>(high) - static_cast<uint32_t>(low));
}

/// Determines the construction radius from half-spans, rounding the diagonal to nearest even.
int32_t build_radius(const KingdomsUnitDef& definition, bool structure) {
    const auto x = extent(definition.extent_max_x, definition.extent_min_x) / 2;
    const auto z = extent(definition.extent_max_z, definition.extent_min_z) / 2;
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
            std::min(maximum_divisor, extent(owner.maximum_detail, owner.detail) / 2);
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

std::unique_ptr<ModelState> render_alloc_model_object_state(
    oa_ref32 reference, oa_ref32 root, oa_ref32 palette, const PieceHooks& hooks
) {
    const auto count = required(hooks.count, "render_count_model_pieces")(hooks.context, root);
    auto state = std::make_unique<ModelState>();
    state->reference = reference;
    state->pieces.resize(count);
    auto& object = state->object;
    object.root_piece =
        required(hooks.point_list, "render_point_list")(hooks.context, *state, root, 0);
    object.transform_dirty = 1;
    object.refresh_layers = 1;
    object.build_emitter = 0;
    object.palette_slot = palette;
    return state;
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
        oa::sim::sprite_animation::Cursor cursor{};
        oa::sim::sprite_animation::initialize(
            cursor, required(owner.shadow, "alternate shadow"), 0
        );
        object.alternate_shadow.frame = cursor.frame_index;
        object.alternate_shadow.remaining = cursor.remaining_ticks;
        object.alternate_shadow.repeat = cursor.repeat_flag;
        object.alternate_shadow.sequence = definition.shadow;
    }
    const auto radius = build_radius(definition, structure);
    const auto amount = density(owner, radius);
    const auto height = extent(definition.extent_or_model, definition.extent_min_y);
    if (slot) {
        slot->links = {slot->head, slot->head};
        auto& emitter = slot->emitter;
        emitter.head = slot->head;
        emitter.count = 0;
        emitter.density = amount;
        emitter.unit = owner.reference;
        emitter.methods = slot->methods;
        emitter.radius = radius;
        emitter.height = height;
    }
    object.build_emitter = slot ? slot->reference : 0;
    if (!owner.names.empty())
        required(hooks.order, "script piece order")(hooks.context, state->pieces, owner.names);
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
            required(hooks.drop_emitter, "drop_emitter")(hooks.context, emitter, delete_emitter);
    };
    drop(object.build_emitter);
    drop(object.wake_emitter);
    drop(object.smoke_emitter);
    drop(object.spray_emitter);
    drop(object.damage_flame_emitter);

    const auto release = [&](KingdomsModelLayer layer, size_t position) {
        const auto slot = state->reference +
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

void render_build_object_rotation(
    ModelState& state, const KingdomsUnit& unit, const PieceHooks& hooks
) {
    auto& object = state.object;
    render_store_object_angles(object, resolve(state, object.root_piece), unit);
    if (!object.transform_dirty)
        return;
    render_restore_piece_points(state, object.root_piece, false, hooks);
    ModelBasis identity{}, rotated{};
    required(hooks.identity, "render_write_identity_matrix")(hooks.context, identity);
    required(hooks.affine, "render_affine_effect_matrix")(
        hooks.context,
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
        const auto& model = required(hooks.node, "model node")(hooks.context, node);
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
    do {
        auto& piece = resolve(state, root);
        const bool restore = !piece.transform_stamp || force;
        if (restore) {
            const auto& node = required(hooks.node, "model node")(hooks.context, piece.model);
            if (node.vertex_count > 0) {
                const auto* source =
                    required(hooks.vertices, "model vertices")(hooks.context, node.vertices);
                const oa_ref32 slot = piece.vertices;
                std::memcpy(
                    state.points.at(slot).get(),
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
    auto& piece = resolve(state, root);
    const auto& node = required(hooks.node, "model node")(hooks.context, piece.model);
    ModelBasis composed{};
    required(hooks.affine, "render_affine_effect_matrix")(
        hooks.context,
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
            auto* points = state.points.at(slot).get();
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
    do {
        auto& piece = resolve(state, root);
        ++piece.transform_stamp;
        if (piece.child)
            render_stamp_piece(state, piece.child);
        root = piece.sibling;
    } while (root);
}

std::span<const std::string_view> pieces_not_implemented() noexcept {
    static constexpr std::string_view names[] = {"render_count_model_pieces"};
    return names;
}

} // namespace oa::kingdoms::present::model
