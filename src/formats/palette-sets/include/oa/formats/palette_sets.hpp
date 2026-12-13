// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette tables that recolour Kingdoms pictures. Each palette keeps five
// tables: a blend of every pair of colours, a darkening ramp, a brightening
// ramp, a gray stand-in for each colour, and an underwater stand-in.
#pragma once

#include "oa/base/bytes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace oa::formats::palette_sets {

/// Colours in one palette.
inline constexpr std::size_t color_count = 256;
/// Bytes of one palette: 256 colours, four bytes each. The fourth byte is ignored.
inline constexpr std::size_t palette_bytes = color_count * 4;
/// Bytes of the blend table: one byte for every pair of colours.
inline constexpr std::size_t alpha_bytes = color_count * color_count;
/// Rows of the darkening and brightening ramps.
inline constexpr std::size_t ramp_rows = 32;
/// Bytes of the darkening ramp.
inline constexpr std::size_t shade_bytes = ramp_rows * color_count;
/// Bytes of the brightening ramp.
inline constexpr std::size_t light_bytes = ramp_rows * color_count;
/// Bytes of the gray stand-ins, one per colour.
inline constexpr std::size_t gray_bytes = color_count;
/// Bytes of the underwater stand-ins, one per colour.
inline constexpr std::size_t blue_bytes = color_count;

/// Which recolouring table a caller means.
enum class TableKind : uint8_t {
    alpha, ///< blend of every pair of colours
    shade, ///< darkening ramp
    light, ///< brightening ramp
    gray,  ///< gray stand-in for each colour
    blue,  ///< underwater stand-in for each colour
};

/// Returns how many bytes that table holds when a palette has one.
///
/// @param kind which table
/// @return its size, in bytes
[[nodiscard]] constexpr std::size_t table_bytes(TableKind kind) noexcept {
    switch (kind) {
    case TableKind::alpha:
        return alpha_bytes;
    case TableKind::shade:
        return shade_bytes;
    case TableKind::light:
        return light_bytes;
    case TableKind::gray:
        return gray_bytes;
    case TableKind::blue:
        return blue_bytes;
    }
    return 0;
}

/// The five tables of one palette. An empty vector is a table the palette does not have.
struct TableSet {
    std::vector<uint8_t> alpha{};
    std::vector<uint8_t> shade{};
    std::vector<uint8_t> light{};
    std::vector<uint8_t> gray{};
    std::vector<uint8_t> blue{};
};

/// The five table files of one palette, each the file's bytes or an empty span when it is absent.
struct TableFiles {
    std::span<const uint8_t> alpha{};
    std::span<const uint8_t> shade{};
    std::span<const uint8_t> light{};
    std::span<const uint8_t> gray{};
    std::span<const uint8_t> blue{};
};

/// One palette, 256 colours of four bytes. The fourth byte of each colour is ignored.
using Palette = std::array<uint8_t, palette_bytes>;

/// Copies the table files of one palette.
///
/// An empty file is a table the palette does not have. Any other size than
/// the table's own is rejected, and then nothing is copied.
///
/// @param files the five files
/// @return the tables, or the file that was the wrong size
[[nodiscard]] base::bytes::Decoded<TableSet> load_tables(const TableFiles& files);

/// Reads the 256 colours at the end of a version-5 picture.
///
/// The picture starts with marker 0x0A and version 5. Its colour map is the
/// last 768 bytes, three bytes per colour, and each colour is stored with a
/// zero fourth byte. A picture shorter than 128 bytes, or one with no room
/// for the map, is truncated. A different marker or version is rejected.
///
/// @param picture the picture bytes
/// @return the palette, or why the picture was rejected
[[nodiscard]] base::bytes::Decoded<Palette> palette_from_picture(std::span<const uint8_t> picture);

/// Builds the five recolouring tables of one palette.
///
/// The blend table's diagonal is the colour itself; every other pair is the
/// nearest colour to the average of the two. Each row of the darkening ramp
/// is the palette scaled a step darker, and each row of the brightening ramp
/// a step brighter. Gray is the nearest colour to each entry's average
/// channel. Underwater is the nearest colour to each entry shifted toward blue.
/// The fourth byte of each colour is ignored. A palette of any other size is
/// rejected.
///
/// @param palette 1024 bytes, 256 colours
/// @return the five tables, or why the palette was rejected
[[nodiscard]] base::bytes::Decoded<TableSet> build_tables(std::span<const uint8_t> palette);

} // namespace oa::formats::palette_sets
