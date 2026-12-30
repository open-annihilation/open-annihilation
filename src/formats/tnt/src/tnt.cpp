// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/tnt.hpp"
#include "oa/base/bytes.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace oa::formats::tnt {
namespace {

using base::bytes::load_le16;
using base::bytes::load_le32;

[[nodiscard]] bool fits(std::size_t at, std::size_t count, std::size_t size) noexcept {
    return at <= size && count <= size - at;
}

[[nodiscard]] ParseResult failure(ErrorCode code, std::size_t at, std::string message) {
    return {std::nullopt, Error{code, at, std::move(message)}};
}

[[nodiscard]] bool multiply(std::size_t left, std::size_t right, std::size_t& result) noexcept {
    if (left != 0 && right > std::numeric_limits<std::size_t>::max() / left)
        return false;
    result = left * right;
    return true;
}

/// Reads the three words common to all layouts after a size check.
[[nodiscard]] Header read_prefix(std::span<const uint8_t> bytes) noexcept {
    Header header;
    header.id_version = load_le32(bytes.data() + offsetof(Header, id_version));
    header.width = load_le32(bytes.data() + offsetof(Header, width));
    header.height = load_le32(bytes.data() + offsetof(Header, height));
    return header;
}

/// Decodes the 64-byte file header; the caller has checked that it fits.
[[nodiscard]] Header read_header(std::span<const uint8_t> bytes) noexcept {
    Header header = read_prefix(bytes);
    header.tile_map_offset = load_le32(bytes.data() + offsetof(Header, tile_map_offset));
    header.attribute_offset = load_le32(bytes.data() + offsetof(Header, attribute_offset));
    header.tile_pixels_offset = load_le32(bytes.data() + offsetof(Header, tile_pixels_offset));
    header.tile_count = load_le32(bytes.data() + offsetof(Header, tile_count));
    header.feature_count = load_le32(bytes.data() + offsetof(Header, feature_count));
    header.feature_offset = load_le32(bytes.data() + offsetof(Header, feature_offset));
    header.sea_level = load_le32(bytes.data() + offsetof(Header, sea_level));
    header.minimap_offset = load_le32(bytes.data() + offsetof(Header, minimap_offset));
    header.minimap_presence_flags =
        load_le32(bytes.data() + offsetof(Header, minimap_presence_flags));
    header.reserved_after_presence_flags =
        load_le32(bytes.data() + offsetof(Header, reserved_after_presence_flags));
    header.reserved_before_legacy_minimap =
        load_le32(bytes.data() + offsetof(Header, reserved_before_legacy_minimap));
    header.legacy_minimap_offset =
        load_le32(bytes.data() + offsetof(Header, legacy_minimap_offset));
    header.legacy_presence_flags =
        load_le32(bytes.data() + offsetof(Header, legacy_presence_flags));
    return header;
}

[[nodiscard]] TileAttr read_tile_attr(std::span<const uint8_t> bytes, std::size_t at) noexcept {
    TileAttr record;
    record.height = bytes[at + offsetof(TileAttr, height)];
    record.feature = load_le16(bytes.data() + at + offsetof(TileAttr, feature));
    record.padding = bytes[at + offsetof(TileAttr, padding)];
    return record;
}

/// Decodes the height, feature and metal of the version 0x1020 cell at `at`.
[[nodiscard]] LegacyTileAttr
read_legacy_tile_attr(std::span<const uint8_t> bytes, std::size_t at) noexcept {
    LegacyTileAttr record;
    record.height = bytes[at + offsetof(LegacyTileAttr, height)];
    record.feature = bytes[at + offsetof(LegacyTileAttr, feature)];
    record.metal = bytes[at + offsetof(LegacyTileAttr, metal)];
    return record;
}

[[nodiscard]] bool read_grid(
    std::span<const uint8_t> bytes,
    std::size_t at,
    std::size_t count,
    std::size_t stride,
    ErrorCode& code,
    std::size_t& where,
    std::string& message
) {
    if (count == 0)
        return true;
    std::size_t bytes_needed = 0;
    if (!multiply(count, stride, bytes_needed) || !fits(at, bytes_needed, bytes.size())) {
        code = ErrorCode::offset_out_of_range;
        where = at;
        message = "TNT section is outside input";
        return false;
    }
    return true;
}

[[nodiscard]] ParseResult failure_at(ErrorCode code, std::size_t at, std::string message) {
    return failure(code, at, std::move(message));
}

/// The attribute cells a side may have: the caller's limit, and never past
/// the absolute cap.
///
/// @param side_limit the caller's limit
/// @return the smaller of the two
[[nodiscard]] uint32_t side_cap(uint32_t side_limit) noexcept {
    return side_limit < limit::attribute_dimension ? side_limit : limit::attribute_dimension;
}

/// Decodes version 0x4000. The caller has checked the input-size limit.
[[nodiscard]] ParseResult parse_kingdoms(std::span<const uint8_t> bytes, uint32_t side_limit) {
    if (!fits(0, sizeof(uint32_t), bytes.size()))
        return failure(ErrorCode::truncated, 0, "truncated TNT header");
    const auto raw_version = load_le32(bytes.data());
    if (raw_version != static_cast<uint32_t>(Version::kingdoms))
        return failure(ErrorCode::unsupported_version, 0, "unsupported TNT version");
    if (!fits(0, layout::kingdoms_header_bytes, bytes.size()))
        return failure(ErrorCode::truncated, 0, "truncated TNT header");

    uint32_t word[layout::kingdoms_header_words];
    for (std::size_t index = 0; index < layout::kingdoms_header_words; ++index)
        word[index] = load_le32(bytes.data() + index * sizeof(uint32_t));

    Map map;
    map.version = Version::kingdoms;
    if (fits(0, layout::header_bytes, bytes.size()))
        map.header = read_header(bytes);
    else
        map.header.id_version = raw_version;

    KingdomsMap kingdoms;
    kingdoms.width = word[1];
    kingdoms.height = word[2];
    kingdoms.sea_level = word[3];
    map.attribute_width = kingdoms.width;
    map.attribute_height = kingdoms.height;
    map.sea_level = kingdoms.sea_level;
    const uint32_t cap = side_cap(side_limit);
    if (kingdoms.width > cap || kingdoms.height > cap) {
        return failure(
            ErrorCode::dimension_limit, sizeof(uint32_t), "TNT attribute dimensions exceed limit"
        );
    }
    std::size_t cell_count = 0;
    if (!multiply(kingdoms.width, kingdoms.height, cell_count) ||
        cell_count > limit::attribute_cells) {
        return failure(
            ErrorCode::dimension_limit, sizeof(uint32_t), "TNT attribute cell count exceeds limit"
        );
    }
    map.tile_width = kingdoms.width / layout::attribute_cells_per_tile_edge;
    map.tile_height = kingdoms.height / layout::attribute_cells_per_tile_edge;
    std::size_t graphic_count = 0;
    if (!multiply(map.tile_width, map.tile_height, graphic_count)) {
        return failure(ErrorCode::dimension_limit, sizeof(uint32_t), "TNT tile grid overflows");
    }
    const auto feature_count = static_cast<std::size_t>(word[7]);
    if (feature_count > limit::features) {
        return failure(
            ErrorCode::count_limit, 7 * sizeof(uint32_t), "TNT feature count exceeds limit"
        );
    }

    ErrorCode code = ErrorCode::none;
    std::size_t where = 0;
    std::string message;
    const auto heights_at = static_cast<std::size_t>(word[4]);
    const auto features_at = static_cast<std::size_t>(word[5]);
    const auto names_at = static_cast<std::size_t>(word[6]);
    const auto textures_at = static_cast<std::size_t>(word[8]);
    const auto columns_at = static_cast<std::size_t>(word[9]);
    const auto rows_at = static_cast<std::size_t>(word[10]);
    if (!read_grid(bytes, heights_at, cell_count, 1, code, where, message) ||
        !read_grid(bytes, features_at, cell_count, sizeof(uint16_t), code, where, message) ||
        !read_grid(
            bytes, names_at, feature_count, layout::feature_record_bytes, code, where, message
        ) ||
        !read_grid(bytes, textures_at, graphic_count, sizeof(uint32_t), code, where, message) ||
        !read_grid(bytes, columns_at, graphic_count, 1, code, where, message) ||
        !read_grid(bytes, rows_at, graphic_count, 1, code, where, message)) {
        return failure_at(code, where, std::move(message));
    }

    if (cell_count != 0) {
        kingdoms.heights.assign(
            bytes.begin() + static_cast<std::ptrdiff_t>(heights_at),
            bytes.begin() + static_cast<std::ptrdiff_t>(heights_at + cell_count)
        );
    }
    kingdoms.feature_cells.resize(cell_count);
    for (std::size_t index = 0; index < cell_count; ++index) {
        kingdoms.feature_cells[index] =
            load_le16(bytes.data() + features_at + index * sizeof(uint16_t));
    }
    map.features.resize(feature_count);
    for (std::size_t index = 0; index < feature_count; ++index) {
        const auto record_at = names_at + index * layout::feature_record_bytes;
        auto& feature = map.features[index];
        std::copy_n(
            bytes.begin() + static_cast<std::ptrdiff_t>(record_at),
            static_cast<std::ptrdiff_t>(layout::feature_record_bytes),
            feature.raw.begin()
        );
        feature.stored_index =
            load_le32(bytes.data() + record_at + offsetof(FeatureDiskRecord, stored_index));
        const auto name_at = record_at + offsetof(FeatureDiskRecord, name);
        const auto name_end = std::find(
            bytes.begin() + static_cast<std::ptrdiff_t>(name_at),
            bytes.begin() + static_cast<std::ptrdiff_t>(name_at + layout::feature_name_bytes),
            uint8_t{0}
        );
        feature.name.assign(bytes.begin() + static_cast<std::ptrdiff_t>(name_at), name_end);
    }
    kingdoms.texture_names.resize(graphic_count);
    for (std::size_t index = 0; index < graphic_count; ++index) {
        kingdoms.texture_names[index] =
            load_le32(bytes.data() + textures_at + index * sizeof(uint32_t));
    }
    if (graphic_count != 0) {
        kingdoms.texture_columns.assign(
            bytes.begin() + static_cast<std::ptrdiff_t>(columns_at),
            bytes.begin() + static_cast<std::ptrdiff_t>(columns_at + graphic_count)
        );
        kingdoms.texture_rows.assign(
            bytes.begin() + static_cast<std::ptrdiff_t>(rows_at),
            bytes.begin() + static_cast<std::ptrdiff_t>(rows_at + graphic_count)
        );
    }

    const auto load_picture = [&](uint32_t offset,
                                  std::optional<Minimap>& out) -> std::optional<ParseResult> {
        if (offset == 0)
            return std::nullopt;
        const auto at = static_cast<std::size_t>(offset);
        if (!fits(at, layout::minimap_header_bytes, bytes.size())) {
            return failure(
                ErrorCode::offset_out_of_range, at, "TNT picture header is outside input"
            );
        }
        Minimap picture;
        picture.width = load_le32(bytes.data() + at);
        picture.height = load_le32(bytes.data() + at + sizeof(uint32_t));
        if (picture.width > limit::minimap_dimension || picture.height > limit::minimap_dimension) {
            return failure(ErrorCode::dimension_limit, at, "TNT picture dimensions exceed limit");
        }
        std::size_t pixels = 0;
        if (!multiply(picture.width, picture.height, pixels) ||
            !fits(at + layout::minimap_header_bytes, pixels, bytes.size())) {
            return failure(
                ErrorCode::offset_out_of_range, at, "TNT picture pixels are outside input"
            );
        }
        picture.palette_indices.assign(
            bytes.begin() + static_cast<std::ptrdiff_t>(at + layout::minimap_header_bytes),
            bytes.begin() + static_cast<std::ptrdiff_t>(at + layout::minimap_header_bytes + pixels)
        );
        out = std::move(picture);
        return std::nullopt;
    };
    if (auto picture = load_picture(word[11], kingdoms.minimap))
        return *picture;
    if (auto picture = load_picture(word[12], kingdoms.full_screen_radar))
        return *picture;
    if (kingdoms.minimap) {
        map.minimap = kingdoms.minimap;
        map.minimap_presence_flags = layout::minimap_present_flag;
    }
    map.kingdoms = std::move(kingdoms);
    return {std::move(map), std::nullopt};
}

} // namespace

