// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The model pipeline every game shares: projection of a posed vertex, the
// shade row of a lit face, the order of a piece's faces, the bounds of the
// projected vertices and the two planes of a model image. A game says how
// its models differ through oa::present::ModelPolicy; what both games do
// alike, such as the shadow's lean or the depth bases, stays a constant of
// the drawing code that uses it.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/objects3d/model_order.hpp"
#include "oa/present/drawing/polygon.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace oa::present::model_pipeline {

/// Projects one posed vertex, in whole units, to the screen.
/// The height lifts the point by half of itself, or by a quarter for a
/// shadow, whose point also leans by that quarter.
///
/// @param x screen x before the picture's origin is added
/// @param height the vertex's height; also its depth
/// @param neg_z the vertex's z turned against the screen's y, as the caller holds it
/// @param shadow draws the ground silhouette instead of the body
/// @return the projected point, without the picture's origin
[[nodiscard]] drawing::DepthVertex
project_screen(int32_t x, int32_t height, int32_t neg_z, bool shadow) noexcept;

/// Projects one posed vertex held in signed 16.16 units.
///
/// @param x x in 16.16
/// @param y height in 16.16
/// @param z z in 16.16
/// @param detail divisor of the detail level; values of one or less divide by one
/// @param shadow draws the ground silhouette instead of the body
/// @param double_size draws at twice the size, depth still in whole units
/// @return the projected point, without the picture's origin
[[nodiscard]] drawing::DepthVertex project_fixed(
    int32_t x, int32_t y, int32_t z, int32_t detail, bool shadow, bool double_size
) noexcept;

/// Takes the shade row of a normal under a game's model policy.
/// A corner-wrapped row truncates the scaled dot product and wraps it to
/// the 32 rows, and one of 0 takes ModelPolicy::zero_row; a face-ambient row
/// adds the ambient row to the part of the scaled dot product that faces away
/// from the light.
///
/// @param policy the game's light, scale, shading rule and its rows
/// @param normal_x normal's x
/// @param normal_y normal's height
/// @param normal_z normal's z
/// @return the shade row
[[nodiscard]] int32_t
shade_row(const ModelPolicy& policy, float normal_x, float normal_y, float normal_z) noexcept;

/// Orders a piece's faces: a valid selection first, then by mean height.
/// The heights travel with their faces, so the caller's exchange swaps the
/// two faces of a slot and this function keeps each height with its face.
///
/// @param[in,out] heights mean height of the face now in each slot
/// @param selection selection index, or a value outside the faces for none
/// @param exchange swaps the faces in two slots
/// @return whether the selection now occupies slot zero
template <class Exchange>
bool sort_piece_faces(std::span<int32_t> heights, int32_t selection, Exchange exchange) {
    return formats::objects3d::order_piece_faces(
        static_cast<uint32_t>(heights.size()),
        selection,
        [&](uint32_t slot) { return heights[slot]; },
        [&](uint32_t a, uint32_t b) {
            exchange(a, b);
            const int32_t kept = heights[a];
            heights[a] = heights[b];
            heights[b] = kept;
        }
    );
}

/// The unit normal of a face from its first three corners, in whole units.
/// The deltas run from the second corner. Corners at one point give no
/// direction; each game's walk keeps the straight-up normal for a face
/// that names one corner twice, before it calls this.
///
/// @param ax first corner's x
/// @param ay first corner's height
/// @param az first corner's z
/// @param bx second corner's x
/// @param by second corner's height
/// @param bz second corner's z
/// @param cx third corner's x
/// @param cy third corner's height
/// @param cz third corner's z
/// @return the unit normal
[[nodiscard]] base::geometry::Vec3f face_normal(
    int32_t ax,
    int32_t ay,
    int32_t az,
    int32_t bx,
    int32_t by,
    int32_t bz,
    int32_t cx,
    int32_t cy,
    int32_t cz
) noexcept;

/// The extremes of a model's projected vertices. By default the origin is
/// among them; a caller that starts empty keeps only the points it extends
/// by, and `empty` then says whether any point was seen.
struct Bounds {
    int32_t min_x{}, max_x{}, min_y{}, max_y{};

    Bounds() = default;

    /// @param start_empty true starts with no point covered
    explicit Bounds(bool start_empty) noexcept
        : min_x(start_empty ? std::numeric_limits<int32_t>::max() : 0),
          max_x(start_empty ? std::numeric_limits<int32_t>::min() : 0),
          min_y(start_empty ? std::numeric_limits<int32_t>::max() : 0),
          max_y(start_empty ? std::numeric_limits<int32_t>::min() : 0) {}

    /// Whether no point has been covered (only possible from an empty start).
    [[nodiscard]] bool empty() const noexcept { return min_x > max_x || min_y > max_y; }

    /// Grows the bounds to cover one projected point.
    void extend(int32_t x, int32_t y) noexcept {
        min_x = x < min_x ? x : min_x;
        max_x = max_x < x ? x : max_x;
        min_y = y < min_y ? y : min_y;
        max_y = max_y < y ? y : max_y;
    }
};

