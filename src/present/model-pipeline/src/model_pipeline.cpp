// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model_pipeline.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace oa::present::model_pipeline {

drawing::DepthVertex
project_screen(int32_t x, int32_t height, int32_t neg_z, bool shadow) noexcept {
    const int32_t rise = shadow ? height >> 2 : height >> 1;
    return {shadow ? x + rise : x, neg_z - rise, height};
}

drawing::DepthVertex project_fixed(
    int32_t x, int32_t y, int32_t z, int32_t detail, bool shadow, bool double_size
) noexcept {
    const int32_t scale = double_size ? 2 : 1;
    const int32_t height = y >> 16;
    const int32_t screen_x = (x >> 16) * scale;
    const int32_t neg_z = (static_cast<int32_t>(0u - static_cast<uint32_t>(z)) >> 16) * scale;
    // A shadow leans by the unscaled height, so it projects at that height;
    // the body's rise follows the scaled height, and its depth is reset to
    // the unscaled height the caller measures in.
    auto projected = shadow ? project_screen(screen_x, height, neg_z, true)
                            : project_screen(screen_x, height * scale, neg_z, false);
    projected.depth = height;
    if (detail > 1) {
        projected.x /= detail;
        projected.y /= detail;
    }
    return projected;
}

base::geometry::Vec3f face_normal(
    int32_t ax,
    int32_t ay,
    int32_t az,
    int32_t bx,
    int32_t by,
    int32_t bz,
    int32_t cx,
    int32_t cy,
    int32_t cz
) noexcept {
    const auto a = base::geometry::vec3f_int_delta(bx, by, bz, ax, ay, az);
    const auto b = base::geometry::vec3f_int_delta(bx, by, bz, cx, cy, cz);
    const auto v = base::geometry::vec3f_cross(a, b);
    const double length = std::sqrt(
        static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y +
        static_cast<double>(v.z) * v.z
    );
    return {
        static_cast<float>(v.x / length),
        static_cast<float>(v.y / length),
        static_cast<float>(v.z / length)
    };
}

int32_t
shade_row(const ModelPolicy& policy, float normal_x, float normal_y, float normal_z) noexcept {
    if (policy.shading == ModelShading::face_ambient) {
        const auto& light = policy.light;
        const double dot = double(normal_z) * double(light[2]) +
                           double(normal_x) * double(light[0]) +
                           double(normal_y) * double(light[1]);
        const auto diffuse =
            static_cast<int32_t>((dot > 0 ? 0 : -dot) * double(policy.light_scale));
        return static_cast<int32_t>(
            static_cast<uint32_t>(policy.ambient) + static_cast<uint32_t>(diffuse)
        );
    }
    const auto& light = policy.light;
    const double dot =
        (static_cast<double>(light[2]) * normal_z + static_cast<double>(light[1]) * normal_y) +
        static_cast<double>(light[0]) * normal_x;
    const uint32_t truncated =
        static_cast<uint32_t>(base::game_math::truncate_low32(dot * double(policy.light_scale)));
    return static_cast<int32_t>(truncated & uint32_t{0x1f});
}

Frame frame_of(const Bounds& bounds, int32_t margin) noexcept {
    return {
        (bounds.max_x - (bounds.min_x - margin)) + margin,
        (bounds.max_y - (bounds.min_y - margin)) + margin,
        -(bounds.min_x - margin),
        -(bounds.min_y - margin)
    };
}

std::string fold_texture_name(std::string_view name) {
    std::string folded(name);
    for (char& c : folded)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return folded;
}

bool is_team_sequence(
    const GameRenderProfile& profile,
    std::string_view archive,
    std::string_view sequence,
    std::size_t frames
) {
    return profile.team_sequence != nullptr &&
           profile.team_sequence(profile.context, archive, sequence, frames);
}

TextureIndex build_texture_index(
    std::span<const TextureArchiveInput> archives, const GameRenderProfile& profile
) {
    TextureIndex index;
    for (const TextureArchiveInput& input : archives) {
        if (input.archive == nullptr)
            continue;
        for (const formats::gaf::Sequence& sequence : input.archive->sequences) {
            TextureSequenceRef entry;
            entry.sequence = &sequence;
            entry.team =
                is_team_sequence(profile, input.name, sequence.name, sequence.frames.size());
            entry.link = index.sequences.size() + 1;
            const auto [placed, inserted] = index.first_by_name.emplace(
                fold_texture_name(sequence.name), index.sequences.size()
            );
            (void)placed;
            entry.first = inserted;
            index.sequences.push_back(entry);
        }
    }
    return index;
}