std::optional<Header> peek_header(std::span<const uint8_t> bytes) noexcept {
    if (bytes.size() < offsetof(Header, tile_map_offset))
        return std::nullopt;
    const Header header = read_prefix(bytes);
    switch (static_cast<Version>(header.id_version)) {
    case Version::legacy_1020:
    case Version::total_annihilation:
    case Version::kingdoms:
        return header;
    }
    return std::nullopt;
}

ParseResult parse(std::span<const uint8_t> bytes, Accepted accepted, uint32_t side_limit) {
    if (bytes.size() > limit::input_bytes)
        return failure(ErrorCode::input_limit, 0, "TNT input exceeds 256 MiB limit");
    if (accepted == Accepted::kingdoms)
        return parse_kingdoms(bytes, side_limit);
    if (!fits(0, layout::header_bytes, bytes.size()))
        return failure(ErrorCode::truncated, 0, "truncated TNT header");

    Map map;
    map.header = read_header(bytes);
    const auto raw_version = map.header.id_version;
    if (raw_version == static_cast<uint32_t>(Version::total_annihilation)) {
        map.version = Version::total_annihilation;
    } else if (raw_version == static_cast<uint32_t>(Version::legacy_1020)) {
        map.version = Version::legacy_1020;
    } else {
        return failure(ErrorCode::unsupported_version, 0, "unsupported TNT version");
    }
    map.attribute_width = map.header.width;
    map.attribute_height = map.header.height;
    const uint32_t cap = side_cap(side_limit);
    if (map.attribute_width > cap || map.attribute_height > cap) {
        return failure(
            ErrorCode::dimension_limit,
            offsetof(Header, width),
            "TNT attribute dimensions exceed limit"
        );
    }
    std::size_t attribute_count = 0;
    if (!multiply(map.attribute_width, map.attribute_height, attribute_count) ||
        attribute_count > limit::attribute_cells) {
        return failure(
            ErrorCode::dimension_limit,
            offsetof(Header, width),
            "TNT attribute cell count exceeds limit"
        );
    }
    map.tile_width = map.attribute_width / layout::attribute_cells_per_tile_edge;
    map.tile_height = map.attribute_height / layout::attribute_cells_per_tile_edge;
    std::size_t tile_map_count = 0;
    if (!multiply(map.tile_width, map.tile_height, tile_map_count)) {
        return failure(
            ErrorCode::dimension_limit, offsetof(Header, width), "TNT tile grid overflows"
        );
    }
    map.sea_level = map.header.sea_level;
    map.tile_count = map.header.tile_count;
    const auto feature_count = static_cast<std::size_t>(map.header.feature_count);
    if (map.tile_count > limit::tiles || feature_count > limit::features) {
        return failure(
            ErrorCode::count_limit,
            offsetof(Header, tile_count),
            "TNT tile or feature count exceeds limit"
        );
    }

    const auto tile_map_at = static_cast<std::size_t>(map.header.tile_map_offset);
    std::size_t tile_map_bytes = 0;
    if (!multiply(tile_map_count, sizeof(uint16_t), tile_map_bytes) ||
        !fits(tile_map_at, tile_map_bytes, bytes.size())) {
        return failure(
            ErrorCode::offset_out_of_range, tile_map_at, "TNT tile map is outside input"
        );
    }
    map.tile_indices.resize(tile_map_count);
    for (std::size_t index = 0; index < tile_map_count; ++index) {
        map.tile_indices[index] = load_le16(bytes.data() + tile_map_at + index * sizeof(uint16_t));
        if (map.tile_indices[index] >= map.tile_count) {
            return failure(
                ErrorCode::invalid_tile_index,
                tile_map_at + index * sizeof(uint16_t),
                "TNT tile map references a missing tile"
            );
        }
    }

    const auto attribute_at = static_cast<std::size_t>(map.header.attribute_offset);
    const auto attribute_stride = map.version == Version::total_annihilation
                                      ? layout::current_attribute_bytes
                                      : layout::legacy_attribute_bytes;
    std::size_t attribute_bytes = 0;
    if (!multiply(attribute_count, attribute_stride, attribute_bytes) ||
        !fits(attribute_at, attribute_bytes, bytes.size())) {
        return failure(
            ErrorCode::offset_out_of_range, attribute_at, "TNT attributes are outside input"
        );
    }
    map.attributes.resize(attribute_count);
    for (std::size_t index = 0; index < attribute_count; ++index) {
        const auto record_at = attribute_at + index * attribute_stride;
        auto& attribute = map.attributes[index];
        if (map.version == Version::total_annihilation) {
            const auto record = read_tile_attr(bytes, record_at);
            attribute.height = record.height;
            attribute.feature = record.feature;
            attribute.padding = record.padding;
        } else {
            const auto record = read_legacy_tile_attr(bytes, record_at);
            attribute.height = record.height;
            attribute.feature = record.feature;
            attribute.legacy_metal = record.metal;
        }
    }

    const auto tile_pixels_at = static_cast<std::size_t>(map.header.tile_pixels_offset);
    std::size_t tile_pixels_bytes = 0;
    if (!multiply(map.tile_count, layout::tile_bytes, tile_pixels_bytes) ||
        !fits(tile_pixels_at, tile_pixels_bytes, bytes.size())) {
        return failure(
            ErrorCode::offset_out_of_range, tile_pixels_at, "TNT tile pixels are outside input"
        );
    }
    map.tile_palette_indices.assign(
        bytes.begin() + static_cast<std::ptrdiff_t>(tile_pixels_at),
        bytes.begin() + static_cast<std::ptrdiff_t>(tile_pixels_at + tile_pixels_bytes)
    );

    const auto feature_at = static_cast<std::size_t>(map.header.feature_offset);
    std::size_t feature_bytes = 0;
    if (!multiply(feature_count, layout::feature_record_bytes, feature_bytes) ||
        !fits(feature_at, feature_bytes, bytes.size())) {
        return failure(
            ErrorCode::offset_out_of_range, feature_at, "TNT feature records are outside input"
        );
    }
    map.features.resize(feature_count);
    for (std::size_t index = 0; index < feature_count; ++index) {
        const auto record_at = feature_at + index * layout::feature_record_bytes;
        auto& feature = map.features[index];
        std::copy_n(
            bytes.begin() + static_cast<std::ptrdiff_t>(record_at),
            static_cast<std::ptrdiff_t>(layout::feature_record_bytes),
            feature.raw.begin()
        );
        feature.stored_index =
            load_le32(bytes.data() + record_at + offsetof(FeatureDiskRecord, stored_index));
        const auto name_at = record_at + offsetof(FeatureDiskRecord, name);
        const auto name_end = std::find(
            bytes.begin() + static_cast<std::ptrdiff_t>(name_at),
            bytes.begin() + static_cast<std::ptrdiff_t>(name_at + layout::feature_name_bytes),
            uint8_t{0}
        );
        feature.name.assign(bytes.begin() + static_cast<std::ptrdiff_t>(name_at), name_end);
    }

    const auto current = map.version == Version::total_annihilation;
    map.minimap_presence_flags =
        current ? map.header.minimap_presence_flags : map.header.legacy_presence_flags;
    if ((map.minimap_presence_flags & layout::minimap_present_flag) != 0) {
        const auto minimap_at = static_cast<std::size_t>(
            current ? map.header.minimap_offset : map.header.legacy_minimap_offset
        );
        if (!fits(minimap_at, layout::minimap_header_bytes, bytes.size())) {
            return failure(
                ErrorCode::offset_out_of_range, minimap_at, "TNT minimap header is outside input"
            );
        }
        Minimap minimap;
        minimap.width = load_le32(bytes.data() + minimap_at + offsetof(MinimapHeader, width));
        minimap.height = load_le32(bytes.data() + minimap_at + offsetof(MinimapHeader, height));
        if (minimap.width > limit::minimap_dimension || minimap.height > limit::minimap_dimension) {
            return failure(
                ErrorCode::dimension_limit, minimap_at, "TNT minimap dimensions exceed limit"
            );
        }
        std::size_t minimap_pixels = 0;
        if (!multiply(minimap.width, minimap.height, minimap_pixels) ||
            !fits(minimap_at + layout::minimap_header_bytes, minimap_pixels, bytes.size())) {
            return failure(
                ErrorCode::offset_out_of_range, minimap_at, "TNT minimap pixels are outside input"
            );
        }
        minimap.palette_indices.assign(
            bytes.begin() + static_cast<std::ptrdiff_t>(minimap_at + layout::minimap_header_bytes),
            bytes.begin() + static_cast<std::ptrdiff_t>(
                                minimap_at + layout::minimap_header_bytes + minimap_pixels
                            )
        );
        map.minimap = std::move(minimap);
    }
    return {std::move(map), std::nullopt};
}

