// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map drawn from a truecolour picture at more than one texel per map
// pixel, held to a stored frame. The palette atlas is what a picture that
// does not claim programmable materials draws, and the largest shipped map
// stays inside the terrain picture budget.
#include "oa/present/gpu_world.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;

constexpr uint32_t picture_edge = gw::tile_edge * 2U;

/// The crop draw_terrain_picture reads at camera (1, 0), 4 by 2: picture
/// texels x 2..5, y 0..1, each texel (x, y, 7, 255).
constexpr uint8_t stored_frame[] = {
    2, 0, 7, 255, 3, 0, 7, 255, 4, 0, 7, 255, 5, 0, 7, 255,
    2, 1, 7, 255, 3, 1, 7, 255, 4, 1, 7, 255, 5, 1, 7, 255,
};

std::vector<uint8_t> covering_picture() {
    std::vector<uint8_t> pixels(std::size_t{picture_edge} * picture_edge * gw::texel_bytes);
    for (uint32_t y = 0; y < picture_edge; ++y) {
        for (uint32_t x = 0; x < picture_edge; ++x) {
            uint8_t* texel = pixels.data() + (std::size_t{y} * picture_edge + x) * gw::texel_bytes;
            texel[0] = static_cast<uint8_t>(x);
            texel[1] = static_cast<uint8_t>(y);
            texel[2] = 7;
            texel[3] = 255;
        }
    }
    return pixels;
}

bool same_bytes(const uint8_t* left, const uint8_t* right, std::size_t count) {
    return std::memcmp(left, right, count) == 0;
}

/// The stored crop, a texel past the map, and a picture the budget refuses.
void test_stored_frame() {
    const std::vector<uint8_t> pixels = covering_picture();
    const std::size_t crop = (std::size_t{0} * picture_edge + 2U) * gw::texel_bytes;
    OA_CHECK(same_bytes(pixels.data() + crop, stored_frame, 4U * gw::texel_bytes));
    const std::size_t second = (std::size_t{1} * picture_edge + 2U) * gw::texel_bytes;
    OA_CHECK(same_bytes(pixels.data() + second, stored_frame + 16, 4U * gw::texel_bytes));

    materials::Picture picture{picture_edge, picture_edge, pixels};
    const gw::TerrainPictureView view{1, 0, 4, 2};
    const gw::TerrainFrame frame = gw::draw_terrain_picture(1, 1, picture, view);
    OA_CHECK(frame.width == 4 && frame.height == 2);
    OA_CHECK(frame.pixels.size() == sizeof stored_frame);
    OA_CHECK(same_bytes(frame.pixels.data(), stored_frame, sizeof stored_frame));
    OA_CHECK(frame.pixels[0] != frame.pixels[4]);

    const gw::TerrainFrame outside = gw::draw_terrain_picture(1, 1, picture, {-1, 0, 4, 1});
    OA_CHECK(outside.pixels.size() == 16);
    const uint8_t black_then_picture[] = {
        0,
        0,
        0,
        255,
        0,
        0,
        0,
        255,
        0,
        0,
        7,
        255,
        1,
        0,
        7,
        255,
    };
    OA_CHECK(same_bytes(outside.pixels.data(), black_then_picture, sizeof black_then_picture));

    materials::Picture huge{
        gw::largest_shipped_map_tiles * gw::tile_edge * 2U,
        gw::largest_shipped_map_tiles * gw::tile_edge * 2U,
        {}
    };
    const gw::TerrainFrame refused = gw::draw_terrain_picture(
        gw::largest_shipped_map_tiles, gw::largest_shipped_map_tiles, huge, view
    );
    OA_CHECK(refused.width == 0 && refused.pixels.empty());

    std::vector<uint8_t> short_pixels = pixels;
    short_pixels.pop_back();
    materials::Picture short_picture{picture_edge, picture_edge, short_pixels};
    const gw::TerrainFrame mismatch = gw::draw_terrain_picture(1, 1, short_picture, view);
    OA_CHECK(mismatch.pixels.empty());
    const gw::TerrainFrame none = gw::draw_terrain_picture(1, 1, picture, {0, 0, 0, 4});
    OA_CHECK(none.pixels.empty());
}

