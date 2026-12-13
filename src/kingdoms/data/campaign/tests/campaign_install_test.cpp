// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every campaign table and mission unit list in the Kingdoms installation.

#include "oa/kingdoms/data/campaign.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr char kBook[] = "camps/book of darien.tdf";
constexpr char kPlague[] = "camps/the iron plague.tdf";
constexpr char kAlternate[] = "camps/ipalt.tdf";

constexpr std::string_view kBookMissions[] = {
    "takmission01_mt", "takmission02_mt", "takmission03_mt", "takmission04_ph", "takmission05_dh",
    "takmission06_ph", "takmission07_ph", "takmission08_dh", "takmission09_dh", "takmission10_dh",
    "takmission11_dh", "takmission12_mt", "takmission13_ph", "takmission14_ph", "takmission15_ph",
    "takmission16_mt", "takmission17_mt", "takmission18_ph", "takmission19_ph", "takmission20_ph",
    "takmission21_ph", "takmission22_ph", "takmission23_ph", "takmission24_mt", "takmission25_dh",
    "takmission26_dh", "takmission27_mt", "takmission28_dh", "takmission29_dh", "takmission30_dh",
    "takmission31_dh", "takmission32_mt", "takmission33_mt", "takmission34_mt", "takmission35_mt",
    "takmission36_mt", "takmission37_mt", "takmission38_mt", "takmission39_mt", "takmission39a_mt",
    "takmission40_dh", "takmission41_dh", "takmission42_dh", "takmission43_ph", "takmission44_dh",
    "takmission45_ph", "takmission46_dh", "takmission47_ph",
};

constexpr std::string_view kPlagueMissions[] = {
    "takx01_dh", "takx02_ph", "takx03_ph", "takx04_ph", "takx05_ph", "takx06_dh", "takx07_ph",
    "takx08_ph", "takx09_mt", "takx10_mt", "takx11_mt", "takx12_mt", "takx13_mt", "takx14_mt",
    "takx15_dh", "takx16_mt", "takx17_ph", "takx18_ph", "takx19_dh", "takx20_dh", "takx21_dh",
    "takx22_mt", "takx23_ph", "takx24_mt", "takx25_dh",
};

constexpr std::string_view kAlternateMissions[] = {
    "takx01_dh", "takx02_ph", "takx03_ph", "takx04_ph", "takx05_ph", "takx06_dh", "takx07_ph",
    "takx08_ph", "takx09_mt", "takx10_mt", "takx11_mt", "takx12_mt", "takx13_mt", "takx14_mt",
    "takx15_dh", "takx16_mt", "takx17_ph", "takx18_ph", "takx19_dh", "takx20_dh", "takx21_dh",
    "takx22_mt", "takx23_ph", "takx24_mt", "takx26_dh",
};

constexpr std::string_view kFirstMissionUnits[] = {
    "ARAARCH",
    "ARABROAD",
    "ARAHEAL",
    "ARASWORD",
    "MONGHOUL",
    "NPCBEG",
    "NPCEMEN",
    "NPCMERCH",
    "NPCPEAS",
    "TARZOM",
};

std::string text_of(const oa::AssetData& data) {
    return std::string(data.bytes.begin(), data.bytes.end());
}

const std::string* find_path(const std::vector<std::string>& paths, std::string_view name) {
    for (const auto& path : paths)
        if (path == name)
            return &path;
    return nullptr;
}

void check_table(
    const oa::kingdoms::data::campaign::CampaignTable& table,
    const std::string_view* names,
    std::size_t count
) {
    OA_CHECK(static_cast<std::size_t>(table.count) == count);
    if (static_cast<std::size_t>(table.count) != count)
        return;
    for (std::size_t index = 0; index < count; ++index) {
        const std::string name{names[index]};
        OA_CHECK(std::strcmp(table.missions[index].name, name.c_str()) == 0);
        const std::string file = std::string{names[index]} + ".ota";
        OA_CHECK(std::strcmp(table.missions[index].file, file.c_str()) == 0);
    }
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the campaign tables");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto campaigns = store.list_effective_in_mount_order("camps", ".tdf");
    OA_CHECK(campaigns.size() == 3);
    const std::string* book = find_path(campaigns, kBook);
    const std::string* plague = find_path(campaigns, kPlague);
    const std::string* alternate = find_path(campaigns, kAlternate);
    OA_CHECK(book != nullptr && plague != nullptr && alternate != nullptr);
    if (book != nullptr) {
        const auto loaded = oa::kingdoms::data::campaign::load_campaign(text_of(store.read(*book)));
        OA_CHECK(loaded.ok);
        check_table(loaded.table, kBookMissions, std::size(kBookMissions));
    }
    if (plague != nullptr) {
        const auto loaded =
            oa::kingdoms::data::campaign::load_campaign(text_of(store.read(*plague)));
        OA_CHECK(loaded.ok);
        check_table(loaded.table, kPlagueMissions, std::size(kPlagueMissions));
    }
    if (alternate != nullptr) {
        const auto loaded =
            oa::kingdoms::data::campaign::load_campaign(text_of(store.read(*alternate)));
        OA_CHECK(loaded.ok);
        check_table(loaded.table, kAlternateMissions, std::size(kAlternateMissions));
    }

    const auto missions = store.list_effective_in_mount_order("missions", ".tdf");
    OA_CHECK(missions.size() == 64);
    bool saw_first = false;
    bool saw_last = false;
    for (const std::string& path : missions) {
        const auto loaded =
            oa::kingdoms::data::campaign::load_mission_units(text_of(store.read(path)));
        OA_CHECK(loaded.ok);
        OA_CHECK(loaded.units.count > 0);
        if (path == "missions/takmission01_mt.tdf") {
            saw_first = true;
            OA_CHECK(static_cast<std::size_t>(loaded.units.count) == std::size(kFirstMissionUnits));
            if (static_cast<std::size_t>(loaded.units.count) == std::size(kFirstMissionUnits)) {
                for (int32_t index = 0; index < loaded.units.count; ++index)
                    OA_CHECK(
                        std::strcmp(loaded.units.units[index], kFirstMissionUnits[index].data()) ==
                        0
                    );
            }
        }
        if (path == "missions/takx26_dh.tdf") {
            saw_last = true;
            OA_CHECK(loaded.units.count == 203);
            bool fast = false;
            bool piran = false;
            for (int32_t index = 0; index < loaded.units.count; ++index) {
                fast = fast || std::strcmp(loaded.units.units[index], "arafast") == 0;
                piran = piran || std::strcmp(loaded.units.units[index], "Monpiran") == 0;
            }
            OA_CHECK(fast);
            OA_CHECK(piran);
        }
    }
    OA_CHECK(saw_first);
    OA_CHECK(saw_last);
    return oa::test::check_exit_status();
}