RenderResult render_palette_indices(const Map& map) {
    if (map.version == Version::kingdoms) {
        return {
            std::nullopt,
            Error{ErrorCode::unsupported_version, 0, "Kingdoms maps have no tile mosaic"}
        };
    }
    const auto width = static_cast<std::size_t>(map.tile_width) * layout::tile_edge_pixels;
    const auto height = static_cast<std::size_t>(map.tile_height) * layout::tile_edge_pixels;
    std::size_t pixel_count = 0;
    if (!multiply(width, height, pixel_count) || pixel_count > limit::rendered_pixels ||
        width > std::numeric_limits<uint32_t>::max() ||
        height > std::numeric_limits<uint32_t>::max()) {
        return {
            std::nullopt,
            Error{ErrorCode::render_limit, 0, "expanded TNT terrain exceeds render limit"}
        };
    }
    const auto tile_count = static_cast<std::size_t>(map.tile_width) * map.tile_height;
    if (map.tile_indices.size() != tile_count ||
        map.tile_palette_indices.size() !=
            static_cast<std::size_t>(map.tile_count) * layout::tile_bytes) {
        return {
            std::nullopt,
            Error{ErrorCode::count_limit, 0, "TNT model arrays do not match dimensions"}
        };
    }
    TerrainIndices output{
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height),
        std::vector<uint8_t>(pixel_count)
    };
    for (std::size_t tile_y = 0; tile_y < map.tile_height; ++tile_y) {
        for (std::size_t tile_x = 0; tile_x < map.tile_width; ++tile_x) {
            const auto tile_index = map.tile_indices[tile_y * map.tile_width + tile_x];
            if (tile_index >= map.tile_count) {
                return {
                    std::nullopt,
                    Error{ErrorCode::invalid_tile_index, 0, "TNT model references a missing tile"}
                };
            }
            const auto source_at = static_cast<std::size_t>(tile_index) * layout::tile_bytes;
            for (std::size_t row = 0; row < layout::tile_edge_pixels; ++row) {
                const auto destination_at = (tile_y * layout::tile_edge_pixels + row) * width +
                                            tile_x * layout::tile_edge_pixels;
                std::copy_n(
                    map.tile_palette_indices.begin() +
                        static_cast<std::ptrdiff_t>(source_at + row * layout::tile_edge_pixels),
                    static_cast<std::ptrdiff_t>(layout::tile_edge_pixels),
                    output.palette_indices.begin() + static_cast<std::ptrdiff_t>(destination_at)
                );
            }
        }
    }
    return {std::move(output), std::nullopt};
}