/// The lookup supplies the picture only when the drawing picture claims
/// programmable materials. Removing it leaves nothing to draw.
void test_lookup() {
    OA_CHECK(!gw::replacements_apply(oa::present::renderer::Capabilities{}));
    const std::vector<uint8_t> pixels = covering_picture();
    materials::Lookup lookup;
    materials::TextureAsset asset;
    asset.name = "Maps/Plain.TNT";
    asset.picture = {picture_edge, picture_edge, pixels};
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);

    const gw::TerrainPictureView view{1, 0, 4, 2};
    const gw::TerrainFrame ignored =
        gw::draw_map_terrain("maps/plain.tnt", 1, 1, false, &lookup, view);
    OA_CHECK(ignored.pixels.empty());
    const materials::ResolvedTexture unread =
        gw::map_terrain_picture("maps/plain.tnt", false, &lookup);
    OA_CHECK(!unread.enhanced);

    const gw::TerrainFrame drawn =
        gw::draw_map_terrain("maps\\plain.tnt", 1, 1, true, &lookup, view);
    OA_CHECK(drawn.pixels.size() == sizeof stored_frame);
    OA_CHECK(same_bytes(drawn.pixels.data(), stored_frame, sizeof stored_frame));

    OA_CHECK(lookup.remove_texture("maps/plain.tnt"));
    const gw::TerrainFrame gone = gw::draw_map_terrain("maps/plain.tnt", 1, 1, true, &lookup, view);
    OA_CHECK(gone.pixels.empty());
    const gw::TerrainFrame no_lookup =
        gw::draw_map_terrain("maps/plain.tnt", 1, 1, true, nullptr, view);
    OA_CHECK(no_lookup.pixels.empty());
}

/// Two tile pictures meet on the tile edge, and a set past the budget is
/// not drawn.
void test_tile_pictures() {
    constexpr uint32_t edge = picture_edge;
    const std::vector<uint8_t> red(std::size_t{edge} * edge * gw::texel_bytes, 0);
    std::vector<uint8_t> left = red;
    std::vector<uint8_t> right = red;
    for (std::size_t i = 0; i < left.size(); i += gw::texel_bytes) {
        left[i] = 255;
        left[i + 3] = 255;
        right[i + 1] = 255;
        right[i + 3] = 255;
    }
    const gw::TerrainTilePicture pictures[] = {{left}, {right}};
    const uint16_t grid[] = {0, 1};
    gw::TerrainTileSet tiles;
    tiles.grid_width = 2;
    tiles.grid_height = 1;
    tiles.texels_per_map_pixel = 2;
    tiles.grid = grid;
    tiles.pictures = pictures;
    // Map pixel 31 is the last of the first tile. At two texels per map
    // pixel the window starts on picture texel 62: two red, then two green.
    const gw::TerrainFrame frame = gw::draw_terrain_tiles(tiles, {31, 0, 4, 1});
    constexpr uint8_t stored[] = {
        255,
        0,
        0,
        255,
        255,
        0,
        0,
        255,
        0,
        255,
        0,
        255,
        0,
        255,
        0,
        255,
    };
    OA_CHECK(frame.pixels.size() == sizeof stored);
    OA_CHECK(same_bytes(frame.pixels.data(), stored, sizeof stored));

    std::vector<gw::TerrainTilePicture> too_many(gw::terrain_picture_budget_tiles + 1U);
    gw::TerrainTileSet over;
    over.grid_width = 1;
    over.grid_height = 1;
    over.texels_per_map_pixel = gw::max_texels_per_map_pixel;
    const uint16_t one[] = {0};
    over.grid = one;
    over.pictures = too_many;
    const gw::TerrainFrame refused = gw::draw_terrain_tiles(over, {0, 0, 1, 1});
    OA_CHECK(refused.pixels.empty());
}

