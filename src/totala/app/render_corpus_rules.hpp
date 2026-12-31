// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Comparison metrics, limits and manifest reader for the Total Annihilation
// default-view render corpus (--check-render-corpus).
//
// The limits a Full 3D frame is held to against the Software frame of the same
// moment, at zoom 1:
//   - terrain and opaque sprites equal, on the tile seams too;
//   - blended sprites, shadows and fog edges within 2 levels a channel;
//   - every pixel of a Software line covered within one pixel;
//   - at most 0.5% of the battlefield's pixels on meshes more than 2 levels
//     away, and none of those on a tile seam;
//   - luminance SSIM of the battlefield and of the whole frame at least 0.985.
// A graphics card's frame is allowed one level more wherever levels are
// allowed (kMaxCardChannelDiff); all else is the same for it.
// Today's frames are over the mesh and blend limits in places, and Full 3D draws
// slanted lines a pixel wider. Each scene's plain counts of those are therefore pinned in the manifest as ceilings
// (SceneCeilings): a count above its ceiling fails, whatever its cause.

#include "world_bands.hpp"
#include "world_draws.hpp"

#include "oa/present/world_renderer.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/ui/frontend_renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::render_corpus {

/// Most levels a channel of a blended, mesh or line pixel may differ by before
/// the pixel counts as over the limit. Opaque pixels may not differ at all.
inline constexpr int kMaxChannelDiff = 2;
/// The same for a frame a graphics card drew. SceneCeilings count the pixels
/// over kMaxChannelDiff on SDL's software renderer. A card rounds what it mixes
/// and shades differently, nearly always by one level, and that level alone
/// would take pixels past the limit.
inline constexpr int kMaxCardChannelDiff = kMaxChannelDiff + 1;
/// Most of the battlefield's pixels that may be mesh pixels over
/// kMaxChannelDiff (0.5%).
inline constexpr double kMaxMeshBattlefieldShare = 0.005;
/// Least luminance-plane SSIM between the Software and Full 3D frames.
inline constexpr double kMinLuminanceSsim = 0.985;
/// Pixel radius within which the Full 3D frame must cover a Software line, and
/// within which a mesh pixel over the limit is also looked for moved.
inline constexpr int kCoverRadius = 1;
/// Terrain tile edge in map pixels, used to locate tile seams.
inline constexpr int32_t kTerrainTileEdge = 32;

/// Pixel classification bitmask for battlefield comparisons. A pixel over the
/// limit on or beside a line counts as the line where a frame shows the line's
/// colour; any other counts as a mesh, else as a blend, else as opaque.
inline constexpr uint8_t kPixelOpaque = 0U;
inline constexpr uint8_t kPixelBlend = 1U << 0U; ///< blended sprite, shadow or fog edge
inline constexpr uint8_t kPixelLine = 1U << 1U;  ///< line or selection box line
inline constexpr uint8_t kPixelMesh = 1U << 2U;  ///< unit, 3D feature, projectile, debris, fragment

/// A rectangle in frame pixels.
struct FrameArea {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// What differs between the Software and Full 3D frames of one scene.
struct FrameComparison {
    /// Most levels a channel may differ by before a pixel counts as over:
    /// kMaxChannelDiff or, for a card's frame, kMaxCardChannelDiff.
    int max_channel_diff{kMaxChannelDiff};
    std::size_t battlefield_pixels{};
    std::size_t opaque_pixels{};
    std::size_t opaque_mismatches{}; ///< opaque pixels that differ at all
    int opaque_max_diff{};
    std::size_t seam_pixels{};     ///< opaque pixels on a tile seam
    std::size_t seam_mismatches{}; ///< of them, those that differ at all
    std::size_t blend_pixels{};
    std::size_t blend_over{}; ///< blended pixels over max_channel_diff
    /// Of blend_over, the pixels whose Software colour is not the palette's
    /// nearest to any colour within max_channel_diff of the Full 3D one either.
    std::size_t blend_unmatched{};
    int blend_max_diff{};
    /// Pixels over max_channel_diff where either frame shows a line.
    std::size_t line_over{};
    /// Of line_over, the Software line's pixels with no like colour within
    /// kCoverRadius in the Full 3D frame.
    std::size_t line_uncovered{};
    std::size_t mesh_pixels{};
    std::size_t mesh_over{};      ///< mesh pixels over max_channel_diff
    std::size_t mesh_seam_over{}; ///< of them, those on a tile seam
    /// Of mesh_over, the pixels with no like colour within kCoverRadius in the
    /// other frame. Reported only: no limit reads it.
    std::size_t mesh_over_outside_one_px{};
    int mesh_max_diff{};
    double battlefield_ssim{};
    double whole_frame_ssim{};