std::vector<FeaturePlacement> feature_placements(const Map& map) {
    std::vector<FeaturePlacement> placements;
    if (map.kingdoms) {
        const auto& cells = map.kingdoms->feature_cells;
        if (map.attribute_width == 0 ||
            cells.size() != static_cast<std::size_t>(map.attribute_width) * map.attribute_height) {
            return placements;
        }
        for (std::size_t index = 0; index < cells.size(); ++index) {
            const auto feature = cells[index];
            if (feature >= value::kingdoms_feature_index_limit || feature >= map.features.size())
                continue;
            placements.push_back(
                {static_cast<uint32_t>(index % map.attribute_width),
                 static_cast<uint32_t>(index / map.attribute_width),
                 feature}
            );
        }
        return placements;
    }
    if (map.attribute_width == 0 ||
        map.attributes.size() !=
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height) {
        return placements;
    }
    for (std::size_t index = 0; index < map.attributes.size(); ++index) {
        const auto feature = map.attributes[index].feature;
        const auto sentinel_floor = map.version == Version::total_annihilation
                                        ? value::current_feature_sentinel_floor
                                        : value::legacy_feature_sentinel_floor;
        if (feature >= sentinel_floor || feature >= map.features.size())
            continue;
        placements.push_back(
            {static_cast<uint32_t>(index % map.attribute_width),
             static_cast<uint32_t>(index / map.attribute_width),
             feature}
        );
    }
    return placements;
}

