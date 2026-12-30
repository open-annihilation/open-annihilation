// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The map overview against the installed maps: what it reads from a loose map
// and from a package, and every pixel it draws, taken from the files' own bytes.
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include "oa/data/limits.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms::ui::screens_skirmish;
using oa::data::limits::MapSide;
using oa::formats::gui::Widget;
using oa::kingdoms::present::surface::Frame;
namespace fs = std::filesystem;

constexpr uint16_t untouched = 0x1234;
constexpr uint16_t black = 0x8000;

/// One installed map, as its description and its ground file state it, and
/// where its overview lands in a 128x127 control.
struct Installed {
    const char* name{};
    bool packaged{};
    const char* description{};
    const char* kingdom{};
    int32_t starts{};
    int32_t cells_across{}, cells_down{}; ///< the ground's size, border included
    int32_t left{}, top{};                ///< first drawn pixel inside the control
    int32_t columns{}, rows{};            ///< drawn pixels
    int32_t x_step{}, y_step{};           ///< picture pixels per drawn pixel, in 1/65536
};

// A wide loose map and a tall packaged one. Play covers 318x184 and 286x408 cells.
constexpr Installed wide{
    "Varro Passage",
    false,
    "10 x 6  2 Player  32MB (Scripted)",
    "",
    2,
    320,
    192,
    0,
    27,
    127,
    73,
    64000,
    63740
};
constexpr Installed tall{
    "Two Sins", true, "9 x 13, 2 players, 32MB", "taros", 2, 288, 416, 19, 0, 88, 127, 64063, 64503
};

uint32_t word(std::span<const uint8_t> bytes, size_t at) {
    return static_cast<uint32_t>(
        bytes[at] | bytes[at + 1] << 8 | bytes[at + 2] << 16 | bytes[at + 3] << 24
    );
}

/// The map's two files, loose or from its package.
struct Files {
    std::optional<oa::AssetData> description{};
    std::optional<oa::AssetData> ground{};

    Files(const oa::AssetStore& store, const Installed& map) {
        if (map.packaged) {
            OA_CHECK(read_map_package(store, std::string("kmap/") + map.name, description, ground)
                         .empty());
        } else {
            description = store.read_if_present(std::string("maps/") + map.name + ".ota");
            ground = store.read_if_present(std::string("maps/") + map.name + ".tnt");
        }
        OA_CHECK(description && ground);
    }

    /// The kingdom named in the description, in the file's own spelling.
    std::string kingdom() const {
        std::string text(description->bytes.begin(), description->bytes.end());
        std::ranges::transform(text, text.begin(), [](char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        });
        const auto at = text.find("kingdom=");
        OA_CHECK(at != std::string::npos);
        return at == std::string::npos ? "" : text.substr(at + 8, text.find(';', at) - at - 8);
    }
};

/// The colours at the end of the kingdom's picture.
std::vector<uint8_t> kingdom_colours(const oa::AssetStore& store, const std::string& kingdom) {
    const auto picture = store.read_if_present("palettes/" + kingdom + ".pcx");
    constexpr size_t size = 256 * 3;
    OA_CHECK(picture && picture->bytes.size() > size);
    if (!picture || picture->bytes.size() <= size)
        return std::vector<uint8_t>(size);
    return {picture->bytes.end() - static_cast<std::ptrdiff_t>(size), picture->bytes.end()};
}

Widget control(int32_t x, int32_t y, int32_t width, int32_t height) {
    Widget box;
    box.x = x;
    box.y = y;
    box.width = width;
    box.height = height;
    return box;
}

Frame blank(int32_t width, int32_t height) {
    Frame frame(width, height);
    std::fill_n(frame.pixels(), static_cast<size_t>(frame.stride()) * frame.height(), untouched);
    return frame;
}

uint16_t pixel(const Frame& frame, int32_t x, int32_t y) {
    return frame.pixels()[y * frame.stride() + x];
}

