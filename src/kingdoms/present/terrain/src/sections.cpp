// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/sim/scenario/mission_files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace oa::kingdoms::present::terrain {
namespace {

constexpr int32_t dds_capability = 12;
constexpr int32_t terrain_state = 41;
constexpr int32_t indexed_format = 6;
constexpr int32_t pixel_to_square_shift = 5;   // 32 pixels per graphic square
constexpr int32_t square_to_section_shift = 3; // eight squares per section
constexpr uint16_t double_period = 512;
constexpr int32_t cells_per_square = 2;
constexpr uint32_t full_percent = 100;
constexpr size_t section_limit = size_t{1} << 16; // a texel names its section in 16 bits

using core::require_hook;

/// Reports a broken storage or asset contract before touching the missing data.
[[noreturn]] void fail(const char* message) {
    std::fprintf(stderr, "terrain: %s\n", message);
    std::abort();
}

/// Reads the header of an owned surface.
core::PictureSurface header(const core::ImageBuffers& images, oa_ref32 block) {
    core::PictureSurface picture{};
    std::memcpy(&picture, images.bytes(block).data(), sizeof picture);
    return picture;
}

/// Reserves the header and contiguous rows as one block.
oa_ref32 make_surface(
    int32_t width, int32_t height, core::ImageBuffers& images, const core::PictureAccess& access
) {
    require_hook(access.refer, "picture pixel reference", core::not_implemented);
    const auto area = static_cast<uint64_t>(width) * static_cast<uint64_t>(height);
    const auto size = sizeof(core::PictureSurface) + area;
    if (size > UINT32_MAX)
        fail("picture too large");
    const auto block = images.allocate(static_cast<size_t>(size));
    auto* bytes = images.bytes(block).data();
    core::PictureSurface picture{};
    core::init_surface(picture, width, height, width, bytes + sizeof picture, access);
    std::memcpy(bytes, &picture, sizeof picture);
    return block;
}

/// Rounds a picture edge up to the next complete section.
int32_t padded(int32_t edge) {
    const auto end = static_cast<int32_t>(static_cast<uint32_t>(edge) + (section_pixels - 1));
    return end / section_pixels * section_pixels;
}

/// Reads a kingdom palette once, before the first graphic cell.
GroundPalette
colours(const AssetStore& assets, const sim::scenario::mission_state::Mission& mission) {
    const auto* kingdom = sim::scenario::mission_files::map_get_mission_name(mission);
    const auto file = assets.read_if_present(std::string("palettes/") + kingdom + ".pcx");
    if (!file)
        fail("missing kingdom palette");
    const auto palette = ground_palette(file->bytes);
    if (!palette)
        fail("invalid kingdom palette");
    return *palette;
}

/// Copies a decoded plane into the picture that owns it for the upload.
oa_ref32 indexed_picture(
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    core::ImageBuffers& images,
    const core::PictureAccess& access
) {
    const auto block =
        make_surface(static_cast<int32_t>(width), static_cast<int32_t>(height), images, access);
    const auto rows = images.bytes(block).subspan(sizeof(core::PictureSurface));
    std::memcpy(rows.data(), pixels.data(), rows.size());
    return block;
}

/// Tries the indexed PCX when the JPEG is absent or cannot be drawn.
///
/// @param[out] sheet the picture, whose name is left alone
/// @return false when the game has no such picture
bool read_picture(
    const AssetStore& assets, const char* stem, const GroundPalette& palette, GroundSheet& sheet
) {
    if (auto file = assets.read_if_present(std::string(stem) + ".jpg")) {
        auto decoded = formats::jpeg::decode(file->bytes, palette);
        if (decoded.error == formats::jpeg::Error::none) {
            sheet.width = decoded.picture.width;
            sheet.height = decoded.picture.height;
            sheet.indices = std::move(decoded.picture.pixels);
            return true;
        }
    }
    if (const auto file = assets.read_if_present(std::string(stem) + ".pcx")) {
        // Ground pictures need the version-five header and colour map.
        // The general image reader also accepts earlier versions.
        if (!formats::palette_sets::palette_from_picture(file->bytes).ok())
            return false;
        auto picture = decode_pcx(file->bytes);
        if (picture.ok() && !picture.value->indices.empty()) {
            sheet.width = picture.value->width;
            sheet.height = picture.value->height;
            sheet.indices = std::move(picture.value->indices);
            return true;
        }
    }
    return false;
}

/// The ground pictures of a map, decoded several at a time in the order the
/// graphic cells first name them.
///
/// The files are read in order on the calling thread and only their decoding
/// is shared out. A picture that cannot be read or decoded here is left to
/// read_picture at its turn, which tries its other file.
class PicturesAhead {
  public:

