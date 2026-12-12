// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "oa/formats/tnt.hpp"
#include <array>
#include <span>
#include <vector>

namespace oa::app::renderer_water {
/// Stable map-derived surface flow and water-texture travel in world pixels.
struct Wind {
    float x{1}, z{};            ///< Fixed unit direction in the horizontal world plane.
    float strength{.55F};       ///< Moderate visual flow, independent of simulation wind changes.
    float drift_x{}, drift_z{}; ///< Texture travel at the current simulation tick.
};

/// Presentation-only map flow; no simulation changes or random samples.
struct WindState {
    Wind value{};
    /// Derive a stable heading from bounded map metadata, without consuming random state.
    void reset(const formats::tnt::Map& map) noexcept;
    /// Absolute tick phase makes repeated frames, reloads and seeks reproducible.
    void advance(uint32_t now) noexcept;
};

/// The map's sea as the keys of its OTA's GlobalHeader describe it, which
/// decides which of OA's water effects it shows.
struct Sea {
    /// lavaworld=1: the sea is lava, which the game draws with lava splashes
    /// and lava explosions, and which shows none of OA's water effects.
    bool lava{};
    /// nosealeveltrigger=1: shots and debris that reach the sea vanish
    /// without a splash, so no shot stirs it with rings or splashes.
    bool swallows_shots{};
};

/// How strongly OA draws each water effect: its slider's percent over 100,
/// 0 to 2, 0 leaving it out.
struct Levels {
    float ripples{};     ///< Water ripples, and the rings and splashes of shots
    float coast{};       ///< Coastal waves
    float shimmer{};     ///< Underwater shimmer
    float reflections{}; ///< Naval reflections
};

/// Gives the strengths a sea shows the water effects at: none on lava, as
/// chosen on any other sea.
/// @param sea the map's sea
/// @param chosen the strengths the settings choose
/// @return all zero on lava, else `chosen`
[[nodiscard]] Levels shown_levels(const Sea& sea, const Levels& chosen) noexcept;

/// Tells whether shots and naval guns stir the sea with rings and splashes:
/// not on a sea that swallows shots, nor on lava, which takes the game's
/// own lava splashes instead.
/// @param sea the map's sea
/// @return true where the rings and splashes are drawn
[[nodiscard]] bool stirred_by_shots(const Sea& sea) noexcept;

/// Distinguish small naval firing and hull-hit rings from open-water splashes.
enum class Kind { firing, hit, water_impact };

/// A visible, presentation-only water disturbance in world pixels and simulation ticks.
struct Disturbance {
    float x{}, z{};
    uint32_t birth{};
    float strength{1};
    Kind kind{Kind::water_impact};
};

/// Surface-ring eligibility from the actual weapon-event height, never its projected image.
/// Submerged firing/hits produce no surface disturbance; water weapons require proven entry.
/// A detonating projectile crossing the surface may overshoot the plane within its last tick.
float surface_strength(
    Kind kind, float height, float sea, bool water_weapon, bool crossed_surface
) noexcept;

inline constexpr uint32_t lifetime_ticks = 60;

/// Fixed storage prevents sustained bombardment from growing presentation work.
struct History {
    static constexpr std::size_t capacity = 128;
    std::array<Disturbance, capacity> entries{};
    std::size_t count{};
    uint32_t tick{};
    bool seen{};
    /// Expire old rings and discard history when simulation time moves backwards.
    void advance(uint32_t now) noexcept;
    /// Retain a currently visible event, coalescing nearby events from the same burst.
    void add(Disturbance event, bool visible) noexcept;
    /// Contiguous retained events, oldest first.
    std::span<const Disturbance> active() const noexcept;
};

/// Gives the colour coastal waves' foam takes over ground of a colour: the
/// ground's colour lightened towards white by
/// renderer_water_appearance::foam_lift, keeping foam_chroma of its colour.
/// @param ground the ground's red, green and blue, each 0 to 1
/// @return the foam's red, green and blue, each lighter than the ground's
///         unless that is already white
[[nodiscard]] std::array<float, 3> foam_tint(const std::array<float, 3>& ground) noexcept;

/// The share of the submerged picture cells, the deepest, whose colours are
/// taken as the map's water colours (SurfaceCache::water_colour).
inline constexpr float water_sample_share = 0.25F;
/// The share of the sampled texels that the commonest colours of a sample
/// cover before the rest are left out of it, so that a few rocks painted on
/// the sea bed, or a few pools painted on the land, do not count.
inline constexpr float water_sample_cover = 0.9F;
/// A colour making up less than this share of a sample is left out of it.
inline constexpr float water_sample_least = 0.002F;
/// How much a difference in lightness counts against a difference in hue
/// and saturation when a colour in neither sample is matched to the nearest
/// colour of each: half, so that the lighter shallows of a sea take the
/// sea's colours and a bank of rock or sand takes the land's.
inline constexpr float water_lightness_weight = 0.5F;
/// A picture cell whose water art, on the mean of the cells about it, is
/// below this share takes none (SurfaceCache::water_art), so that a stray
/// cell of water-coloured texels on a bank stays still.
inline constexpr float water_art_least_mean = 0.3F;
/// A picture cell whose water art, on that mean, is above this share takes
/// it whole, so that a rock painted on the sea bed moves with the sea.
inline constexpr float water_art_whole_mean = 0.7F;
/// A patch of water art standing alone in fewer picture cells than this,
/// such as the dark shadows among a bank's painted rocks, counts as ground.
inline constexpr std::size_t water_art_least_patch_cells = 16;
/// The most picture cells a side the water art's grids hold; a larger map
/// takes one cell in several each way.
inline constexpr uint32_t water_art_maximum_edge = 2048;
/// How far into the water, in picture cells, the painted waterline's depth
/// reaches (SurfaceCache::shore_depth), fading to none.
inline constexpr int32_t shore_reach_cells = 6;
/// A painted waterline at most this deep, in map pixels, takes the coastal
/// waves' foam as fully as the sea level's contour does.
inline constexpr float shore_full_depth = 32.0F;
/// A painted waterline this deep, or deeper, takes no foam of its own: the
/// foam's depth there is counted from the sea level. Between
/// shore_full_depth and this the waterline counts less and less, so that
/// its foam fades out by about 48 map pixels.
inline constexpr float shore_none_depth = 64.0F;

/// Bounded coarse water-body metadata rebuilt once for each loaded match.
class SurfaceCache {
  public:

