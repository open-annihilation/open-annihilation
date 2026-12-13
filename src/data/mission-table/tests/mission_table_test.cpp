// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared mission list: a gap, a language name and an unnamed mission.

#include "oa/data/mission_table.hpp"

#include "oa/test/check.hpp"

#include <cstring>

namespace {

using oa::data::mission_table::count_missions;
using oa::data::mission_table::mission_block;
using oa::data::mission_table::mission_file;
using oa::data::mission_table::mission_title;
using oa::data::mission_table::unnamed_mission;

} // namespace

int main() {
    const char* text = "[MISSION0]\n"
                       "{\n"
                       "missionname=One;\n"
                       "missionfile=one.ota;\n"
                       "Frenchmissionname=Un;\n"
                       "}\n"
                       "[MISSION1]\n"
                       "{\n"
                       "missionfile=two.ota;\n"
                       "}\n"
                       "[MISSION3]\n"
                       "{\n"
                       "missionname=Skipped;\n"
                       "}\n";
    oa::formats::tdf::OwnedDocument document;
    OA_CHECK(document.parse(text));
    const oa::formats::tdf::Block* root = document.root();
    OA_CHECK(count_missions(root, 256) == 2);
    OA_CHECK(count_missions(root, 1) == 1);
    OA_CHECK(mission_block(root, 1) != nullptr);
    OA_CHECK(mission_block(root, 2) == nullptr);

    char name[0x100];
    char file[0x100];
    mission_title(mission_block(root, 0), {}, name, sizeof name);
    mission_file(mission_block(root, 0), file, sizeof file);
    OA_CHECK(std::strcmp(name, "One") == 0);
    OA_CHECK(std::strcmp(file, "one.ota") == 0);
    mission_title(mission_block(root, 0), "French", name, sizeof name);
    OA_CHECK(std::strcmp(name, "Un") == 0);
    mission_title(mission_block(root, 0), "German", name, sizeof name);
    OA_CHECK(std::strcmp(name, "One") == 0);
    mission_title(mission_block(root, 1), {}, name, sizeof name);
    OA_CHECK(std::strcmp(name, unnamed_mission) == 0);
    return oa::test::check_exit_status();
}
