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
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace oa::kingdoms::ui::screens_skirmish {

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
    description = parsed.metadata->mission_description;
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
    std::array<uint16_t, std::tuple_size_v<present::terrain::GroundPalette> / 3> ramp{};
    for (size_t i = 0; i < ramp.size(); ++i)
        ramp[i] =
            present::palette::pack_opaque(colours[3 * i], colours[3 * i + 1], colours[3 * i + 2]);
    present::blit::scale_picture(
        frame,
        {source_width, source_height, nullptr, image.palette_indices.data(), ramp.data()},
        area
    );
}

} // namespace oa::kingdoms::ui::screens_skirmish
