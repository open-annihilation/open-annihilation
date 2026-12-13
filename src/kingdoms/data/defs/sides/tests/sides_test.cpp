// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Side definitions: text, track numbers, fog and picture requests, and the
// eight sides the installed file names, Creon included.
#include "oa/kingdoms/data/defs_sides.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstring>
#include <memory>
#include <string>

namespace {

namespace sides = oa::kingdoms::data::defs_sides;

using sides::SideAsset;
using sides::SideTable;

bool same_text(const char* left, const char* right) {
    return std::strcmp(left, right) == 0;
}

bool tracks_are(const char* field, const char* expected, std::size_t count) {
    return std::memcmp(field, expected, count) == 0;
}

// Red in the high byte, then green, then blue.
constexpr uint32_t fog(uint32_t red, uint32_t green, uint32_t blue) noexcept {
    return (red << 16) | (green << 8) | blue;
}

void one_side_fills_its_record() {
    const char text[] = "[SIDE0]{"
                        "name=ARAMON; nameprefix=ARA; commander=ARAKING; God=ARAGOD;"
                        "musictracks=1 3 4 5; underattack_sound=AlarmAra; underattack_delay=30;"
                        "palette=ara_textures.pal; buildpalette=arabipal.pcx;"
                        "FogColor=255 255 255;"
                        "logogaf=colorlogos2; logoart=arateam;"
                        "stonegaf=ara_stone; stoneanim=basiliskstone;"
                        "frozengaf=araice; frozenanim=creonice;"
                        "buildsparklygaf=aramonbuild; buildsparklyanim=aramonbuild;"
                        "resurrectsparklygaf=aramonbuild; resurrectsparklyanim=aramonbuild;"
                        "nimbus=nimbus_aramon; waterheight=40;"
                        "}";
    SideTable table;
    OA_CHECK(sides::load_text(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 1);
    const auto& side = table.sides[0];
    OA_CHECK(same_text(side.name, "ARAMON"));
    OA_CHECK(same_text(side.nameprefix, "ARA"));
    OA_CHECK(same_text(side.commander, "ARAKING"));
    OA_CHECK(same_text(side.god, "ARAGOD"));
    OA_CHECK(same_text(side.underattack_sound, "AlarmAra"));
    OA_CHECK(side.underattack_delay == 30.0f);
    const char tracks[] = {1, 3, 4, 5, 0};
    OA_CHECK(tracks_are(side.musictracks, tracks, sizeof tracks));
    OA_CHECK(side.fog_color == 0x00ffffffu);
    OA_CHECK(side.side_index == 0);
    OA_CHECK(side.release_ptr == 0);
    OA_CHECK(side.palette == sides::side_asset_ref(0, SideAsset::palette));
    OA_CHECK(side.shade_file == sides::side_asset_ref(0, SideAsset::shade));
    OA_CHECK(side.blue_file == sides::side_asset_ref(0, SideAsset::blue));
    OA_CHECK(side.alpha_file == sides::side_asset_ref(0, SideAsset::alpha));
    OA_CHECK(side.build_palette == sides::side_asset_ref(0, SideAsset::build_palette));
    OA_CHECK(same_text(table.assets[0].palette, "ara_textures.pal"));
    OA_CHECK(same_text(table.assets[0].build_palette, "arabipal.pcx"));
    OA_CHECK(same_text(table.assets[0].logo.file, "colorlogos2"));
    OA_CHECK(same_text(table.assets[0].logo.frame, "arateam"));
    OA_CHECK(same_text(table.assets[0].stone.file, "ara_stone"));
    OA_CHECK(same_text(table.assets[0].nimbus, "nimbus_aramon"));
    OA_CHECK(side.nimbus == sides::side_asset_ref(0, SideAsset::nimbus));
    // The next section is missing, so that slot keeps only its number.
    OA_CHECK(table.sides[1].side_index == 1 && table.sides[1].name[0] == '\0');
    OA_CHECK(table.sides[2].side_index == 0);

    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    std::memset(game.get(), 0, sizeof *game);
    sides::store(game.get(), &table);
    OA_CHECK(game->side_count == 1);
    OA_CHECK(same_text(game->sides[0].name, "ARAMON"));
    OA_CHECK(game->sides[0].fog_color == 0x00ffffffu);
}

void a_gap_stops_the_load() {
    const char text[] = "[SIDE0]{name=ARAMON;}[SIDE2]{name=VERUNA; commander=VERMAGE;}";
    SideTable table;
    OA_CHECK(sides::load_text(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 1);
    OA_CHECK(same_text(table.sides[0].name, "ARAMON"));
    OA_CHECK(table.sides[0].commander[0] == '\0');
    OA_CHECK(table.sides[0].underattack_delay == 30.0f);
    OA_CHECK(table.sides[0].fog_color == 0x00ffffffu);
    OA_CHECK(table.sides[0].build_palette == 0);
    OA_CHECK(table.sides[0].logo == 0 && table.sides[0].nimbus == 0);
    OA_CHECK(table.sides[0].palette == sides::side_asset_ref(0, SideAsset::palette));
    OA_CHECK(table.sides[2].name[0] == '\0');
}

void track_numbers_keep_the_low_byte() {
    // Leading white space, one sign, then decimal digits. The value wraps at
    // 32 bits and the low byte is what the side stores. The first number is
    // longer than 64 bits; a reader that saturates stores 255 there.
    const char text[] =
        "[SIDE0]{musictracks=\v99999999999999999998 \f-1 +257 ++9 12abc 0x10;}";
    SideTable table;
    OA_CHECK(sides::load_text(text, sizeof text - 1, &table, nullptr));
    const char tracks[] = {
        static_cast<char>(254), static_cast<char>(255), 1, 0, 12, 0, 0
    };
    OA_CHECK(tracks_are(table.sides[0].musictracks, tracks, sizeof tracks));
}

void colours_tracks_and_absent_pictures() {
    const char text[] = "[SIDE0]{name=TAROS; FogColor=100 50 25; musictracks=6,7,8; buildpalette=; "
                        "nimbus=; stonegaf=ara_stone; nameprefix=TOOLONG;}"
                        "[SIDE1]{name=ONLY;}";
    SideTable table;
    OA_CHECK(sides::load_text(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 2);
    OA_CHECK(table.sides[0].fog_color == fog(100, 50, 25));
    const char tracks[] = {6, 7, 8, 0};
    OA_CHECK(tracks_are(table.sides[0].musictracks, tracks, sizeof tracks));
    OA_CHECK(table.sides[0].build_palette == 0);
    OA_CHECK(table.assets[0].build_palette[0] == '\0');
    OA_CHECK(table.sides[0].nimbus == sides::side_asset_ref(0, SideAsset::nimbus));
    OA_CHECK(table.assets[0].nimbus[0] == '\0');
    OA_CHECK(table.sides[0].stone == 0);
    OA_CHECK(same_text(table.sides[0].nameprefix, "TOO"));
    OA_CHECK(table.sides[1].fog_color == 0x00ffffffu);
    OA_CHECK(table.sides[1].musictracks[0] == '\0');
    OA_CHECK(table.sides[1].underattack_delay == 30.0f);
}

void empty_text_fails() {
    SideTable table;
    table.count = 4;
    OA_CHECK(!sides::load_text("", 0, &table, nullptr));
    OA_CHECK(table.count == 0);
    const char text[] = "[SIDE0]{name=ARAMON";
    OA_CHECK(!sides::load_text(text, sizeof text - 1, &table, nullptr));
    OA_CHECK(table.count == 0 && table.sides[0].name[0] == '\0');
}

bool ends_with(const std::filesystem::path& path, const char* name) {
    const std::string file = path.filename().string();
    const std::string wanted(name);
    if (file.size() != wanted.size())
        return false;
    for (std::size_t index = 0; index < file.size(); ++index) {
        const char left = file[index] >= 'A' && file[index] <= 'Z'
                              ? static_cast<char>(file[index] - 'A' + 'a')
                              : file[index];
        const char right = wanted[index] >= 'A' && wanted[index] <= 'Z'
                               ? static_cast<char>(wanted[index] - 'A' + 'a')
                               : wanted[index];
        if (left != right)
            return false;
    }
    return true;
}

void installed_sides() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed sides");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const oa::AssetData file = store.read("gamedata/sidedata.tdf");
    OA_CHECK(file.archived);
    OA_CHECK(ends_with(file.source, "IPData.hpi"));

    SideTable table;
    OA_CHECK(
        sides::load_text(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size()),
            &table,
            nullptr
        )
    );
    OA_CHECK(table.count == 8);
    OA_CHECK(same_text(table.sides[0].name, "ARAMON"));
    OA_CHECK(same_text(table.sides[0].commander, "ARAKING"));
    OA_CHECK(same_text(table.sides[0].god, "ARAGOD"));
    const char aramon_tracks[] = {1, 3, 4, 5, 0};
    OA_CHECK(tracks_are(table.sides[0].musictracks, aramon_tracks, sizeof aramon_tracks));
    OA_CHECK(table.sides[0].fog_color == 0x00ffffffu);
    OA_CHECK(same_text(table.assets[0].frozen.file, "araice"));
    OA_CHECK(same_text(table.assets[0].frozen.frame, "creonice"));
    OA_CHECK(same_text(table.assets[0].nimbus, "nimbus_aramon"));

    OA_CHECK(table.sides[1].fog_color == fog(100, 50, 25));
    OA_CHECK(table.sides[2].fog_color == 0x00c8e1ebu);
    const char zhon_tracks[] = {16, 17, 20, 0};
    OA_CHECK(tracks_are(table.sides[3].musictracks, zhon_tracks, sizeof zhon_tracks));
    OA_CHECK(same_text(table.sides[3].nameprefix, "ZON"));
    OA_CHECK(table.sides[3].fog_color == 0x00ffdcbeu);
    OA_CHECK(same_text(table.assets[3].palette, "zon_textures.pal"));

    OA_CHECK(same_text(table.sides[4].name, "LIFEFORMS"));
    OA_CHECK(table.sides[4].commander[0] == '\0' && table.sides[4].god[0] == '\0');
    OA_CHECK(table.sides[4].musictracks[0] == '\0');
    OA_CHECK(table.sides[4].fog_color == 0x00ffffffu);
    OA_CHECK(table.sides[4].nimbus == 0 && table.sides[4].logo == 0);
    OA_CHECK(table.sides[4].stone == sides::side_asset_ref(4, SideAsset::stone));
    OA_CHECK(same_text(table.assets[4].build_palette, "arabipal.pcx"));
    OA_CHECK(table.sides[4].underattack_delay == 30.0f);

    OA_CHECK(same_text(table.sides[7].name, "CREON"));
    OA_CHECK(same_text(table.sides[7].commander, "CRESAGE"));
    OA_CHECK(same_text(table.sides[7].god, "CREGOD"));
    OA_CHECK(same_text(table.sides[7].nameprefix, "CRE"));
    const char creon_tracks[] = {2, 10, 11, 18, 19, 0};
    OA_CHECK(tracks_are(table.sides[7].musictracks, creon_tracks, sizeof creon_tracks));
    OA_CHECK(table.sides[7].fog_color == 0x00c8f0ffu);
    OA_CHECK(same_text(table.assets[7].build_palette, "crebipal.pcx"));
    OA_CHECK(same_text(table.assets[7].logo.frame, "creteam"));
    OA_CHECK(table.sides[8].side_index == 8 && table.sides[8].name[0] == '\0');
    OA_CHECK(table.sides[9].side_index == 0);
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv))
        installed_sides();
    else {
        one_side_fills_its_record();
        a_gap_stops_the_load();
        track_numbers_keep_the_low_byte();
        colours_tracks_and_absent_pictures();
        empty_text_fails();
    }
    return oa::test::check_exit_status();
}