    /// Returns the share of the battlefield that mesh pixels over the limit take.
    ///
    /// @return mesh_over over battlefield_pixels
    [[nodiscard]] double mesh_share() const noexcept {
        return static_cast<double>(mesh_over) / static_cast<double>(battlefield_pixels);
    }
};

/// The most pixels of a scene that may be over a limit the scene does not meet
/// yet. They may only be lowered.
struct SceneCeilings {
    std::size_t mesh_over{};
    /// The scene is known to be over kMaxMeshBattlefieldShare. Any other scene
    /// is held to that share as well as to mesh_over.
    bool mesh_share_over{};
    std::size_t mesh_seam_over{};
    std::size_t blend_over{};
    std::size_t blend_unmatched{};
    std::size_t line_over{};
};

/// One pinned entry loaded from the render corpus digest table.
struct PinnedScene {
    std::string scene{};
    int32_t width{};
    int32_t height{};
    uint32_t tick{};
    std::string world_hash{};
    std::string software_sha256{};
    std::string full_software_sha256{};
    SceneCeilings ceilings{};
};

/// Returns the lowercase hexadecimal SHA-256 digest of a presented RGB frame.
///
/// @param frame the presented RGB24 surface
/// @return 64-character lowercase hexadecimal digest
[[nodiscard]] std::string frame_sha256_hex(const oa::ui::frontend_renderer::Surface& frame);

/// Computes mean luminance-plane SSIM between two equal-sized RGB24 frames
/// over `area`, using 8x8 windows at stride 4.
///
/// @param a the first RGB24 frame
/// @param b the second RGB24 frame, matching `a`'s dimensions
/// @param area the pixel rectangle to measure
/// @return SSIM in [-1, 1]; 1.0 for identical pixels
[[nodiscard]] double luminance_ssim(
    const oa::ui::frontend_renderer::Surface& a,
    const oa::ui::frontend_renderer::Surface& b,
    const FrameArea& area
);

/// Marks the pixels a frame's models and their shadows cover, from pictures of
/// the models drawn alone over one colour.
///
/// A body marks the pixels within two of it too and a shadow those beside it:
/// Software samples a model at a pixel's corner and the Full tier at its
/// centre, so the two outlines lie a little apart.
///
/// @param bodies the models without their shadows
/// @param with_shadows the same models with them, of the same size
/// @param key the colour of the pixels no model draws
/// @return kPixelMesh and kPixelBlend bits, one byte a pixel, row by row
[[nodiscard]] std::vector<uint8_t> mark_models(
    const oa::ui::frontend_renderer::Surface& bodies,
    const oa::ui::frontend_renderer::Surface& with_shadows,
    const std::array<uint8_t, 3>& key
);

/// Classifies every battlefield pixel at zoom 1 into opaque, blended, line and
/// mesh pixels.
///
/// A blended sprite, a shadow sprite, a sprite the Full tier filters and a
/// sprite that meets fog mark their rectangle and a pixel around it; a fog cell
/// partly in sight marks its tile; a lens marks its square; a line marks its
/// own pixels.
///
/// @param draws the battlefield draw list of the Full 3D frame
/// @param fog_grid the fog grid of the frame
/// @param field the battlefield rectangle on the frame
/// @param models the models' bits (mark_models), one byte a battlefield pixel
/// @return one bitmask byte a pixel of `field`, row by row
[[nodiscard]] std::vector<uint8_t> classify_battlefield_pixels(
    const WorldDrawList& draws,
    const oa::present::world_renderer::FogGrid& fog_grid,
    const FrameArea& field,
    std::span<const uint8_t> models
);

/// Compares a Full 3D default-view frame against its Software reference over
/// the battlefield and whole frame.
///
/// @param software the Software reference frame
/// @param full the Full 3D frame, matching `software`'s dimensions
/// @param field the battlefield rectangle on both frames
/// @param camera_x battlefield left edge in map pixels
/// @param camera_z battlefield top edge in map pixels
/// @param pixel_flags classification bytes from classify_battlefield_pixels
/// @param palette the match's palette, 4 bytes an entry, which blend_unmatched
///     is counted through
/// @param line_colours the RGB colours of the frame's lines, by which a pixel
///     on or beside a line is told from a unit or a tree that hides the line
/// @param max_channel_diff most levels a channel may differ by before a pixel
///     counts as over: kMaxChannelDiff or kMaxCardChannelDiff
/// @return per-category pixel counts, maximum differences and luminance SSIM
[[nodiscard]] FrameComparison compare_corpus_frames(
    const oa::ui::frontend_renderer::Surface& software,
    const oa::ui::frontend_renderer::Surface& full,
    const FrameArea& field,
    int32_t camera_x,
    int32_t camera_z,
    std::span<const uint8_t> pixel_flags,
    const oa::PaletteBytes& palette,
    std::span<const std::array<uint8_t, 3>> line_colours,
    int max_channel_diff
);

/// Holds a comparison to the limits and to its scene's ceilings.
///
/// @param comparison what differs between the scene's frames
/// @param ceilings the scene's pinned ceilings
/// @return one description for each limit or ceiling passed; empty on pass
[[nodiscard]] std::vector<std::string>
check_limits(const FrameComparison& comparison, const SceneCeilings& ceilings);

/// Writes a manifest row, as load_pinned_scenes reads it.
///
/// @param row the scene
/// @return the row without a newline
[[nodiscard]] std::string manifest_row(const PinnedScene& row);

/// Loads pinned scenes from a tab-separated manifest file.
///
/// Blank lines and lines starting with '#' are skipped. Each data row holds
/// twelve tab-separated fields: scene, width, height, tick, world_hash,
/// software_sha256, full_software_sha256, mesh_over, mesh_share ("within" or
/// "over" kMaxMeshBattlefieldShare), mesh_seam_over, blend_over and
/// blend_unmatched. Throws std::runtime_error on any other row.
///
/// @param path the manifest file path
/// @return the parsed rows in file order
[[nodiscard]] std::vector<PinnedScene> load_pinned_scenes(const std::filesystem::path& path);

} // namespace oa::app::render_corpus