int32_t map_file_memory_class(int32_t file_bytes) noexcept {
    if (file_bytes < file_memory::class_16_below)
        return file_memory::class_16;
    if (file_bytes < file_memory::class_24_below)
        return file_memory::class_24;
    if (file_bytes < file_memory::class_32_below)
        return file_memory::class_32;
    if (file_bytes < file_memory::class_48_below)
        return file_memory::class_48;
    // At least class_128_at gives 128, else 64: (flag - 1) & upper_mask, plus upper_bias.
    const auto at_least_12mib = file_bytes >= file_memory::class_128_at ? 1 : 0;
    return ((at_least_12mib - 1) & file_memory::upper_mask) + file_memory::upper_bias;
}

bool load_radar_picture(
    const MapFileReader& file, RadarPicture& picture, int32_t* map_width, int32_t* map_height
) {
    picture = {};
    uint8_t bytes[layout::header_bytes];
    if (file.read == nullptr || !file.read(file.context, 0, bytes, sizeof bytes))
        return false;
    const Header header = read_header(bytes);
    if (header.id_version == static_cast<uint32_t>(Version::kingdoms)) {
        if (map_width != nullptr && map_height != nullptr) {
            *map_width = static_cast<int32_t>(header.width);
            *map_height = static_cast<int32_t>(header.height);
        }
        return false;
    }
    bool loaded = false;
    uint8_t extent[layout::minimap_header_bytes];
    if ((header.minimap_presence_flags & layout::minimap_present_flag) != 0 &&
        file.read(file.context, header.minimap_offset, extent, sizeof extent)) {
        const MinimapHeader size{
            load_le32(extent + offsetof(MinimapHeader, width)),
            load_le32(extent + offsetof(MinimapHeader, height))
        };
        // The pixels follow the minimap's 8-byte header: the whole of them
        // must lie within the 32-bit offsets a map file is read at.
        const uint64_t pixel_count = uint64_t{size.width} * size.height;
        const uint64_t pixels_end = uint64_t{header.minimap_offset} + sizeof extent + pixel_count;
        if (size.width <= limit::minimap_dimension && size.height <= limit::minimap_dimension &&
            pixels_end <= UINT32_MAX) {
            picture.width = static_cast<int32_t>(size.width);
            picture.height = static_cast<int32_t>(size.height);
            picture.pixels.resize(static_cast<std::size_t>(pixel_count));
            loaded = picture.pixels.empty() ||
                     file.read(
                         file.context,
                         header.minimap_offset + static_cast<uint32_t>(sizeof extent),
                         picture.pixels.data(),
                         static_cast<uint32_t>(picture.pixels.size())
                     );
            if (!loaded)
                picture = {};
        }
    }
    if (map_width != nullptr && map_height != nullptr) {
        *map_width = static_cast<int32_t>(header.width);
        *map_height = static_cast<int32_t>(header.height);
    }
    return loaded;
}

