// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A formation line's values and refusals, and the places its units stand,
// which are the places the place lines a generator would write stand.
#include "stage_formation.hpp"
#include "oa/test/check.hpp"

#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using oa::app::StageFormation;

/// Reads the words after `formation`.
bool read(const std::string& text, StageFormation& formation, std::string& error) {
    std::istringstream line(text);
    return oa::app::read_stage_formation(line, formation, error);
}

/// Reads every value, the facing included and left out.
void complete_lines() {
    StageFormation formation;
    std::string error;
    OA_CHECK(read("1 ARMPW 7 3520 128 3 48 east  ", formation, error));
    OA_CHECK(
        formation.player == 1 && formation.type == "ARMPW" && formation.count == 7 &&
        formation.x == 3520 && formation.z == 128 && formation.columns == 3 &&
        formation.spacing == 48 && formation.facing == "east"
    );
    OA_CHECK(read("0 CORAK 1 0 0 1 1", formation, error));
    OA_CHECK(formation.player == 0 && formation.count == 1 && formation.facing.empty());
    OA_CHECK(read("0 CORAK 65535 0 0 65535 4096 west", formation, error));
    OA_CHECK(formation.count == 65535 && formation.spacing == 4096);
}

/// Refuses a short line, values out of range and words after the facing,
/// keeping the formation read before.
void refused_lines() {
    StageFormation formation;
    std::string error;
    OA_CHECK(read("1 ARMPW 7 3520 128 3 48 east", formation, error));
    for (const auto* text :
         {"",
          "1 ARMPW 7 3520 128 3",
          "1 ARMPW seven 3520 128 3 48",
          "1 ARMPW 0 3520 128 3 48",
          "1 ARMPW -1 3520 128 3 48",
          "1 ARMPW 65536 3520 128 3 48",
          "1 ARMPW 7 3520 128 0 48",
          "1 ARMPW 7 3520 128 3 0",
          "1 ARMPW 7 3520 128 3 -48",
          "1 ARMPW 7 3520 128 3 4097",
          "1 ARMPW 7 3520 128 3 48 east north"}) {
        error.clear();
        OA_CHECK(!read(text, formation, error));
        OA_CHECK(!error.empty());
        OA_CHECK(formation.count == 7 && formation.facing == "east");
    }
}

/// Places rows of COLUMNS units across from X, each row SPACING below the
/// one before, the last row short; the far corner is the widest row's last
/// column and the last row.
void rows_of_units() {
    StageFormation formation;
    std::string error;
    OA_CHECK(read("1 ARMPW 7 3520 128 3 48", formation, error));
    const std::vector<std::array<int64_t, 2>> expected{
        {3520, 128}, {3568, 128}, {3616, 128}, {3520, 176}, {3568, 176}, {3616, 176}, {3520, 224}
    };
    for (uint32_t index = 0; index < expected.size(); ++index)
        OA_CHECK(oa::app::formation_point(formation, index) == expected[index]);
    OA_CHECK((oa::app::formation_far_corner(formation) == std::array<int64_t, 2>{3616, 224}));
    OA_CHECK(read("1 ARMPW 2 3520 128 3 48", formation, error));
    OA_CHECK((oa::app::formation_far_corner(formation) == std::array<int64_t, 2>{3568, 128}));
    // The farthest a line reaches stays within 64 bits.
    OA_CHECK(read("1 ARMPW 65535 2147483647 2147483647 1 4096", formation, error));
    OA_CHECK(
        (oa::app::formation_far_corner(formation) ==
         std::array<int64_t, 2>{2147483647, 2147483647 + int64_t{65534} * 4096})
    );
}

/// The 20,000 units of formation lines a battle might hold stand where the
/// place lines a generator writes for them stand: every one on its own
/// map pixel, in the order the place lines give.
void twenty_thousand_units() {
    const std::vector<std::string> lines{
        "1 ARMPW 7800 3520 128 12 48 east",
        "1 ARMROCK 2200 1000 128 22 32 east",
        "0 CORAK 7800 6192 128 12 48 west",
        "0 CORSTORM 2200 8000 128 22 32 west",
    };
    std::set<std::pair<int32_t, std::array<int64_t, 2>>> places;
    std::size_t units = 0;
    for (const auto& text : lines) {
        StageFormation formation;
        std::string error;
        OA_CHECK(read(text, formation, error));
        // What a generator writes, one place line a unit.
        std::ostringstream generated;
        for (uint32_t index = 0; index < formation.count; ++index) {
            const int64_t x = formation.x + int64_t{index % formation.columns} * formation.spacing;
            const int64_t z = formation.z + int64_t{index / formation.columns} * formation.spacing;
            generated << "place " << formation.player << ' ' << formation.type << ' ' << x << ' '
                      << z << ' ' << formation.facing << '\n';
        }
        std::istringstream place_lines(generated.str());
        std::string place;
        for (uint32_t index = 0; std::getline(place_lines, place); ++index) {
            std::istringstream words(place);
            std::string action, type, facing;
            int32_t player{};
            int64_t x{}, z{};
            words >> action >> player >> type >> x >> z >> facing;
            OA_CHECK(player == formation.player && type == formation.type);
            OA_CHECK(facing == formation.facing);
            OA_CHECK((oa::app::formation_point(formation, index) == std::array<int64_t, 2>{x, z}));
            places.insert({player, {x, z}});
            ++units;
        }
    }
    OA_CHECK(units == 20'000);
    OA_CHECK(places.size() == 20'000);
}

} // namespace

int main() {
    complete_lines();
    refused_lines();
    rows_of_units();
    twenty_thousand_units();
    return oa::test::check_exit_status();
}
