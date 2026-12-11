// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The minimap movie: the picture taken from a minimap and from tiles, the
// frame schedule, a dot that moves, a death's flash and a lost building's
// cross, the palette entry kept transparent, a jump back, and the track.

#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/formats/apng.hpp"
#include "oa/present/minimap_movie.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace movie = oa::present::minimap_movie;

constexpr int32_t k_map_width = 1024;
constexpr int32_t k_map_height = 768;
constexpr uint16_t k_kbot = 1;
constexpr uint16_t k_plant = 2;
constexpr uint16_t k_commander = 3;
constexpr uint16_t k_plane = 4;

/// A palette of distinct colours: a cube of six levels a channel, then greys.
std::vector<uint8_t> test_palette() {
    std::vector<uint8_t> rgbx(256 * 4, 0);
    for (int index = 0; index < 256; ++index) {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        if (index < 216) {
            r = static_cast<uint8_t>((index / 36) * 51);
            g = static_cast<uint8_t>(((index / 6) % 6) * 51);
            b = static_cast<uint8_t>((index % 6) * 51);
        } else {
            r = g = b = static_cast<uint8_t>((index - 216) * 6);
        }
        rgbx[static_cast<std::size_t>(index) * 4] = r;
        rgbx[static_cast<std::size_t>(index) * 4 + 1] = g;
        rgbx[static_cast<std::size_t>(index) * 4 + 2] = b;
    }
    return rgbx;
}

/// A world of four unit types and room for 32 units.
struct Scene {
    oa::World* world{};

    Scene() {
        world = oa::world_create();
        oa::WorldCapacity capacity{32, 5, 1};
        if (world == nullptr || !oa::world_alloc_tables(world, &capacity))
            return;
        world->game.map_pixel_width = k_map_width;
        world->game.map_pixel_height = k_map_height;
        world->unit_defs[k_kbot].max_velocity = 0x20000;
        std::memcpy(world->unit_defs[k_kbot].unit_name, "ARMPW", 6);
        std::memcpy(world->unit_defs[k_plant].unit_name, "ARMSOLAR", 9);
        world->unit_defs[k_commander].max_velocity = 0x10000;
        world->unit_defs[k_commander].abilities = OA_UNIT_DEF_ABILITY_COMMANDER;
        world->unit_defs[k_plane].max_velocity = 0x80000;
        world->unit_defs[k_plane].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    }

    ~Scene() { oa::world_destroy(world); }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    /// Places a unit at whole world pixels, on the ground.
    oa::Unit& place(uint16_t slot, uint16_t type, uint8_t owner, int32_t x, int32_t z) {
        oa::Unit& unit = world->units[slot];
        unit.type_index = type;
        unit.def = oa::oa_ref_from_index(type);
        unit.id = slot;
        unit.owner_index = owner;
        unit.position.x = x * 0x10000;
        unit.position.z = z * 0x10000;
        unit.position.y = 0;
        return unit;
    }
};

/// A 64 by 48 picture of two colours in stripes.
movie::Picture striped_picture() {
    movie::Picture picture;
    picture.width = 64;
    picture.height = 48;
    picture.pixels.resize(64 * 48);
    for (uint32_t row = 0; row < 48; ++row)
        for (uint32_t column = 0; column < 64; ++column)
            picture.pixels[row * 64 + column] =
                static_cast<uint8_t>((column / 4) % 2 == 0 ? 7 : 13);
    return picture;
}

/// The start of a movie over the striped picture: player 0 red, 1 blue.
movie::Start striped_start(const std::vector<uint8_t>& palette) {
    movie::Start start;
    start.palette_rgbx = palette;
    start.picture = striped_picture();
    start.map_pixel_width = k_map_width;
    start.map_pixel_height = k_map_height;
    start.player_colours.fill(100);
    start.player_colours[0] = 180; // (255, 0, 0)
    start.player_colours[1] = 5;   // (0, 0, 255)
    start.listed[0] = true;
    start.listed[1] = true;
    start.map_name = "Ridge \"Test\" Plateau";
    return start;
}

/// The pixel of a frame at a column and row.
uint8_t pixel_at(const movie::Movie& played, int32_t x, int32_t y) {
    const std::span<const uint8_t> frame = played.last_frame();
    return frame[static_cast<std::size_t>(y) * played.width() + static_cast<std::size_t>(x)];
}

