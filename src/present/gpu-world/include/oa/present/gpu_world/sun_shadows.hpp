// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Shadows from a map's sun. Each caster's box is projected onto the ground
// once, along the sun, and receivers read that cell. A byte of 0 is in
// shadow and 255 is lit. The ground on the card multiplies by the mask for
// the frame. Model and sprite brightness is darkened here. The kept ground
// and the ground sent ahead are left as the frame built them.
//
// The height grid's cell and the caster list are the caller's. Total
// Annihilation and Kingdoms both call lay_sun_shadows. A crop wider than
// the grid grows the cell until it fits, and samples each shadow cell's
// height from the centre of that cell on the source grid.

#include "oa/core/types.h"
#include "oa/present/materials/lighting.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

namespace oa::present::gpu_world {

/// Maximum number of casters projected in one frame.
inline constexpr int32_t sun_shadow_caster_limit = 256;

/// Cells on one side of the height grid. A wider crop grows its cell until
/// the mask fits, or the frame is left lit when the cell cannot grow.
inline constexpr int32_t sun_shadow_grid_limit = 128;

/// One caster's volume, half-open on every edge: x0 <= x < x1, and the same
/// for y and z. A sample inside its own volume is not shadowed by it.
struct SunCaster {
    int32_t x0{};
    int32_t y0{};
    int32_t z0{};
    int32_t x1{};
    int32_t y1{};
    int32_t z1{};

    /// Compares all six edges of two volumes.
    /// @param other the box to compare
    /// @return true when both boxes cover the same volume
    bool operator==(const SunCaster& other) const = default;
};

/// The ground the rays start from. `heights` is row-major, one byte a cell,
/// and a missing byte is height 0. A sample is the cell's centre, one above
/// that height.
struct SunShadowGrid {
    int32_t origin_x{};
    int32_t origin_z{};
    int32_t cell{};
    int32_t columns{};
    int32_t rows{};
    std::span<const uint8_t> heights{};
};

/// One projection. `casters` past the limit are ignored.
struct SunShadowRequest {
    materials::MapLight light{};
    std::span<const SunCaster> casters{};
    SunShadowGrid grid{};
};

/// The crop, the source height grid, and the casters for one frame.
///
/// `cell` is the source grid's cell, in world pixels. The mask starts at
/// that size and doubles until the crop fits in sun_shadow_grid_limit.
/// `heights` is row-major from `height_origin_x` and `height_origin_z`.
/// A sample outside that grid is height 0.
struct SunShadowField {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    int32_t cell{};
    int32_t height_origin_x{};
    int32_t height_origin_z{};
    int32_t height_columns{};
    int32_t height_rows{};
    std::span<const uint8_t> heights{};
    std::span<const SunCaster> casters{};
};

/// Buildings cast with units. Scenery includes both models and sprites.
enum class SunCasterKind { unit, feature };

/// Keeps one bounded selection across all the draw lists of a frame.
/// Units take priority over features, then nearer ground centres win,
/// with the earlier draw winning a tie.
class SunCasterSelection {
  public:

    /// Sets the centre of the visible ground before the grid rounds its edges.
    /// @param field the frame's crop in world pixels
    explicit SunCasterSelection(const SunShadowField& field) noexcept;

    /// Considers another volume, even after the list fills.
    /// @param box the caster's world bounds
    /// @param kind the caster's priority group
    void consider(const SunCaster& box, SunCasterKind kind) noexcept;

    /// Writes the chosen boxes and empties the selection.
    /// @param[out] casters all boxes in draw order if they fit, otherwise the best in priority order
    void finish(std::vector<SunCaster>& casters);

  private:

    struct Candidate {
        std::tuple<SunCasterKind, double, std::size_t> priority{};
        SunCaster box{};
    };