std::string describe_kingdoms(
    const Map& map, std::size_t file_bytes, std::string_view path, std::string_view kingdom
) {
    const uint32_t width = map.kingdoms ? map.kingdoms->width : map.attribute_width;
    const uint32_t height = map.kingdoms ? map.kingdoms->height : map.attribute_height;
    const uint32_t graphic_width = width / layout::attribute_cells_per_tile_edge;
    const uint32_t graphic_height = height / layout::attribute_cells_per_tile_edge;
    const uint32_t pixel_width =
        graphic_width * static_cast<uint32_t>(layout::kingdoms_graphic_unit_pixels);
    const uint32_t pixel_height =
        graphic_height * static_cast<uint32_t>(layout::kingdoms_graphic_unit_pixels);
    uint32_t minimap_width = 0;
    uint32_t minimap_height = 0;
    if (map.kingdoms && map.kingdoms->minimap) {
        minimap_width = map.kingdoms->minimap->width;
        minimap_height = map.kingdoms->minimap->height;
    }

    std::size_t placements = 0;
    std::vector<int> counts(map.features.size(), 0);
    if (map.kingdoms && width != 0 &&
        map.kingdoms->feature_cells.size() == static_cast<std::size_t>(width) * height) {
        for (const auto cell : map.kingdoms->feature_cells) {
            if (cell >= value::kingdoms_summary_placement_limit)
                continue;
            ++placements;
            if (cell < counts.size())
                ++counts[static_cast<std::size_t>(cell)];
        }
    }

    std::ostringstream out;
    out << "TNT File: " << path << '\n';
    out << "File Size: " << file_bytes << " bytes\n\n";
    out << "Header (TA: Kingdoms variant):\n";
    // Every line below is far shorter than the buffer: numbers, and a
    // feature name of at most 128 bytes.
    const auto append_formatted = [&out](const char* format, auto... args) {
        char line[512];
        const int written = std::snprintf(line, sizeof line, format, args...);
        if (written < 0)
            return;
        out.write(
            line, std::min<std::streamsize>(written, static_cast<std::streamsize>(sizeof line - 1))
        );
    };
    append_formatted(
        "  IDVersion:   0x%X (%s)\n",
        static_cast<unsigned>(map.header.id_version),
        "TA: Kingdoms only; Total Annihilation cannot load it"
    );
    append_formatted("  Width:       %u DataUnits (%u px)\n", width, pixel_width);
    append_formatted("  Height:      %u DataUnits (%u px)\n", height, pixel_height);
    append_formatted("  Minimap:     %ux%u\n", minimap_width, minimap_height);
    if (!kingdom.empty())
        out << "  Kingdom:     " << kingdom << " (terrain/minimap palette)\n";
    append_formatted("  Heightmap:   %ux%u DataUnits\n", width, height);
    append_formatted(
        "  Terrain:     %ux%u Graphic Units (texture-mapped, %ux%u px)\n",
        graphic_width,
        graphic_height,
        pixel_width,
        pixel_height
    );
    append_formatted(
        "  Features:    %zu in table, %zu placements\n", map.features.size(), placements
    );

    if (!map.features.empty() && placements > 0) {
        struct Row {
            int index = 0;
            int count = 0;
        };

        std::vector<Row> ranked;
        for (std::size_t index = 0; index < counts.size(); ++index) {
            if (counts[index] > 0)
                ranked.push_back(Row{static_cast<int>(index), counts[index]});
        }
        std::stable_sort(ranked.begin(), ranked.end(), [](const Row& left, const Row& right) {
            if (left.count != right.count)
                return left.count > right.count;
            return left.index < right.index;
        });
        const auto shown = std::min<std::size_t>(10, ranked.size());
        out << "\nTop features:\n";
        for (std::size_t index = 0; index < shown; ++index) {
            append_formatted(
                "  [%3d] %-20s  count=%d\n",
                ranked[index].index,
                map.features[static_cast<std::size_t>(ranked[index].index)].name.c_str(),
                ranked[index].count
            );
        }
    }

    return out.str();
}

} // namespace oa::formats::tnt