size_t drawn(const Frame& frame) {
    size_t count = 0;
    for (int32_t y = 0; y < frame.height(); ++y)
        for (int32_t x = 0; x < frame.width(); ++x)
            count += pixel(frame, x, y) != untouched;
    return count;
}

void check_map(const oa::AssetStore& store, const Installed& map) {
    const Files files(store, map);
    if (!files.description || !files.ground)
        return;
    const std::span<const uint8_t> ground = files.ground->bytes;
    constexpr size_t width_at = 4, height_at = 8, picture_at = 44;
    OA_CHECK(word(ground, width_at) == static_cast<uint32_t>(map.cells_across));
    OA_CHECK(word(ground, height_at) == static_cast<uint32_t>(map.cells_down));
    const auto picture = word(ground, picture_at);
    const auto across = word(ground, picture), down = word(ground, picture + 4);
    const auto indices = ground.subspan(picture + 8, size_t{across} * down);
    const auto kingdom = files.kingdom();
    OA_CHECK(!*map.kingdom || kingdom == map.kingdom);
    const auto colours = kingdom_colours(store, kingdom);

    Preview preview;
    preview.read(store, map.name, nullptr);
    OA_CHECK(preview.description == map.description);
    OA_CHECK(preview.capacity == map.starts);
    OA_CHECK(preview.columns == map.cells_across - 2);
    OA_CHECK(preview.rows == map.cells_down - 8);
    OA_CHECK(preview.image.width == across && preview.image.height == down);
    OA_CHECK(std::ranges::equal(preview.image.palette_indices, indices));
    OA_CHECK(std::ranges::equal(preview.colours, colours));
    if (oa::test::failed_checks())
        return;

    const auto box = control(5, 3, 128, 127);
    auto frame = blank(160, 140);
    preview.draw(frame, box);
    size_t wrong = 0;
    for (int32_t y = 0; y < frame.height(); ++y) {
        for (int32_t x = 0; x < frame.width(); ++x) {
            const auto in_x = x - box.x, in_y = y - box.y;
            auto expected = untouched;
            if (in_x >= 0 && in_x < box.width && in_y >= 0 && in_y < box.height) {
                expected = black;
                const auto column = in_x - map.left, row = in_y - map.top;
                if (column >= 0 && column < map.columns && row >= 0 && row < map.rows) {
                    const auto from = static_cast<size_t>((row * map.y_step) >> 16) * across +
                                      static_cast<size_t>((column * map.x_step) >> 16);
                    const auto* rgb = &colours[size_t{indices[from]} * 3];
                    expected = oa::kingdoms::present::palette::pack_opaque(rgb[0], rgb[1], rgb[2]);
                }
            }
            wrong += pixel(frame, x, y) != expected;
        }
    }
    OA_CHECK(wrong == 0);
}