/// Counts the pixels of a frame within a square around a point that hold a colour.
int count_near(const movie::Movie& played, int32_t x, int32_t y, int32_t half, uint8_t colour) {
    int count = 0;
    for (int32_t row = y - half; row <= y + half; ++row)
        for (int32_t column = x - half; column <= x + half; ++column)
            if (column >= 0 && row >= 0 && column < static_cast<int32_t>(played.width()) &&
                row < static_cast<int32_t>(played.height()) &&
                pixel_at(played, column, row) == colour)
                ++count;
    return count;
}

/// Counts the lines of a track that start with a prefix.
int count_lines(std::string_view track, std::string_view prefix) {
    int count = 0;
    std::size_t at = 0;
    while (at < track.size()) {
        const std::size_t end = track.find('\n', at);
        const std::string_view line = track.substr(at, end - at);
        if (line.starts_with(prefix))
            ++count;
        at = end == std::string_view::npos ? track.size() : end + 1;
    }
    return count;
}

// The minimap's part that is the map, fitted to the buffer's shorter side
// from the top-left, as the game's minimap reads it.
void minimap_part() {
    std::vector<uint8_t> buffer(252 * 252);
    for (std::size_t index = 0; index < buffer.size(); ++index)
        buffer[index] = static_cast<uint8_t>(index % 251);
    const movie::Picture wide = movie::picture_from_minimap(buffer, 252, 252, 4096, 2048);
    OA_CHECK(wide.width == 252 && wide.height == 126);
    OA_CHECK(wide.pixels.size() == 252u * 126u);
    OA_CHECK(wide.pixels[0] == buffer[0] && wide.pixels[125 * 252 + 7] == buffer[125 * 252 + 7]);
    const movie::Picture tall = movie::picture_from_minimap(buffer, 252, 252, 1024, 4096);
    OA_CHECK(tall.width == 63 && tall.height == 252);
    OA_CHECK(tall.pixels[1 * 63 + 2] == buffer[1 * 252 + 2]);
    OA_CHECK(movie::picture_from_minimap(buffer, 252, 253, 1024, 1024).pixels.empty());
    OA_CHECK(movie::picture_from_minimap(buffer, 252, 252, 0, 1024).pixels.empty());
}

// A map with no minimap is drawn from its tiles.
void tile_picture() {
    // Two tiles: the first all 3, the second all 9; a 4 by 2 tile map of
    // 128 by 64 world pixels, the right half the second tile.
    std::vector<uint8_t> tile_pixels(2 * 1024, 3);
    std::fill(tile_pixels.begin() + 1024, tile_pixels.end(), uint8_t{9});
    const std::vector<uint16_t> tile_map{0, 0, 1, 1, 0, 0, 1, 7};
    movie::TileSource source;
    source.tile_map = tile_map;
    source.tiles_across = 4;
    source.tile_pixels = tile_pixels;
    const movie::Picture picture = movie::picture_from_tiles(source, 128, 64);
    OA_CHECK(picture.width == movie::tile_picture_side && picture.height == 126);
    OA_CHECK(picture.pixels.front() == 3);
    OA_CHECK(picture.pixels[200] == 9);
    // A tile past the set reads as the first tile.
    OA_CHECK(picture.pixels.back() == 3);
    OA_CHECK(movie::picture_from_tiles(source, 256, 64).pixels.empty());
}