const TextureSequenceRef* find_texture_sequence(const TextureIndex& index, std::string_view name) {
    const auto found = index.first_by_name.find(fold_texture_name(name));
    if (found == index.first_by_name.end())
        return nullptr;
    return &index.sequences[found->second];
}

TextureBinding classify_texture_binding(std::size_t frames, bool team) noexcept {
    if (frames == 0)
        return TextureBinding::empty;
    if (frames == 1)
        return TextureBinding::single;
    return team ? TextureBinding::team : TextureBinding::animated;
}

bool two_plane_size(
    int32_t width, int32_t height, int32_t max_side, uint64_t max_pixels, std::size_t& pixels
) noexcept {
    if (width < 0 || height < 0 || width > max_side || height > max_side)
        return false;
    const auto count = static_cast<uint64_t>(static_cast<uint32_t>(width)) *
                       static_cast<uint64_t>(static_cast<uint32_t>(height));
    if (count > max_pixels)
        return false;
    pixels = static_cast<std::size_t>(count);
    return true;
}

ModelCover cover_model(
    const scene::MeshModel& model,
    std::span<const scene::MeshPiece> pieces,
    bool shadow,
    int32_t max_side
) {
    ModelCover cover;
    if (model.model == nullptr)
        return cover;
    // Every face's corners on the screen, one face after another.
    std::vector<drawing::DepthVertex> corners;
    std::vector<int32_t> counts;
    int32_t left = std::numeric_limits<int32_t>::max();
    int32_t top = left;
    int32_t right = std::numeric_limits<int32_t>::min();
    int32_t bottom = right;
    for (const scene::MeshPiece& piece : pieces) {
        if ((piece.flags & scene::piece_visible) == 0 ||
            piece.object >= model.model->objects.size())
            continue;
        for (const auto& face : model.model->objects[piece.object].primitives) {
            const auto& indices = face.vertex_indices;
            if (indices.size() < 3 ||
                std::any_of(indices.begin(), indices.end(), [&](uint16_t index) {
                    return index >= piece.points.size();
                }))
                continue;
            for (const uint16_t index : indices) {
                const auto& point = piece.points[index];
                const auto at = project_fixed(point.x, point.y, point.z, 1, shadow, false);
                left = std::min(left, at.x);
                right = std::max(right, at.x);
                top = std::min(top, at.y);
                bottom = std::max(bottom, at.y);
                corners.push_back(at);
            }
            counts.push_back(static_cast<int32_t>(indices.size()));
        }
    }
    if (counts.empty() || right <= left || bottom <= top)
        return cover;
    const int64_t width = int64_t{right} - left;
    const int64_t height = int64_t{bottom} - top;
    if (width > max_side || height > max_side)
        return cover;
    cover.width = static_cast<int32_t>(width);
    cover.height = static_cast<int32_t>(height);
    cover.origin_x = -left;
    cover.origin_y = -top;
    cover.pixels.assign(static_cast<std::size_t>(width * height), 0);
    std::vector<drawing::PolygonSpanRow> rows;
    const drawing::DepthVertex* face = corners.data();
    for (const int32_t count : counts) {
        std::vector<drawing::DepthVertex> outline(face, face + count);
        face += count;
        for (auto& corner : outline) {
            corner.x -= left;
            corner.y -= top;
        }
        const auto& first = outline.front();
        const auto bounds =
            drawing::polygon_bounds(outline.data(), count, {first.x, first.x, first.y, first.y});
        if (bounds.max_y == bounds.min_y)
            continue;
        rows.assign(static_cast<std::size_t>(bounds.max_y - bounds.min_y), {});
        drawing::scan_polygon(
            rows, outline.data(), count, bounds, bounds.min_y, bounds.max_y, [](int32_t extent) {
                return drawing::divide_steps(extent);
            }
        );
        for (int32_t y = bounds.min_y; y < bounds.max_y; ++y) {
            // A face turned away runs its sides the other way round.
            const auto& row = rows[static_cast<std::size_t>(y - bounds.min_y)];
            const int32_t low = std::clamp(std::min(row.left, row.right), 0, cover.width);
            const int32_t high = std::clamp(std::max(row.left, row.right), 0, cover.width);
            std::fill_n(
                cover.pixels.begin() + static_cast<std::ptrdiff_t>(y) * cover.width + low,
                high - low,
                uint8_t{1}
            );
        }
    }
    return cover;
}

} // namespace oa::present::model_pipeline
