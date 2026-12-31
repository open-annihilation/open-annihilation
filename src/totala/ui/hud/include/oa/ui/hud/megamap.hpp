// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of ui.megamap's megamap that read the game's records: the
// features drawn, the unit icons chosen by category, and the sensor and
// weapon rings. The layout, the shrunk terrain and pictures, the icon file
// and the footprints are oa/ui/megamap.hpp's. Clicks on the megamap give
// ordinary orders at the map point they stand for.
#pragma once

#include "oa/core/world.h"
#include "oa/data/defs/categories.hpp"
#include "oa/present/surface.h"
#include "oa/ui/megamap.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::ui::hud {

using megamap::FeatureSpot;
using megamap::FootprintBox;
using megamap::GroundHeights;
using megamap::IconConfig;
using megamap::IconLine;
using megamap::IconOptions;
using megamap::MegamapGround;
using megamap::MegamapLayout;
using megamap::OpaqueBounds;
using megamap::PathDot;
using megamap::PerceptualPalette;
using megamap::ShrunkPicture;
using megamap::TerrainDither;
using megamap::TerrainSource;
using megamap::blend_picture;
using megamap::downscale_terrain;
using megamap::feature_picture_top;
using megamap::icon_pixel;
using megamap::megamap_feature_spot;
using megamap::megamap_footprint;
using megamap::megamap_ground_point;
using megamap::megamap_layout;
using megamap::megamap_lifted_point;
using megamap::megamap_map_point;
using megamap::megamap_path_dots;
using megamap::megamap_point;
using megamap::nearest_palette_entry;
using megamap::nearest_perceptual;
using megamap::opaque_bounds;
using megamap::parse_icon_config;
using megamap::perceptual_palette;
using megamap::shrink_picture;

/// Tells whether the megamap draws a feature (ui.megamap feature-blobs):
/// only one that is indestructible and not reclaimable, such as a rock, a
/// vent or a metal patch made of features. Trees, wrecks and other features
/// that can be destroyed or reclaimed are not drawn.
[[nodiscard]] bool megamap_draws_feature(const FeatureDef& def) noexcept;

/// Palette indices of the mark a drawn feature takes when it has no picture.
inline constexpr uint8_t feature_mark_metal = 0xfe;
inline constexpr uint8_t feature_mark_spire = 0xd3;
inline constexpr uint8_t feature_mark_other = 0xa5;

/// Pixels across and down the mark a drawn feature without a picture takes.
inline constexpr int32_t feature_mark_size = 3;

/// Returns the colour of a drawn feature's mark: features worth metal, a
/// feature described as "Spire" in any case, and the rest.
[[nodiscard]] uint8_t feature_mark_color(const FeatureDef& def) noexcept;

/// The mask of a line's category word, matched without case.
///
/// A category no unit carries is null, which matches nothing. The lookup never
/// adds a category: adding one can move the masks earlier lines point at.
///
/// @param registry the unit table's category registry
/// @param line one [Icon] line
/// @return the category's mask, or null when no unit carries that word
[[nodiscard]] const data::defs::CategoryMask*
icon_category_mask(const data::defs::CategoryRegistry& registry, const IconLine& line) noexcept;

/// Which icon a unit takes.
enum class IconChoice : uint8_t {
    category, ///< the first line whose category holds the unit's type
    unknown,  ///< seen, but no line matches
    nothing,  ///< out of sight
};

/// Chooses a unit's icon: out of sight, the "Nothing" icon; else the first
/// category line holding its type, or the "Unknow" icon.
///
/// @param visible the viewer sees the unit
/// @param type_id its type
/// @param categories each line's category mask, in file order; null entries match nothing
/// @param[out] line the matching line's index for IconChoice::category
/// @return the choice
[[nodiscard]] IconChoice choose_icon(
    bool visible,
    uint16_t type_id,
    std::span<const data::defs::CategoryMask* const> categories,
    std::size_t& line
) noexcept;

/// One sensor ring on the megamap.
struct MegamapRing {
    int32_t radius{}; ///< map pixels
    uint8_t color{};
    /// Drawn as every other chord, the chords moving with the radar's blink:
    /// an interceptor's ring while its weapon holds a stockpiled missile.
    bool dotted{};
};

/// The most rings one unit shows: four sensor rings and one interceptor
/// ring for each of its three weapons.
inline constexpr std::size_t kMegamapRingLimit = 7;