/// The size and hotspot of a model image measured from its bounds.
struct Frame {
    int32_t width{}, height{}, origin_x{}, origin_y{};
};

/// Measures an image's frame from its bounds and the margin around them.
///
/// @param bounds extremes of the projected vertices
/// @param margin pixels added at every side
/// @return the image's size and hotspot
[[nodiscard]] Frame frame_of(const Bounds& bounds, int32_t margin) noexcept;

/// Returns a texture or model name folded to lower case: ASCII letters
/// only, every other byte kept.
///
/// @param name the name as loaded
/// @return the folded name
[[nodiscard]] std::string fold_texture_name(std::string_view name);

/// Tells whether one texture sequence is a team's under a game's profile.
///
/// @param profile the game's rules; a profile with no `team_sequence` has none
/// @param archive the archive the sequence was loaded from, as the game names it
/// @param sequence the sequence's name, as loaded
/// @param frames the sequence's frame count
/// @return true for a team sequence
[[nodiscard]] bool is_team_sequence(
    const GameRenderProfile& profile,
    std::string_view archive,
    std::string_view sequence,
    std::size_t frames
);

/// One loaded texture archive handed to build_texture_index, in the order
/// its game loads them.
struct TextureArchiveInput {
    std::string_view name{};                ///< as the game names the archive; may be empty
    const formats::gaf::Archive* archive{}; ///< null contributes nothing
};

/// One sequence of the texture index, in load order across its archives.
struct TextureSequenceRef {
    const formats::gaf::Sequence* sequence{};
    bool team{};  ///< a team sequence under the profile that built the index
    bool first{}; ///< the first sequence of its folded name, in load order
    /// One-based place among every sequence of the index, in load order.
    std::size_t link{};
};

/// Every game's texture archives as one index: the sequences in load order
/// and, by folded name, the first of them.
struct TextureIndex {
    std::vector<TextureSequenceRef> sequences;
    std::unordered_map<std::string, std::size_t> first_by_name;
};

/// Builds the one texture index over a game's loaded archives.
///
/// @param archives the archives in load order; a folded name is kept by the
///     first archive that has it, and a sequence's link counts every
///     sequence before it in that order
/// @param profile the game's rules, for each sequence's team flag
/// @return the index; its references borrow the archives
[[nodiscard]] TextureIndex build_texture_index(
    std::span<const TextureArchiveInput> archives, const GameRenderProfile& profile
);

/// Finds the first sequence of a texture name, ignoring ASCII case.
///
/// @param index the texture index
/// @param name the texture name a model names
/// @return the sequence, or null where no archive has the name
[[nodiscard]] const TextureSequenceRef*
find_texture_sequence(const TextureIndex& index, std::string_view name);

/// How a model face binds to its texture sequence.
enum class TextureBinding : uint8_t {
    empty,    ///< no frames: no picture
    single,   ///< one frame, shown as it is
    animated, ///< stepped through its frames
    team,     ///< stepped frames, but the frame is the team colour's
};

/// Classifies a texture binding from its frame count and team flag.
///
/// @param frames the sequence's frame count
/// @param team whether the sequence is a team sequence
/// @return the binding
[[nodiscard]] TextureBinding classify_texture_binding(std::size_t frames, bool team) noexcept;

/// Steps registered animation cursors, last registered first.
///
/// @param count how many cursors are registered
/// @param advance steps the cursor at the given registration place
template <class Advance>
void step_cursors_last_first(std::size_t count, Advance advance) {
    for (std::size_t place = count; place-- > 0;)
        advance(place);
}

/// Whether a two-plane picture of this size can be allocated, and how
/// many pixels one of its planes holds.
///
/// @param width columns per row
/// @param height rows per plane
/// @param max_side largest width or height the picture's fields hold
/// @param max_pixels largest pixel count of one plane
/// @param[out] pixels pixels of one plane; untouched when the size is refused
/// @return whether the size can be allocated
[[nodiscard]] bool two_plane_size(
    int32_t width, int32_t height, int32_t max_side, uint64_t max_pixels, std::size_t& pixels
) noexcept;

/// The pixels a posed model's faces fall on.
struct ModelCover {
    /// A byte for each pixel from the top-left corner, a row after another:
    /// 1 where a face falls and 0 elsewhere. Empty where no face falls.
    std::vector<uint8_t> pixels{};
    int32_t width{};
    int32_t height{};
    int32_t origin_x{}; ///< the pixel the model's position lies on
    int32_t origin_y{};
};

/// Finds what a posed model covers on the screen, as its body or as the
/// shadow it leans on the ground (project_fixed). Every face of a visible
/// piece counts, whichever way it faces, and a face of fewer than three
/// corners counts for nothing.
///
/// @param model the model, whose objects hold the faces
/// @param pieces its posed pieces; one without scene::piece_visible is left out
/// @param shadow finds the shadow instead of the body
/// @param max_side the widest and the tallest cover made; a larger one comes back empty
/// @return the cover
[[nodiscard]] ModelCover cover_model(
    const scene::MeshModel& model,
    std::span<const scene::MeshPiece> pieces,
    bool shadow,
    int32_t max_side = 2048
);

} // namespace oa::present::model_pipeline
