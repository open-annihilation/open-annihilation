// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/card_model.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>

namespace oa::present::gpu_world {
namespace {

uint32_t wrapped(int64_t value) noexcept {
    return static_cast<uint32_t>(static_cast<uint64_t>(value));
}

/// Writes an instance's records from its current pose, or from the pose its
/// transforms were last built from.
void write_records(
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    bool built,
    uint32_t first,
    std::vector<uint32_t>& records
) {
    const auto pieces = instance.pieces();
    const auto& model = instance.model_handle();
    for (uint32_t index = 0; index < pieces.size(); ++index) {
        const auto& piece = pieces[index];
        auto top = index;
        while (pieces[top].parent != sim::model_runtime::kNoPiece)
            top = pieces[top].parent;
        auto turn = built ? piece.built_rotation : piece.rotation;
        const auto& translation = built ? piece.built_translation : piece.translation;
        if (piece.parent == sim::model_runtime::kNoPiece) {
            turn.xy = static_cast<int16_t>(turn.xy + root_rotation.xy);
            turn.xz = static_cast<int16_t>(turn.xz + root_rotation.xz);
            turn.yz = static_cast<int16_t>(turn.yz + root_rotation.yz);
        }
        const auto& offset = model->objects[piece.object_index].offset_from_parent;
        const auto low_half = [](int16_t word) {
            return static_cast<uint32_t>(static_cast<uint16_t>(word));
        };
        records.push_back(
            piece.parent == sim::model_runtime::kNoPiece ? card_no_piece : first + piece.parent
        );
        records.push_back(low_half(turn.xy) | (low_half(turn.yz) << 16));
        records.push_back(
            low_half(turn.xz) | (top == instance.root_piece() ? 0U : card_piece_unplaced)
        );
        records.push_back(wrapped(int64_t{translation.x} - offset.x));
        records.push_back(wrapped(int64_t{translation.y} + offset.y));
        records.push_back(wrapped(int64_t{translation.z} - offset.z));
        records.push_back(0);
        records.push_back(0);
    }
}

constexpr int32_t fixed_one = 0x10000;
constexpr int32_t fixed_ceiling = 0xffff;

/// One corner of a face as the edge walk reads it.
struct Corner {
    int32_t x{};
    int32_t y{};
    /// Texel coordinate, whole texels. The walk keeps it in 16.16.
    int32_t u{};
    int32_t v{};
    FaceTexel colour{};
};

/// One scanline of a face.
struct Row {
    int32_t left{};
    int32_t right{};
    int64_t u_left{};
    int64_t v_left{};
    int64_t u_right{};
    int64_t v_right{};
};

/// Walks one edge from `from` down to `to` into successive rows of one side.
void scan_edge(
    std::vector<Row>& rows,
    std::size_t& cursor,
    bool right,
    const Corner& from,
    const Corner& to,
    int32_t last_row
) {
    if (to.y <= 0 || from.y >= to.y)
        return;
    const int32_t dy = to.y - from.y;
    const int64_t dx = (static_cast<int64_t>(to.x) - from.x) * fixed_one / dy;
    int64_t x = static_cast<int64_t>(from.x) * fixed_one + fixed_ceiling;
    int64_t u = static_cast<int64_t>(from.u) * fixed_one;
    int64_t v = static_cast<int64_t>(from.v) * fixed_one;
    const int64_t du = (static_cast<int64_t>(to.u) - from.u) * fixed_one / dy;
    const int64_t dv = (static_cast<int64_t>(to.v) - from.v) * fixed_one / dy;
    int32_t y = from.y;
    if (y < 0) {
        const int32_t skipped = -y;
        x += static_cast<int64_t>(skipped) * dx;
        u += static_cast<int64_t>(skipped) * du;
        v += static_cast<int64_t>(skipped) * dv;
        y = 0;
    }
    const int32_t end = std::min(to.y, last_row);
    for (; y < end; ++y, ++cursor) {
        if (cursor >= rows.size())
            return;
        Row& row = rows[cursor];
        if (right) {
            row.right = static_cast<int32_t>(x >> 16);
            row.u_right = u;
            row.v_right = v;
        } else {
            row.left = static_cast<int32_t>(x >> 16);
            row.u_left = u;
            row.v_left = v;
        }
        x += dx;
        u += du;
        v += dv;
    }
}

/// Writes one span. A truecolour texel of alpha 0 is left unwritten.
void sample_span(
    UnitFrame& frame,
    int32_t y,
    Row row,
    const FacePicture* picture,
    FaceTexel solid,
    const Palette& palette,
    float gamma
) {
    const int32_t span = row.right - row.left;
    if (span <= 0)
        return;
    const int64_t du = (row.u_right - row.u_left) / span;
    const int64_t dv = (row.v_right - row.v_left) / span;
    if (row.left < 0) {
        row.u_left -= static_cast<int64_t>(row.left) * du;
        row.v_left -= static_cast<int64_t>(row.left) * dv;
        row.left = 0;
    }
    if (row.right > frame.width - 1)
        row.right = frame.width - 1;
    const int32_t count = row.right - row.left;
    if (count <= 0)
        return;
    int64_t u = row.u_left;
    int64_t v = row.v_left;
    uint8_t* pixel =
        frame.pixels.data() + (static_cast<std::size_t>(y) * frame.width + row.left) * texel_bytes;
    for (int32_t i = 0; i < count; ++i) {
        FaceTexel texel = solid;
        if (picture != nullptr && picture->truecolour)
            texel = truecolour_texel(*picture, u >> 16, v >> 16);
        else if (picture != nullptr && picture->palette_frame != nullptr)
            texel = palette_sample(*picture->palette_frame, u, v, palette, gamma);
        if (texel.alpha != 0) {
            pixel[0] = texel.red;
            pixel[1] = texel.green;
            pixel[2] = texel.blue;
            pixel[3] = texel.alpha;
        }
        pixel += texel_bytes;
        u += du;
        v += dv;
    }
}

/// Rasterises one convex face. The last row and the last column stay unfilled.
void raster_face(
    UnitFrame& frame,
    const std::vector<Corner>& corners,
    const FacePicture* picture,
    const Palette& palette,
    float gamma
) {
    if (corners.size() < 3 || frame.width <= 1 || frame.height <= 1)
        return;
    const auto count = static_cast<int32_t>(corners.size());
    int32_t top = corners[0].y;
    int32_t bottom = corners[0].y;
    int32_t top_index = 0;
    int32_t bottom_index = 0;
    int32_t left_x = corners[0].x;
    int32_t right_x = corners[0].x;
    for (int32_t i = 1; i < count; ++i) {
        if (corners[static_cast<std::size_t>(i)].y < top) {
            top = corners[static_cast<std::size_t>(i)].y;
            top_index = i;
        }
        if (bottom < corners[static_cast<std::size_t>(i)].y) {
            bottom = corners[static_cast<std::size_t>(i)].y;
            bottom_index = i;
        }
        left_x = std::min(left_x, corners[static_cast<std::size_t>(i)].x);
        right_x = std::max(right_x, corners[static_cast<std::size_t>(i)].x);
    }
    const int32_t last_row = frame.height - 1;
    if (right_x < 0 || left_x > frame.width - 1 || bottom < 0 || top > last_row)
        return;
    top = std::max(top, 0);
    bottom = std::min(bottom, last_row);
    if (bottom == top)
        return;
    const std::size_t rows_needed =
        static_cast<std::size_t>(bottom - top) * corners.size() + corners.size();
    std::vector<Row> rows(rows_needed);
    std::size_t cursor = 0;
    int32_t i = top_index;
    do {
        const int32_t previous = i - 1 < 0 ? count - 1 : i - 1;
        scan_edge(
            rows,
            cursor,
            false,
            corners[static_cast<std::size_t>(i)],
            corners[static_cast<std::size_t>(previous)],
            last_row
        );
        i = previous;
    } while (i != bottom_index);
    cursor = 0;
    i = top_index;
    do {
        const int32_t next = i + 1 >= count ? 0 : i + 1;
        scan_edge(
            rows,
            cursor,
            true,
            corners[static_cast<std::size_t>(i)],
            corners[static_cast<std::size_t>(next)],
            last_row
        );
        i = next;
    } while (i != bottom_index);
    const FaceTexel solid = corners[0].colour;
    for (int32_t y = top, row = 0; y < bottom; ++y, ++row)
        sample_span(frame, y, rows[static_cast<std::size_t>(row)], picture, solid, palette, gamma);
}

/// Places one mesh corner into the frame.
Corner place_corner(
    const MeshVertex& vertex,
    const formats::objects3d::FixedVector3& point,
    int32_t origin_x,
    int32_t origin_y,
    const FacePicture* picture
) {
    const PixelPoint pixel = pixel_of_model_point(point, 0);
    Corner corner;
    corner.x = pixel.x + origin_x;
    corner.y = pixel.y + origin_y;
    corner.colour = {vertex.red, vertex.green, vertex.blue, vertex.alpha};
    if (picture != nullptr && picture->width > 0 && picture->height > 0) {
        corner.u = coordinate_to_texel(vertex.u, picture->width);
        corner.v = coordinate_to_texel(vertex.v, picture->height);
    }
    return corner;
}

} // namespace

void card_piece_records(
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    uint32_t first,
    std::vector<uint32_t>& records
) {
    write_records(instance, root_rotation, false, first, records);
}

bool card_built_piece_records(
    const sim::model_runtime::Instance& instance, uint32_t first, std::vector<uint32_t>& records
) {
    if (!instance.transforms_built())
        return false;
    write_records(instance, instance.built_root(), true, first, records);
    return true;
}

void card_type_vertices(
    const sim::model_runtime::Instance& instance, std::vector<uint32_t>& vertices
) {
    const auto pieces = instance.pieces();
    const auto& model = instance.model_handle();
    for (uint32_t index = 0; index < pieces.size(); ++index)
        for (const auto& vertex : model->objects[pieces[index].object_index].vertices) {
            vertices.push_back(index);
            vertices.push_back(0U - std::bit_cast<uint32_t>(vertex.x));
            vertices.push_back(std::bit_cast<uint32_t>(vertex.y));
            vertices.push_back(0U - std::bit_cast<uint32_t>(vertex.z));
        }
}

UnitFrame draw_unit_frame(
    const ModelMesh& mesh,
    const sim::model_runtime::Instance& instance,
    int32_t width,
    int32_t height,
    int32_t origin_x,
    int32_t origin_y,
    const Palette& palette,
    float gamma,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
) {
    UnitFrame frame;
    if (width <= 0 || height <= 0 || width > max_unit_frame_edge || height > max_unit_frame_edge)
        return frame;
    if (static_cast<int64_t>(width) * height > max_unit_frame_pixels)
        return frame;
    frame.width = width;
    frame.height = height;
    frame.origin_x = origin_x;
    frame.origin_y = origin_y;
    frame.pixels.assign(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * texel_bytes, 0
    );

    const auto visible = static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible);
    const auto pieces = instance.pieces();
    std::vector<Corner> corners;
    for (std::size_t n = pieces.size(); n != 0; --n) {
        const sim::model_runtime::PieceState& state = pieces[n - 1];
        if ((state.flags & visible) == 0)
            continue;
        if (state.object_index >= mesh.pieces.size())
            continue;
        const MeshPiece& piece = mesh.pieces[state.object_index];
        for (uint32_t p = piece.first_primitive; p < piece.first_primitive + piece.primitive_count;
             ++p) {
            const MeshPrimitive& run = mesh.primitives[p];
            if (run.corner_count < 3)
                continue;
            FacePicture face;
            const FacePicture* sampled = nullptr;
            if ((run.flags & primitive_flag_textured) != 0) {
                if (run.texture >= mesh.textures.size())
                    continue;
                face = face_picture(
                    mesh.textures[run.texture], team, animated_frame, replacements, lookup
                );
                if (!face.truecolour && face.palette_frame == nullptr)
                    continue;
                sampled = &face;
            }
            corners.clear();
            bool placed = true;
            for (uint32_t k = 0; k < run.corner_count; ++k) {
                const uint32_t vertex_index = run.first_vertex + k;
                if (vertex_index >= mesh.vertices.size() ||
                    vertex_index >= mesh.source_vertex.size()) {
                    placed = false;
                    break;
                }
                const uint16_t source = mesh.source_vertex[vertex_index];
                if (source >= state.transformed_vertices.size()) {
                    placed = false;
                    break;
                }
                corners.push_back(place_corner(
                    mesh.vertices[vertex_index],
                    state.transformed_vertices[source],
                    origin_x,
                    origin_y,
                    sampled
                ));
            }
            if (placed)
                raster_face(frame, corners, sampled, palette, gamma);
        }
    }
    return frame;
}

} // namespace oa::present::gpu_world