    PicturesAhead(
        const AssetStore& assets,
        std::span<const KingdomsGraphicCell> cells,
        const GroundPalette& palette,
        const base::threads::PartsHooks& parts
    )
        : assets_(assets), cells_(cells), palette_(palette), parts_(parts) {}

    /// Gives up the picture of a cell, reading it and those after it first
    /// when it has not been read.
    ///
    /// @param index the cell whose picture is wanted
    /// @param[out] sheet the picture
    /// @return false when it was not decoded here
    bool take(size_t index, GroundSheet& sheet) {
        if (parts_.run == nullptr)
            return false;
        const auto name = cells_[index].texture_name;
        if (!read_.contains(name))
            decode_from(index);
        const auto held = held_.find(name);
        if (held == held_.end())
            return false;
        sheet = std::move(held->second);
        held_.erase(held);
        return true;
    }

  private:

    struct Waiting {
        uint32_t name{};
        AssetData file{};
        formats::jpeg::Decoded decoded{};
    };

    /// Reads and decodes the next pictures no cell before `index` names.
    void decode_from(size_t index) {
        std::vector<Waiting> waiting;
        size_t stored = 0;
        for (next_ = std::max(next_, index); next_ < cells_.size(); ++next_) {
            if (held_.size() + waiting.size() >= pictures_ahead || stored >= picture_bytes_ahead)
                break;
            const auto name = cells_[next_].texture_name;
            if (!read_.insert(name).second)
                continue;
            if (auto file =
                    assets_.read_if_present(std::string(picture_stem(name).data()) + ".jpg")) {
                stored += file->bytes.size();
                waiting.push_back({name, std::move(*file), {}});
            }
        }
        base::threads::run_parts(parts_, static_cast<uint32_t>(waiting.size()), [&](uint32_t part) {
            auto& picture = waiting[part];
            picture.decoded = formats::jpeg::decode(picture.file.bytes, palette_);
            picture.file = {};
        });
        for (auto& picture : waiting) {
            if (picture.decoded.error != formats::jpeg::Error::none)
                continue;
            GroundSheet sheet;
            sheet.width = picture.decoded.picture.width;
            sheet.height = picture.decoded.picture.height;
            sheet.indices = std::move(picture.decoded.picture.pixels);
            held_.emplace(picture.name, std::move(sheet));
        }
    }

    const AssetStore& assets_;
    std::span<const KingdomsGraphicCell> cells_;
    const GroundPalette& palette_;
    base::threads::PartsHooks parts_;
    std::unordered_set<uint32_t> read_{};              ///< every picture tried so far
    std::unordered_map<uint32_t, GroundSheet> held_{}; ///< decoded and not yet taken
    size_t next_{};                                    ///< the first cell not looked at
};

/// Appends one section in the space reserved by the map owner.
void append(SectionStorage storage, KingdomsTerrainTile tile) {
    auto& set = storage.set;
    const auto index = static_cast<size_t>(set.count);
    if (index >= storage.sections.size())
        fail("section array full");
    set.sections = storage.section_ref;
    storage.sections[index] = tile;
    ++set.count;
}

/// Copies one 256-pixel section out of an indexed picture.
bool copy_section(
    const core::PictureSurface& picture,
    const uint8_t* pixels,
    int32_t row,
    int32_t column,
    std::span<uint8_t> block
) {
    if (row < 0 || column < 0 || block.size() < section_pixels * section_pixels)
        return false;
    if ((row + 1) * section_pixels > picture.height ||
        (column + 1) * section_pixels > picture.width)
        return false;
    const auto start = (static_cast<size_t>(row) * picture.pitch + column) * section_pixels;
    for (size_t y = 0; y < section_pixels; ++y)
        std::memcpy(
            block.data() + y * section_pixels, pixels + start + y * picture.pitch, section_pixels
        );
    return true;
}

/// Sends each section as 256 consecutive rows without the source pitch.
void split(
    SectionStorage storage,
    uint32_t name,
    const core::PictureSurface& picture,
    const core::PictureAccess& access,
    oa_ref32 device,
    const TerrainHooks& hooks
) {
    const auto* pixels = require_hook(access.resolve, "picture pixels", core::not_implemented)(
        access.context, picture.pixels
    );
    std::array<uint8_t, section_pixels * section_pixels> block;
    for (int32_t row = 0; row < picture.height / section_pixels; ++row) {
        for (int32_t column = 0; column < picture.width / section_pixels; ++column) {
            if (!copy_section(picture, pixels, row, column, block))
                fail("terrain section outside the picture");
            const auto texture =
                require_hook(hooks.upload, "upload indexed terrain", core::not_implemented)(
                    hooks.context,
                    device,
                    indexed_format,
                    section_pixels,
                    section_pixels,
                    block,
                    0,
                    storage.set.palette
                );
            append(
                storage,
                {name,
                 static_cast<uint16_t>(row),
                 static_cast<uint16_t>(column),
                 section_pixels,
                 section_pixels,
                 texture}
            );
        }
    }
}

/// Finds the newest matching section. Double periods adjust the opposite
/// coordinate before the name check and keep doing so through earlier entries.
KingdomsTerrainTexel lookup(std::span<const KingdomsTerrainTile> tiles, KingdomsGraphicCell cell) {
    int32_t row = cell.row >> square_to_section_shift;
    int32_t column = cell.column >> square_to_section_shift;
    for (size_t end = tiles.size(); end != 0;) {
        const auto& tile = tiles[--end];
        if (tile.u_period == double_period)
            row /= 2;
        if (tile.v_period == double_period)
            column /= 2;
        if (tile.texture_name != cell.texture_name || tile.section_row != row ||
            tile.section_column != column)
            continue;
        const int32_t width = tile.u_period >> pixel_to_square_shift;
        const int32_t height = tile.v_period >> pixel_to_square_shift;
        if (!width || !height)
            return {};
        return {
            static_cast<uint16_t>(end),
            static_cast<uint8_t>(cell.column % width),
            static_cast<uint8_t>(cell.row % height)
        };
    }
    return {};
}

} // namespace

