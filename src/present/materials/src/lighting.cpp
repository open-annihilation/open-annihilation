// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lights one picture from a map's sun and the surface's extra pictures.
#include "oa/present/materials/lighting.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::materials {
namespace {

MapLight g_draw{};
const Lookup* g_cards = nullptr;
/// Pictures `light_rgba` has shaded. A cached face does not add to it.
uint64_t g_lit_shades{};

/// Whole square root, rounded down. `value` is not negative.
int floor_sqrt(int value) noexcept {
    unsigned left = static_cast<unsigned>(value);
    unsigned result{};
    // 1 << 30 is the highest power of four that fits. Smaller inputs skip those bits.
    unsigned bit = 1u << 30;
    while (bit != 0) {
        const unsigned trial = result + bit;
        result >>= 1;
        if (left >= trial) {
            left -= trial;
            result += bit;
        }
        bit >>= 2;
    }
    return static_cast<int>(result);
}

/// A picture with room for every texel.
bool picture_ready(const Picture& picture) noexcept {
    if (picture.width == 0)
        return false;
    if (picture.height == 0)
        return false;
    const uint64_t span = picture.pixels.size();
    const uint64_t row = span / bytes_per_pixel / picture.width;
    return row >= picture.height;
}

/// One channel of a map texel. The column and row are inside the picture.
uint8_t map_channel(const Picture& picture, int x, int y, int channel) noexcept {
    const std::size_t offset =
        (static_cast<std::size_t>(y) * picture.width + static_cast<std::size_t>(x)) *
        bytes_per_pixel;
    return picture.pixels[offset + static_cast<std::size_t>(channel)];
}

/// The map texel that sits on one base texel. A picture of one texel is that texel.
int map_texel(int base_texel, int base_edge, int map_edge) noexcept {
    if (base_edge < 2)
        return 0;
    if (map_edge < 2)
        return 0;
    if (base_texel >= base_edge)
        base_texel = base_edge - 1;
    const int along = map_edge - 1;
    const int span = base_edge - 1;
    return static_cast<int>((static_cast<int64_t>(base_texel) * along) / span);
}

/// The column or row a picture is sampled at.
///
/// Tiling of 256 uses the same map as an unscaled picture. Any other tiling
/// wraps. A negative scaled texel is treated as 0.
int sample_coord(int texel, int out_edge, int src_edge, uint16_t tiling) noexcept {
    if (tiling == 256)
        return map_texel(texel, out_edge, src_edge);
    const int scaled = static_cast<int>((static_cast<int64_t>(texel) * tiling) / 256);
    // A negative product is not a column. Zero is the first texel.
    return std::max(scaled, 0) % src_edge;
}

int signed_byte(uint8_t byte) noexcept {
    return static_cast<int>(byte) - 128;
}

/// The pictures and factors the bound lookup stored for one texture.
///
/// @param texture the texture's name
/// @param[in,out] light the frame's sun; factors are replaced when a surface is stored
/// @return the pictures, empty when no surface is stored
SurfaceMaps maps_of(std::string_view texture, MapLight& light) {
    SurfaceMaps maps;
    const Lookup* lookup = g_cards;
    if (lookup == nullptr)
        return maps;
    const SurfaceRecord surface = lookup->surface(texture);
    if (!surface.present)
        return maps;
    maps.normal = surface.normal;
    maps.roughness = surface.roughness;
    maps.emissive = surface.emissive;
    maps.team_colour = surface.team_colour;
    maps.tiling_256 = surface.tiling_256;
    maps.two_sided = surface.two_sided;
    light.roughness_factor = surface.roughness_factor;
    light.metallic = surface.metallic;
    light.emissive_strength = surface.emissive_strength;
    return maps;
}

} // namespace

FacePlaceKey face_place_key(const SurfaceRecord& record, PixelFormat picture) noexcept {
    FacePlaceKey key;
    if (!record.present)
        return key;
    const bool tinted = record.base_colour.red != 255 || record.base_colour.green != 255 ||
                        record.base_colour.blue != 255 || record.base_colour.alpha != 255;
    const bool base = !record.base.pixels.empty();
    const bool tiled = record.tiling_256 != 256;
    // A base map is the colour picture, so a team range is not read over it.
    const bool range = picture == PixelFormat::palette8 && !base && record.team_count != 0;
    key.declaration = tinted || base || tiled || range;
    key.team = range;
    return key;
}

