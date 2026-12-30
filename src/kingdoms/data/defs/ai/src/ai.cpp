// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player profiles. A profile is a list of weight and limit lines.

#include "oa/kingdoms/data/defs_ai.hpp"

#include "oa/data/profile_lines.hpp"

namespace oa::kingdoms::data::defs_ai {

Profile parse_profile(std::string_view text) {
    Profile profile;
    bool accept = true;
    oa::data::profile_lines::walk_profile_commands<oa::data::profile_lines::profile_words_kingdoms>(
        text, oa::data::profile_lines::ProfilePlan::keep, accept, [&](uint32_t, const auto& line) {
            const char* command = oa::data::profile_lines::profile_word(line, 0);
            ProfileLine entry;
            if (oa::data::profile_lines::same_profile_word(command, "weight")) {
                entry.kind = ProfileLineKind::weight;
                entry.unit = oa::data::profile_lines::profile_word(line, 1);
                entry.weight = oa::data::profile_lines::profile_weight(
                    oa::data::profile_lines::profile_word(line, 2)
                );
            } else if (oa::data::profile_lines::same_profile_word(command, "limit")) {
                entry.kind = ProfileLineKind::limit;
                entry.unit = oa::data::profile_lines::profile_word(line, 1);
                entry.limit = oa::data::profile_lines::profile_limit(
                    oa::data::profile_lines::profile_word(line, 2)
                );
            } else {
                return;
            }
            profile.lines.push_back(std::move(entry));
        }
    );
    return profile;
}

} // namespace oa::kingdoms::data::defs_ai
