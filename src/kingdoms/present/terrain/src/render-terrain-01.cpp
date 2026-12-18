// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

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

/// Stops when the caller has not supplied the operation this picture needs.
template <class F>
F require(F operation, const char* name) {
    if (!operation)
        core::not_implemented(name);
    return operation;
}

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
    require(access.refer, "picture pixel reference");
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
oa_ref32 load_picture(
    const AssetStore& assets,
    const char* stem,
    const GroundPalette& palette,
    core::ImageBuffers& images,
    const core::PictureAccess& access
) {
    if (auto file = assets.read_if_present(std::string(stem) + ".jpg")) {
        const auto decoded = formats::jpeg::decode(file->bytes, palette);
        file.reset();
        if (decoded.error == formats::jpeg::Error::none) {
            const auto& picture = decoded.picture;
            return indexed_picture(picture.width, picture.height, picture.pixels, images, access);
        }
    }
    if (const auto file = assets.read_if_present(std::string(stem) + ".pcx")) {
        // Ground pictures need the version-five header and colour map.
        // The general image reader also accepts earlier versions.
        if (!formats::palette_sets::palette_from_picture(file->bytes).ok())
            return 0;
        const auto picture = decode_pcx(file->bytes);
        if (picture.ok() && !picture.value->indices.empty())
            return indexed_picture(
                picture.value->width, picture.value->height, picture.value->indices, images, access
            );
    }
    return 0;
}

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
    const auto* pixels = require(access.resolve, "picture pixels")(access.context, picture.pixels);
    std::array<uint8_t, section_pixels * section_pixels> block;
    for (int32_t row = 0; row < picture.height / section_pixels; ++row) {
        for (int32_t column = 0; column < picture.width / section_pixels; ++column) {
            if (!copy_section(picture, pixels, row, column, block))
                fail("terrain section outside the picture");
            const auto texture = require(hooks.upload, "upload indexed terrain")(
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

/// Keeps the renderer acquired until the last picture block has been released.
struct RendererLock {
    const core::HandlerDrawHooks& draw;
    oa_ref32 device{};

    /// Acquires the current holder's backend for one picture.
    explicit RendererLock(const core::HandlerDrawHooks& operations) : draw(operations) {
        auto& holder = require(draw.holder, "draw holder")(draw.context);
        device = require(draw.acquire, "acquire renderer")(draw.context, holder);
    }

    /// Releases the current holder even when the picture could not be loaded.
    ~RendererLock() {
        auto& holder = draw.holder(draw.context);
        require(draw.leave, "leave renderer")(draw.context, holder);
    }
};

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
    require(access.resolve, "picture pixels");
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
            const RendererLock lock(draw);
            const auto device = lock.device;
            const auto dds =
                require(draw.query_value, "query renderer")(draw.context, device, dds_capability);
            char stem[sizeof("terrain/00000000")];
            std::snprintf(
                stem, sizeof stem, "terrain/%08x", static_cast<unsigned>(cell.texture_name)
            );
            const auto file =
                dds ? assets.read_if_present(std::string(stem) + ".dds", LoosePolicy::prefer_loose)
                    : std::nullopt;
            if (file && !file->bytes.empty()) {
                const auto texture = require(hooks.dds, "upload terrain DDS")(
                    hooks.context, device, file->bytes, u_period, v_period
                );
                append(storage, {cell.texture_name, 0, 0, u_period, v_period, texture});
            } else {
                const auto surface = load_picture(assets, stem, palette, images, access);
                if (!surface)
                    continue;
                require(hooks.state, "set terrain state")(hooks.context, device, terrain_state, 0);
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

KingdomsTerrainTexel
terrain_texel(std::span<const KingdomsTerrainTile> tiles, KingdomsGraphicCell cell) {
    return lookup(tiles, cell);
}

oa_ref32 upload_ground_section(
    const AssetStore& assets,
    uint32_t texture_name,
    const GroundPalette& palette,
    uint16_t section_row,
    uint16_t section_column,
    core::ImageBuffers& images,
    GroundSheet& held,
    const core::PictureAccess& access,
    const core::HandlerDrawHooks& draw,
    const TerrainHooks& hooks,
    oa_ref32 palette_handle
) {
    if (!held.open || held.name != texture_name) {
        if (held.block) {
            images.release(held.block);
            held.block = 0;
        }
        held.open = false;
        char stem[sizeof("terrain/00000000")];
        std::snprintf(stem, sizeof stem, "terrain/%08x", static_cast<unsigned>(texture_name));
        const auto surface = load_picture(assets, stem, palette, images, access);
        if (!surface)
            return 0;
        held.block = render_note_terrain_gap(surface, images, access);
        held.name = texture_name;
        held.open = true;
    }
    const RendererLock lock(draw);
    const auto device = lock.device;
    require(hooks.state, "set terrain state")(hooks.context, device, terrain_state, 0);
    const auto picture = header(images, held.block);
    const auto* pixels = require(access.resolve, "picture pixels")(access.context, picture.pixels);
    std::array<uint8_t, section_pixels * section_pixels> block{};
    if (!copy_section(
            picture,
            pixels,
            static_cast<int32_t>(section_row),
            static_cast<int32_t>(section_column),
            block
        ))
        return 0;
    return require(hooks.upload, "upload indexed terrain")(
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

std::span<const std::string_view> sections_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::terrain