std::array<char, sizeof("terrain/00000000")> picture_stem(uint32_t name) {
    std::array<char, sizeof("terrain/00000000")> stem{};
    std::snprintf(stem.data(), stem.size(), "terrain/%08x", static_cast<unsigned>(name));
    return stem;
}

std::optional<GroundPalette> ground_palette(std::span<const uint8_t> picture) {
    const auto colours = formats::palette_sets::palette_from_picture(picture);
    if (!colours.ok())
        return std::nullopt;
    constexpr size_t entry_bytes = 4;
    constexpr size_t channels = 3;
    GroundPalette rgb{};
    for (size_t i = 0; i < formats::palette_sets::color_count; ++i)
        std::copy_n(&colours.value->at(i * entry_bytes), channels, &rgb.at(i * channels));
    return rgb;
}

oa_ref32 render_note_terrain_gap(
    oa_ref32 surface, core::ImageBuffers& images, const core::PictureAccess& access
) {
    const auto source = header(images, surface);
    const auto width = padded(source.width);
    const auto height = padded(source.height);
    if (width == source.width && height == source.height)
        return surface;
    require_hook(access.resolve, "picture pixels", core::not_implemented);
    const auto block = make_surface(width, height, images, access);
    auto target = header(images, block);
    core::render_blit_origin_shifted_rect(access, target, source, 0, 0);
    images.release(surface);
    return block;
}

void render_load_terrain_section(
    KingdomsGame& game,
    const KingdomsTerrainLoad& load,
    const sim::scenario::mission_state::Mission& mission,
    SectionStorage storage,
    const AssetStore& assets,
    core::ImageBuffers& images,
    const core::PictureAccess& access,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks
) {
    const auto palette = colours(assets, mission);
    const auto count = static_cast<int32_t>(
        static_cast<uint32_t>(load.height / cells_per_square) *
        static_cast<uint32_t>(load.width / cells_per_square)
    );
    if (count <= 0)
        return;
    const auto cells = static_cast<size_t>(count);
    if (cells > storage.cells.size() || cells > storage.texels.size() ||
        static_cast<size_t>(storage.set.count) > storage.sections.size())
        fail("incomplete terrain grids");
    PicturesAhead ahead(assets, storage.cells.first(cells), palette, hooks.parts);
    uint16_t u_period{}, v_period{};
    const auto sections = [&] {
        return storage.sections.first(static_cast<size_t>(storage.set.count));
    };
    for (size_t i = 0; i < cells; ++i) {
        const auto cell = storage.cells[i];
        const auto present = sections();
        if (std::find_if(present.rbegin(), present.rend(), [&](const auto& tile) {
                return tile.texture_name == cell.texture_name;
            }) == present.rend()) {
            const core::DrawingLock lock(
                draw, core::not_implemented, "draw holder", "acquire renderer", "leave renderer"
            );
            const auto device = lock.device;
            const auto dds =
                require_hook(draw.query_value, "query renderer", core::not_implemented)(
                    draw.context, device, dds_capability
                );
            const auto stem = picture_stem(cell.texture_name);
            const auto file = dds ? assets.read_if_present(
                                        std::string(stem.data()) + ".dds", LoosePolicy::prefer_loose
                                    )
                                  : std::nullopt;
            if (file && !file->bytes.empty()) {
                const auto texture =
                    require_hook(hooks.dds, "upload terrain DDS", core::not_implemented)(
                        hooks.context, device, file->bytes, u_period, v_period
                    );
                append(storage, {cell.texture_name, 0, 0, u_period, v_period, texture});
            } else {
                GroundSheet sheet;
                // A backend that takes its own pictures rarely wants these.
                if (!(dds == 0 && ahead.take(i, sheet)) &&
                    !read_picture(assets, stem.data(), palette, sheet))
                    continue;
                const auto surface =
                    indexed_picture(sheet.width, sheet.height, sheet.indices, images, access);
                sheet = {};
                require_hook(hooks.state, "set terrain state", core::not_implemented)(
                    hooks.context, device, terrain_state, 0
                );
                const auto block = render_note_terrain_gap(surface, images, access);
                split(storage, cell.texture_name, header(images, block), access, device, hooks);
                images.release(block);
            }
        }
        storage.texels[i] = lookup(sections(), cell);
        const auto progress = static_cast<int32_t>(static_cast<uint32_t>(i) * full_percent);
        game.terrain_load_percent = static_cast<uint8_t>(progress / count);
    }
}

