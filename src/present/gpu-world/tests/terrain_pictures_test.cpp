// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A map drawn from a truecolour picture at more than one texel per map
// pixel, held to a stored frame. The palette atlas is what a picture that
// does not claim programmable materials draws, and the largest shipped map
// stays inside the terrain picture budget.
#include "oa/present/gpu_world.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstdint>
#include <cstring>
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

} // namespace

int main() {
    test_stored_frame();
    test_lookup();
    test_tile_pictures();
    test_budget();
    return oa::test::check_exit_status();
}