    /// Sample water connectivity and local fetch without retaining the map,
    /// and with the game's palette the colour the map's picture gives the
    /// coastal waves' foam (foam_colour) and where the picture shows the
    /// map's water art (water_art, shore_depth).
    /// @param map the match's map
    /// @param palette the game's palette: 256 colours of red, green and blue
    ///        bytes; empty or short leaves the foam its plain colour and
    ///        takes all the ground under the sea as water art
    void reset(const formats::tnt::Map& map, std::span<const uint8_t> palette = {});
    /// Gives how much of the map's picture around a point shows the map's
    /// water art, rather than ground sunk below the sea, such as a river's
    /// rock or sand bank: the share of its 16-pixel cell's texels in the
    /// map's water colours (water_colour), evened out over the cells about
    /// it so that a few stray texels count for nothing, a patch of it
    /// smaller than water_art_least_patch_cells standing alone counting as
    /// ground, kept by ground art only beside water art, and blended
    /// between the cells' centres. Water ripples, Underwater shimmer and
    /// Coastal waves draw on the ground in proportion to it.
    /// @param x map pixels across the picture
    /// @param y the picture's row, map pixels down
    /// @return 0 for ground to 1 for water; 1 everywhere where the map's
    ///         water colours are not known, without a palette or without
    ///         ground under the sea, so that the effects follow the depth
    ///         alone; 0 at a point that is not a number
    float water_art(float x, float y) const noexcept;
    /// Gives how deep under the sea the painted waterline nearest a point of
    /// the picture lies, which the coastal waves' foam takes as its shore:
    /// the depth of the ground art at the water art's edge, carried out over
    /// the water art for shore_reach_cells and fading as it goes, so that the
    /// foam lies along a river's painted bank sunk below the sea instead of
    /// on the bank. A waterline deeper than shore_full_depth counts less and
    /// less, none from shore_none_depth, so that the edges of art deep in
    /// the sea, such as a reef painted on the sea bed, take no foam.
    /// @param x map pixels across the picture
    /// @param y the picture's row, map pixels down
    /// @return map pixels, 0 where the waterline is the sea level's contour
    ///         or the map's water colours are not known
    float shore_depth(float x, float y) const noexcept;
    /// Tells whether a palette colour is one of the map's water colours:
    /// those of the texels the picture shows over its deepest water, the
    /// water_sample_share of the submerged cells whose ground lies deepest,
    /// as far as they cover water_sample_cover of them; a colour also
    /// common on dry land counts where it is commoner in that water. A
    /// colour in neither the water's sample nor the dry land's is a water
    /// colour where it lies nearer the water's colours than the land's,
    /// lightness counting for water_lightness_weight, so that the lighter
    /// shallows of blue, green or icy water are water too. This adapts to
    /// every world's water without naming its colours.
    /// @param index the palette index
    /// @return true for a water colour; false for every colour where they
    ///         are not known
    bool water_colour(uint8_t index) const noexcept;
    /// Gives a number that changes whenever reset() samples a map, so that
    /// what was drawn from the cache is known to be drawn from this sample.
    /// @return the sample's number, 0 before any
    uint64_t sample_number() const noexcept;
    /// Local wave strength, zero outside water and reduced on small enclosed bodies.
    float fetch(float x, float z) const noexcept;
    /// fetch blended between the centres of the coarse cells around a point,
    /// so that it changes evenly from cell to cell; zero outside the map.
    float smooth_fetch(float x, float z) const noexcept;
    /// Gives the colour of the coastal waves' foam over a point of the map's
    /// picture: foam_tint of the picture's colour around it, averaged over
    /// the cells about the point and blended between their centres.
    /// @param x map pixels across the picture
    /// @param y the picture's row, map pixels down
    /// @return red, green and blue, each 0 to 1; the foam's plain colour
    ///         (renderer_water_appearance::foam_red and the others) where
    ///         the picture's colours are not known
    std::array<float, 3> foam_colour(float x, float y) const noexcept;

