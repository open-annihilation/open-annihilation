// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model_pipeline.hpp"

#include "oa/base/game_math.hpp"

#include <algorithm>
#include <cmath>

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
    if (truncated == 0)
        return policy.zero_row;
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

} // namespace oa::present::model_pipeline