Colour shade_surface(
    Colour base,
    const SurfaceMaps& maps,
    int32_t texel_x,
    int32_t texel_y,
    int32_t base_width,
    int32_t base_height,
    const MapLight& light
) noexcept {
    if (!light.enabled || base.alpha == 0)
        return base;
    int red = base.red;
    int green = base.green;
    int blue = base.blue;
    if (picture_ready(maps.team_colour)) {
        const int column = sample_coord(
            texel_x, base_width, static_cast<int>(maps.team_colour.width), maps.tiling_256
        );
        const int row = sample_coord(
            texel_y, base_height, static_cast<int>(maps.team_colour.height), maps.tiling_256
        );
        const int mask = map_channel(maps.team_colour, column, row, 0);
        red = (red * (255 - mask) + static_cast<int>(light.team.red) * mask) / 255;
        green = (green * (255 - mask) + static_cast<int>(light.team.green) * mask) / 255;
        blue = (blue * (255 - mask) + static_cast<int>(light.team.blue) * mask) / 255;
    }
    int normal_x = 0;
    int normal_y = 127;
    int normal_z = 0;
    if (picture_ready(maps.normal)) {
        const int column =
            sample_coord(texel_x, base_width, static_cast<int>(maps.normal.width), maps.tiling_256);
        const int row = sample_coord(
            texel_y, base_height, static_cast<int>(maps.normal.height), maps.tiling_256
        );
        normal_x = signed_byte(map_channel(maps.normal, column, row, 0));
        normal_y = signed_byte(map_channel(maps.normal, column, row, 1));
        normal_z = signed_byte(map_channel(maps.normal, column, row, 2));
    }
    const int sun_x = signed_byte(light.sun_x);
    const int sun_y = signed_byte(light.sun_y);
    const int sun_z = signed_byte(light.sun_z);
    const int normal_length =
        floor_sqrt(normal_x * normal_x + normal_y * normal_y + normal_z * normal_z);
    const int sun_length = floor_sqrt(sun_x * sun_x + sun_y * sun_y + sun_z * sun_z);
    int facing = normal_x * sun_x + normal_y * sun_y + normal_z * sun_z;
    // A back face lights when the surface is drawn from either side.
    if (maps.two_sided)
        facing = std::abs(facing);
    int ndotl = 0;
    // A positive dot needs both lengths, so the division below stays defined.
    if (facing >= 1) {
        ndotl = facing * 255 / (normal_length * sun_length);
        ndotl = std::min(ndotl, 255);
    }
    const int shade = 40 + (215 * ndotl) / 255;
    int rough = 255;
    if (picture_ready(maps.roughness)) {
        const int column = sample_coord(
            texel_x, base_width, static_cast<int>(maps.roughness.width), maps.tiling_256
        );
        const int row = sample_coord(
            texel_y, base_height, static_cast<int>(maps.roughness.height), maps.tiling_256
        );
        rough = map_channel(maps.roughness, column, row, 0);
    }
    rough = rough * static_cast<int>(light.roughness_factor) / 255;
    const int smooth = 255 - rough;
    const int highlight = ndotl > rough ? smooth * (ndotl - rough) / 255 : 0;
    const int metal = light.metallic;
    const auto lit_channel = [&](int channel) noexcept {
        const int mixed = channel * (255 - metal) / 255 + 255 * metal / 255;
        return mixed * shade / 255 + highlight;
    };
    int add_red = 0;
    int add_green = 0;
    int add_blue = 0;
    if (picture_ready(maps.emissive)) {
        const int column = sample_coord(
            texel_x, base_width, static_cast<int>(maps.emissive.width), maps.tiling_256
        );
        const int row = sample_coord(
            texel_y, base_height, static_cast<int>(maps.emissive.height), maps.tiling_256
        );
        // A strength byte of 255 is 16 times the picture, so 16 is once.
        const int strength = light.emissive_strength * 16;
        add_red = map_channel(maps.emissive, column, row, 0) * strength / 255;
        add_green = map_channel(maps.emissive, column, row, 1) * strength / 255;
        add_blue = map_channel(maps.emissive, column, row, 2) * strength / 255;
    }
    Colour out;
    out.red = static_cast<uint8_t>(std::clamp(lit_channel(red) + add_red, 0, 255));
    out.green = static_cast<uint8_t>(std::clamp(lit_channel(green) + add_green, 0, 255));
    out.blue = static_cast<uint8_t>(std::clamp(lit_channel(blue) + add_blue, 0, 255));
    out.alpha = base.alpha;
    return out;
}