  private:

    /// Averages the map's picture over cells and keeps the foam's colour
    /// for each.
    /// @param map the match's map
    /// @param palette the game's palette, as reset() takes it
    void reset_foam(const formats::tnt::Map& map, std::span<const uint8_t> palette);
    /// Finds the map's water colours (water_colour) and, for each cell of
    /// the picture, its water art's share and its shore's depth.
    /// @param map the match's map
    /// @param palette the game's palette, as reset() takes it
    void reset_water_art(const formats::tnt::Map& map, std::span<const uint8_t> palette);
    /// Blends one of the water art's grids between its cells' centres.
    /// @param grid art_share_ or art_shore_
    /// @param x map pixels across the picture
    /// @param y the picture's row, map pixels down
    /// @return the blended value, as the grid holds it
    float art_blend(const std::vector<uint8_t>& grid, float x, float y) const noexcept;

    uint32_t width_{}, height_{}, stride_{1};
    float world_width_{}, world_height_{};
    std::vector<float> fetch_;
    /// The foam's colour in cells of foam_cell_ picture pixels a side,
    /// foam_width_ across; empty without a palette.
    uint32_t foam_width_{}, foam_height_{};
    float foam_cell_{16};
    std::vector<std::array<uint8_t, 3>> foam_;
    /// The water art in cells of art_cell_ picture pixels a side,
    /// art_width_ across: each cell's share of water art (water_art) from 0
    /// to 255, and its shore's depth (shore_depth) in map pixels; both empty
    /// where the water colours are not known.
    uint32_t art_width_{}, art_height_{};
    float art_cell_{16};
    std::vector<uint8_t> art_share_;
    std::vector<uint8_t> art_shore_;
    std::array<bool, 256> water_colours_{};
    uint64_t sample_number_{};
};
} // namespace oa::app::renderer_water
