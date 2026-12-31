// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "map_folder.hpp"

#include "files.hpp"
#include "pack_names.hpp"
#include "package_entries.hpp"

#include "oa/app/package_install.hpp"
#include "oa/formats/png.hpp"

#include <algorithm>
#include <array>
#include <exception>
#include <limits>
#include <system_error>
#include <utility>

namespace oa::tool {

namespace fs = std::filesystem;
namespace install = oa::app::package_install;
namespace map_fit = oa::data::map_fit;
namespace tdf = oa::formats::tdf;
namespace tnt = oa::formats::tnt;
namespace png = oa::formats::png;

using detail::bytes_before;
using detail::folded;
using detail::Omit;
using detail::omit_of;
using detail::relative_of;
using detail::utf8_of;

uint32_t map_side(uint32_t attribute_cells) {
    const uint32_t side = attribute_cells / 32;
    return side < 1 ? 1 : side;
}

uint64_t open_read(const fs::path& path, FilePos& file) {
    file.stream = oa::platform::open_file(path, "rb");
    if (file.stream == nullptr)
        throw Failure("cannot read " + utf8_of(path));
    file.files = oa::platform::stdio_files();
    auto* handle = reinterpret_cast<oa::platform::FileHandle*>(file.stream);
    if (file.files.seek(nullptr, handle, 0, oa::platform::SeekOrigin::end) != 0)
        throw Failure("cannot read " + utf8_of(path));
    const int64_t end = file.files.tell(nullptr, handle);
    if (end < 0)
        throw Failure("cannot read " + utf8_of(path));
    if (file.files.seek(nullptr, handle, 0, oa::platform::SeekOrigin::begin) != 0)
        throw Failure("cannot read " + utf8_of(path));
    return static_cast<uint64_t>(end);
}

std::map<std::string, Source> index_folder(const fs::path& folder) {
    std::error_code error;
    const fs::file_status root = fs::symlink_status(folder, error);
    if (error)
        throw Failure("cannot read the folder: " + error.message());
    if (install::is_link_or_junction(folder))
        throw Failure("the folder is a link");
    if (!fs::is_directory(root))
        throw Failure("the folder is not a folder");

    std::map<std::string, Source> files;
    fs::recursive_directory_iterator cursor(folder, fs::directory_options::none, error);
    if (error)
        throw Failure("cannot read the folder: " + error.message());
    const fs::recursive_directory_iterator end;
    while (cursor != end) {
        const fs::directory_entry& entry = *cursor;
        const std::string relative = relative_of(folder, entry.path());
        if (install::is_link_or_junction(entry.path()))
            throw Failure("the folder holds a link: " + relative);
        const fs::file_status status = entry.symlink_status(error);
        if (error)
            throw Failure("cannot read " + relative + ": " + error.message());
        const bool directory = fs::is_directory(status);
        if (!directory && !fs::is_regular_file(status))
            throw Failure("the folder holds a special file: " + relative);
        const Omit omit = omit_of(relative);
        if (omit == Omit::tree)
            cursor.disable_recursion_pending();
        if (omit == Omit::none && !directory) {
            const auto size = entry.file_size(error);
            if (error)
                throw Failure("cannot read " + relative + ": " + error.message());
            const std::string key = folded(relative);
            const auto clash = files.find(key);
            if (clash != files.end())
                throw Failure(
                    "the folder holds two names that differ only in case: " + clash->second.name +
                    " and " + relative
                );
            Source source;
            source.name = relative;
            source.path = entry.path();
            source.bytes = static_cast<uint64_t>(size);
            files.emplace(key, std::move(source));
        }
        cursor.increment(error);
        if (error)
            throw Failure("cannot read the folder: " + error.message());
    }
    return files;
}

const Source*
find_source(const std::map<std::string, Source>& files, std::string_view folded_path) {
    const auto found = files.find(std::string{folded_path});
    return found == files.end() ? nullptr : &found->second;
}

bool kingdoms_terrain(std::span<const uint8_t> bytes) {
    return map_fit::first_word(bytes) == static_cast<uint32_t>(tnt::Version::kingdoms);
}

std::map<std::string, Section> feature_index(
    const std::map<std::string, Source>& files, std::vector<tdf::OwnedDocument>& documents
) {
    std::vector<const Source*> td_files;
    for (const auto& [key, source] : files) {
        if (key.starts_with("features/") && key.ends_with(".tdf"))
            td_files.push_back(&source);
    }
    documents.reserve(td_files.size());
    std::map<std::string, Section> sections;
    for (const Source* source : td_files) {
        const std::vector<uint8_t> bytes = read_file(source->path);
        const std::string text(bytes.begin(), bytes.end());
        tdf::OwnedDocument document;
        tdf::ParseError error{};
        if (!document.parse(text, &error))
            throw Failure(source->name + " could not be read: " + tdf::describe(error));
        documents.push_back(std::move(document));
        const tdf::Block* root = documents.back().root();
        for (uint32_t index = 0; index < tdf::child_count(root); ++index) {
            const tdf::Block* child = tdf::child_at(root, index);
            if (child == nullptr || child->name == nullptr || child->name[0] == '\0')
                continue;
            const std::string name = child->name;
            const std::string key = folded(name);
            const auto existing = sections.find(key);
            if (existing != sections.end())
                throw Failure(
                    "the feature '" + name + "' is defined in " + existing->second.file + " and " +
                    source->name
                );
            sections.emplace(key, Section{name, source->name, child});
        }
    }
    return sections;
}

void add_need(std::vector<std::string>& needs, std::string name) {
    const std::string key = folded(name);
    for (const std::string& have : needs)
        if (folded(have) == key)
            return;
    needs.push_back(std::move(name));
}

void add_file(std::map<std::string, std::string>& files, const std::string& path) {
    files.emplace(folded(path), path);
}

void walk_uses(
    const map_fit::MapUses& uses,
    const std::map<std::string, Section>& sections,
    const std::map<std::string, Source>& sources,
    std::map<std::string, std::string>& files,
    std::vector<std::string>& needs
) {
    std::vector<std::string> pending = uses.features;
    std::vector<std::string> seen;
    for (std::size_t at = 0; at < pending.size(); ++at) {
        const std::string name = pending[at];
        const std::string key = folded(name);
        bool again = false;
        for (const std::string& earlier : seen) {
            if (earlier == key)
                again = true;
        }
        if (again)
            continue;
        seen.push_back(key);
        const auto section = sections.find(key);
        if (section == sections.end()) {
            add_need(needs, name);
            continue;
        }
        add_file(files, section->second.file);
        const map_fit::SectionReferences references =
            map_fit::references_of(*section->second.block);
        const auto take_file = [&](const std::string& path) {
            if (path.empty())
                return;
            if (const Source* source = find_source(sources, folded(path)))
                add_file(files, source->name);
            else
                add_need(needs, path);
        };
        take_file(references.gaf);
        take_file(references.model);
        if (!references.burn_weapon.empty())
            add_need(needs, references.burn_weapon);
        for (const std::string& link : references.features)
            pending.push_back(link);
    }
    for (const std::string& unit : uses.units)
        add_need(needs, unit);
}

void sort_needs(std::vector<std::string>& needs) {
    std::sort(needs.begin(), needs.end(), [](const std::string& left, const std::string& right) {
        const std::string folded_left = folded(left);
        const std::string folded_right = folded(right);
        if (folded_left != folded_right)
            return bytes_before(folded_left, folded_right);
        return bytes_before(left, right);
    });
}

std::optional<Crop>
crop_minimap(const tnt::Minimap& minimap, uint32_t attribute_width, uint32_t attribute_height) {
    if (minimap.width == 0 || minimap.height == 0)
        return std::nullopt;
    if (minimap.palette_indices.size() < uint64_t{minimap.width} * minimap.height)
        return std::nullopt;
    const int64_t world_width = int64_t{attribute_width} * 16;
    const int64_t world_height = int64_t{attribute_height} * 16;
    const int64_t playable_width = world_width - 32;
    const int64_t playable_height = world_height - 128;
    if (playable_width <= 0 || playable_height <= 0)
        return std::nullopt;
    int64_t used_width = minimap.width;
    int64_t used_height = minimap.height;
    if (playable_width >= playable_height)
        used_height = int64_t{minimap.height} * playable_height / playable_width;
    else
        used_width = int64_t{minimap.width} * playable_width / playable_height;
    if (used_width < 1 || used_height < 1)
        return std::nullopt;
    if (used_width > minimap.width)
        used_width = minimap.width;
    if (used_height > minimap.height)
        used_height = minimap.height;
    Crop crop;
    crop.width = static_cast<uint32_t>(used_width);
    crop.height = static_cast<uint32_t>(used_height);
    crop.pixels.resize(static_cast<std::size_t>(crop.width) * crop.height);
    for (uint32_t row = 0; row < crop.height; ++row) {
        const uint8_t* from =
            minimap.palette_indices.data() + static_cast<std::size_t>(row) * minimap.width;
        uint8_t* to = crop.pixels.data() + static_cast<std::size_t>(row) * crop.width;
        std::copy_n(from, crop.width, to);
    }
    return crop;
}

std::vector<uint8_t> load_palette(oa::AssetStore& store) {
    try {
        const oa::AssetData data = store.read("palettes/palette.pal");
        if (data.bytes.size() != oa::PaletteBytes{}.size())
            throw Failure("palettes/palette.pal is not a palette of 256 colours");
        return data.bytes;
    } catch (const Failure&) {
        throw;
    } catch (const std::exception& error) {
        throw Failure(std::string("the game's palette could not be read: ") + error.what());
    }
}

std::vector<uint8_t> load_kingdom_palette(oa::AssetStore& store, const std::string& kingdom) {
    const std::string path = "palettes/" + kingdom + ".pcx";
    try {
        const oa::AssetData data = store.read(path);
        const auto decoded = oa::decode_pcx(data.bytes);
        if (!decoded.ok() || !decoded.value || !decoded.value->palette)
            throw Failure(path + " is not a palette");
        const oa::PaletteBytes& colours = *decoded.value->palette;
        return {colours.begin(), colours.end()};
    } catch (const Failure&) {
        throw;
    } catch (const std::exception& error) {
        throw Failure(path + " could not be read: " + error.what());
    }
}

std::vector<uint8_t>
preview_png(const std::vector<uint8_t>& palette, const Crop& crop, const std::string& stem) {
    std::array<png::Rgb, oa::palette_color_count> colours{};
    for (std::size_t index = 0; index < colours.size(); ++index) {
        colours[index].r = palette[index * oa::palette_entry_bytes];
        colours[index].g = palette[index * oa::palette_entry_bytes + 1];
        colours[index].b = palette[index * oa::palette_entry_bytes + 2];
    }
    png::Header header{};
    header.width = crop.width;
    header.height = crop.height;
    header.bit_depth = 8;
    header.color_type = png::ColorType::palette;
    header.interlace = png::Interlace::none;
    png::Image image{};
    image.header = header;
    image.palette = colours;
    image.rows = crop.pixels;
    std::vector<uint8_t> encoded;
    if (!png::write(image, &encoded))
        throw Failure("the preview for " + stem + " could not be written");
    return encoded;
}

} // namespace oa::tool