bool light_rgba(
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> base,
    const SurfaceMaps& maps,
    const MapLight& light,
    std::span<uint8_t> out
) noexcept {
    if (width == 0)
        return false;
    if (height == 0)
        return false;
    const std::size_t bytes = static_cast<std::size_t>(width) * height * bytes_per_pixel;
    if (base.size() < bytes)
        return false;
    if (out.size() < bytes)
        return false;
    if (!light.enabled) {
        for (std::size_t index = 0; index < bytes; ++index)
            out[index] = base[index];
        return true;
    }
    ++g_lit_shades;
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * bytes_per_pixel;
            const Colour shaded = shade_surface(
                Colour{base[offset], base[offset + 1], base[offset + 2], base[offset + 3]},
                maps,
                static_cast<int32_t>(x),
                static_cast<int32_t>(y),
                static_cast<int32_t>(width),
                static_cast<int32_t>(height),
                light
            );
            out[offset] = shaded.red;
            out[offset + 1] = shaded.green;
            out[offset + 2] = shaded.blue;
            out[offset + 3] = shaded.alpha;
        }
    }
    return true;
}

MapLight map_light(const Lookup* lookup, std::string_view map) {
    MapLight light{};
    if (lookup == nullptr)
        return light;
    SunRecord sun = lookup->sun(map);
    // A match knows its map by its bare name, a pack by its file's.
    if (!sun.present)
        sun = lookup->sun("maps/" + std::string(map) + ".tnt");
    if (sun.present) {
        light.enabled = true;
        light.sun_x = sun.x;
        light.sun_y = sun.y;
        light.sun_z = sun.z;
    }
    return light;
}

MapLight draw_light() noexcept {
    return g_draw;
}

void bind_draw_light(const MapLight& light) noexcept {
    g_draw = light;
}

void clear_draw_light() noexcept {
    g_draw = MapLight{};
}

void bind_card_lookup(const Lookup* lookup) noexcept {
    g_cards = lookup;
}

const Lookup* card_lookup() noexcept {
    return g_cards;
}

uint64_t lit_shade_count() noexcept {
    return g_lit_shades;
}

namespace {

/// Reads one tightly packed rgba8 texel.
Colour read_texel(const uint8_t* pixels, uint32_t width, int x, int y) noexcept {
    const std::size_t offset =
        (static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x)) * bytes_per_pixel;
    return Colour{pixels[offset], pixels[offset + 1], pixels[offset + 2], pixels[offset + 3]};
}

/// One channel multiplied by a base-colour byte. 255 leaves the channel.
uint8_t tint_channel(uint8_t channel, uint8_t factor) noexcept {
    return static_cast<uint8_t>(static_cast<int>(channel) * static_cast<int>(factor) / 255);
}

/// A palette index. One inside the team range is the team. Any other is the
/// game palette, four bytes an entry. A missing entry is black.
Colour palette_colour(
    uint8_t index, const SurfaceRecord& record, Colour team, std::span<const uint8_t> palette
) noexcept {
    const int64_t at = index;
    if (at >= record.team_first &&
        at < static_cast<int64_t>(record.team_first) + record.team_count) {
        return Colour{team.red, team.green, team.blue, 255};
    }
    constexpr std::size_t entry_bytes = 4;
    const std::size_t offset = static_cast<std::size_t>(index) * entry_bytes;
    if (palette.size() < offset + 3)
        return Colour{0, 0, 0, 255};
    return Colour{palette[offset], palette[offset + 1], palette[offset + 2], 255};
}

void tint_colour(Colour& colour, Colour factor) noexcept {
    colour.red = tint_channel(colour.red, factor.red);
    colour.green = tint_channel(colour.green, factor.green);
    colour.blue = tint_channel(colour.blue, factor.blue);
    colour.alpha = tint_channel(colour.alpha, factor.alpha);
}

