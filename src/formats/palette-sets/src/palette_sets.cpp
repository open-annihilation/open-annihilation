// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Palette tables that recolour Kingdoms pictures.

#include "oa/formats/palette_sets.hpp"

namespace oa::formats::palette_sets {
namespace {

using base::bytes::DecodeCode;
using base::bytes::DecodeError;
using base::bytes::Decoded;

constexpr std::size_t picture_header_bytes = 128;
constexpr std::size_t colour_map_bytes = color_count * 3;
constexpr uint8_t picture_marker = 0x0A;
constexpr uint8_t picture_version = 5;

Decoded<TableSet> rejected(DecodeCode code, uint64_t offset, const char* message) {
    return DecodeError{code, offset, message};
}

bool accepted_file(std::span<const uint8_t> bytes, std::size_t expected) noexcept {
    return bytes.empty() || bytes.size() == expected;
}

std::vector<uint8_t> copied(std::span<const uint8_t> bytes) {
    return std::vector<uint8_t>(bytes.begin(), bytes.end());
}

} // namespace

Decoded<TableSet> load_tables(const TableFiles& files) {
    if (!accepted_file(files.alpha, alpha_bytes))
        return rejected(DecodeCode::malformed, files.alpha.size(), "blend table is the wrong size");
    if (!accepted_file(files.shade, shade_bytes))
        return rejected(
            DecodeCode::malformed, files.shade.size(), "darkening ramp is the wrong size"
        );
    if (!accepted_file(files.light, light_bytes))
        return rejected(
            DecodeCode::malformed, files.light.size(), "brightening ramp is the wrong size"
        );
    if (!accepted_file(files.gray, gray_bytes))
        return rejected(DecodeCode::malformed, files.gray.size(), "gray table is the wrong size");
    if (!accepted_file(files.blue, blue_bytes))
        return rejected(
            DecodeCode::malformed, files.blue.size(), "underwater table is the wrong size"
        );

    TableSet tables;
    if (!files.alpha.empty())
        tables.alpha = copied(files.alpha);
    if (!files.shade.empty())
        tables.shade = copied(files.shade);
    if (!files.light.empty())
        tables.light = copied(files.light);
    if (!files.gray.empty())
        tables.gray = copied(files.gray);
    if (!files.blue.empty())
        tables.blue = copied(files.blue);
    return tables;
}

Decoded<Palette> palette_from_picture(std::span<const uint8_t> picture) {
    if (picture.size() < picture_header_bytes) {
        return DecodeError{
            DecodeCode::truncated, picture.size(), "picture header is shorter than 128 bytes"
        };
    }
    if (picture[0] != picture_marker)
        return DecodeError{DecodeCode::bad_signature, 0, "picture does not start with its marker"};
    if (picture[1] != picture_version) {
        return DecodeError{DecodeCode::unsupported_version, 1, "picture version is not 5"};
    }
    if (picture.size() < colour_map_bytes) {
        return DecodeError{DecodeCode::truncated, picture.size(), "picture has no 256-colour map"};
    }

    const uint8_t* map = picture.data() + picture.size() - colour_map_bytes;
    Palette palette{};
    for (std::size_t index = 0; index < color_count; ++index) {
        palette[index * 4] = map[index * 3];
        palette[index * 4 + 1] = map[index * 3 + 1];
        palette[index * 4 + 2] = map[index * 3 + 2];
    }
    return palette;
}

} // namespace oa::formats::palette_sets
