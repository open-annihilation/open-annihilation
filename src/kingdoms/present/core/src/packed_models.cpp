// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Surface fills and packed model pieces.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/game_math.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/present/drawing/display.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace oa::kingdoms::present::core {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

int32_t render_fill_surface(
    const PictureAccess& access, PictureSurface& surface, uint32_t colour
) noexcept {
    return oa::present::drawing::clear_surface(access, surface, static_cast<uint8_t>(colour));
}

void render_blit_origin_shifted_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept {
    render_copy_rect_clipped(
        access, dst, src, wrap_sub(x, src.origin_x), wrap_sub(y, src.origin_y)
    );
}

namespace {

constexpr uint32_t alignment_mask = sizeof(uint32_t) - 1;
constexpr int32_t minimum_face_vertices = 3;

/// Resolves a live model reference.
const uint8_t* resolve(const PictureAccess& access, oa_ref32 ref) {
    if (!access.resolve)
        not_implemented("model reference");
    return access.resolve(access.context, ref);
}

/// Reads a packed record without assuming alignment.
template <typename Record>
Record read_record(const uint8_t* bytes) {
    Record result;
    std::memcpy(&result, bytes, sizeof result);
    return result;
}

/// A measuring pass advances the same cursor without a destination.
struct NodeWriter {
    const PictureAccess& access;
    std::span<uint8_t>* destination{};
    oa_ref32 next{};

    /// Reserves one block and leaves the alignment bytes untouched.
    oa_ref32 reserve(uint32_t bytes) {
        const auto start = next;
        next = (next + bytes + alignment_mask) & ~alignment_mask;
        if (destination) {
            const auto padded = next - start;
            if (padded > destination->size())
                throw std::length_error("packed model piece");
            *destination = destination->subspan(padded);
        }
        return start;
    }

    /// Keeps a destination reference even for an empty array.
    oa_ref32 array(oa_ref32 source, uint32_t bytes) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(bytes);
        if (target && bytes)
            std::memcpy(target, resolve(access, source), bytes);
        return start;
    }

    /// Includes the terminating byte of a present string.
    oa_ref32 text(oa_ref32 source) {
        if (!source)
            return 0;
        const auto* bytes = reinterpret_cast<const char*>(resolve(access, source));
        const auto size = static_cast<uint32_t>(std::strlen(bytes)) + 1u;
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(size);
        if (target)
            std::memcpy(target, bytes, size);
        return start;
    }

    /// Packs all face headers together, followed by each face's private arrays.
    oa_ref32 faces(const PackedNode& node) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start =
            reserve(static_cast<uint32_t>(node.face_count) * uint32_t{sizeof(PackedFace)});
        if (node.face_count > 0) {
            const auto* source = resolve(access, node.faces);
            for (int32_t i = 0; i < node.face_count; ++i) {
                auto face = read_record<PackedFace>(source);
                if (face.corner_data)
                    face.corner_data =
                        array(face.corner_data, face.corners * uint32_t{sizeof(uint32_t)});
                face.indices = array(face.indices, face.corners * uint32_t{sizeof(uint16_t)});
                face.texture = text(face.texture);
                if (target) {
                    std::memcpy(target, &face, sizeof face);
                    target += sizeof face;
                }
                source += sizeof face;
            }
        }
        return start;
    }

    /// Places a piece header before its payload and its linked pieces.
    oa_ref32 piece(PackedNode node) {
        auto* target = destination ? destination->data() : nullptr;
        const auto start = reserve(sizeof node);
        node.name = text(node.name);
        node.secondary_name = text(node.secondary_name);
        node.vertices = array(
            node.vertices, static_cast<uint32_t>(node.vertex_count) * uint32_t{sizeof(ModelPoint)}
        );
        node.faces = faces(node);
        if (node.sibling)
            node.sibling = piece(read_record<PackedNode>(resolve(access, node.sibling)));
        if (node.child)
            node.child = piece(read_record<PackedNode>(resolve(access, node.child)));
        if (target)
            std::memcpy(target, &node, sizeof node);
        return start;
    }
};

/// Shifts a point into the parent's coordinate space.
ModelPoint shifted(ModelPoint point, ModelPoint offset) {
    return {wrap_add(point.x, offset.x), wrap_add(point.y, offset.y), wrap_add(point.z, offset.z)};
}

} // namespace

oa_ref32 render_relocate_packed_node(
    std::span<uint8_t> destination,
    oa_ref32 base,
    const PackedNode& node,
    const PictureAccess& access
) {
    NodeWriter writer{access, &destination, base};
    writer.piece(node);
    return writer.next;
}

uint32_t render_packed_node_size(const PackedNode& node, const PictureAccess& access) {
    NodeWriter writer{access};
    writer.piece(node);
    return writer.next;
}

void render_node_bounds(
    const PackedNode& node,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
) {
    minimum = {};
    maximum = {};
    render_accumulate_bounds(node, {}, minimum, maximum, recurse, access);
}

void render_accumulate_bounds(
    const PackedNode& node,
    ModelPoint point,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
) {
    const auto origin = shifted(point, node.offset);
    if (node.vertex_count >= minimum_face_vertices) {
        const auto* vertex = resolve(access, node.vertices);
        for (int32_t i = 0; i < node.vertex_count; ++i) {
            const auto p = shifted(read_record<ModelPoint>(vertex), origin);
            maximum.x = std::max<int32_t>({maximum.x, p.x});
            minimum.x = std::min<int32_t>({minimum.x, p.x});
            maximum.y = std::max<int32_t>({maximum.y, p.y});
            minimum.y = std::min<int32_t>({minimum.y, p.y});
            maximum.z = std::max<int32_t>({maximum.z, p.z});
            minimum.z = std::min<int32_t>({minimum.z, p.z});
            vertex += sizeof(ModelPoint);
        }
    }
    if (recurse) {
        if (node.child)
            render_accumulate_bounds(
                read_record<PackedNode>(resolve(access, node.child)),
                origin,
                minimum,
                maximum,
                recurse,
                access
            );
        if (node.sibling)
            render_accumulate_bounds(
                read_record<PackedNode>(resolve(access, node.sibling)),
                point,
                minimum,
                maximum,
                recurse,
                access
            );
    }
}

} // namespace oa::kingdoms::present::core