// Frames are due every 15 ticks at five times real time and 10 frames a
// second; a dot follows its unit; a death flashes and a lost building
// leaves a cross; the track has a line for each.
void schedule_dots_and_deaths() {
    Scene scene;
    const std::vector<uint8_t> palette = test_palette();
    movie::Movie played;
    scene.place(1, k_kbot, 0, 100, 100);
    scene.place(2, k_plant, 1, 800, 600);
    scene.place(3, k_commander, 0, 200, 300);
    scene.place(4, k_plane, 1, 600, 200);
    scene.world->game.tick = 0;
    OA_CHECK(played.begin(striped_start(palette), *scene.world));
    OA_CHECK(played.width() == 128 && played.height() == 96 + 18);
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 1);
    // The kbot's dot: three by three of red at the scaled place.
    const int32_t kbot_x = 100 * 128 / k_map_width;
    const int32_t kbot_y = 100 * 96 / k_map_height;
    OA_CHECK(count_near(played, kbot_x, kbot_y, 1, 180) == 9);
    // The commander's square has a white edge: (255, 255, 255) is entry 215.
    OA_CHECK(count_near(played, 200 * 128 / k_map_width, 300 * 96 / k_map_height, 3, 215) > 0);

    scene.world->game.tick = 14;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 1);
    scene.world->game.tick = 15;
    scene.place(1, k_kbot, 0, 400, 100);
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 2);
    OA_CHECK(count_near(played, kbot_x, kbot_y, 1, 180) == 0);
    OA_CHECK(count_near(played, 400 * 128 / k_map_width, kbot_y, 1, 180) == 9);

    // The plant dies at tick 40: the frame at 45 flashes white there, the
    // next yellow; the one after the flash still shows the cross.
    scene.world->game.tick = 40;
    played.note_death(*scene.world, 2);
    scene.world->units[2].type_index = 0;
    scene.world->game.tick = 45;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 4);
    const int32_t plant_x = 800 * 128 / k_map_width;
    const int32_t plant_y = 600 * 96 / k_map_height;
    OA_CHECK(count_near(played, plant_x, plant_y, 2, 215) == 25);
    scene.world->game.tick = 60;
    played.observe(*scene.world);
    OA_CHECK(count_near(played, plant_x, plant_y, 8, 210) > 0); // (255, 255, 0)
    scene.world->game.tick = 120;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 9);
    OA_CHECK(count_near(played, plant_x, plant_y, 6, 108) > 0); // (153, 0, 0), the cross
    OA_CHECK(count_near(played, plant_x, plant_y, 8, 210) == 0);

    // The strip under the map holds the clock's text.
    int text_pixels = 0;
    for (uint32_t row = 96; row < played.height(); ++row)
        for (uint32_t column = 0; column < 40; ++column)
            if (pixel_at(played, static_cast<int32_t>(column), static_cast<int32_t>(row)) !=
                pixel_at(played, 0, static_cast<int32_t>(played.height()) - 1))
                ++text_pixels;
    OA_CHECK(text_pixels > 20);

    // No frame holds the kept index.
    for (const uint8_t pixel : played.last_frame())
        OA_CHECK(pixel != played.kept_index());

    scene.world->game.tick = 130;
    played.end(scene.world);
    OA_CHECK(played.frames_taken() == 10);
    OA_CHECK(played.last_tick() == 130);
    std::vector<uint8_t> file;
    OA_CHECK(played.write(file));
    OA_CHECK(file.size() > 100);
    OA_CHECK(played.frames_stored() >= 2 && played.frames_stored() <= 10);

    const std::string track = played.take_track();
    OA_CHECK(
        count_lines(
            track, "{\"kind\":\"header\",\"format\":1,\"map\":\"Ridge \\\"Test\\\" Plateau\""
        ) == 1
    );
    OA_CHECK(
        track.find("\"speed\":5,\"frames-per-second\":10,\"start-tick\":0") != std::string::npos
    );
    OA_CHECK(
        track.find(
            "\"seats\":[{\"seat\":1,\"colour\":\"#ff0000\"},{\"seat\":2,\"colour\":\"#0000ff\"}]"
        ) != std::string::npos
    );
    OA_CHECK(count_lines(track, "{\"kind\":\"frame\"") == 10);
    OA_CHECK(
        count_lines(
            track,
            "{\"kind\":\"death\",\"frame\":3,\"tick\":40,\"unit\":2,\"seat\":2,\"x\":800,\"y\":600,"
            "\"mark\":\"b\",\"type\":\"ARMSOLAR\"}"
        ) == 1
    );
    OA_CHECK(
        track.find(
            "{\"kind\":\"frame\",\"frame\":1,\"tick\":15,\"units\":[[1,1,400,100,\"m\"],[2,2,800,"
            "600,\"b\"],[3,1,200,300,\"c\"],[4,2,600,200,\"a\"]]}"
        ) != std::string::npos
    );
    OA_CHECK(count_lines(track, "{\"kind\":\"end\",\"tick\":130,\"frames\":10}") == 1);
    OA_CHECK(played.take_track().empty());
}