/// The shipped maps fit at two texels per map pixel. One picture of the
/// largest map does not, and the plan is not cut for it.
void test_budget() {
    const uint64_t shipped = gw::terrain_picture_bytes(gw::most_shipped_atlas_slots, 2);
    const uint64_t finer =
        gw::terrain_picture_bytes(gw::most_shipped_atlas_slots, gw::max_texels_per_map_pixel);
    const uint64_t whole =
        gw::covering_picture_bytes(gw::largest_shipped_map_tiles, gw::largest_shipped_map_tiles, 2);
    OA_CHECK(gw::fit_terrain_picture_scale(gw::most_shipped_atlas_slots) == 2);
    OA_CHECK(gw::terrain_picture_within_budget(shipped));
    OA_CHECK(!gw::terrain_picture_within_budget(finer));
    OA_CHECK(!gw::terrain_picture_within_budget(whole));
    OA_CHECK(gw::fit_terrain_picture_scale(1) == gw::max_texels_per_map_pixel);
    OA_CHECK(gw::fit_terrain_picture_scale(gw::slot_limit) == 0);
    // A small machine keeps a sixty-fourth of its memory, and a large one no
    // more than the whole budget.
    OA_CHECK(gw::terrain_budget(268435456) == 4194304);
    OA_CHECK(gw::terrain_budget(1073741824) == 16777216);
    OA_CHECK(gw::terrain_budget(68719476736) == 201326592);
    OA_CHECK(
        gw::fit_terrain_picture_scale(gw::terrain_picture_budget_tiles) ==
        gw::max_texels_per_map_pixel
    );
    // One tile past the scale-4 budget still fits at 3 texels per map pixel.
    OA_CHECK(!gw::terrain_picture_within_budget(
        gw::terrain_picture_bytes(
            gw::terrain_picture_budget_tiles + 1U, gw::max_texels_per_map_pixel
        )
    ));
    OA_CHECK(gw::fit_terrain_picture_scale(gw::terrain_picture_budget_tiles + 1U) == 3);

    const gw::TerrainPicturePlan kept = gw::plan_terrain_picture(2, 1, 2, 4096);
    OA_CHECK(kept.texels_per_map_pixel == 2 && kept.width == 128 && kept.height == 64);
    OA_CHECK(kept.chunks.size() == 1);
    if (kept.chunks.size() == 1) {
        const gw::TerrainPictureChunk& chunk = kept.chunks[0];
        OA_CHECK(chunk.width == 128 && chunk.height == 64);
        OA_CHECK(chunk.drawn_width == 128 && chunk.drawn_height == 64);
        OA_CHECK(chunk.x == 0 && chunk.y == 0);
    }
    const gw::TerrainPicturePlan cut = gw::plan_terrain_picture(4, 1, 2, 64);
    OA_CHECK(cut.width == 256 && cut.height == 64 && cut.chunks.size() == 5);
    uint32_t next = 0;
    for (const gw::TerrainPictureChunk& chunk : cut.chunks) {
        OA_CHECK(chunk.width <= 64 && chunk.height == 64);
        OA_CHECK(chunk.drawn_x == next);
        next = chunk.drawn_x + chunk.drawn_width;
    }
    OA_CHECK(next == cut.width);

    const gw::TerrainPicturePlan largest = gw::plan_terrain_picture(
        gw::largest_shipped_map_tiles, gw::largest_shipped_map_tiles, 2, 4096
    );
    OA_CHECK(largest.chunks.empty());
    OA_CHECK(gw::plan_terrain_picture(1, 1, 2, 2).chunks.empty());

    OA_CHECK(gw::kept_covering_scale(60, 60, 4) == 2);
    const gw::TerrainPicturePlan reduced = gw::plan_terrain_picture(60, 60, 4, 4096);
    OA_CHECK(reduced.texels_per_map_pixel == 2);
    OA_CHECK(reduced.width == 60U * gw::tile_edge * 2U);
    OA_CHECK(reduced.height == 60U * gw::tile_edge * 2U);
    OA_CHECK(!reduced.chunks.empty());
    OA_CHECK(
        gw::kept_covering_scale(gw::largest_shipped_map_tiles, gw::largest_shipped_map_tiles, 4) ==
        0
    );
    // A 1,020-tile side keeps no whole-ground picture at the largest scale or at one texel.
    OA_CHECK(gw::kept_covering_scale(1020, 1020, gw::max_texels_per_map_pixel) == 0);
    OA_CHECK(gw::kept_covering_scale(1020, 1020, 1) == 0);
    OA_CHECK(gw::reduced_source_texel(3, 4, 2) == 6);

    std::printf(
        "terrain pictures: %u slots at 2 texels per map pixel, %llu bytes (%.1f MiB), "
        "budget %llu bytes (%.1f MiB)\n",
        gw::most_shipped_atlas_slots,
        static_cast<unsigned long long>(shipped),
        static_cast<double>(shipped) / (1024.0 * 1024.0),
        static_cast<unsigned long long>(gw::terrain_picture_budget),
        static_cast<double>(gw::terrain_picture_budget) / (1024.0 * 1024.0)
    );
}

/// Writes one pack folder: a 1 by 1 picture and a manifest for one game.
void write_pack(
    const std::filesystem::path& folder,
    std::string_view id,
    std::string_view game,
    uint8_t red,
    uint8_t green
) {
    std::filesystem::create_directories(folder);
    {
        std::ofstream picture(folder / "ground.rgba", std::ios::binary);
        const unsigned char bytes[] = {red, green, 0, 255};
        picture.write(reinterpret_cast<const char*>(bytes), 4);
    }
    std::ofstream manifest(folder / "oagfx.yaml");
    manifest << "oagfx: 1\nid: " << id << "\nname: " << id
             << "\nversion: \"1.0\"\nauthor:\n  name: Test\nlicence: Original work.\n"
             << "supportedGames: [" << game << "]\nassets:\n"
             << "  - original: maps/plain.tnt\n    file: ground.rgba\n    role: texture\n"
             << "    format: rgba8\n    width: 1\n    height: 1\n";
}

