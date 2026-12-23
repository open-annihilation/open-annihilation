// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map's sun and the extra pictures a surface can carry: a normal, a
// roughness, an emissive colour and a team-colour mask. With the sun off,
// a texel is the picture it already was. One drawing thread. The texel shade
// allocates nothing and writes nothing in the simulation.

#pragma once

#include "oa/present/materials.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace oa::present::materials {

/// The sun and the scalar factors one map draws with.
///
/// A byte of the sun is 128 at zero, so 255 is the positive end and 0 the
/// negative end. `roughness_factor` 255 leaves a roughness sample as it is.
/// `metallic` and `emissive_strength` 0 add nothing. `emissive_strength` 16
/// adds the emissive picture once and 255 adds it sixteen times. `enabled` false leaves
/// every texel unchanged.
struct MapLight {
    bool enabled{false};
    uint8_t sun_x{128};
    uint8_t sun_y{128};
    uint8_t sun_z{128};
    Colour team{};
    uint8_t roughness_factor{255};
    uint8_t metallic{0};
    uint8_t emissive_strength{0};
};

/// Tells whether two maps' suns light a picture alike: both off or both on,
/// from the same place.
[[nodiscard]] constexpr bool same_sun(const MapLight& a, const MapLight& b) noexcept {
    return a.enabled == b.enabled && a.sun_x == b.sun_x && a.sun_y == b.sun_y && a.sun_z == b.sun_z;
}

/// The sun a map's installed pack gives it.
///
/// @param lookup the installed pictures; null has no sun
/// @param map the map's name: as the pack stores it, or without the folder
///     and ending of its file, `maps/NAME.tnt`
/// @return the map's light, off when no pack gives it a sun
[[nodiscard]] MapLight map_light(const Lookup* lookup, std::string_view map);

/// The extra pictures of one surface. An empty picture is an absent map.
///
/// `tiling_256` of 256 and `two_sided` false leave a texel as the shade
/// below already writes it. Each map is read as its bytes.
struct SurfaceMaps {
    Picture normal{};
    Picture roughness{};
    Picture emissive{};
    Picture team_colour{};
    uint16_t tiling_256{256};
    bool two_sided{false};
};

/// The colour of one texel under a map's sun.
///
/// `light.enabled` false returns `base`. A texel of alpha 0 returns `base`.
/// Otherwise the team mask mixes in `light.team`, the normal faces the sun,
/// a side-on surface keeps a little of its colour, a smooth surface gains a
/// highlight, metal moves the colour toward white, and the emissive picture
/// is added. Alpha is the base alpha. An absent normal faces straight up.
/// With `two_sided`, a surface that faces away lights as its front does.
/// Tiling other than 256 wraps the map.
///
/// @param base the unlit texel
/// @param maps the surface's pictures; empty pictures are absent
/// @param texel_x the base picture's column
/// @param texel_y the base picture's row
/// @param base_width the base picture's width, in texels
/// @param base_height the base picture's height, in texels
/// @param light the sun
/// @return the lit texel
[[nodiscard]] Colour shade_surface(
    Colour base,
    const SurfaceMaps& maps,
    int32_t texel_x,
    int32_t texel_y,
    int32_t base_width,
    int32_t base_height,
    const MapLight& light
) noexcept;

/// Writes a picture lit by `light` into `out`.
///
/// `light.enabled` false copies `base`. A texel of alpha 0 is copied. The
/// pictures in `maps` follow the base picture's texels.
///
/// @param width the picture's width
/// @param height its height
/// @param base packed red, green, blue, alpha
/// @param maps the surface's pictures
/// @param light the sun
/// @param out the lit picture; at least `width * height * 4` bytes
/// @return false when the size is zero or either span is shorter than the picture
[[nodiscard]] bool light_rgba(
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> base,
    const SurfaceMaps& maps,
    const MapLight& light,
    std::span<uint8_t> out
) noexcept;

/// The card picture, lit by the frame's sun when that sun is on.
///
/// The sun off returns `pixels` when the stored surface does not change the
/// colour and `source` is rgba8. A base map, a base colour other than white,
/// a tiling other than one, or a team range on a palette picture writes
/// `storage` even with the sun off. A palette picture's bytes are indices
/// into `palette`: four bytes an entry, red, green, blue, then an unused
/// byte. An index in the surface's team range is `team`. A zero edge, a
/// short span, or a size that does not fit returns `pixels`. Otherwise
/// `storage` is resized to the rgba picture and the bytes are written there.
/// The extra pictures and the factors are the surface the bound lookup
/// stored for `texture`. The caller keeps `storage` alive while the returned
/// span is in use.
///
/// @param pixels the unlit picture, rgba8 or palette indices
/// @param width its width
/// @param texture the name whose extra pictures are stored
/// @param height its height
/// @param team the colour a team range or a team-colour mask mixes in
/// @param storage the buffer filled when the face is baked
/// @param palette the game palette, four bytes an entry; empty leaves an
///        index outside the team range black
/// @param source how `pixels` are stored; rgba8 is packed colour, palette8
///        is one index a texel
/// @return the picture the card should pack
[[nodiscard]] std::span<const uint8_t> lit_card_pixels(
    std::span<const uint8_t> pixels,
    uint32_t width,
    std::string_view texture,
    uint32_t height,
    Colour team,
    std::vector<uint8_t>& storage,
    std::span<const uint8_t> palette = {},
    PixelFormat source = PixelFormat::rgba8
);

/// How many pictures `light_rgba` has shaded since the process started.
///
/// A picture the card atlas already holds is not shaded again, so a second
/// frame with the same sun does not move this count.
///
/// @return the number of shaded pictures
[[nodiscard]] uint64_t lit_shade_count() noexcept;

/// The sun the frame is drawing with. Disabled until a map's sun is selected.
///
/// @return the sun, by value
[[nodiscard]] MapLight draw_light() noexcept;

/// Sets the sun the frame is drawing with.
///
/// @param light the sun
void bind_draw_light(const MapLight& light) noexcept;

/// Draws with the sun off.
void clear_draw_light() noexcept;

/// The lookup whose surfaces the card bake reads. Null reads no extra pictures.
///
/// The pointer is not copied. It stays valid while the card bakes.
///
/// @param lookup the installed pictures, or null
void bind_card_lookup(const Lookup* lookup) noexcept;

/// The lookup the card bake reads, or null.
///
/// @return the lookup
[[nodiscard]] const Lookup* card_lookup() noexcept;

} // namespace oa::present::materials
