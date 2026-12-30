// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The archive path and the picture words a graphics pack and the enhanced-asset
// lookup share. One spelling, so a pack and a draw name the same file.
#pragma once

#include "oa/base/fnv1a.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace oa::formats::graphics_pack {

/// Longest archive path the pack and the lookup accept, in bytes.
inline constexpr std::size_t max_archive_name_bytes = 256;

/// How one material of a replacement model is drawn.
struct ModelSurface {
    std::string material{};   ///< the name of the material in the model's file, as written there
    std::string texture{};    ///< the original of the pack's own picture, in stored form
    bool owner_colour{false}; ///< true when the part takes the colour of the unit's owner
};

/// Folds one byte of an archive path: ASCII letters to lower case, `\\` to `/`.
///
/// @param byte the byte
/// @return the folded byte
[[nodiscard]] inline char fold_archive_byte(unsigned char byte) noexcept {
    if (byte >= 'A' && byte <= 'Z')
        return static_cast<char>(byte - 'A' + 'a');
    if (byte == '\\')
        return '/';
    return static_cast<char>(byte);
}

/// Reports whether two archive paths are the same file.
///
/// ASCII case and `\\` against `/` do not count. The extension does: a path
/// without it is a different name. The comparison does not allocate.
///
/// @param left one path
/// @param right the other
/// @return true when folding both makes the same bytes
[[nodiscard]] inline bool
archive_names_equal(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        const char folded_left = fold_archive_byte(static_cast<unsigned char>(left[index]));
        const char folded_right = fold_archive_byte(static_cast<unsigned char>(right[index]));
        if (folded_left != folded_right)
            return false;
    }
    return true;
}

/// Hashes an archive path the way archive_names_equal compares one.
///
/// The hash does not allocate. A stored canonical path and a query that
/// differs only by ASCII case or `\\` hash equal.
///
/// @param name the path
/// @return the hash
[[nodiscard]] inline std::size_t archive_name_hash(std::string_view name) noexcept {
    uint64_t hash = base::fnv1a::basis64;
    for (const unsigned char byte : name) {
        hash = base::fnv1a::fold64(hash, static_cast<unsigned char>(fold_archive_byte(byte)));
    }
    return static_cast<std::size_t>(hash);
}

/// Writes an archive path in the form a pack stores.
///
/// ASCII letters are lower case and `\\` is `/`. A leading `/` is dropped
/// once. An empty path, a path longer than max_archive_name_bytes, a NUL, or
/// a `.` or `..` segment is refused. Repeated slashes are not collapsed, so
/// an empty segment is refused too.
///
/// @param name the path as written or as a caller passed it
/// @param[out] canonical the stored form; unchanged when the path is refused
/// @return true when `canonical` was written
[[nodiscard]] inline bool canonical_archive_name(std::string_view name, std::string& canonical) {
    if (name.empty() || name.size() > max_archive_name_bytes)
        return false;
    std::string folded(name.size(), '\0');
    for (std::size_t index = 0; index < name.size(); ++index) {
        const unsigned char byte = static_cast<unsigned char>(name[index]);
        if (byte == 0)
            return false;
        folded[index] = fold_archive_byte(byte);
    }
    std::string_view path = folded;
    if (path.front() == '/')
        path.remove_prefix(1);
    if (path.empty())
        return false;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t slash = path.find('/', start);
        const std::string_view segment = path.substr(
            start, slash == std::string_view::npos ? std::string_view::npos : slash - start
        );
        if (segment.empty() || segment == "." || segment == "..")
            return false;
        if (slash == std::string_view::npos)
            break;
        start = slash + 1;
    }
    canonical.assign(path);
    return true;
}

/// How many bytes one pixel of a picture takes.
enum class PixelFormat : uint8_t {
    rgba8,    ///< red, green, blue, alpha, one byte each
    r8,       ///< one byte
    rg8,      ///< two bytes
    rgba16,   ///< red, green, blue, alpha, two bytes each
    palette8, ///< one palette index
};

/// How a surface combines with what is already drawn.
enum class Blend : uint8_t {
    opaque,   ///< the surface covers the pixel
    cutout,   ///< a texel is drawn or skipped
    alpha,    ///< the texel blends by its alpha
    additive, ///< the texel is added
};

/// Whether a map is colour, which a display may treat as sRGB, or data.
enum class MapRole : uint8_t {
    colour, ///< a colour, read as sRGB
    data,   ///< numbers, read as data
};

/// A whole-picture effect a pack may name. The list is fixed.
enum class PictureEffect : uint8_t {
    vignette, ///< darkens toward the corners
    warm,     ///< shifts the picture toward red
    cool,     ///< shifts the picture toward blue
    mono,     ///< moves the picture toward grey
    sharpen,  ///< raises a pixel against its neighbours
};

