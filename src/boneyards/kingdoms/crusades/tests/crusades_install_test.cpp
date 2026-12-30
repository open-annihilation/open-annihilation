// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed Darien definition and pictures: territory names, the owners'
// colours of the painted map, the crests and the side shields. The answers
// then come from a Rover replay through the War Room session: they refresh all
// 313 territories and leave each one's briefing text as the definition has it.

#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_warroom.hpp"
#include "oa/formats/hpi.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_crusades;
using oa::boneyards::ServiceResult;

constexpr const char* kReplay = OA_KINGDOMS_CRUSADES_TEST_DATA "/territory_answers.replay";

uint16_t pixel_at(const PaintedMap& map, int32_t x, int32_t y) {
    return map.pixels
        [static_cast<std::size_t>(y) * static_cast<std::size_t>(map.width) +
         static_cast<std::size_t>(x)];
}

/// Pixels of a crest that are not the clear colour.
std::ptrdiff_t painted_pixels(const ColourPicture& crest) {
    return static_cast<std::ptrdiff_t>(crest.pixels.size()) -
           std::count(crest.pixels.begin(), crest.pixels.end(), 0x7c1f);
}

void check_loaded(const CrusadesData& data) {
    OA_CHECK(data.map.name == "Darien");
    OA_CHECK(data.painted.width == 1672 && data.painted.height == 1083);

    // Territories in ascending id order, with the definition's own text.
    const Territory& torcairn = data.map.territories[0];
    OA_CHECK(torcairn.terr_id == 8193);
    OA_CHECK(torcairn.name == "Torcairn");
    const Territory& geola = data.map.territories[2];
    OA_CHECK(geola.terr_id == 8195);
    OA_CHECK(geola.name == "Geola's Inlet");
    OA_CHECK(
        geola.description.rfind("A long, rambling bay leading from the Sea of Mannan", 0) == 0
    );
    OA_CHECK(geola.terrain == "Coastal");
    OA_CHECK(geola.native_race == "Aramon");
    OA_CHECK(find_territory(data.map, 8195) == 2);

    // Every territory starts contested, painted in the contested colours.
    OA_CHECK(pixel_at(data.painted, 232, 387) == 0xc861); // Torcairn's anchor
    OA_CHECK(pixel_at(data.painted, 240, 483) == 0xb041); // Whisper Hills' anchor
    OA_CHECK(pixel_at(data.painted, 330, 359) == 0xc861); // Geola's Inlet's anchor
    OA_CHECK(pixel_at(data.painted, 93, 0) == 0x8000);    // a border pixel stays black

    OA_CHECK(data.honor_shield.width == 114 && data.honor_shield.height == 200);
    OA_CHECK(data.terror_shield.width == 140 && data.terror_shield.height == 235);
    const CrestPictures& crests = data.crests;
    OA_CHECK(!crests.icons.frames.empty() && crests.standards.frames.size() >= 2);
    OA_CHECK(!crests.shadows.frames.empty());
    OA_CHECK(crests.primary.frames.size() == crests.shadows.frames.size());
    OA_CHECK(crests.secondary.frames.size() == crests.shadows.frames.size());
    OA_CHECK(crests.lift.size() >= crests.shadows.frames.size());
}

