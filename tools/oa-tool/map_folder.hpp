// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The folder a map pack or a campaign is packed from: its files, the feature
// sections they define, what one map uses of them, and the pictures drawn
// from a map's own minimap.
#pragma once

#include "command.hpp"

#include "oa/data/map_fit/map_fit.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::tool {

/// One regular file in the source folder.
struct Source {
    std::string name;           ///< path inside the folder, '/' between parts
    std::filesystem::path path; ///< where its bytes are read
    uint64_t bytes{};           ///< uncompressed size
};

/// The minimap share a preview keeps, at the minimap's own resolution.
struct Crop {
    uint32_t width{};
    uint32_t height{};
    std::vector<uint8_t> pixels;
};

/// A file opened for a positioned read or write.
struct FilePos {
    std::FILE* stream{};
    oa::platform::Files files{};

    FilePos() = default;
    FilePos(const FilePos&) = delete;
    FilePos& operator=(const FilePos&) = delete;

    /// Closes the file.
    ~FilePos() {
        if (stream != nullptr)
            std::fclose(stream);
    }
};

/// One feature section and the file that defined it.
struct Section {
    std::string name;
    std::string file;
    const oa::formats::tdf::Block* block{};
};

/// Returns a map side in the game's units of 512 pixels, at least 1.
[[nodiscard]] uint32_t map_side(uint32_t attribute_cells);

/// Opens a file for reading and measures it.
[[nodiscard]] uint64_t open_read(const std::filesystem::path& path, FilePos& file);

/// Indexes the folder's regular files, refusing a link, a special file or a case clash.
[[nodiscard]] std::map<std::string, Source> index_folder(const std::filesystem::path& folder);

/// Finds a source file by its folded path.
[[nodiscard]] const Source*
find_source(const std::map<std::string, Source>& files, std::string_view folded_path);

/// Tells whether a terrain file is version 0x4000.
///
/// @param bytes the file
/// @return true when the first word is that version
[[nodiscard]] bool kingdoms_terrain(std::span<const uint8_t> bytes);

/// Parses every feature TDF once. A section defined twice stops the pack.
[[nodiscard]] std::map<std::string, Section> feature_index(
    const std::map<std::string, Source>& files,
    std::vector<oa::formats::tdf::OwnedDocument>& documents
);

/// Notes a name the game must supply, keeping the first spelling.
void add_need(std::vector<std::string>& needs, std::string name);

/// Remembers a file the map loads, once.
void add_file(std::map<std::string, std::string>& files, const std::string& path);

/// Walks the feature names a map places and fills its files and its needs.
void walk_uses(
    const oa::data::map_fit::MapUses& uses,
    const std::map<std::string, Section>& sections,
    const std::map<std::string, Source>& sources,
    std::map<std::string, std::string>& files,
    std::vector<std::string>& needs
);

/// Sorts needs by folded path, then by the spelling first kept.
void sort_needs(std::vector<std::string>& needs);

/// Returns the minimap share the game's map pictures show, from the top-left.
[[nodiscard]] std::optional<Crop> crop_minimap(
    const oa::formats::tnt::Minimap& minimap, uint32_t attribute_width, uint32_t attribute_height
);

/// Reads palettes/palette.pal. The file itself is never packed.
///
/// @param store the game
/// @return 256 colours, four bytes each
[[nodiscard]] std::vector<uint8_t> load_palette(oa::AssetStore& store);

/// Reads one kingdom's palette picture. The file itself is never packed.
///
/// @param store the game
/// @param kingdom the kingdom's name, with no slash
/// @return 256 colours, four bytes each
[[nodiscard]] std::vector<uint8_t>
load_kingdom_palette(oa::AssetStore& store, const std::string& kingdom);

/// Writes one minimap share as an 8-bit palette PNG.
[[nodiscard]] std::vector<uint8_t>
preview_png(const std::vector<uint8_t>& palette, const Crop& crop, const std::string& stem);

} // namespace oa::tool