// A map that uses every palette entry gives up its least used one, which
// is drawn as the nearest other colour, so that it can be kept transparent.
void kept_index_freed() {
    Scene scene;
    const std::vector<uint8_t> palette = test_palette();
    movie::Start start = striped_start(palette);
    start.picture.width = 256;
    start.picture.height = 4;
    start.picture.pixels.resize(1024);
    for (std::size_t index = 0; index < 1024; ++index)
        start.picture.pixels[index] = static_cast<uint8_t>(index % 256);
    start.picture.pixels[1] = 0; // entry 1 is used three times, the others four
    start.settings.scale = 1;
    movie::Movie played;
    OA_CHECK(played.begin(start, *scene.world));
    OA_CHECK(played.kept_index() == 1);
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 1);
    for (const uint8_t pixel : played.last_frame())
        OA_CHECK(pixel != 1);
    // (0, 0, 51) is drawn as its nearest other entry, the grey (18, 18, 18).
    OA_CHECK(pixel_at(played, 257 % 256, 1) == 219);
    std::vector<uint8_t> file;
    played.end(scene.world);
    OA_CHECK(played.write(file));
}

// A death in the match's last tick flashes in the last frame, and the
// flash plays out in frames of that tick before the hold.
void end_plays_out_flashes() {
    Scene scene;
    const std::vector<uint8_t> palette = test_palette();
    movie::Movie played;
    scene.place(1, k_kbot, 0, 100, 100);
    scene.place(2, k_kbot, 1, 300, 300);
    OA_CHECK(played.begin(striped_start(palette), *scene.world));
    played.observe(*scene.world);
    scene.world->game.tick = 20;
    played.note_death(*scene.world, 2);
    scene.world->units[2].type_index = 0;
    played.end(scene.world);
    // Frame 0 at tick 0, frame 1 at tick 20 with the white disc, and three
    // more as the flash turns yellow, orange and red.
    OA_CHECK(played.frames_taken() == 5);
    OA_CHECK(played.last_tick() == 20);
    const int32_t x = 300 * 128 / k_map_width;
    const int32_t y = 300 * 96 / k_map_height;
    OA_CHECK(count_near(played, x, y, 12, 180) > 0); // the red ring, (255, 0, 0)
    const std::string track = played.take_track();
    OA_CHECK(count_lines(track, "{\"kind\":\"frame\",\"frame\":4,\"tick\":20,") == 1);
    OA_CHECK(count_lines(track, "{\"kind\":\"end\",\"tick\":20,\"frames\":5}") == 1);
}

// A replay's jump back takes a frame at once; a track-only movie draws no
// picture; settings out of range are refused.
void jumps_and_refusals() {
    Scene scene;
    const std::vector<uint8_t> palette = test_palette();
    movie::Start start = striped_start(palette);
    start.settings.pictures = false;
    movie::Movie played;
    scene.world->game.tick = 300;
    OA_CHECK(played.begin(start, *scene.world));
    played.observe(*scene.world);
    scene.world->game.tick = 330;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 3);
    scene.world->game.tick = 100;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 4);
    scene.world->game.tick = 114;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 4);
    scene.world->game.tick = 115;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 5);
    // A jump forward past two seconds of movie is a cut too.
    scene.world->game.tick = 5000;
    played.observe(*scene.world);
    OA_CHECK(played.frames_taken() == 6);
    OA_CHECK(played.last_frame().empty());
    std::vector<uint8_t> file;
    played.end(scene.world);
    OA_CHECK(!played.write(file));
    OA_CHECK(count_lines(played.take_track(), "{\"kind\":\"frame\"") == 6);

    movie::Movie refused;
    start.settings.speed_hundredths = movie::min_speed_hundredths - 1;
    OA_CHECK(!refused.begin(start, *scene.world));
    start.settings.speed_hundredths = 250;
    start.settings.frames_per_second = 0;
    OA_CHECK(!refused.begin(start, *scene.world));
    start.settings.frames_per_second = 12;
    start.settings.scale = movie::max_scale + 1;
    OA_CHECK(!refused.begin(start, *scene.world));
    start.settings.scale = 1;
    start.map_pixel_width = 0;
    OA_CHECK(!refused.begin(start, *scene.world));
    start.map_pixel_width = k_map_width;
    OA_CHECK(refused.begin(start, *scene.world));
    OA_CHECK(
        refused.take_track().find("\"speed\":2.5,\"frames-per-second\":12") != std::string::npos
    );
}

} // namespace

int main() {
    minimap_part();
    tile_picture();
    schedule_dots_and_deaths();
    kept_index_freed();
    end_plays_out_flashes();
    jumps_and_refusals();
    return oa::test::check_exit_status();
}