void check_refreshed(const CrusadesData& data) {
    // The extra fills and the six set pixels of the painted map.
    OA_CHECK(pixel_at(data.painted, 367, 869) != 0xfc1f); // Peream Woods' second region
    constexpr int32_t set_pixels[6][2] = {
        {994, 139}, {1175, 284}, {680, 827}, {995, 449}, {1185, 428}, {206, 974}
    };
    for (const int32_t (&point)[2] : set_pixels)
        OA_CHECK(pixel_at(data.painted, point[0], point[1]) == 0xff20);

    // Honor and Terror colours where the letters put them.
    OA_CHECK(pixel_at(data.painted, 232, 387) == 0xc26c); // Torcairn in Honor's colours
    OA_CHECK(pixel_at(data.painted, 240, 483) == 0xa8c4); // Whisper Hills in Terror's colours
    OA_CHECK(pixel_at(data.painted, 330, 359) == 0xc861); // Geola's Inlet still contested
    OA_CHECK(pixel_at(data.painted, 93, 0) == 0x8000);

    // Every territory, by the rules the replay's heading gives.
    constexpr Owner owners[] = {Owner::honor, Owner::terror, Owner::contested};
    int32_t index = 0;
    int32_t contested = 0;
    for (const Territory& territory : data.map.territories) {
        OA_CHECK(territory.owner == owners[index % 3]);
        if (territory.owner == Owner::contested) {
            OA_CHECK(territory.activity_count == contested % 14 + 1);
            OA_CHECK(territory.activity_side == contested % 3);
            const float size = static_cast<float>(0x41 + contested % 26) * (1.0f / 255.0f);
            OA_CHECK(territory.activity_scale == size);
            ++contested;
        } else {
            OA_CHECK(territory.activity_count == 0);
        }
        const Crest crest{
            0, index / 10 % 10 * 16 + index % 10, index % 7, index % 8, index % 9, index % 5
        };
        OA_CHECK(territory.crest == (index < 120 ? crest : Crest{}));
        ++index;
    }
    OA_CHECK(contested == 104);

    const Territory& geola = data.map.territories[2];
    OA_CHECK(geola.contest_line == "1d 1h 1m Contested");
    OA_CHECK(geola.contest_duration == "1 days 1 hours and 1 minutes");
    OA_CHECK(geola.momentum_line == "Honor has momentum ( 2 / 3 )");
    OA_CHECK(geola.map_type == "Coastal");
    OA_CHECK(geola.map_revealed == true && geola.on_death == false && !geola.line_of_sight);
    OA_CHECK(geola.honor_races == "Aramon" && geola.terror_races == "Taros");
    OA_CHECK(geola.honor_houses[0].name == "House Lern");
    OA_CHECK(painted_pixels(geola.honor_houses[0].picture) > 0);
    OA_CHECK(geola.terror_houses[0].crest.kind == 1);
    OA_CHECK(painted_pixels(geola.terror_houses[0].picture) > 0);
    OA_CHECK(
        data.map.event_line == "Geola's Inlet is now controlled by Honor. "
                               "Sir Robin owns top honors in this land."
    );
    const std::vector<NeededTerritory> needed{{1, Owner::honor}, {2, Owner::contested}};
    OA_CHECK(data.map.needed == needed);
}

/// The War Room reads the game's files as the game does: with no installation
/// folder named, the map comes from the store, and a mod's file wins over the game's.
void check_game_files(const std::filesystem::path& game) {
    const auto mod = oa::test::make_scratch_directory("oa-crusades-mod");
    const auto metagame = mod / "Boneyards" / "Metagame";
    std::filesystem::create_directories(metagame);
    std::ofstream(metagame / "PreInit.jje", std::ios::binary) << "THC";
    oa::AssetStore store(std::vector<std::filesystem::path>{mod, game});
    store.discover(oa::kingdoms_discovery_plan());

    oa::boneyards::kingdoms_warroom::WarRoomSession session;
    oa::boneyards::kingdoms_warroom::SessionConfig config{};
    config.replay_file = kReplay;
    config.files.context = &store;
    config.files.store = [](void* context) { return static_cast<const oa::AssetStore*>(context); };
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    OA_CHECK(session.status().territories_loaded);
    const CrusadesData& held = session.territories();
    check_loaded(held);
    OA_CHECK(held.opening_owners == "THC");
    session.shutdown();
    std::filesystem::remove_all(mod);
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Darien territory map");
    CrusadesData data{};
    std::string error;
    OA_CHECK(load_crusades_data(folder.string(), &data, &error));
    if (!error.empty())
        std::fprintf(stderr, "%s\n", error.c_str());
    OA_CHECK(data.map.territories.size() == 313);
    if (data.map.territories.size() != 313)
        return oa::test::check_exit_status();
    check_loaded(data);

    oa::boneyards::kingdoms_warroom::WarRoomSession session;
    oa::boneyards::kingdoms_warroom::SessionConfig config{};
    config.install_dir = folder.string();
    config.replay_file = kReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    // The login the player makes on the login console.
    OA_CHECK(session.login({"oa_check", "", false, nullptr}) == ServiceResult::pending);
    const auto pump = [&session] {
        for (int frame = 0; frame < 8; ++frame)
            session.pump(0);
    };
    pump();
    OA_CHECK(session.enter_crusades({8195, "d6"}) == ServiceResult::pending);
    OA_CHECK(session.selected_territory() == 2);
    pump();
    OA_CHECK(session.status().crusades_anew);
    // The map asked for the territory's status itself when it opened.
    for (const char* kind : {"recon", "mapinfo"}) {
        OA_CHECK(session.request_territory(8195, kind) == ServiceResult::pending);
        pump();
    }
    const CrusadesData& held = session.territories();
    OA_CHECK(held.map.territories.size() == 313);
    if (held.map.territories.size() == 313) {
        check_refreshed(held);
        std::size_t at = 0;
        for (const Territory& territory : held.map.territories) {
            const Territory& written = data.map.territories[at++];
            OA_CHECK(!territory.description.empty());
            OA_CHECK(territory.name == written.name);
            OA_CHECK(territory.description == written.description);
        }
    }
    session.shutdown();
    check_game_files(folder);
    return oa::test::check_exit_status();
}