/// A pack for the other game is not drawn. Two folders, one picture each.
void test_pack_game() {
    const std::filesystem::path root = oa::test::make_scratch_directory("terrain-packs");
    const std::filesystem::path kingdoms = root / "kingdoms";
    const std::filesystem::path totala = root / "totala";
    write_pack(kingdoms, "kingdoms-ground", "kingdoms", 255, 0);
    write_pack(totala, "totala-ground", "totala", 0, 255);
    const std::filesystem::path folders[] = {kingdoms, totala};
    std::string error;
    const gw::InstalledTerrainPicture played =
        gw::map_terrain_from_packs("maps/plain.tnt", true, folders, "totala", error);
    OA_CHECK(error.empty());
    OA_CHECK(played.enhanced);
    OA_CHECK(played.pixels.size() == 4);
    if (played.pixels.size() == 4) {
        OA_CHECK(played.pixels[0] == 0);
        OA_CHECK(played.pixels[1] == 255);
    }
    const gw::InstalledTerrainPicture other =
        gw::map_terrain_from_packs("maps/plain.tnt", true, folders, "kingdoms", error);
    OA_CHECK(other.enhanced);
    if (other.pixels.size() == 4)
        OA_CHECK(other.pixels[0] == 255);
    const std::filesystem::path only_other[] = {kingdoms};
    const gw::InstalledTerrainPicture skipped =
        gw::map_terrain_from_packs("maps/plain.tnt", true, only_other, "totala", error);
    OA_CHECK(!skipped.enhanced);
    OA_CHECK(error.empty());
    const gw::InstalledTerrainPicture closed =
        gw::map_terrain_from_packs("maps/plain.tnt", false, folders, "totala", error);
    OA_CHECK(!closed.enhanced);
    std::error_code removed;
    std::filesystem::remove_all(root, removed);
}

/// A picture over the whole map: its scale, a chunk of it, and a tile of it
/// at one texel a map pixel.
void test_covering_parts() {
    constexpr uint32_t across = 2 * picture_edge;
    std::vector<uint8_t> pixels(std::size_t{across} * picture_edge * gw::texel_bytes);
    for (uint32_t y = 0; y < picture_edge; ++y)
        for (uint32_t x = 0; x < across; ++x) {
            uint8_t* texel = pixels.data() + (std::size_t{y} * across + x) * gw::texel_bytes;
            texel[0] = static_cast<uint8_t>(x);
            texel[1] = static_cast<uint8_t>(y);
            texel[2] = 7;
            texel[3] = 50;
        }
    materials::Picture picture;
    picture.width = across;
    picture.height = picture_edge;
    picture.pixels = pixels;
    OA_CHECK(gw::covering_scale(2, 1, picture) == 2);
    OA_CHECK(gw::covering_scale(1, 1, picture) == 0 && gw::covering_scale(4, 2, picture) == 1);
    picture.format = materials::PixelFormat::palette8;
    OA_CHECK(gw::covering_scale(2, 1, picture) == 0);
    picture.format = materials::PixelFormat::rgba8;

    // Every chunk holds the picture's own texels, opaque.
    const auto plan = gw::plan_terrain_picture(2, 1, 2, 48);
    OA_CHECK(plan.chunks.size() > 1);
    for (const auto& chunk : plan.chunks) {
        std::vector<uint8_t> copied(std::size_t{chunk.width} * chunk.height * gw::texel_bytes);
        gw::copy_covering_chunk(picture, 2, plan, chunk, copied);
        const uint8_t* last = copied.data() + copied.size() - gw::texel_bytes;
        OA_CHECK(copied[0] == chunk.x && copied[1] == chunk.y && copied[3] == 255);
        OA_CHECK(last[0] == chunk.x + chunk.width - 1 && last[1] == chunk.y + chunk.height - 1);
    }
    // The second tile starts at texel 64. Texels 64 and 65 make its first
    // pixel, and 126 and 127 its last.
    std::vector<uint8_t> tile(std::size_t{gw::tile_edge} * gw::tile_edge * gw::texel_bytes);
    gw::average_covering_tile(picture, 2, 1, 0, tile);
    const uint8_t* last = tile.data() + tile.size() - gw::texel_bytes;
    OA_CHECK(tile[0] / 2 == 32 && tile[1] <= 1 && tile[2] == 7 && tile[3] == 255);
    OA_CHECK(last[0] / 2 == 63 && last[1] / 2 == 31 && last[2] == 7 && last[3] == 255);
}

} // namespace

int main() {
    test_covering_parts();
    test_stored_frame();
    test_lookup();
    test_tile_pictures();
    test_budget();
    test_pack_game();
    return oa::test::check_exit_status();
}
