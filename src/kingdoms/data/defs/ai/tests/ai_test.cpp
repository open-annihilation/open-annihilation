// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player profile lines: weights, limits, comments and missing words.

#include "oa/kingdoms/data/defs_ai.hpp"

#include "oa/test/check.hpp"

#include <string>

namespace {

using oa::kingdoms::data::defs_ai::ProfileLineKind;
using oa::kingdoms::data::defs_ai::parse_profile;

} // namespace

int main() {
    const auto profile = parse_profile(
        "// a note\n"
        "\n"
        "weight araarch 5\n"
        "weight arafly 1.5\n"
        "plan\n"
        "limit araarch 16\n"
        "limit zonwolf 12\r\n"
        "weight truncated#kept aside\n"
        "Weight othercase 9\n"
        "LIMIT othercase 4\n"
        "limit onlyname\n"
        "weight\n"
    );
    OA_CHECK(profile.lines.size() == 9);

    OA_CHECK(profile.lines[0].kind == ProfileLineKind::weight);
    OA_CHECK(profile.lines[0].unit == "araarch");
    OA_CHECK(profile.lines[0].weight == 5.0F);
    OA_CHECK(profile.lines[0].limit == 0);

    OA_CHECK(profile.lines[1].unit == "arafly");
    OA_CHECK(profile.lines[1].weight == 1.5F);

    OA_CHECK(profile.lines[2].kind == ProfileLineKind::limit);
    OA_CHECK(profile.lines[2].unit == "araarch");
    OA_CHECK(profile.lines[2].limit == 16);
    OA_CHECK(profile.lines[2].weight == 0.0F);

    OA_CHECK(profile.lines[3].unit == "zonwolf");
    OA_CHECK(profile.lines[3].limit == 12);

    OA_CHECK(profile.lines[4].kind == ProfileLineKind::weight);
    OA_CHECK(profile.lines[4].unit == "truncated");
    OA_CHECK(profile.lines[4].weight == 0.0F);

    OA_CHECK(profile.lines[5].kind == ProfileLineKind::weight);
    OA_CHECK(profile.lines[5].unit == "othercase");
    OA_CHECK(profile.lines[5].weight == 9.0F);

    OA_CHECK(profile.lines[6].kind == ProfileLineKind::limit);
    OA_CHECK(profile.lines[6].unit == "othercase");
    OA_CHECK(profile.lines[6].limit == 4);

    OA_CHECK(profile.lines[7].kind == ProfileLineKind::limit);
    OA_CHECK(profile.lines[7].unit == "onlyname");
    OA_CHECK(profile.lines[7].limit == 0);

    OA_CHECK(profile.lines[8].kind == ProfileLineKind::weight);
    OA_CHECK(profile.lines[8].unit.empty());
    OA_CHECK(profile.lines[8].weight == 0.0F);

    const auto partial = parse_profile("limit gate 16extra\nweight gate 2abc\n");
    OA_CHECK(partial.lines.size() == 2);
    OA_CHECK(partial.lines[0].limit == 16);
    OA_CHECK(partial.lines[1].weight == 2.0F);

    const std::string long_unit(200, 'u');
    const auto clipped = parse_profile("weight " + long_unit + " 3\n");
    // "weight" and its terminating NUL take 7 of the line's 126 text bytes.
    OA_CHECK(clipped.lines.size() == 1);
    OA_CHECK(clipped.lines[0].unit.size() == 119);
    OA_CHECK(clipped.lines[0].unit == std::string(119, 'u'));
    OA_CHECK(clipped.lines[0].weight == 0.0F);

    OA_CHECK(parse_profile("").lines.empty());
    OA_CHECK(parse_profile("# nothing\n   \n").lines.empty());
    return oa::test::check_exit_status();
}