    double centre_x_{};
    double centre_z_{};
    std::size_t seen_{};
    std::array<Candidate, sun_shadow_caster_limit> kept_{};
};

/// What one lay stored. `grid.heights` addresses `heights`. `draw` is false
/// when the frame published nothing.
struct SunShadowLaid {
    bool draw{false};
    SunShadowGrid grid{};
    std::vector<uint8_t> heights{};
    std::vector<uint8_t> mask{};
    std::vector<SunCaster> casters{};
};

/// The mask byte at one world point, 0 in shadow and 255 in light.
///
/// The sun off, or a sun that is not above the ground, is 255. The ray is
/// the half-open slab of the sun through the point. A caster that already
/// contains the start is skipped when `skip_containing` is set, so a unit
/// does not shadow itself.
///
/// @param light the map's sun
/// @param casters the volumes, at most sun_shadow_caster_limit of them
/// @param x the sample's world x
/// @param y its world height
/// @param z its world z
/// @param skip_containing skip casters that contain the start
/// @return 0 in shadow, 255 in light
[[nodiscard]] uint8_t sun_shadow_of_point(
    const materials::MapLight& light,
    std::span<const SunCaster> casters,
    int32_t x,
    int32_t y,
    int32_t z,
    bool skip_containing
) noexcept;

/// Writes one mask byte a cell, row-major, into `mask`.
///
/// A cell past the grid limit, a cell edge below 1, or a short `mask`
/// writes nothing and returns false. The sun off, a sun that is not above
/// the ground, or no caster fills 255 and returns true. A grid past the
/// limit fills 255 when `mask` holds the cells, and returns false.
///
/// @param request the sun, the casters and the ground
/// @param mask at least columns times rows bytes
/// @return false when the grid cannot be walked
[[nodiscard]] bool
cast_sun_shadows(const SunShadowRequest& request, std::span<uint8_t> mask) noexcept;

/// The mask byte under a world point. Outside the grid, or a short mask, is 255.
///
/// @param grid the ground the mask was built for
/// @param mask the bytes cast_sun_shadows wrote
/// @param x world x
/// @param z world z
/// @return the cell's byte, or 255 outside it
[[nodiscard]] uint8_t
sun_shadow_at(const SunShadowGrid& grid, std::span<const uint8_t> mask, float x, float z) noexcept;

/// Brightness after one mask byte. Off, or a lit byte, returns `brightness`.
///
/// A shadowed byte keeps the share (128 + mask / 2) / 255, so 0 keeps
/// 128/255 of the brightness and 255 keeps all of it.
///
/// @param brightness the brightness before the shadow, usually in [0, 1]
/// @param mask 0 in shadow, 255 in light
/// @param enabled false leaves `brightness` as it is
/// @return the brightness to upload
[[nodiscard]] float brightness_in_sun_shadow(float brightness, uint8_t mask, bool enabled) noexcept;

/// The mask for a receiver. A sample inside a caster asks the other casters
/// only, so it does not shadow itself. Anything else reads the cell.
[[nodiscard]] uint8_t sun_shadow_receiver(
    const materials::MapLight& light,
    std::span<const SunCaster> casters,
    const SunShadowGrid& grid,
    std::span<const uint8_t> mask,
    int32_t x,
    int32_t y,
    int32_t z
) noexcept;

/// World pixels in one 16.16 coordinate.
inline constexpr int32_t sun_shadow_fixed_pixel = 65536;

/// Header texels on the mask picture: origin x, origin z, cell, flags.
inline constexpr int32_t sun_shadow_card_header = 4;

/// Fragment samplers the scene binds: nearest atlas, linear atlas, sun mask.
inline constexpr int sun_shadow_bound_samplers = 3;

/// Byte index of the flag in the mask picture. Its low byte is 1 while drawing.
inline constexpr int sun_shadow_flag_index = 12;

/// Map-feature terrain sizes. The ground pass darkens these. The processor does not.
inline constexpr float sun_shadow_feature_nearest = -6.0f;
inline constexpr float sun_shadow_feature_filtered = -7.0f;

/// The mask picture for this frame, row 0 a header and the cells below it.
struct SunShadowCardImage {
    std::span<const uint8_t> texels{};
    uint32_t width{};
    uint32_t height{};
    bool draw{false};
};

/// Drops the mask. The next frame allocates nothing until shadows are drawn.
void release_sun_shadow_card() noexcept;

/// Stores the mask as an RGBA picture the card can sample.
void publish_sun_shadow_card(const SunShadowGrid& grid, std::span<const uint8_t> mask) noexcept;

/// The picture publish stored, or an empty one after release.
[[nodiscard]] SunShadowCardImage sun_shadow_card() noexcept;

/// Bytes of the picture while it is drawing, otherwise 0.
[[nodiscard]] std::size_t sun_shadow_card_bytes() noexcept;

/// Four white bytes. The card binds these when the frame is not drawing shadows.
[[nodiscard]] inline const uint8_t* sun_shadow_white_texels() noexcept {
    static const uint8_t white[4] = {255, 255, 255, 255};
    return white;
}

/// Bytes of an RGBA picture.
[[nodiscard]] inline uint32_t sun_shadow_texel_bytes(uint32_t width, uint32_t height) noexcept {
    return width * height * static_cast<uint32_t>(sun_shadow_card_header);
}

/// True when `size` does not hold the flag byte.
[[nodiscard]] inline bool sun_shadow_card_short(std::size_t size) noexcept {
    return size <= static_cast<std::size_t>(sun_shadow_flag_index);
}

/// Samplers a scene stage declares. A vertex stage has none. Resolve keeps one.
[[nodiscard]] inline uint32_t sun_shadow_scene_samplers(bool vertex, bool resolve) noexcept {
    if (vertex)
        return 0;
    if (resolve)
        return 1;
    return static_cast<uint32_t>(sun_shadow_bound_samplers);
}

/// A pack is read for a picture with programmable materials, or any card picture,
/// so Legacy 3D can take the map's sun without taking its face pictures.
[[nodiscard]] inline bool sun_shadow_reads_pack(bool programmable, bool card) noexcept {
    if (programmable)
        return true;
    if (card)
        return true;
    return false;
}

/// Records whether the next picture bind keeps face pictures.
///
/// Legacy passes false, so the sun is still read and the faces are not.
/// The bind reads this once.
///
/// @param keep true when the picture keeps its face pictures
void sun_shadow_note_faces(bool keep) noexcept;

/// The half-open box of a posed model. `positions` is local x, y, z.
/// World is the origin plus that point. A short list casts nothing.
[[nodiscard]] inline bool sun_shadow_model_box(
    float origin_x,
    float origin_y,
    float origin_z,
    std::span<const float> positions,
    std::size_t first,
    std::size_t count,
    SunCaster& box
) noexcept {
    if (count < 1)
        return false;
    const std::size_t begin = first * 3;
    const std::size_t need = count * 3;
    if (positions.size() < begin + need)
        return false;
    float min_x = positions[begin];
    float min_y = positions[begin + 1];
    float min_z = positions[begin + 2];
    float max_x = min_x;
    float max_y = min_y;
    float max_z = min_z;
    for (std::size_t point = 1; point < count; ++point) {
        const std::size_t at = begin + point * 3;
        min_x = std::min(min_x, positions[at]);
        min_y = std::min(min_y, positions[at + 1]);
        min_z = std::min(min_z, positions[at + 2]);
        max_x = std::max(max_x, positions[at]);
        max_y = std::max(max_y, positions[at + 1]);
        max_z = std::max(max_z, positions[at + 2]);
    }
    box.x0 = static_cast<int32_t>(std::floor(origin_x + min_x));
    box.y0 = static_cast<int32_t>(std::floor(origin_y + min_y));
    box.z0 = static_cast<int32_t>(std::floor(origin_z + min_z));
    box.x1 = static_cast<int32_t>(std::floor(origin_x + max_x)) + 1;
    box.y1 = static_cast<int32_t>(std::floor(origin_y + max_y)) + 1;
    box.z1 = static_cast<int32_t>(std::floor(origin_z + max_z)) + 1;
    return true;
}

/// The half-open box of a sprite. Width below 2 or height below 1 casts nothing.
/// The box is `width / 2` each side of the place and `height` above it.
[[nodiscard]] inline bool sun_shadow_sprite_box(
    int32_t x, int32_t y, int32_t z, int32_t width, int32_t height, SunCaster& box
) noexcept {
    if (width < 2)
        return false;
    if (height < 1)
        return false;
    const int32_t half = width / 2;
    box.x0 = x - half;
    box.y0 = y;
    box.z0 = z - half;
    box.x1 = x + half;
    box.y1 = y + height;
    box.z1 = z + half;
    return true;
}

/// Whether this built frame should be darkened.
///
/// A photo tile that keeps a scene already built, and a check that draws
/// the same scene again, are left alone: they were darkened when built.
///
/// @param built the frame has a scene
/// @param tiling the frame is one tile of a photo
/// @param hold the photo keeps the scene across its tiles
/// @param scene_was_built a scene was already built before this frame
/// @param checked the frame draws a scene a check already drew
/// @return true when the frame was built now and should take the sun
inline bool sun_shadow_on_built_frame(
    bool built, bool tiling, bool hold, bool scene_was_built, bool checked
) noexcept {
    const bool reuse = (tiling && hold && scene_was_built) || checked;
    return built && !reuse;
}

/// Reads one packed 16.16 coordinate into a local and converts it.
///
/// @param coordinate the packed coordinate
/// @return whole world pixels, toward zero
inline int32_t sun_shadow_pixels(oa_fixed coordinate) noexcept {
    const oa_fixed value = coordinate;
    return static_cast<int32_t>(value / sun_shadow_fixed_pixel);
}

/// Projects `field` and publishes the mask, or releases it.
///
/// `enabled` false releases the mask. The sun off, a sun that is not above
/// the ground, an empty crop, or a cell that cannot grow inside the grid
/// does the same. Otherwise the cell doubles until the crop fits in
/// sun_shadow_grid_limit. Each shadow cell takes the source height under
/// its centre. A cell past 1 shifted 30 releases the mask.
///
/// @param field the crop, the source heights and the casters
/// @param enabled false leaves the frame unshadowed
/// @return the mask, with draw false when nothing was published
[[nodiscard]] SunShadowLaid lay_sun_shadows(const SunShadowField& field, bool enabled);

/// Drops the frame's cast quads once a mask is published.
///
/// Full 3D lists a type, a depth, corners and groups beside each cast.
/// Legacy 3D lists indices, runs and a shadow stream beside each cast.
/// Whichever of those the scene keeps are cleared with the casts, so the
/// lists still agree and the cast pass is not drawn.
template <typename Cards>
void drop_published_casts(Cards& cards) {
    cards.casts.clear();
    if constexpr (requires { cards.cast_types.clear(); })
        cards.cast_types.clear();
    if constexpr (requires { cards.cast_indices.clear(); })
        cards.cast_indices.clear();
    if constexpr (requires { cards.cast_runs.clear(); })
        cards.cast_runs.clear();
    if constexpr (requires { cards.cast_listed.clear(); })
        cards.cast_listed.clear();
    if constexpr (requires { cards.cast_groups.clear(); })
        cards.cast_groups.clear();
    if constexpr (requires { cards.cast_corners = std::size_t{}; })
        cards.cast_corners = 0;
    if constexpr (requires { cards.cast_depths = 0; })
        cards.cast_depths = 0;
    if constexpr (requires { cards.shadow_indices.indices.clear(); }) {
        auto& shadow = cards.shadow_indices;
        shadow.enabled = false;
        shadow.procedural = false;
        shadow.patterns.reset();
        shadow.indices.clear();
        shadow.runs.clear();
        shadow.casts.clear();
        shadow.logical_indices = 0;
        shadow.candidate_count = 0;
    }
}

/// Projects `field` and darkens a built Total Annihilation scene.
///
/// Ground vertices are not darkened: the card multiplies them by the mask.
/// Feature vertices, terrain size -6 and -7, are not darkened here either:
/// the ground pass darkens them once. While the mask is published,
/// drop_published_casts clears the cast quads, so a unit does not also draw
/// its original shadow quad. `enabled` false leaves the scene byte for byte.
///
/// @param scene the frame just built
/// @param field that frame's crop, heights and casters
/// @param enabled true when this frame draws shadows
/// @return the mask lay_sun_shadows published
template <typename Scene>
SunShadowLaid lay_sun_shadows(Scene& scene, const SunShadowField& field, bool enabled) {
    SunShadowLaid laid = lay_sun_shadows(field, enabled);
    if (!laid.draw)
        return laid;
    const oa::present::materials::MapLight light = oa::present::materials::draw_light();
    const auto darken = [&](float brightness, float x, float y, float z) {
        const int32_t sample_x = static_cast<int32_t>(std::lround(x));
        const int32_t sample_y = static_cast<int32_t>(std::lround(y));
        const int32_t sample_z = static_cast<int32_t>(std::lround(z));
        const uint8_t covered = sun_shadow_receiver(
            light, laid.casters, laid.grid, laid.mask, sample_x, sample_y, sample_z
        );
        return brightness_in_sun_shadow(brightness, covered, true);
    };
    const std::size_t ground_count = std::min(scene.terrain_vertex_count, scene.vertices.size());
    for (std::size_t index = ground_count; index < scene.vertices.size(); ++index) {
        auto& vertex = scene.vertices[index];
        if (vertex.terrain_size == sun_shadow_feature_nearest)
            continue;
        if (vertex.terrain_size == sun_shadow_feature_filtered)
            continue;
        vertex.brightness = darken(vertex.brightness, vertex.x, vertex.height, vertex.z);
    }
    for (auto& vertex : scene.translucent_vertices) {
        if (vertex.terrain_size == sun_shadow_feature_nearest)
            continue;
        if (vertex.terrain_size == sun_shadow_feature_filtered)
            continue;
        vertex.brightness = darken(vertex.brightness, vertex.x, vertex.height, vertex.z);
    }
    for (auto& instance : scene.cards.instances) {
        SunCaster box{};
        const bool posed = sun_shadow_model_box(
            instance.origin[0],
            instance.origin[1],
            instance.origin[2],
            scene.cards.positions,
            instance.positions,
            instance.position_count,
            box
        );
        const float sample_x =
            posed ? (static_cast<float>(box.x0) + static_cast<float>(box.x1)) / 2.0f
                  : instance.origin[0];
        const float sample_y =
            posed ? (static_cast<float>(box.y0) + static_cast<float>(box.y1)) / 2.0f
                  : instance.origin[1];
        const float sample_z =
            posed ? (static_cast<float>(box.z0) + static_cast<float>(box.z1)) / 2.0f
                  : instance.origin[2];
        instance.brightness = darken(instance.brightness, sample_x, sample_y, sample_z);
    }
    drop_published_casts(scene.cards);
    return laid;
}

} // namespace oa::present::gpu_world
