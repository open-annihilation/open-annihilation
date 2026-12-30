// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared profile split: word limit and what a plan line does.

#include "oa/data/profile_lines.hpp"

#include "oa/test/check.hpp"

#include <string>

namespace {

using oa::data::profile_lines::ProfilePlan;
using oa::data::profile_lines::profile_words_kingdoms;
using oa::data::profile_lines::profile_words_totala;
using oa::data::profile_lines::walk_profile_commands;
using oa::data::profile_lines::walk_profile_lines;

} // namespace

int main() {
    std::string many = "a";
    for (int index = 0; index < 20; ++index)
        many += " b";
    uint32_t totala_count = 0;
    walk_profile_lines<profile_words_totala>(many, [&](uint32_t, const auto& line) {
        totala_count = line.count;
    });
    uint32_t kingdoms_count = 0;
    walk_profile_lines<profile_words_kingdoms>(many, [&](uint32_t, const auto& line) {
        kingdoms_count = line.count;
    });
    OA_CHECK(totala_count == profile_words_totala);
    OA_CHECK(kingdoms_count == 21);

    const char* text = "weight a 1\nplan hard\nweight b 2\n";
    int kept = 0;
    bool accept = true;
    walk_profile_commands<profile_words_kingdoms>(
        text, ProfilePlan::keep, accept, [&](uint32_t, const auto&) { ++kept; }
    );
    OA_CHECK(kept == 2);
    OA_CHECK(accept);

    int followed = 0;
    bool gated = true;
    walk_profile_commands<profile_words_totala>(
        text, ProfilePlan::follow, gated, [&](uint32_t, const auto& line) {
            if (oa::data::profile_lines::same_profile_word(
                    oa::data::profile_lines::profile_word(line, 0), "plan"
                ))
                gated = false;
            else
                ++followed;
        }
    );
    OA_CHECK(followed == 1);
    OA_CHECK(!gated);
    return oa::test::check_exit_status();
}