/// Map pixels inside its coverage the megamap draws the ring of an
/// interceptor that stockpiles its missiles.
inline constexpr int32_t kInterceptorRingInset = 0x200;

/// The sensor and anti-nuke rings a unit shows: radar, sonar, radar jammer
/// and sonar jammer, each when its range reaches the ring's minimum
/// (ui.megamap ring-minimums, in that order) and is above 0; then, for a
/// type with anti-weapons, one ring for each of its weapons that intercepts
/// shots, in slot order, at the weapon's coverage, or kInterceptorRingInset
/// inside it for a weapon that stockpiles its missiles, when that radius is
/// above the fifth minimum and above 0, and dotted while the weapon holds a
/// stockpiled missile.
///
/// @param world the unit's weapons and the UI colours
/// @param unit the unit
/// @param def its type
/// @param minimums the five minimums
/// @param[out] out the rings
/// @return how many were written
uint32_t megamap_rings(
    const World& world,
    const Unit& unit,
    const UnitDef& def,
    const std::array<int32_t, 5>& minimums,
    std::array<MegamapRing, kMegamapRingLimit>& out
) noexcept;

/// The reach of a unit's weapon drawn on the megamap: its range, or for a
/// ballistic weapon the shorter of its range and the farthest its shell
/// flies on flat ground, velocity squared over gravity.
///
/// @param weapon the weapon
/// @param gravity the map's gravity, 16.16 map pixels a tick each tick
/// @return the reach in map pixels
[[nodiscard]] int32_t megamap_weapon_reach(const WeaponDef& weapon, oa_fixed gravity) noexcept;

/// One weapon ring of a unit whose ranges the megamap shows.
struct MegamapWeaponRing {
    int32_t radius{}; ///< map pixels (megamap_weapon_reach)
    uint8_t color{};
};

/// The weapon rings the megamap draws for a unit while the order-queue
/// modifier is held: its third, second and first weapon, in that order,
/// each while its slot is enabled and its range is not 0. The first takes
/// UI colour 6, the second and third palette index 1.
///
/// @param world the weapons, the gravity and the UI colours
/// @param unit the unit
/// @param[out] out the rings
/// @return how many were written
uint32_t megamap_weapon_rings(
    const World& world, const Unit& unit, std::array<MegamapWeaponRing, 3>& out
) noexcept;

/// Draws a ring on the megamap's picture as the minimap draws its rings: a
/// circle of 32 chords, or dotted, every other one of 32 chords from the
/// blink's phase; every chord cut to the picture.
///
/// @param[in,out] picture the megamap's picture, its clip the whole picture
/// @param x the centre's column
/// @param y the centre's row
/// @param radius radius in pixels; 0 or less draws nothing
/// @param color palette index
/// @param dotted every other chord
/// @param phase the radar's blink (Game.radar_blink_flags); its lowest bit picks the chords
void draw_megamap_ring(
    oa::Surface& picture,
    int32_t x,
    int32_t y,
    int32_t radius,
    uint8_t color,
    bool dotted,
    int32_t phase
) noexcept;

/// Tells whether a unit's icon shows this frame: always, unless
/// `under_attack_flash` is on and the unit was hit lately
/// (Unit.damage_countdown above 0), when it shows only on the blink phases
/// that draw a dotted ring's first chord.
///
/// @param unit the unit
/// @param under_attack_flash ui.megamap under-attack-flash
/// @param phase the radar's blink (Game.radar_blink_flags)
/// @return true when the icon is drawn
[[nodiscard]] bool
megamap_icon_shown(const Unit& unit, bool under_attack_flash, int32_t phase) noexcept;

/// How a shot in flight shows on the megamap.
enum class ShotMark : uint8_t {
    none, ///< not drawn
    dot,  ///< a 2 by 2 dot in UI colour 14
    icon, ///< the icon file's NukeIcon in its owner's colour
};

/// Tells how the megamap shows a shot: not at all for a weapon whose shots
/// raise no alarm (weapons.no-map-alert); the NukeIcon for a cruise
/// missile that can be shot down, or an interceptor's missile; a dot for
/// the rest.
///
/// @param weapon the shot's weapon
/// @param hidden the shot raises no alarm on the map
/// @return the mark
[[nodiscard]] ShotMark megamap_shot_mark(const WeaponDef& weapon, bool hidden) noexcept;

} // namespace oa::ui::hud