/// The most whole-picture effects one pack names. One of each named effect.
inline constexpr std::size_t most_picture_effects = 5;

/// Which game a pack replaces pictures for.
enum class Game : uint8_t {
    totala,        ///< the base game
    totala_demo,   ///< the base game's demo
    kingdoms,      ///< Kingdoms
    kingdoms_demo, ///< the Kingdoms demo
};

/// The bytes one pixel takes in `format`.
///
/// @param format the format
/// @return 4, 1, 2, 8 or 1
[[nodiscard]] inline std::size_t bytes_per_pixel_of(PixelFormat format) noexcept {
    switch (format) {
    case PixelFormat::rgba8:
        return 4;
    case PixelFormat::r8:
        return 1;
    case PixelFormat::rg8:
        return 2;
    case PixelFormat::rgba16:
        return 8;
    case PixelFormat::palette8:
        return 1;
    }
    return 4;
}

/// The name a manifest writes for a pixel format.
///
/// @param format the format
/// @return `rgba8`, `r8`, `rg8`, `rgba16` or `palette8`
[[nodiscard]] inline const char* pixel_format_name(PixelFormat format) noexcept {
    switch (format) {
    case PixelFormat::rgba8:
        return "rgba8";
    case PixelFormat::r8:
        return "r8";
    case PixelFormat::rg8:
        return "rg8";
    case PixelFormat::rgba16:
        return "rgba16";
    case PixelFormat::palette8:
        return "palette8";
    }
    return "rgba8";
}

/// Reads a pixel format name.
///
/// @param text the name, compared byte for byte
/// @return the format, or nothing when the text is not one of the five
[[nodiscard]] inline std::optional<PixelFormat> pixel_format_named(std::string_view text) noexcept {
    if (text == "rgba8")
        return PixelFormat::rgba8;
    if (text == "r8")
        return PixelFormat::r8;
    if (text == "rg8")
        return PixelFormat::rg8;
    if (text == "rgba16")
        return PixelFormat::rgba16;
    if (text == "palette8")
        return PixelFormat::palette8;
    return std::nullopt;
}

/// The name a manifest writes for a blend.
///
/// @param blend the blend
/// @return `opaque`, `cutout`, `alpha` or `additive`
[[nodiscard]] inline const char* blend_name(Blend blend) noexcept {
    switch (blend) {
    case Blend::opaque:
        return "opaque";
    case Blend::cutout:
        return "cutout";
    case Blend::alpha:
        return "alpha";
    case Blend::additive:
        return "additive";
    }
    return "opaque";
}

/// Reads a blend name.
///
/// @param text the name, compared byte for byte
/// @return the blend, or nothing when the text is not one of the four
[[nodiscard]] inline std::optional<Blend> blend_named(std::string_view text) noexcept {
    if (text == "opaque")
        return Blend::opaque;
    if (text == "cutout")
        return Blend::cutout;
    if (text == "alpha")
        return Blend::alpha;
    if (text == "additive")
        return Blend::additive;
    return std::nullopt;
}

/// The name a manifest writes for a map role.
///
/// @param role the role
/// @return `colour` or `data`
[[nodiscard]] inline const char* map_role_name(MapRole role) noexcept {
    return role == MapRole::data ? "data" : "colour";
}

/// Reads a map role.
///
/// @param text the name, compared byte for byte
/// @return the role, or nothing when the text is neither
[[nodiscard]] inline std::optional<MapRole> map_role_named(std::string_view text) noexcept {
    if (text == "colour")
        return MapRole::colour;
    if (text == "data")
        return MapRole::data;
    return std::nullopt;
}

/// The name a manifest writes for a game.
///
/// @param game the game
/// @return `totala`, `totala-demo`, `kingdoms` or `kingdoms-demo`
[[nodiscard]] inline const char* game_name(Game game) noexcept {
    switch (game) {
    case Game::totala:
        return "totala";
    case Game::totala_demo:
        return "totala-demo";
    case Game::kingdoms:
        return "kingdoms";
    case Game::kingdoms_demo:
        return "kingdoms-demo";
    }
    return "totala";
}

/// Reads a game name.
///
/// @param text the name, compared byte for byte
/// @return the game, or nothing when the text is not one of the four
[[nodiscard]] inline std::optional<Game> game_named(std::string_view text) noexcept {
    if (text == "totala")
        return Game::totala;
    if (text == "totala-demo")
        return Game::totala_demo;
    if (text == "kingdoms")
        return Game::kingdoms;
    if (text == "kingdoms-demo")
        return Game::kingdoms_demo;
    return std::nullopt;
}

} // namespace oa::formats::graphics_pack