std::vector<KingdomsGraphicCell> graphic_cells(const formats::tnt::KingdomsMap& map) {
    std::vector<KingdomsGraphicCell> cells(map.texture_names.size());
    for (size_t i = 0; i < cells.size(); ++i)
        cells[i] = {map.texture_names[i], map.texture_columns[i], map.texture_rows[i], 0};
    return cells;
}

std::vector<KingdomsTerrainTile>
place_sections(std::span<const KingdomsGraphicCell> cells, std::span<KingdomsTerrainTexel> texels) {
    if (cells.size() > texels.size())
        fail("incomplete terrain grids");
    const auto section_of = [](KingdomsGraphicCell cell) {
        return std::tuple<uint32_t, uint32_t, uint32_t>{
            cell.texture_name,
            cell.row >> square_to_section_shift,
            cell.column >> square_to_section_shift
        };
    };
    std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> used;
    used.reserve(cells.size());
    for (const auto& cell : cells)
        used.push_back(section_of(cell));
    std::sort(used.begin(), used.end());
    used.erase(std::unique(used.begin(), used.end()), used.end());
    if (used.size() > section_limit)
        fail("section array full");
    std::vector<KingdomsTerrainTile> sections;
    sections.reserve(used.size());
    for (const auto& [name, row, column] : used)
        sections.push_back(
            {name,
             static_cast<uint16_t>(row),
             static_cast<uint16_t>(column),
             section_pixels,
             section_pixels,
             0}
        );
    constexpr uint8_t square_in_section = (1 << square_to_section_shift) - 1;
    for (size_t i = 0; i < cells.size(); ++i) {
        const auto at = std::lower_bound(used.begin(), used.end(), section_of(cells[i]));
        texels[i] = {
            static_cast<uint16_t>(at - used.begin()),
            static_cast<uint8_t>(cells[i].column & square_in_section),
            static_cast<uint8_t>(cells[i].row & square_in_section)
        };
    }
    return sections;
}

bool read_section(
    const AssetStore& assets,
    const KingdomsTerrainTile& section,
    const GroundPalette& palette,
    GroundSheet& held,
    std::span<uint8_t, section_bytes> indices
) {
    if (held.indices.empty() || held.name != section.texture_name) {
        held = {};
        if (!read_picture(assets, picture_stem(section.texture_name).data(), palette, held))
            return false;
        held.name = section.texture_name;
    }
    const auto left = static_cast<uint32_t>(section.section_column) * section_pixels;
    const auto top = static_cast<uint32_t>(section.section_row) * section_pixels;
    if (left >= held.width || top >= held.height)
        return false;
    // The ground past a picture's edge takes the first palette entry.
    std::ranges::fill(indices, uint8_t{});
    const auto width = std::min<uint32_t>(section_pixels, held.width - left);
    const auto height = std::min<uint32_t>(section_pixels, held.height - top);
    for (uint32_t y = 0; y < height; ++y)
        std::memcpy(
            indices.data() + y * section_pixels,
            held.indices.data() + static_cast<size_t>(top + y) * held.width + left,
            width
        );
    return true;
}

oa_ref32 upload_ground_section(
    const AssetStore& assets,
    const KingdomsTerrainTile& section,
    const GroundPalette& palette,
    GroundSheet& held,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks,
    oa_ref32 palette_handle
) {
    std::array<uint8_t, section_bytes> block;
    if (!read_section(assets, section, palette, held, block))
        return 0;
    const core::DrawingLock lock(
        draw, core::not_implemented, "draw holder", "acquire renderer", "leave renderer"
    );
    const auto device = lock.device;
    require_hook(hooks.state, "set terrain state", core::not_implemented)(
        hooks.context, device, terrain_state, 0
    );
    return require_hook(hooks.upload, "upload indexed terrain", core::not_implemented)(
        hooks.context,
        device,
        indexed_format,
        section_pixels,
        section_pixels,
        block,
        0,
        palette_handle
    );
}

} // namespace oa::kingdoms::present::terrain
