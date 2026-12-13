// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign mission tables and the units a mission names.

#include "oa/kingdoms/data/campaign.hpp"

#include "oa/test/check.hpp"

#include <cstring>
#include <string>

namespace {

using oa::kingdoms::data::campaign::load_campaign;
using oa::kingdoms::data::campaign::load_mission_units;

} // namespace

int main() {
    const char* text = "[HEADER]\n"
                       "{\n"
                       "campaignside=Core;\n"
                       "}\n"
                       "[MISSION0]\n"
                       "{\n"
                       "missionfile=takmission01_mt.ota;\n"
                       "missionname=takmission01_mt;\n"
                       "Frenchmissionname=Premiere;\n"
                       "}\n"
                       "[MISSION1]\n"
                       "{\n"
                       "missionfile=second.ota;\n"
                       "}\n"
                       "[MISSION3]\n"
                       "{\n"
                       "missionname=skipped;\n"
                       "missionfile=skipped.ota;\n"
                       "}\n";
    const auto english = load_campaign(text);
    OA_CHECK(english.ok);
    OA_CHECK(english.table.count == 2);
    OA_CHECK(std::strcmp(english.table.missions[0].name, "takmission01_mt") == 0);
    OA_CHECK(std::strcmp(english.table.missions[0].file, "takmission01_mt.ota") == 0);
    OA_CHECK(std::strcmp(english.table.missions[1].name, "Error -- Unnamed Mission") == 0);
    OA_CHECK(std::strcmp(english.table.missions[1].file, "second.ota") == 0);

    const auto french = load_campaign(text, "French");
    OA_CHECK(french.ok);
    OA_CHECK(french.table.count == 2);
    OA_CHECK(std::strcmp(french.table.missions[0].name, "Premiere") == 0);
    OA_CHECK(std::strcmp(french.table.missions[1].name, "Error -- Unnamed Mission") == 0);

    const auto german = load_campaign(text, "German");
    OA_CHECK(german.ok);
    OA_CHECK(std::strcmp(german.table.missions[0].name, "takmission01_mt") == 0);

    const std::string long_name(300, 'n');
    const auto clipped = load_campaign("[MISSION0]\n{\nmissionname=" + long_name + ";\n}\n");
    OA_CHECK(clipped.ok);
    OA_CHECK(clipped.table.count == 1);
    OA_CHECK(std::strlen(clipped.table.missions[0].name) == 255);
    OA_CHECK(std::strcmp(clipped.table.missions[0].name, std::string(255, 'n').c_str()) == 0);
    OA_CHECK(clipped.table.missions[0].file[0] == '\0');

    const auto empty = load_campaign("[HEADER]\n{\ncampaignside=Core;\n}\n");
    OA_CHECK(empty.ok);
    OA_CHECK(empty.table.count == 0);

    const auto broken = load_campaign("[MISSION0]\n{\nmissionname=open\n");
    OA_CHECK(!broken.ok);
    OA_CHECK(broken.table.count == 0);
    OA_CHECK(broken.error[0] != '\0');

    const auto units = load_mission_units(
        "[ARAARCH]\n{\n}\n"
        "[arafast]\n{\nnote=1;\n}\n"
        "[Monpiran]\n{\n}\n"
    );
    OA_CHECK(units.ok);
    OA_CHECK(units.units.count == 3);
    OA_CHECK(std::strcmp(units.units.units[0], "ARAARCH") == 0);
    OA_CHECK(std::strcmp(units.units.units[1], "arafast") == 0);
    OA_CHECK(std::strcmp(units.units.units[2], "Monpiran") == 0);

    const std::string long_unit(300, 'U');
    const auto long_units = load_mission_units("[" + long_unit + "]\n{\n}\n");
    OA_CHECK(long_units.ok);
    OA_CHECK(long_units.units.count == 1);
    OA_CHECK(std::strlen(long_units.units.units[0]) == 255);

    const auto bad_units = load_mission_units("[ARAARCH]\n{\n");
    OA_CHECK(!bad_units.ok);
    OA_CHECK(bad_units.units.count == 0);

    OA_CHECK(oa::kingdoms::data::campaign::campaign_mission_capacity == 64);
    OA_CHECK(oa::kingdoms::data::campaign::mission_unit_capacity == 256);
    std::string missions;
    for (int index = 0; index < 65; ++index) {
        missions += "[MISSION";
        missions += std::to_string(index);
        missions += "]\n{\nmissionname=m;\nmissionfile=m.ota;\n}\n";
    }
    const auto too_many_missions = load_campaign(missions);
    OA_CHECK(!too_many_missions.ok);
    OA_CHECK(too_many_missions.table.count == 64);
    OA_CHECK(
        std::strcmp(
            too_many_missions.error, "the campaign names more missions than the table holds"
        ) == 0
    );

    const auto gapped = load_campaign(
        "[MISSION0]\n{\nmissionname=one;\nmissionfile=a.ota;\n}\n"
        "[MISSION64]\n{\nmissionname=later;\nmissionfile=b.ota;\n}\n"
    );
    OA_CHECK(gapped.ok);
    OA_CHECK(gapped.table.count == 1);
    OA_CHECK(std::strcmp(gapped.table.missions[0].name, "one") == 0);
    OA_CHECK(std::strcmp(gapped.table.missions[0].file, "a.ota") == 0);

    std::string unit_text;
    for (int index = 0; index < 257; ++index) {
        unit_text += "[u";
        unit_text += std::to_string(index);
        unit_text += "]\n{\n}\n";
    }
    const auto too_many_units = load_mission_units(unit_text);
    OA_CHECK(!too_many_units.ok);
    OA_CHECK(too_many_units.units.count == 256);
    return oa::test::check_exit_status();
}