/// The page's element: the file's stored indices through its kingdom's colours,
/// one sample for one from the top left. Index 9 and the uncovered edge stay clear.
void check_place(
    const oa::AssetStore& store, const char* name, bool packaged, bool has_open_index
) {
    const Installed map{name, packaged, "", "", 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const Files files(store, map);
    if (!files.description || !files.ground)
        return;
    const std::span<const uint8_t> ground = files.ground->bytes;
    constexpr size_t picture_at = 44;
    const auto picture = word(ground, picture_at);
    const auto across = word(ground, picture);
    const auto down = word(ground, picture + 4);
    OA_CHECK(across > 0 && down > 0 && picture + 8 + size_t{across} * down <= ground.size());
    if (across == 0 || down == 0 || picture + 8 + size_t{across} * down > ground.size())
        return;
    const auto indices = ground.subspan(picture + 8, size_t{across} * down);
    const auto colours = kingdom_colours(store, files.kingdom());
    constexpr int32_t side = 128;
    constexpr uint16_t clear = 0x7c1f;
    OA_CHECK(across < static_cast<uint32_t>(side) && down < static_cast<uint32_t>(side));
    std::vector<uint16_t> expected(static_cast<size_t>(side) * side, clear);
    int open = 0;
    for (uint32_t y = 0; y < down && y < static_cast<uint32_t>(side); ++y) {
        for (uint32_t x = 0; x < across && x < static_cast<uint32_t>(side); ++x) {
            const auto index = indices[size_t{y} * across + x];
            if (index == 9) {
                ++open;
                continue;
            }
            const auto* rgb = &colours[size_t{index} * 3];
            expected[size_t{y} * side + x] =
                oa::kingdoms::present::palette::pack_opaque(rgb[0], rgb[1], rgb[2]);
        }
    }
    OA_CHECK((open > 0) == has_open_index);

    Preview preview;
    preview.read(store, name, nullptr);
    std::vector<uint16_t> samples(expected.size(), untouched);
    preview.place(samples.data(), side, side);
    OA_CHECK(samples == expected);
    if (!has_open_index) {
        std::vector<uint16_t> distinct = samples;
        std::ranges::sort(distinct);
        OA_CHECK(std::ranges::unique(distinct).begin() - distinct.begin() > 8);
    }
}

/// A map that cannot be read leaves the page's element clear.
void check_place_missing(const oa::AssetStore& store) {
    Preview preview;
    preview.read(store, "no such map", nullptr);
    std::vector<uint16_t> samples(4, untouched);
    preview.place(samples.data(), 2, 2);
    OA_CHECK((samples == std::vector<uint16_t>{0x7c1f, 0x7c1f, 0x7c1f, 0x7c1f}));
}

/// A control is drawn whole or not at all.
void check_bounds(const oa::AssetStore& store) {
    Preview preview;
    preview.read(store, tall.name, nullptr);
    const auto marks = [&](const Preview& shown, const Widget& box) {
        auto frame = blank(60, 50);
        shown.draw(frame, box);
        return drawn(frame);
    };
    OA_CHECK(marks(preview, control(0, 0, 60, 50)) == 60 * 50);
    OA_CHECK(marks(preview, control(59, 49, 1, 1)) == 1);
    for (const auto& outside :
         {control(-1, 0, 60, 50),
          control(0, -1, 60, 50),
          control(1, 0, 60, 50),
          control(0, 1, 60, 50),
          control(0, 0, 61, 50),
          control(0, 0, 60, 51),
          control(0, 0, 0, 50),
          control(0, 0, 60, 0)})
        OA_CHECK(marks(preview, outside) == 0);

    // Without a picture or a playable size there is nothing to draw.
    const auto without = [&](auto change) {
        auto shown = preview;
        change(shown);
        return marks(shown, control(0, 0, 60, 50));
    };
    OA_CHECK(without([](Preview& p) { p.image.width = 0; }) == 0);
    OA_CHECK(without([](Preview& p) { p.image.height = 0; }) == 0);
    OA_CHECK(without([](Preview& p) { p.columns = 0; }) == 0);
    OA_CHECK(without([](Preview& p) { p.rows = 0; }) == 0);

    // The narrowest map still gives one column, which is the exclusive one.
    preview.columns = 1;
    auto frame = blank(60, 50);
    preview.draw(frame, control(0, 0, 60, 50));
    for (int32_t y = 0; y < frame.height(); ++y)
        for (int32_t x = 0; x < frame.width(); ++x)
            OA_CHECK(pixel(frame, x, y) == black);
}

void write(const fs::path& path, std::span<const uint8_t> bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
}

void write(const fs::path& path, const std::string& text) {
    write(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

/// A map that cannot be shown keeps its description and has no overview.
void check_unreadable(const fs::path& game, const oa::AssetStore& installed) {
    Preview preview;
    preview.read(installed, wide.name, nullptr);
    OA_CHECK(preview.image.width != 0);
    preview.read(installed, "no such map", nullptr);
    OA_CHECK(preview.description.empty() && preview.capacity == 0);
    OA_CHECK(preview.image.width == 0 && preview.columns == 0 && preview.rows == 0);

    const Files files(installed, wide);
    if (!files.ground)
        return;
    const auto scratch = oa::test::make_scratch_directory("kingdoms-map-overview");
    const auto describe = [&](const std::string& name, const std::string& kingdom) {
        write(
            scratch / "maps" / (name + ".ota"),
            "[GlobalHeader]{MissionName=" + name + ";MissionDescription=Marked;Kingdom=" + kingdom +
                ";[Map Data]{Type=Network 1;[specials]{"
                "[special0]{specialwhat=STARTPOS1;XPos=1;ZPos=1;}"
                "[special1]{specialwhat=startpos2;XPos=2;ZPos=2;}"
                "[special2]{specialwhat=StartPos;XPos=3;ZPos=3;}"
                "[special3]{specialwhat=WavePoint1;XPos=4;ZPos=4;}}}}"
        );
    };
    const auto& ground = files.ground->bytes;
    describe("sound", "taros");
    write(scratch / "maps" / "sound.tnt", ground);
    describe("groundless", "taros");
    describe("damaged", "taros");
    write(scratch / "maps" / "damaged.tnt", std::string("not a map"));
    describe("stateless", "nowhere");
    write(scratch / "maps" / "stateless.tnt", ground);
    describe("colourless", "spoiled");
    write(scratch / "maps" / "colourless.tnt", ground);
    write(scratch / "palettes" / "spoiled.pcx", std::string("not a picture"));
    // A ground file may leave its overview out.
    auto plain = ground;
    std::fill_n(plain.begin() + 44, 4, uint8_t{});
    describe("pictureless", "taros");
    write(scratch / "maps" / "pictureless.tnt", plain);
    // One cell past the side the game plays.
    auto past = ground;
    constexpr uint32_t past_side = oa::data::limits::base_map_side + 1;
    for (size_t i = 0; i < 4; ++i)
        past[4 + i] = static_cast<uint8_t>(past_side >> (8 * i));
    describe("past", "taros");
    write(scratch / "maps" / "past.tnt", past);
    oa::AssetStore store(std::vector<fs::path>{scratch, game});
    store.discover(oa::kingdoms_discovery_plan());
    for (const char* name :
         {"sound", "groundless", "damaged", "stateless", "colourless", "pictureless"}) {
        preview.read(store, name, nullptr);
        OA_CHECK(preview.description == "Marked");
        // Both spellings mark a start. A marker without a number marks none.
        OA_CHECK(preview.capacity == 2);
        const bool shown = std::string_view(name) == "sound";
        OA_CHECK((preview.image.width != 0) == shown);
        OA_CHECK((preview.columns != 0) == shown && (preview.rows != 0) == shown);
    }
    preview.read(store, "past", nullptr);
    OA_CHECK(preview.description == oa::data::limits::oversized_map_sentence);
    OA_CHECK(preview.capacity == 2 && preview.image.width == 0);
    // A profile with a wider side takes it. This ground is then only cut short.
    const MapSide wider{past_side};
    preview.read(store, "past", &wider);
    OA_CHECK(preview.description == "Marked" && preview.image.width == 0);
    fs::remove_all(scratch);
}

} // namespace

int main() {
    const auto game = oa::test::require_kingdoms_game_directory("map overview");
    oa::AssetStore store(game);
    store.discover(oa::kingdoms_discovery_plan());
    check_map(store, wide);
    check_map(store, tall);
    check_place(store, wide.name, wide.packaged, false);
    check_place(store, tall.name, tall.packaged, false);
    check_place(store, "Waterworks", true, true);
    check_place_missing(store);
    check_bounds(store);
    check_unreadable(game, store);
    return oa::test::check_exit_status();
}
