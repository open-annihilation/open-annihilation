// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads and draws the selected map's overview.
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include "oa/base/text.hpp"
#include "oa/data/limits.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>

namespace oa::kingdoms::ui::screens_skirmish {
namespace {

/// The sample a page leaves where a picture does not draw.
constexpr uint16_t kPageClear = 0x7c1f;
/// A stored sample of this index is left clear, so the page shows through.
constexpr uint8_t kOpenIndex = 9;

using ColourRamp = std::array<uint16_t, std::tuple_size_v<present::terrain::GroundPalette> / 3>;

ColourRamp opaque_colours(const present::terrain::GroundPalette& colours) {
    ColourRamp ramp{};
    for (size_t i = 0; i < ramp.size(); ++i)
        ramp[i] =
            present::palette::pack_opaque(colours[3 * i], colours[3 * i + 1], colours[3 * i + 2]);
    return ramp;
}

} // namespace

void Preview::read(
    const AssetStore& store,
    const std::string& name,
    const oa::data::limits::MapSide* map_side,
    const std::filesystem::path& downloads
) {
    *this = {};
    const std::string stem = "maps/" + name;
    auto header = store.read_if_present(stem + ".ota");
    std::optional<AssetData> terrain;
    if (!header && !read_map_package(store, "kmap/" + name, header, terrain).empty())
        return;
    std::string base;
    if (!header && !read_map_package_file(store, name, downloads, base, header, terrain).empty())
        return;
    if (!header)
        return;
    const auto& data = header->bytes;
    const auto parsed =
        formats::ota::parse({reinterpret_cast<const char*>(data.data()), data.size()});
    if (!parsed.ok())
        return;
    description = language::wording(nullptr, parsed.metadata->mission_description.c_str());
    if (parsed.metadata->kingdoms_map) {
        for (const auto& marker : parsed.metadata->kingdoms_map->specials) {
            constexpr std::string_view prefix = "startpos";
            const std::string_view kind = marker.special_what;
            if (kind.size() > prefix.size() &&
                oa::base::text::iequals(kind.substr(0, prefix.size()), prefix))
                ++capacity;
        }
    }
    const auto file = store.read_if_present("palettes/" + parsed.metadata->kingdom + ".pcx");
    if (!file)
        return;
    const auto palette = present::terrain::ground_palette(file->bytes);
    if (!terrain)
        terrain = store.read_if_present(stem + ".tnt");
    if (!palette || !terrain)
        return;
    auto map = formats::tnt::parse(
        terrain->bytes,
        formats::tnt::Accepted::kingdoms,
        oa::data::limits::played_map_side(map_side)
    );
    if (!map.ok() && map.error->code == formats::tnt::ErrorCode::dimension_limit) {
        description = std::string(oa::data::limits::oversized_map_sentence);
        return;
    }
    if (map.ok() && map.map->minimap) {
        // Omit the two border columns and the eight rows outside play.
        columns = static_cast<int32_t>(map.map->attribute_width) - 2;
        rows = static_cast<int32_t>(map.map->attribute_height) - 8;
        image = std::move(*map.map->minimap);
        colours = *palette;
    }
}

void Preview::draw(present::surface::Frame& frame, const formats::gui::Widget& box) const {
    if (!image.width || !image.height || columns <= 0 || rows <= 0 || box.width <= 0 ||
        box.height <= 0 || box.x < 0 || box.y < 0 || box.x > frame.width() - box.width ||
        box.y > frame.height() - box.height)
        return;
    const auto longest = std::max(columns, rows);
    const auto fit = [longest](int32_t size, int32_t extent) {
        return std::max(1, static_cast<int32_t>(int64_t{size} * extent / longest));
    };
    const auto width = fit(box.width, columns);
    const auto height = fit(box.height, rows);
    const auto source_width = static_cast<int32_t>(image.width);
    const auto source_height = static_cast<int32_t>(image.height);
    constexpr uint16_t black = 0x8000;
    for (int32_t y = box.y; y < box.y + box.height; ++y)
        std::fill_n(frame.pixels() + y * frame.stride() + box.x, box.width, black);
    present::blit::Draw area{};
    area.dest_x = box.x + (box.width - width) / 2;
    area.dest_y = box.y + (box.height - height) / 2;
    // The textured quad ends at its last column, which is exclusive.
    area.dest_right = area.dest_x + width - 1;
    area.dest_bottom = area.dest_y + height;
    area.x_step = ((fit(source_width, columns) - 1) << 16) / width;
    area.y_step = ((fit(source_height, rows) - 1) << 16) / height;
    const ColourRamp ramp = opaque_colours(colours);
    present::blit::scale_picture(
        frame,
        {source_width, source_height, nullptr, image.palette_indices.data(), ramp.data()},
        area
    );
}

void Preview::place(uint16_t* samples, int32_t width, int32_t height) const {
    if (samples == nullptr || width < 1 || height < 1)
        return;
    std::fill_n(samples, static_cast<size_t>(width) * static_cast<size_t>(height), kPageClear);
    if (image.width == 0 || image.height == 0 || image.palette_indices.empty())
        return;
    const ColourRamp ramp = opaque_colours(colours);
    const auto shown_columns = std::min(width, static_cast<int32_t>(image.width));
    const auto shown_rows = std::min(height, static_cast<int32_t>(image.height));
    const auto stored = static_cast<int32_t>(image.palette_indices.size());
    for (int32_t y = 0; y < shown_rows; ++y) {
        for (int32_t x = 0; x < shown_columns; ++x) {
            const auto at = y * static_cast<int32_t>(image.width) + x;
            if (at < 0 || at >= stored)
                continue;
            const auto index = image.palette_indices[static_cast<size_t>(at)];
            if (index == kOpenIndex)
                continue;
            samples[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
                ramp[index];
        }
    }
}

} // namespace oa::kingdoms::ui::screens_skirmish