/// The card picture when the declaration or a palette file changes its colour.
///
/// A palette picture's bytes are indices. A base map, when it is rgba8, is
/// the colour picture instead. The base colour multiplies that colour. The
/// sun, when it is on, lights the result.
std::span<const uint8_t> declared_pixels(
    std::span<const uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    const SurfaceRecord& record,
    const SurfaceMaps& maps,
    const MapLight& light,
    std::vector<uint8_t>& storage,
    std::span<const uint8_t> palette,
    PixelFormat source
) {
    if (width == 0 || height == 0)
        return pixels;
    const std::size_t texels = static_cast<std::size_t>(width) * height;
    if (texels / width != static_cast<std::size_t>(height))
        return pixels;
    const std::size_t rgba = texels * bytes_per_pixel;
    if (rgba / bytes_per_pixel != texels)
        return pixels;

    const bool use_base = record.base.format == PixelFormat::rgba8 && picture_ready(record.base);
    const bool indexed = source == PixelFormat::palette8 && !use_base;
    if (indexed) {
        if (pixels.size() < texels)
            return pixels;
    } else if (pixels.size() < rgba) {
        return pixels;
    }

    const uint32_t src_width = use_base ? record.base.width : width;
    const uint32_t src_height = use_base ? record.base.height : height;
    const uint8_t* src = use_base ? record.base.pixels.data() : pixels.data();

    storage.resize(rgba);
    if (light.enabled)
        ++g_lit_shades;
    for (uint32_t y = 0; y != height; ++y) {
        for (uint32_t x = 0; x != width; ++x) {
            const int column = sample_coord(
                static_cast<int>(x),
                static_cast<int>(width),
                static_cast<int>(src_width),
                record.tiling_256
            );
            const int row = sample_coord(
                static_cast<int>(y),
                static_cast<int>(height),
                static_cast<int>(src_height),
                record.tiling_256
            );
            Colour colour;
            if (indexed) {
                const std::size_t index_at =
                    static_cast<std::size_t>(row) * src_width + static_cast<std::size_t>(column);
                colour = palette_colour(src[index_at], record, light.team, palette);
            } else {
                colour = read_texel(src, src_width, column, row);
            }
            tint_colour(colour, record.base_colour);
            if (light.enabled) {
                colour = shade_surface(
                    colour,
                    maps,
                    static_cast<int32_t>(x),
                    static_cast<int32_t>(y),
                    static_cast<int32_t>(width),
                    static_cast<int32_t>(height),
                    light
                );
            }
            const std::size_t offset = (static_cast<std::size_t>(y) * width + x) * bytes_per_pixel;
            storage[offset] = colour.red;
            storage[offset + 1] = colour.green;
            storage[offset + 2] = colour.blue;
            storage[offset + 3] = colour.alpha;
        }
    }
    return std::span<const uint8_t>(storage.data(), storage.size());
}

} // namespace

std::span<const uint8_t> lit_card_pixels(
    std::span<const uint8_t> pixels,
    uint32_t width,
    std::string_view texture,
    uint32_t height,
    Colour team,
    std::vector<uint8_t>& storage,
    std::span<const uint8_t> palette,
    PixelFormat source
) {
    MapLight light = draw_light();
    const SurfaceMaps maps = maps_of(texture, light);
    light.team = team;
    SurfaceRecord record;
    if (const Lookup* lookup = card_lookup())
        record = lookup->surface(texture);
    const bool palette_file = source == PixelFormat::palette8;
    if (palette_file || face_place_key(record, source).declaration)
        return declared_pixels(
            pixels, width, height, record, maps, light, storage, palette, source
        );
    if (!light.enabled)
        return pixels;
    if (width == 0)
        return pixels;
    if (height == 0)
        return pixels;
    const std::size_t bytes = static_cast<std::size_t>(width) * height;
    if (bytes / width != static_cast<std::size_t>(height))
        return pixels;
    const std::size_t rgba = bytes * bytes_per_pixel;
    if (rgba / bytes_per_pixel != bytes)
        return pixels;
    if (pixels.size() < rgba)
        return pixels;
    storage.resize(rgba);
    if (!light_rgba(width, height, pixels, maps, light, storage))
        return pixels;
    return std::span<const uint8_t>(storage.data(), storage.size());
}

} // namespace oa::present::materials
